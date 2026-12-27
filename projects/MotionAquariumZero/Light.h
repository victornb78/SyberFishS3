#pragma once
#include <cstring>
#include "ReefScene.h"

namespace motion {
using reef::Point;
using reef::Color;
using reef::Style;
using reef::kTau;
using reef::kPi;
using reef::clamp;
using reef::smooth;
using reef::fastSin;
using reef::fastCos;
using reef::rgb565;
using reef::mix;
using reef::length;

// A rotation split into three integer shears is one-to-one on the pixel
// grid. All marks of one sprite share this pivot, including eyes and fins.
struct PixelRotation {
  int h=0,v=0;
  void set(const reef::SwimAxis &axis){
    h=int(std::lround(-4096*axis.si/(1+axis.co)));
    v=int(std::lround(4096*axis.si));
  }
  void apply(int &x,int &y)const{
    x+=(y*h+2048)>>12;
    y+=(x*v+2048)>>12;
    x+=(y*h+2048)>>12;
  }
};

struct Frame {
  static constexpr int size=240, count=size*size;
  uint16_t *data;
  void fillScreen(uint16_t c){
    if(c==0)std::memset(data,0,count*2);
    else std::fill(data,data+count,c);
  }
  void drawPixel(int x,int y,uint16_t c){data[y*size+x]=c;}
  uint16_t getPixel(int x,int y)const{return data[y*size+x];}
  static uint16_t shade(uint16_t c,int k){
    return uint16_t(((((c&0xf800u)*k)>>8)&0xf800u)|((((c&0x07e0u)*k)>>8)&0x07e0u)|(((c&31u)*k)>>8));
  }
  void dim(float amount){
    if(amount>=.999f)return;
    int k=int(256*clamp(amount,0,1));
    for(int i=0;i<count;i++)if(data[i])data[i]=shade(data[i],k);
  }
  void glow(int x,int y,uint16_t ink,int k){
    if(k<2||unsigned(x)>=size||unsigned(y)>=size)return;
    uint16_t c=shade(ink,std::min(256,k)),&p=data[y*size+x];
    p=std::max(p&0xf800,c&0xf800)|std::max(p&0x07e0,c&0x07e0)|std::max(p&31,c&31);
  }
  void point(Point p,uint16_t c,float light){
    int x=int(std::floor(p.x)),y=int(std::floor(p.y));
    float fx=p.x-x,fy=p.y-y;
    float b=light*332;
    glow(x,y,c,int(b*(1-fx)*(1-fy)));glow(x+1,y,c,int(b*fx*(1-fy)));
    glow(x,y+1,c,int(b*(1-fx)*fy));glow(x+1,y+1,c,int(b*fx*fy));
  }
  void halo(Point p,float radius,Color color,float power){
    if(power<.005f||radius<1)return;
    uint16_t ink=rgb565(color);
    float r=1/(radius*radius);
    int x0=std::max(0,int(p.x-radius)),x1=std::min(239,int(p.x+radius));
    for(int y=std::max(0,int(p.y-radius));y<=std::min(239,int(p.y+radius));++y){
      float f=1-(y-p.y)*(y-p.y)*r;
      for(int x=x0;x<=x1;x++){
        float k=f-(x-p.x)*(x-p.x)*r;
        if(k>0)glow(x,y,ink,int(256*power*k*k*k));
      }
    }
  }
  void star(Point p,float radius,Color c,float power){
    if(radius<=0||power<.01f)return;
    uint16_t ink=rgb565(c);
    if(radius<.93f){point(p,ink,power);return;}
    int r=int(radius*1.25f)+1;
    for(int y=int(p.y)-r;y<=int(p.y)+r;++y){
      float dy=std::fabs(y-p.y)*.82f;
      for(int x=int(p.x)-r;x<=int(p.x)+r;++x){
        float dx=std::fabs(x-p.x);
        float d=std::max(dx,dy)+3.25f*std::min(dx,dy);
        float cross=clamp((radius-d)*.65f+.54f,0,1);
        float core=clamp(radius*.41f+.4f-.70f*(dx+dy),0,1);
        glow(x,y,ink,int(256*power*std::max(cross,core)));
      }
    }
  }
};
using Pen=reef::Painter<Frame>;
}
