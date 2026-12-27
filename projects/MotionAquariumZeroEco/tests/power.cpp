#include "../../MotionAquariumZero/Control.h"
#include "../PowerPolicy.h"
#include "../PanelTransfer.h"
#include "../DisplayRotation.h"
#include "../ManualEffects.h"
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using namespace motion;
static AquariumEngine engine;
static uint16_t pixels[Frame::count], panel[Frame::count];
static Frame frame{pixels};
static eco::PanelTransfer tx;
static int frames=0;

uint32_t transfer(bool dense=false){
  uint32_t written=0;
  auto n=tx.present(pixels,dense,[&](int x,int y,int w,int h,uint16_t* ptr){
    assert(x>=0&&y>=0&&w>0&&h>0&&x+w<=240&&y+h<=240);
    assert(ptr==pixels+y*240+x);
    for(int i=0;i<h;++i)std::memcpy(panel+(y+i)*240+x,ptr+i*240,2*w);
    written+=w*h;
  });
  assert(n==written&&n<=Frame::count);
  assert(std::memcmp(pixels,panel,sizeof(panel))==0);
  ++frames;
  return n;
}

void policies(){
  eco::RadioWindow radio;
  const uint32_t start=0xfffffe00u;
  radio.renew(start);
  assert(!radio.canStop(start+44999,0));
  assert(!radio.canStop(start+45000,1));
  assert(!radio.canStop(start+85000,0));
  assert(radio.canStop(start+90000,0));
  eco::SideTilt tilt;
  auto request=[&](uint32_t t,bool ready,float x,float z){
    return tilt.sample(t,ready,x,z)==eco::SideTilt::Event::Hotspot;
  };
  assert(!request(start,false,1,.6f));
  // Starting the board already on its side is not a gesture.
  assert(!request(start-12000,true,-.80f,.60f));
  assert(!request(start-500,true,-.80f,.60f));
  assert(!request(start-100,true,0,1));
  assert(!request(start,true,.55f,.86f));
  assert(!request(start+4999,true,.55f,.86f));
  assert(!request(start+5000,true,.60f,.80f));
  assert(request(start+5001,true,.60f,.80f));
  assert(!request(start+60000,true,.60f,.80f));
  assert(!request(start+70000,true,-.60f,.80f));
  tilt={};
  assert(!request(7000,true,.10f,.98f));
  assert(!request(8000,true,-.60f,.80f));
  assert(!request(9600,true,-.44f,.9f));
  assert(!request(9900,true,-.55f,.82f));
  assert(!request(13900,true,-.48f,.88f));
  assert(!request(14890,true,.60f,.80f));
  assert(!request(19890,true,.60f,.80f));
  assert(request(19891,true,.60f,.80f));
  assert(!request(20000,true,0,1));
  assert(!request(20100,true,.6f,.8f));
  assert(!request(23900,false,0,1));
  assert(!request(29000,true,.6f,.8f));
  assert(!request(35000,true,.6f,.8f));
  assert(!request(36000,true,0,1));
  assert(!request(37000,true,.6f,-.8f));
  assert(!request(44000,true,.6f,-.8f));
  assert(!request(45000,true,0,1));
  assert(!request(46000,true,-1,0));
  assert(request(51001,true,-1,0));
  eco::ClockBudget clocks;
  assert(clocks.target(false,true,false,1)==160);
  assert(clocks.target(false,true,true,start)==240);
  assert(clocks.target(false,true,false,start+1499)==240);
  assert(clocks.target(false,true,false,start+1500)==160);
  for(int i=0;i<10;i++)clocks.record(101000);
  assert(clocks.target(false,true,false,4500)==160);
  for(int i=0;i<10;i++)clocks.record(104000);
  assert(clocks.target(false,true,false,6000)==240);
  assert(clocks.target(true,true,false,6500)==160);
  assert(clocks.target(false,true,false,6700)==160);
  assert(clocks.target(false,false,false,6800)==240);
  assert(eco::sleepFrameMs<250);
  std::puts("PASS radio: flat arming, >5 s, reversal, dropouts, inversion, timeout, unsigned wrap and CPU budget");
}

void rectangularWrites(){
  std::memset(panel,0x55,sizeof panel);
  assert(transfer()==57600);
  assert(transfer()==0);
  for(int x=0;x<240;x+=7){
    std::memset(pixels,0,sizeof pixels);
    for(int y=0;y<240;y+=8)pixels[y*240+(x+y)%240]=0x5aaf;
    pixels[57599]=0xf00f;
    transfer();
  }
  std::memset(pixels,0xff,sizeof pixels);transfer(true);
  std::memset(pixels,0,sizeof pixels);assert(transfer()==57600);
}

void panelDirections(){
  using Result=eco::DisplayRotation::Result;
  eco::DisplayRotation r;
  assert(r.angleDegrees()==90);
  r.restore(255);
  assert(r.angleDegrees()==90);
  r.restore(0);
  assert(r.angleDegrees()==0);
  uint8_t persisted=0,physical=0;
  int writes=0,rotations=0;
  auto save=[&](uint8_t turns){persisted=turns;++writes;return true;};
  auto apply=[&](uint8_t turns){
    assert(turns==persisted&&turns==r.turns);
    physical=turns;++rotations;
    std::memset(panel,0xff,sizeof(panel));
    tx.invalidate();
  };
  const char *invalid[]={nullptr,"","1","90x","90.0"," 90","-90","360","45","00","090","270 "};
  for(const auto *s:invalid)assert(r.change(s,save,apply)==Result::Invalid);
  assert(r.change("0",save,apply)==Result::Unchanged);
  assert(r.change("90",[](uint8_t){return false;},apply)==Result::SaveFailed);
  assert(!writes&&!rotations&&r.turns==0);
  // Check every pair of consecutive orientations, including no-op writes.
  for(unsigned a=0;a<4;++a)for(unsigned b=0;b<4;++b){
    for(unsigned next:{a,b}){
      char degree[8];std::snprintf(degree,sizeof degree,"%u",next*90u);
      const auto count=writes;
      const bool changed=next!=physical;
      const auto result=r.change(degree,save,apply);
      assert(result==(changed?Result::Applied:Result::Unchanged));
      assert(writes==count+changed&&rotations==writes&&physical==next);
      eco::DisplayRotation boot;boot.restore(persisted);
      assert(boot.angleDegrees()==next*90u&&boot.turns==physical);
      if(changed)assert(transfer()==Frame::count);
      char json[384];
      assert(eco::consoleState(json,sizeof json,engine,Imu::Offline,{},101,boot));
      char suffix[32];std::snprintf(suffix,sizeof suffix,",\"rotation\":%s}",degree);
      assert(std::strstr(json,suffix));
      assert(std::strstr(json,"\"restRequested\":false,\"effectsBusy\":false"));
      const auto len=std::strlen(json);
      assert(!eco::consoleState(json,len,engine,Imu::Offline,{},101,boot));
      assert(!eco::consoleState(json,2,engine,Imu::Offline,{},101,boot));
    }
  }
  std::printf("Rotation: all 16 pairs, invalid values, save failure, startup restore, full redraw and state JSON passed\n");
}

void manualActions(){
  eco::ManualEffects manual;
  Attitude pose{};
  auto run=[&](const char* name){return manual.trigger(engine,name,pose);};
  auto state=[&](const char* key){
    char out[384];
    assert(eco::consoleState(out,sizeof out,engine,pose.ready?Imu::Ready:Imu::Offline,pose,101,{}));
    return std::strstr(out,key)!=nullptr;
  };
  assert(equal(run(nullptr),"invalid_argument")&&equal(run(""),"invalid_argument"));
  assert(equal(run("feed"),"invalid_argument")&&equal(run("Sleep"),"invalid_argument"));
  for(auto scene:{SceneId::Reef,SceneId::Symbol,SceneId::Pixel}){
    pose={};engine.init(23456);engine.select(scene);
    auto &w=engine.reefScene.water;
    assert(state("\"imu\":\"offline\"")&&state("\"rotation\":90"));
    assert(!run("shake")&&w.waves[0].age==0);
    engine.update(120,pose);
    assert(std::fabs(w.sway)>.5f);
    assert(!run("shake")&&w.waves[0].sign==-w.waves[1].sign);
    assert(!run("tsunami")&&w.storm==0&&state("\"effectsBusy\":true"));
    assert(equal(run("sleep"),"busy")&&equal(run("vortex"),"busy"));
    for(int i=0;i<68;i++)engine.update(100,pose);
    assert(state("\"storm\":false")&&equal(run("tsunami"),"busy"));
    for(int i=0;i<4;i++)engine.update(100,pose);
    assert(!run("vortex")&&w.spin==0&&state("\"spin\":true"));
    assert(equal(run("shake"),"busy")&&equal(run("tsunami"),"busy"));
    for(int i=0;i<62;i++)engine.update(100,pose);
    assert(!run("sleep")&&state("\"restRequested\":true")&&engine.rest==0);
    assert(!run("sleep"));
    engine.update(100,pose);
    assert(engine.rest>0&&engine.rest<.1f&&state("\"resting\":true"));
    for(int i=0;i<58;i++)engine.update(100,pose);
    assert(engine.rest==1&&w.sleep==1);
    assert(command(engine,Imu::Offline,"/api/wake","")==Result::Ok&&state("\"restRequested\":false"));
    for(int i=0;i<8;i++)engine.update(100,pose);
    assert(engine.rest==0);
    pose.ready=true;pose.activeAt=4321;
    assert(!run("sleep"));engine.update(100,pose);assert(engine.rest>0);
    ++pose.activeAt;engine.update(100,pose);assert(engine.rest==0);
    assert(!run("sleep"));
    assert(command(engine,Imu::Offline,"/api/feed","")==Result::Ok&&engine.foodCount()==8);
    assert(equal(run("sleep"),"busy")&&engine.foodCount()==8&&engine.quiet==0);
    engine.configure(Wave,false);engine.configure(Tsunami,false);engine.configure(Sleep,false);
    assert(equal(run("shake"),"wave_off")&&equal(run("tsunami"),"tsunami_off")&&equal(run("sleep"),"sleep_off"));
    assert(engine.settings==0);
    engine.startGame(GameId::Sand);
    for(auto id:{"sleep","vortex","shake","tsunami"})assert(equal(run(id),"game_active"));
  }
  engine.init(31254);
  std::puts("PASS all 3 tanks: offline manual actions, guard rails, dimming, sensor wake, explicit wake, feed and settings");
}

void exercise(const char* name,SceneId scene,GameId game) {
  engine.select(scene);
  if(game!=GameId::Off)engine.startGame(game);
  uint32_t total=0,cruise=0;
  for(int k=0;k<480;++k){
    if(k==90)engine.handle(Action::Feed);
    if(k==140)engine.handle(Action::ShakeRight);
    if(k==170)engine.handle(Action::SpinLeft);
    if(k==255)engine.handle(Action::SurgeRight);
    if(k==359)engine.quiet=motion::sleepAfter;
    if(k==439)engine.wake();
    if(k==343){std::memset(panel,0xce,sizeof panel);tx.invalidate();}
    Attitude a{};
    if(k>=100&&k<=310){
      a.ready=true;a.x=.41f*fastSin(.04f*k);a.z=.93f;a.activeAt=uint32_t(k+1);
    }
    engine.update(engine.rest>=1?eco::sleepFrameMs:100,a);
    engine.render(frame);
    auto sent=transfer(engine.inTank()&&scene==SceneId::Pixel);
    total+=sent;if(k<90)cruise+=sent;
  }
  std::printf("%-9s cruise %.1f%%, mixed %.1f%% of full display writes\n",
              name,100.*cruise/(90*Frame::count),100.*total/(480*Frame::count));
}
}
int main(){
  policies();rectangularWrites();
  engine.init(325147);
  manualActions();
  exercise("reef",SceneId::Reef,GameId::Off);
  exercise("symbol",SceneId::Symbol,GameId::Off);
  exercise("pixel",SceneId::Pixel,GameId::Off);
  exercise("stars",SceneId::Reef,GameId::Stars);
  exercise("sand",SceneId::Reef,GameId::Sand);
  exercise("neptune",SceneId::Reef,GameId::Neptune);
  panelDirections();
  std::printf("PASS, %d screen reconstructions, every RGB565 pixel matched.\n",frames);
}
