// Reuse the original simulation, renderer and 200 Hz IMU input. Only the
// Eco-specific commands and status fields need an additional browser bridge.
#include "../../MotionAquariumZero/tests/preview.cpp"
#include "../ManualEffects.h"
#include "../TiltControl.h"

namespace {
eco::ManualEffects manual;
eco::DisplayRotation panel;
eco::SideTilt tilt;
unsigned radioRequests=0;
}

EXPOSE(mountedReading) void mountedReading(float ax,float ay,float az,float gx,float gy,float gz){
  engine.handle(detector.sample(ax,ay,az,gx,gy,gz,tick+=5,eco::baseMount));
}
EXPOSE(ecoAdvance) void ecoAdvance(unsigned ms){
  const auto &p=detector.pose;
  auto event=tilt.sample(tick,p.ready,p.x,p.z);
  if(eco::changeTank(engine,event))detector.newView();
  if(event==eco::SideTilt::Event::Hotspot)++radioRequests;
  advance(ms);
}
EXPOSE(resetTilt) void resetTilt(){tilt={};}
EXPOSE(hotspotCount) unsigned hotspotCount(){return radioRequests;}

EXPOSE(ecoRequest) int ecoRequest(){
  const char *error=nullptr;
  if(equal(io,"/api/effect"))error=manual.trigger(engine,io+64,detector.pose);
  else if(equal(io,"/api/rotation")){
    const auto result=panel.change(io+64,[](uint8_t){return true;},[](uint8_t){engine.wake();});
    if(result==eco::DisplayRotation::Result::Invalid)error="invalid_argument";
  }else error="invalid_argument";
  if(!error)return 0;
  std::snprintf(io,sizeof io,"{\"error\":\"%s\"}",error);
  return 1;
}
EXPOSE(ecoState) void ecoState(){
  const Imu imu=detector.ready?Imu::Ready:Imu::Calibrating;
  if(!eco::consoleState(io,384,engine,imu,detector.pose,0,panel))
    std::snprintf(io,sizeof io,"{\"error\":\"state_overflow\"}");
}
