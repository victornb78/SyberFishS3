#pragma once
#include "Light.h"

namespace motion {
// Three optical depths. A bright grain can pass in front of a distant one,
// while grains in the same slice collide and come to rest in a real pile.
class Hourglass {
 public:
  static constexpr int side=34,count=side*side,layers=3;
  struct Grain {
    Point pos,vel;
    float phase;
    // Four independently seeded bytes keep the state at 24 bytes per grain.
    uint8_t speed,flutter,drag,light;
  };
  Grain grains[count];
  Point gravity{0,1};
  float time=0,subtime=0;

  void reset(uint32_t seed){
    reef::Random rng;rng.state=seed;
    gravity={0,1};time=subtime=0;
    auto byte=[&](){return uint8_t(rng.value()*255.f);};
    for(int i=0;i<count;i++){
      constexpr float a=236.f/side;
      grains[i]={{2+(i%side+rng.range(.02f,.98f))*a,2+(i/side+rng.range(.02f,.98f))*a},
                 {},rng.range(0,kTau),byte(),byte(),byte(),byte()};
      walls(grains[i]);
    }
  }
  void update(float dt,Point axis){
    subtime+=dt;
    while(subtime>=tick){
      step(axis);subtime-=tick;
    }
  }
  void render(Frame &frame)const{
    frame.fillScreen(0);
    static constexpr Color hues[]={{255,205,117},{101,201,255},{187,229,255},{149,130,255},
                                   {92,245,228},{255,156,198},{194,180,255},{100,151,255}};
    for(int i=0;i<count;i++){
      const Grain &g=grains[i];
      const int layer=i%layers;
      const Color color=hues[g.light&7];
      float pulse=.75f+.23f*fastSin(g.phase+g.light*.13f+time*1.23f);
      float light=pulse*(.55f+.16f*layer+.0021f*g.light);
      uint16_t ink=rgb565(color);
      if(g.light>239){
        float size=(1.58f+.39f*layer)+.94f*pulse;
        frame.halo(g.pos,6+layer+2*pulse,color,.34f*light);
        frame.halo(g.pos,3.7f,color,.6f*light);
        frame.star(g.pos,size,mix(color,{255,252,245},.65f),light+.09f);
      }else{
        if(g.light>173)frame.halo(g.pos,3.8f+layer,color,light*.25f);
        if(layer>0&&g.light>94)frame.point(g.pos-g.vel*.048f,ink,light*.33f);
        frame.point(g.pos,ink,light);
      }
    }
  }
 private:
  static constexpr float tick=1.f/30;
  static constexpr int grid=40;
  int16_t heads[grid*grid],next[count];

  static void walls(Grain &g){
    if(g.pos.x<2||g.pos.x>237){g.pos.x=clamp(g.pos.x,2,237);g.vel.x=0;}
    if(g.pos.y<2||g.pos.y>237){g.pos.y=clamp(g.pos.y,2,237);g.vel.y=0;}
  }

  void step(Point axis){
    time+=tick;
    if(time>=100*kTau)time-=100*kTau;
    // On a flat board there is no in-plane projection. The prism's nominal
    // down direction takes over within a small neutral zone.
    float mag=length(axis);
    Point target{0,1};
    if(mag>.033f){
      float blend=smooth((mag-.033f)/.078f);
      target=Point{0,1-blend}+axis*(blend/mag);
    }
    gravity=gravity+(target-gravity)*.275f;
    const Point across{gravity.y,-gravity.x};
    const float farEdge=117.5f*(std::fabs(gravity.x)+std::fabs(gravity.y));
    for(int layer=0;layer<layers;layer++){
      for(int i=layer;i<count;i+=layers){
        Grain &g=grains[i];
        // The clock of a grain is continuous across changes of tilt. A small
        // coherent current advects groups, the other phases belong to each star.
        g.phase+=tick*(.53f+.0056f*g.flutter);
        if(g.phase>=kTau)g.phase-=kTau;
        float sweep=fastSin(g.phase);
        float gust=fastSin(time*.59f+.040f*g.pos.x-.029f*g.pos.y+layer*2.1f);
        float flutter=fastSin(g.phase*2+time*.41f+.043f*g.pos.y+g.light*.13f);
        float distance=farEdge-(g.pos.x-119.5f)*gravity.x-(g.pos.y-119.5f)*gravity.y;
        float free=smooth((distance-9.f)/43.f);
        float sink=4.3f+2.2f*layer+(.038f+.015f*layer)*g.speed;
        float fall=sink+free*(.32f*sink*flutter+3.4f*gust-1.9f*sweep);
        float drift=free*((5.8f+.036f*g.drag)*sweep+5.5f*gust+3.1f*flutter);
        Point v=gravity*fall+across*drift;
        g.vel=g.vel+(v-g.vel)*(.075f+.00061f*g.drag);
        g.pos=g.pos+g.vel*tick;
        walls(g);
      }
      // Reuse one table for the three depths. The largest diameter is
      // smaller than a six-pixel cell, so the adjacent 3x3 cells suffice.
      collide(layer,3.8f+layer*.29f);
    }
  }

  void collide(int layer,float base){
    for(int pass=0;pass<2;pass++){
      std::memset(heads,0xff,sizeof heads);
      for(int i=layer;i<count;i+=layers){
        Grain &a=grains[i];
        int x=int(a.pos.x*(1.f/6)),y=int(a.pos.y*(1.f/6));
        for(int gy=std::max(0,y-1);gy<=std::min(grid-1,y+1);++gy){
          for(int gx=std::max(0,x-1);gx<=std::min(grid-1,x+1);++gx){
            for(int j=heads[gy*grid+gx];j!=-1;j=next[j]){
              Grain &b=grains[j];
              Point d=a.pos-b.pos;
              float q=d.x*d.x+d.y*d.y;
              if(q>36.f)continue;
              // Unequal radii keep settled stars from forming a rigid lattice.
              float diameter=base+.0031f*(a.light+b.light);
              if(q>diameter*diameter)continue;
              if(q<.00001f){d={.01f,0};q=.0001f;}
              float len=std::sqrt(q);
              Point n=d*(1.f/len);
              Point gap=n*((diameter-len)*.5f);
              a.pos=a.pos+gap;b.pos=b.pos-gap;
              Point dv=a.vel-b.vel;
              float closing=dv.x*n.x+dv.y*n.y;
              if(closing<0){
                Point impulse=n*(closing*.52f);
                a.vel=a.vel-impulse;b.vel=b.vel+impulse;
              }
              walls(b);
            }
          }
        }
        walls(a);
        int cell=int(a.pos.y*(1.f/6))*grid+int(a.pos.x*(1.f/6));
        next[i]=heads[cell];heads[cell]=int16_t(i);
      }
    }
  }
};
}
