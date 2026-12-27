#pragma once
#include <stdint.h>

// All deadlines use elapsed unsigned milliseconds, including across millis() wrap.
namespace eco {
constexpr uint32_t hotspotIdleMs=45000;
constexpr uint32_t sceneHoldMs=2000;
constexpr uint32_t tiltHoldMs=5000;
constexpr uint32_t sleepFrameMs=190; // The sleeping fish already swim at 10% speed.

struct RadioWindow {
  uint32_t usedAt=0;

  void renew(uint32_t now){usedAt=now;}
  bool canStop(uint32_t now,unsigned stations) {
    if(stations)renew(now);
    return !stations && uint32_t(now-usedAt)>=hotspotIdleMs;
  }
};

// Use one clock for both thresholds. A scene change must not restart the
// timer for the five-second radio gesture.
struct SideTilt {
  enum class Event : int8_t { Previous=-1, None=0, Next=1, Hotspot=2 };
  uint32_t tiltedAt=0;
  bool armed=false,holding=false,right=false,stepped=false;

  // A sensor already leaning at power-up must not start the radio.
  // Require a return to near upright before the first gesture and after a wake.
  Event sample(uint32_t now,bool ready,float x,float z) {
    const float side=x<0?-x:x;
    // A side-on tank has z near zero. Reject an inverted or lost sensor.
    if(!ready||!(z>=-.05f)||!(side<=1.01f)){
      *this={};
      return Event::None;
    }
    if(side<.32f&&z>.70f){armed=true;stepped=false;}
    if(!armed||!(side>=.46f)){
      holding=false;
      return Event::None;
    }
    if(!holding||right!=(x>0)){
      holding=side>=.50f;
      right=x>0;tiltedAt=now;
      return Event::None;
    }
    const uint32_t elapsed=now-tiltedAt;
    if(elapsed>tiltHoldMs){
      *this={};
      return Event::Hotspot;
    }
    if(!stepped&&elapsed>=sceneHoldMs){
      stepped=true;
      return right?Event::Next:Event::Previous;
    }
    return Event::None;
  }
};

// A slow stretch of normal reef animation needs extra CPU until the next
// rest or scene change. Avoid frequent switches on individual busy frames.
struct ClockBudget {
  unsigned samples=0;
  uint32_t totalUs=0;
  uint32_t lastAction=0;
  bool boosted=false,recentAction=false;
  void clear(){samples=0;totalUs=0;boosted=recentAction=false;}
  void record(uint32_t workUs){
    if(boosted)return;
    totalUs+=workUs;
    if(++samples==10){
      boosted=totalUs>1020000;
      totalUs=samples=0;
    }
  }
  unsigned target(bool sleeping,bool reef,bool action,uint32_t now){
    if(sleeping||!reef)clear();
    if(sleeping)return 160;
    if(action){lastAction=now;recentAction=true;}
    else if(uint32_t(now-lastAction)>=1500)recentAction=false;
    return (recentAction||!reef||boosted)?240:160;
  }
};
} // namespace eco
