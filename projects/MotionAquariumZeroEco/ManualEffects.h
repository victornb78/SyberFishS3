#pragma once
#include "../MotionAquariumZero/Control.h"
#include "DisplayRotation.h"

namespace eco {
// The web handler runs on the render thread. Reuse the same actions as
// the IMU without simulating a tilt, changing settings, or queuing a gesture.
struct ManualEffects {
  bool shakeLeft=false,surgeLeft=false,spinLeft=false;

  static bool resting(const motion::AquariumEngine &e){
    return e.inTank()&&e.quiet>=motion::sleepAfter;
  }
  static bool busy(const motion::AquariumEngine &e){
    const auto &water=e.reefScene.water;
    return water.storm<7||water.spin<6;
  }
  const char *trigger(motion::AquariumEngine &engine,const char *name,const Attitude &pose){
    const bool shake=motion::equal(name,"shake");
    const bool surge=motion::equal(name,"tsunami");
    const bool spin=motion::equal(name,"vortex");
    const bool sleep=motion::equal(name,"sleep");
    if(!shake&&!surge&&!spin&&!sleep)return "invalid_argument";
    if(!engine.inTank())return "game_active";
    if(shake&&!(engine.settings&motion::Wave))return "wave_off";
    if(surge&&!(engine.settings&motion::Tsunami))return "tsunami_off";
    if(sleep&&!(engine.settings&motion::Sleep))return "sleep_off";
    // Water::vortex and Water::surge ignore commands until storm reaches 7.
    // Don't acknowledge a request while an effect would be invisible.
    if(busy(engine))return "busy";
    if(sleep){
      if(engine.foodCount())return "busy";
      // Skip only the waiting period. The next real movement still wakes us.
      engine.lastMovement=pose.activeAt;
      engine.quiet=motion::sleepAfter;
    }else if(shake){
      engine.handle(shakeLeft?Action::ShakeLeft:Action::ShakeRight);
      shakeLeft=!shakeLeft;
    }else if(surge){
      engine.handle(surgeLeft?Action::SurgeLeft:Action::SurgeRight);
      surgeLeft=!surgeLeft;
    }else{
      engine.handle(spinLeft?Action::SpinLeft:Action::SpinRight);
      spinLeft=!spinLeft;
    }
    return nullptr;
  }
};

// Keep the visual fade (resting) separate from the requested state. The
// console can show Wake immediately, even before the first dimmed frame.
inline bool consoleState(char *json,size_t capacity,const motion::AquariumEngine &engine,
                         motion::Imu imu,const Attitude &pose,int fps10,const DisplayRotation &rotation){
  const int n=motion::stateJson(json,capacity,engine,imu,pose,fps10);
  if(n<2||size_t(n)>=capacity||json[n-1]!='}')return false;
  const size_t available=capacity-size_t(n-1);
  const int extra=std::snprintf(json+n-1,available,
    ",\"restRequested\":%s,\"effectsBusy\":%s,\"rotation\":%u}",
    motion::flag(ManualEffects::resting(engine)),motion::flag(ManualEffects::busy(engine)),
    rotation.angleDegrees());
  return extra>0&&size_t(extra)<available;
}
} // namespace eco
