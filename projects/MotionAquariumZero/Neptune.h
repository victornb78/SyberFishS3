#pragma once
#include "Light.h"
#include "NeptuneArt.h"

namespace motion {
struct Neptune {
  static constexpr float radius=84;
  float clock=0;
  Point view{};
  void update(float dt, Point axis){
    clock=std::fmod(clock+dt,72.f);
    Point target{clamp(axis.x*2.65f,-1,1),clamp(axis.y*2.65f,-1,1)};
    view=view+(target-view)*(1-std::exp(-dt*6));
  }
  Point center()const{return {119.5f+view.x*7.5f,119.5f+view.y*8.5f};}
  static uint16_t blend(uint16_t a,uint16_t b,unsigned k){
    unsigned r=((a>>11)*(256-k)+(b>>11)*k)>>8;
    unsigned g=(((a>>5)&63)*(256-k)+((b>>5)&63)*k)>>8;
    unsigned blue=((a&31)*(256-k)+(b&31)*k)>>8;
    return (r<<11)|(g<<5)|blue;
  }
  static uint16_t sample(uint16_t u,uint16_t v){
    unsigned col=u>>8,vc=unsigned(v)*127,y=vc>>16,fx=u&255,fy=(vc>>8)&255;
    unsigned right=(col+1)&255;
    const auto *row=atlas::kNeptune+y*256;
    return blend(blend(row[col],row[right],fx),blend(row[col+256],row[right+256],fx),fy);
  }
  static int longitude(float x,float z){
    float a=std::fabs(x),b=std::fabs(z);
    int angle=0;
    if(a+b>.00001f)angle=a>b?16384-atlas::kAtan[int(1024*(b/a))]:atlas::kAtan[int(1024*(a/b))];
    if(z<0)angle=32768-angle;
    return x<0?-angle:angle;
  }
  static int latitude(float y){
    int a=atlas::kAsin[int(std::min(1.f,std::fabs(y))*1024+.5f)];
    return 32768+(y>0?a:-a);
  }
  void sky(Frame &f)const{
    for(int i=0;i<171;i++){
      float scale=1.f+(i%4)*2.7f;
      Point pos{reef::noise(6,i,17)*240-view.x*scale,reef::noise(4,i,14)*240-view.y*scale};
      if(pos.x<0)pos.x+=240;
      if(pos.x>=240)pos.x-=240;
      if(pos.y<0)pos.y+=240;
      if(pos.y>=240)pos.y-=240;
      Color color=i%9==0?Color{255,211,148}:i%4?Color{134,198,255}:Color{184,154,255};
      float pulse=.56f+.30f*fastSin(kTau*(clock*(8+i%18)/72)+i);
      if(i%14==0){
        f.halo(pos,6,color,.25f*pulse);f.star(pos,2.25f,color,pulse);
      }else f.point(pos,rgb565(color),pulse*.80f);
    }
  }
  void triton(Frame &f,Point p,float phase)const{
    f.halo(p,9,{155,207,255},.17f);
    for(int y=int(p.y)-5;y<=int(p.y)+6;y++)for(int x=int(p.x)-5;x<=int(p.x)+6;x++){
      if(unsigned(x)>=240||unsigned(y)>=240)continue;
      float a=(x-p.x)/4.4f,b=(y-p.y)/4.4f,q=a*a+b*b;
      if(q>=1.25f)continue;
      float z=std::sqrt(std::max(0.f,1-q));
      unsigned col=uint16_t(longitude(a,z)+int(phase*(65536.f/kTau)))>>10;
      unsigned row=latitude(b)>>11;
      float rock=atlas::kMoonTexture[row*64+col]/255.f;
      float light=(.60f+.39f*rock)*(.23f+.77f*std::max(0.f,-.51f*a-.3f*b+.778f*z));
      auto ink=Frame::shade(0xef3b,int(light*256));
      f.drawPixel(x,y,blend(f.getPixel(x,y),ink,int(clamp((1.24f-q)*2.2f,0,1)*256)));
    }
  }
  void render(Frame &f)const{
    f.fillScreen(0);
    sky(f);
    const float phase=kTau*clock/72;
    const Point origin=center();
    // Camera roll and elevation rotate both the texture and its orbit plane.
    const float roll=-.285f+.26f*view.x;
    const float ca=fastCos(roll),sa=fastSin(roll);
    const float el=.244f+.43f*view.y,ce=fastCos(el),se=fastSin(el);
    auto local=[&](float x,float y){return origin+Point{x*ca-y*sa,x*sa+y*ca};};
    float ma=1.0067f-phase*2+.42f*view.x;
    Point moon=local(104*fastCos(ma),104*fastSin(ma)*fastSin(.69f+.38f*view.y));
    bool near=fastSin(ma)>0;
    if(!near)triton(f,moon,phase*2);
    auto ring=[&](bool front){
      for(int k=0;k<3;k++){
        float rad=97+3.7f*k;
        for(int i=0;i<480;i++){
          float a=i*kPi/480+(front?0:kPi);
          Point p=local(rad*fastCos(a),rad*se*fastSin(a));
          float arc=smooth((fastSin(a+phase)-.59f)*3.5f);
          float light=(.30f+.31f*arc+.05f*fastSin(a*3-phase*2))*(k==1?.67f:1);
          f.point(p,0xa67f,light);
        }
      }
    };
    ring(false);
    int flow[128];
    for(int j=0;j<128;j++)flow[j]=int(250*fastSin(phase*3+kTau*j/63.5f)*fastSin(kTau*j*3/127.f));
    const int spin=int(clock*(131072.f/72.f)+view.x*6450.f);
    // Inverse-map every visible pixel. No forward-scatter holes, including
    // at longitude 0, the poles or a subpixel centre during a tilt.
    for(int y=int(origin.y)-90;y<=int(origin.y)+90;y++){
      float ny=(y-origin.y)/radius;
      for(int x=int(origin.x)-90;x<=int(origin.x)+90;x++){
        float nx=(x-origin.x)/radius,q=nx*nx+ny*ny;
        if(q>=1.141f)continue;
        uint16_t &out=f.data[240*y+x];
        if(q<1.012f){
          float nz=std::sqrt(std::max(0.f,1.f-q));
          float u=nx*ca+ny*sa,v=ny*ca-nx*sa;
          int lat=latitude(v*ce-nz*se),lng=32768+longitude(u,v*se+nz*ce)+spin+flow[lat>>9];
          float diffuse=std::max(0.f,-.55f*nx-.35f*ny+.758f*nz);
          uint16_t ink=Frame::shade(sample(uint16_t(lng),uint16_t(lat)),int(41+215*diffuse));
          out=q<.988f?ink:blend(out,ink,int(clamp((1.012f-q)*42,0,1)*256));
        }
        if(q>.94f){
          float k=clamp(1-std::fabs(q-1)*7.1f,0,1);
          out=blend(out,0x3cbf,int(111*k*k*k));
        }
      }
    }
    ring(true);
    if(near)triton(f,moon,phase*2);
  }
};
}
