#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <Preferences.h>
#include <WebServer.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "MotionSensor.h"
#include "ConsolePage.h"

#if !defined(CONFIG_IDF_TARGET_ESP32S3) || !defined(BOARD_HAS_PSRAM)
#error Select ESP32S3 Dev Module and enable PSRAM.
#elif defined(MOTION_ZERO_N4R2)
#if !defined(CONFIG_SPIRAM_MODE_QUAD)
#error For the 4 MB Zero select QSPI PSRAM.
#endif
#elif !defined(CONFIG_SPIRAM_MODE_OCT)
#error For the 8 MB Zero select OPI PSRAM.
#endif

// Both S3-Zero boards use the same pins. The display BL stays on 3V3.
constexpr int sckPin=4,mosiPin=6,csPin=7,dcPin=10,rstPin=5,buttonPin=0;
constexpr uint8_t displayRotation=0; // Original Zero screen mounting, independent of IMU axes.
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

void showConnection(){
  showingInfo=true;infoAt=millis();
  lcd.fillScreen(0);lcd.setTextWrap(false);
  auto label=[](int y,const char* name,const char* value){
    lcd.setCursor(14,y);lcd.setTextSize(1);lcd.setTextColor(0x76bb);lcd.print(name);
    lcd.setCursor(14,y+19);lcd.setTextSize(2);lcd.setTextColor(0xffff);lcd.print(value);
  };
  label(24,"Wi-Fi",apReady?ssid:"AP offline");
  label(94,"Password",publicPassword);
  label(164,"IP",WiFi.softAPIP().toString().c_str());
}
void sendState(){
  auto s=imu.latest();
  char json[384];
  motion::stateJson(json,sizeof json,engine,s.state,s.pose,fps10);
  server.sendHeader("Cache-Control","no-store");
  server.send(200,"application/json",json);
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
  if(path=="/api/scene"||path=="/api/game")imu.newView();
  if(previous!=engine.settings&&(!settingsReady||prefs.putUChar("toggles",engine.settings)!=1)){
    engine.settings=previous;
    server.send(503,"application/json","{\"error\":\"save_failed\"}");return;
  }
  showingInfo=false;
  sendState();
}
void startConsole(){
  snprintf(ssid,sizeof ssid,"MotionZero-%04X",unsigned(ESP.getEfuseMac()&0xFFFF));
  WiFi.mode(WIFI_AP);
  apReady=WiFi.softAP(ssid,publicPassword);
  if(!apReady){Serial.println("AP error");return;}
  server.on("/",HTTP_GET,[](){
    server.sendHeader("Content-Encoding","gzip");
    server.sendHeader("Cache-Control","no-cache");
    server.send_P(200,"text/html; charset=utf-8",reinterpret_cast<const char*>(consolePage),sizeof consolePage);
  });
  server.on("/api/state",HTTP_GET,sendState);
  for(const char *route:{"/api/scene","/api/game","/api/settings","/api/feed","/api/wake"})
    server.on(route,HTTP_POST,applyRequest);
  server.onNotFound([](){server.send(404,"application/json","{\"error\":\"not_found\"}");});
  server.begin();
}
void setup(){
  Serial.begin(115200);
  pinMode(buttonPin,INPUT_PULLUP);
  SPI.begin(sckPin,-1,mosiPin,csPin);
  lcd.init(240,240);lcd.setRotation(displayRotation);lcd.setSPISpeed(27000000);
  screen.data=static_cast<uint16_t*>(heap_caps_malloc(115200,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT));
  if(!screen.data){screen.data=static_cast<uint16_t*>(ps_malloc(115200));usingPsram=true;}
  if(!screen.data){lcd.fillScreen(0);lcd.print("Frame allocation failed");for(;;)delay(1000);}
  settingsReady=prefs.begin("motion-zero",false);
  engine.init(esp_random(),settingsReady?prefs.getUChar("toggles",motion::defaults):motion::defaults);
  if(!imu.begin())Serial.println("IMU task allocation failed");
  startConsole();
  showConnection();
  lastFrame=periodStart=millis();
  Serial.printf("MotionAquariumZero AP=%s IP=%s heap=%u PSRAM=%u framebuffer=%s\n",
        ssid,WiFi.softAPIP().toString().c_str(),ESP.getFreeHeap(),ESP.getPsramSize(),usingPsram?"psram":"internal");
}
void loop(){
  static bool buttonDown=false;
  static uint32_t buttonAt=0;
  // Consume sensor events before user commands. A gesture performed while
  // playing cannot leak into the normal aquarium when the game is stopped.
  imu.deliver(engine);
  if(apReady)server.handleClient();
  uint32_t now=millis();
  bool pressed=digitalRead(buttonPin)==LOW;
  if(pressed&&!buttonDown&&now-buttonAt>=280){
    if(showingInfo)showingInfo=false;else showConnection();
    buttonAt=now;engine.wake();
  }
  buttonDown=pressed;
  if(showingInfo&&now-infoAt<7500){
    lastFrame=periodStart=now;frames=0;
    delay(2);return;
  }
  showingInfo=false;
  uint32_t elapsed=now-lastFrame;
  if(elapsed<(engine.rest>=1?100u:40u)){delay(1);return;}
  lastFrame=now;
  const auto s=imu.latest();
  engine.update(elapsed,s.pose);
  engine.render(screen);
  lcd.startWrite();
  lcd.setAddrWindow(0,0,240,240);
  lcd.writePixels(screen.data,57600);
  lcd.endWrite();
  ++frames;
  if(now-periodStart>=3000){
    fps10=int(frames*10000/(now-periodStart));frames=0;periodStart=now;
    if(Serial){
      char json[384];motion::stateJson(json,sizeof json,engine,s.state,s.pose,fps10);
      Serial.printf("%s heap=%u stack=%u\n",json,ESP.getFreeHeap(),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
    }
  }
}
