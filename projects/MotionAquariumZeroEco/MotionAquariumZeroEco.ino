#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "../MotionAquariumZero/MotionSensor.h"
#include "ConsolePage.h"
#include "DisplayRotation.h"
#include "ManualEffects.h"
#include "PowerPolicy.h"
#include "TiltControl.h"
#include "PanelTransfer.h"
#include "ZeroThermal.h"

#if !defined(CONFIG_IDF_TARGET_ESP32S3) || !defined(BOARD_HAS_PSRAM)
#error Select ESP32S3 Dev Module and enable PSRAM.
#elif !defined(CONFIG_SPIRAM_MODE_OCT) || defined(MOTION_ZERO_N4R2)
#error Use the 8 MB Zero with OPI PSRAM.
#endif

// Both S3-Zero boards use the same pins. The display BL stays on 3V3.
constexpr int sckPin=4,mosiPin=6,csPin=7,dcPin=10,rstPin=5,buttonPin=0;
eco::DisplayRotation displayRotation; // Panel mounting is independent of IMU axes.
constexpr char publicPassword[]="12345678"; // Project's public demonstration AP
Adafruit_ST7789 lcd(&SPI,csPin,dcPin,rstPin);
WebServer server(80);
Preferences prefs;
sensor::Inertial imu;
motion::AquariumEngine engine;
motion::Frame screen{};
char ssid[24];
bool apReady=false,settingsReady=false,showingInfo=false,usingPsram=false;
uint32_t infoAt=0,lastFrame=0,periodStart=0,frames=0;
int fps10=0;
eco::RadioWindow radioWindow;
eco::SideTilt sideTilt;
eco::PanelTransfer transfer;
eco::ClockBudget budget;
eco::ManualEffects manualEffects;
uint32_t checkedAt=0,workSum=0,pixelsSum=0,drawSum=0;
unsigned clients=0;

// A tap can finish while a 240x240 frame is being drawn. Only latch the
// edge in the ISR. All Wi-Fi and display calls stay in loop().
volatile uint32_t bootEdges=0;
void ARDUINO_ISR_ATTR rememberBootPress(){bootEdges=bootEdges+1;}

// Do not register HTTP callbacks again on each wake.
void openConsole(){
  radioWindow.renew(millis());
  if(apReady)return;
  apReady=WiFi.mode(WIFI_AP)&&WiFi.softAP(ssid,publicPassword);
  if(!apReady){
    Serial.println("AP error");
    WiFi.mode(WIFI_OFF);
    return;
  }
  server.begin();
  clients=0;
  checkedAt=millis();
  radioWindow.renew(checkedAt);
  Serial.printf("AP on %s\n",ssid);
}

void showConnection();
void updateRadio(uint32_t now){
  const auto s=imu.latest();
  const auto event=sideTilt.sample(now,s.pose.ready,s.pose.x,s.pose.z);
  if(!showingInfo&&eco::changeTank(engine,event)){
    imu.newView();
    transfer.invalidate();
    budget.clear();
    Serial.printf("Scene gesture: %s -> %s\n",
      event==eco::SideTilt::Event::Next?"right":"left",motion::sceneName(engine.scene));
  }
  if(event==eco::SideTilt::Event::Hotspot){
    const bool wasOff=!apReady;
    openConsole();
    if(wasOff){
      showConnection();
      engine.wake();
      Serial.println("Console gesture: tilt");
    }
    return; // Opening Wi-Fi advances millis() beyond the original timestamp.
  }
  if(!apReady||now-checkedAt<500)return;
  checkedAt=now;
  clients=WiFi.softAPgetStationNum();
  if(!radioWindow.canStop(now,clients))return;
  server.stop();
  if(WiFi.mode(WIFI_OFF)){
    apReady=false;
    Serial.printf("AP off ms=%lu idle\n",(unsigned long)millis());
  }else{
    server.begin();
    radioWindow.renew(millis());
    Serial.println("AP stop failed, retry later");
  }
}

void sendArea(int x,int y,int w,int h,uint16_t* data){
  lcd.setAddrWindow(x,y,w,h);
  if(w==240)lcd.writePixels(data,w*h);
  else for(int i=0;i<h;++i)lcd.writePixels(data+i*240,w);
}

void showConnection(){
  transfer.invalidate();
  showingInfo=true;infoAt=millis();
  lcd.fillScreen(0);lcd.setTextWrap(false);
  auto label=[](int y,const char* name,const char* value){
    lcd.setCursor(14,y);lcd.setTextSize(1);lcd.setTextColor(0x76bb);lcd.print(name);
    lcd.setCursor(14,y+19);lcd.setTextSize(2);lcd.setTextColor(0xffff);lcd.print(value);
  };
  if(!apReady){
    label(24,"Wi-Fi","AP offline");
    label(96,"Retry","Press BOOT");
    return;
  }
  label(24,"Wi-Fi",ssid);
  label(94,"Password",publicPassword);
  label(164,"IP",WiFi.softAPIP().toString().c_str());
}
bool formatState(char *json,size_t capacity,const sensor::Snapshot &s){
  return eco::consoleState(json,capacity,engine,s.state,s.pose,fps10,displayRotation);
}
void sendState(){
  char json[384];
  server.sendHeader("Cache-Control","no-store");
  if(!formatState(json,sizeof json,imu.latest())){
    server.send(500,"application/json","{\"error\":\"state_overflow\"}");
    return;
  }
  server.send(200,"application/json",json);
}
void rotatePanel(){
  using Result=eco::DisplayRotation::Result;
  const String value=server.arg("degrees");
  const auto result=displayRotation.change(value.c_str(),[](uint8_t turns){
    return settingsReady&&prefs.putUChar("rotation",turns)==1;
  },[](uint8_t turns){
    lcd.setRotation(turns);
    transfer.invalidate(); // No old tile is valid in the new coordinate system.
    if(showingInfo)showConnection();
    else engine.wake();
    Serial.printf("Display rotation=%u saved\n",displayRotation.angleDegrees());
  });
  if(result==Result::Invalid){
    server.send(400,"application/json","{\"error\":\"invalid_argument\"}");
  }else if(result==Result::SaveFailed){
    server.send(503,"application/json","{\"error\":\"save_failed\"}");
  }else sendState();
}
void applyRequest(){
  const String path=server.uri();
  String arg;
  if(path=="/api/scene")arg=server.arg("id");
  else if(path=="/api/game")arg=server.arg("action");
  else if(path=="/api/settings")arg=server.arg("key");
  const String value=server.arg(path=="/api/game"?"id":"enabled");
  auto s=imu.latest();
  uint8_t previous=engine.settings;
  auto result=motion::command(engine,s.state,path.c_str(),arg.c_str(),value.c_str());
  if(result!=motion::Result::Ok){
    server.send(result==motion::Result::Invalid?400:409,"application/json",
                String("{\"error\":\"")+motion::errorCode(result)+"\"}");
    return;
  }
  if(path=="/api/scene"||path=="/api/game"){
    imu.newView();
    sideTilt={}; // Prevent a held game input from changing the restored tank.
  }
  if(previous!=engine.settings&&(!settingsReady||prefs.putUChar("toggles",engine.settings)!=1)){
    engine.settings=previous;
    server.send(503,"application/json","{\"error\":\"save_failed\"}");return;
  }
  showingInfo=false;
  sendState();
}
void triggerEffect(){
  const String name=server.arg("action");
  const char *error=manualEffects.trigger(engine,name.c_str(),imu.latest().pose);
  if(error){
    server.send(motion::equal(error,"invalid_argument")?400:409,"application/json",
                String("{\"error\":\"")+error+"\"}");
    return;
  }
  showingInfo=false;
  sendState();
}
void configureConsole(){
  snprintf(ssid,sizeof ssid,"MotionZero-%04X",unsigned(ESP.getEfuseMac()&0xFFFF));
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  server.on("/",HTTP_GET,[](){
    server.sendHeader("Content-Encoding","gzip");
    server.sendHeader("Cache-Control","no-cache");
    server.send_P(200,"text/html; charset=utf-8",reinterpret_cast<const char*>(consolePage),sizeof consolePage);
  });
  server.on("/api/state",HTTP_GET,sendState);
  server.on("/api/rotation",HTTP_POST,rotatePanel);
  server.on("/api/effect",HTTP_POST,triggerEffect);
  for(const char *route:{"/api/scene","/api/game","/api/settings","/api/feed","/api/wake"})
    server.on(route,HTTP_POST,applyRequest);
  server.onNotFound([](){server.send(404,"application/json","{\"error\":\"not_found\"}");});
}
void setup(){
  Serial.begin(115200);
  pinMode(buttonPin,INPUT_PULLUP);
  SPI.begin(sckPin,-1,mosiPin,csPin);
  settingsReady=prefs.begin("motion-zero",false);
  displayRotation.restore(settingsReady?prefs.getUChar("rotation",eco::DisplayRotation::defaultTurns)
                                     :eco::DisplayRotation::defaultTurns);
  lcd.init(240,240);lcd.setRotation(displayRotation.turns);lcd.setSPISpeed(27000000);
  screen.data=static_cast<uint16_t*>(heap_caps_malloc(115200,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
  if(!screen.data){screen.data=static_cast<uint16_t*>(ps_malloc(115200));usingPsram=true;}
  if(!screen.data){lcd.fillScreen(0);lcd.print("Frame allocation failed");for(;;)delay(1000);}
  engine.init(esp_random(),settingsReady?prefs.getUChar("toggles",motion::defaults):motion::defaults);
  if(!imu.begin(eco::baseMount))Serial.println("IMU task allocation failed");
  configureConsole();
  attachInterrupt(digitalPinToInterrupt(buttonPin),rememberBootPress,FALLING);
  lastFrame=periodStart=millis();
  Serial.printf("MotionAquariumZero AP=off rotation=%u heap=%u PSRAM=%u framebuffer=%s\n",
        displayRotation.angleDegrees(),ESP.getFreeHeap(),ESP.getPsramSize(),usingPsram?"psram":"internal");
}
void loop(){
  static uint32_t seenEdges=0,buttonAt=0;
  // Consume sensor events before user commands. A gesture performed while
  // playing cannot leak into the normal aquarium when the game is stopped.
  imu.deliver(engine);
  if(apReady)server.handleClient();
  uint32_t now=millis();
  const uint32_t edges=bootEdges;
  const bool pressed=edges!=seenEdges;
  seenEdges=edges;
  if(pressed&&(!buttonAt||now-buttonAt>=280)){
    sideTilt={};
    openConsole();
    if(showingInfo)showingInfo=false;else showConnection();
    buttonAt=millis();engine.wake();
    Serial.println(showingInfo?"BOOT: show connection":"BOOT: return to tank");
  }
  updateRadio(millis());
  now=millis();
  if(showingInfo&&now-infoAt<7500){
    lastFrame=periodStart=now;frames=workSum=pixelsSum=drawSum=0;
    delay(2);return;
  }
  showingInfo=false;
  uint32_t elapsed=now-lastFrame;
  const auto s=imu.latest();
  const bool reef=engine.inTank()&&engine.scene==motion::SceneId::Reef;
  const bool moving=s.pose.ready&&s.pose.activeAt!=engine.lastMovement;
  const bool sleeping=engine.rest>=1&&engine.quiet>=motion::sleepAfter&&!moving;
  const auto &water=engine.reefScene.water;
  // The first valid pose stamps activeAt even on a still table. Let update()
  // establish that baseline without asking for a burst of extra CPU.
  const bool action=(moving&&engine.lastMovement!=0)||engine.foodCount()>0||
                    water.storm<6.7f||water.spin<6;
  const uint32_t interval=sleeping?eco::sleepFrameMs:(reef&&!action?98u:40u);
  if(elapsed<interval){delay(sleeping?4:1);return;}
  lastFrame=now;
  unsigned target=budget.target(sleeping,reef,action,now);
  if(getCpuFrequencyMhz()!=target)setCpuFrequencyMhz(target);
  const uint32_t begin=micros();
  engine.update(elapsed,s.pose);
  engine.render(screen);
  drawSum+=micros()-begin;
  lcd.startWrite();
  const bool dense=engine.inTank()&&engine.scene==motion::SceneId::Pixel;
  pixelsSum+=transfer.present(screen.data,dense,sendArea);
  lcd.endWrite();
  const uint32_t work=micros()-begin;
  workSum+=work;
  if(reef&&!sleeping&&!action&&target==160&&engine.rest==0)budget.record(work);
  ++frames;
  if(now-periodStart>=3000){
    fps10=int(frames*10000/(now-periodStart));periodStart=now;
    if(Serial){
      reportZeroTemperature(clients);
      Serial.printf("ECO cpu=%u ap=%d work_us=%u draw_us=%u pixels=%u\n",
                    unsigned(getCpuFrequencyMhz()),int(apReady),unsigned(workSum/frames),
                    unsigned(drawSum/frames),unsigned(pixelsSum/frames));
      char json[384];
      if(formatState(json,sizeof json,s))
        Serial.printf("%s heap=%u stack=%u\n",json,ESP.getFreeHeap(),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
    }
    frames=workSum=pixelsSum=drawSum=0;
  }
}
