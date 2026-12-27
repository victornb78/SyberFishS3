#pragma once
#include <cstdint>
#include <cstring>

namespace eco {
// The LCD takes quarter turns, the web interface always speaks degrees.
struct DisplayRotation {
  // Clockwise quarter turn from the original ST7789 mounting.
  static constexpr uint8_t defaultTurns=1;
  uint8_t turns=defaultTurns;
  enum class Result { Unchanged, Applied, Invalid, SaveFailed };

  void restore(uint8_t saved){turns=saved<4?saved:defaultTurns;}
  unsigned angleDegrees()const{return unsigned(turns)*90u;}

  template<class Save,class Apply>
  Result change(const char* value,Save save,Apply apply){
    static constexpr const char* labels[]={"0","90","180","270"};
    uint8_t next=0;
    if(!value)return Result::Invalid;
    while(next<4 && std::strcmp(value,labels[next])!=0)++next;
    if(next==4)return Result::Invalid;
    if(next==turns)return Result::Unchanged;
    if(!save(next))return Result::SaveFailed;
    turns=next;
    apply(turns);
    return Result::Applied;
  }
};
} // namespace eco
