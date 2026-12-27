#include "../Control.h"
#include <new>

using namespace motion;
namespace {
AquariumEngine engine;
Motion detector;
uint16_t pixels[Frame::count];
Frame screen{pixels};
uint32_t tick=0;
char io[512];
}
#define EXPOSE(name) extern "C" __attribute__((export_name(#name)))
EXPOSE(boot) void boot(unsigned seed){
  new(&engine) AquariumEngine{};
  engine.init(seed);
  detector=Motion{};tick=0;
  for(int i=0;i<210;i++)detector.sample(0,0,1,0,0,0,tick+=5);
}
EXPOSE(reading) void reading(float ax,float ay,float az,float gx,float gy,float gz){
  engine.handle(detector.sample(ax,ay,az,gx,gy,gz,tick+=5));
}
EXPOSE(advance) void advance(unsigned ms){engine.update(ms,detector.pose);}
EXPOSE(frame) uint16_t *frame(){engine.render(screen);return pixels;}
EXPOSE(buffer) char *buffer(){return io;}
EXPOSE(request) int request(){
  auto r=command(engine,detector.ready?Imu::Ready:Imu::Calibrating,io,io+64,io+128);
  if(r==Result::Ok&&(equal(io,"/api/game")||equal(io,"/api/scene")))detector.newView();
  if(r!=Result::Ok)std::snprintf(io,sizeof io,"{\"error\":\"%s\"}",errorCode(r));
  return int(r);
}
EXPOSE(state) char *state(){
  stateJson(io,sizeof io,engine,detector.ready?Imu::Ready:Imu::Calibrating,detector.pose,0);
  return io;
}
EXPOSE(idle) void idle(){
  if(engine.inTank()&&(engine.settings&Sleep)){
    engine.lastMovement=detector.pose.activeAt;
    engine.quiet=sleepAfter;
  }
}
EXPOSE(goal) float goal(int field){
  auto &g=engine.stars;
  if(field==0)return g.clown.x;
  if(field==1)return g.clown.y;
  if(field==2)return g.velocity.x;
  if(field==3)return g.velocity.y;
  if(field==4)return float(g.score);
  if(field==5)return g.finale;
  if(field==6)return engine.quiet;
  if(field==7)return engine.reefScene.water.storm;
  if(field==8)return engine.rest;
  if(field==9)return float(engine.foodCount());
  if(field>=10&&field<25){
    auto &s=g.stars[(field-10)/3];
    return (field-10)%3==2?float(s.eaten):(field-10)%3==0?s.pos.x:s.pos.y;
  }
  return 0;
}
