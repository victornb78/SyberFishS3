#pragma once
#include "../MotionAquariumZero/Control.h"
#include "PowerPolicy.h"

namespace eco {
// The installed GY-521 needs a half-turn relative to the original axes.
// Screen rotation independently compensates for the LCD mounting.
constexpr Motion::Mount baseMount=Motion::Mount::Turn180;

// A game keeps both axes for steering even during a sustained tilt.
inline bool changeTank(motion::AquariumEngine &engine,SideTilt::Event event){
  using Id=motion::SceneId;
  if(!engine.inTank()||(event!=SideTilt::Event::Next&&event!=SideTilt::Event::Previous))
    return false;
  constexpr Id order[]={Id::Reef,Id::Symbol,Id::Pixel};
  const int current=engine.scene==Id::Reef?0:engine.scene==Id::Symbol?1:2;
  const int step=event==SideTilt::Event::Next?1:-1;
  engine.select(order[(current+step+3)%3]);
  return true;
}
} // namespace eco
