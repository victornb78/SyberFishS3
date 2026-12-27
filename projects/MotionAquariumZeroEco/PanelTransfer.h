#pragma once
#include <stdint.h>

namespace eco {
// Keep just a 120-byte occupancy map. Only tiles that are known black in BOTH
// images may be skipped, so no hash collisions or stale fish silhouettes.
struct PanelTransfer {
  static constexpr int width=240,block=8,side=width/block;
  static constexpr uint32_t all=(uint32_t(1)<<side)-1;
  uint32_t previous[side]{};
  bool force=true;
  uint16_t sweep=0;

  void invalidate(){force=true;}
  static uint32_t occupied(const uint16_t* row){
    uint32_t mask=0;
    for(int column=0;column<side;++column){
      for(int y=0;y<block;++y){
        const uint16_t *p=row+column*block+y*width;
        if(p[0]|p[1]|p[2]|p[3]|p[4]|p[5]|p[6]|p[7]){
          mask|=uint32_t(1)<<column;break;
        }
      }
    }
    return mask;
  }

  // send(x,y,w,h,topLeft) reads h rows from an immutable 240-pixel stride.
  template<class Send> uint32_t present(uint16_t* pixels,bool dense,Send send){
    if(dense){
      send(0,0,width,width,pixels);
      invalidate();
      return width*width;
    }
    uint32_t masks[side];
    for(int row=0;row<side;++row){
      const uint32_t next=occupied(pixels+row*block*width);
      masks[row]=force?all:(next|previous[row]);
      previous[row]=next;
    }
    // Occasionally repair one background band on a write-only SPI display.
    if(++sweep==4*side)sweep=0;
    if(sweep%4==0)masks[sweep/4]=all;
    force=false;
    uint32_t transferred=0;
    for(int top=0;top<side;){
      const uint32_t mask=masks[top];
      int bottom=top+1;
      while(bottom<side&&masks[bottom]==mask)++bottom;
      const int y=top*block,h=(bottom-top)*block;
      for(int col=0;col<side;){
        if(!(mask&(uint32_t(1)<<col))){++col;continue;}
        const int x=col*block;
        while(col<side && (mask&(uint32_t(1)<<col)))++col;
        const int w=col*block-x;
        send(x,y,w,h,pixels+y*width+x);
        transferred+=uint32_t(w*h);
      }
      top=bottom;
    }
    return transferred;
  }
};
} // namespace eco
