#pragma once
// Included inside namespace reef, immediately before Scene.
#include "Surf.h"
struct Water {
  struct Surge {float age=5;int sign=1;} waves[3];
  int slot=0,hand=1;
  float spin=7,sway=0,strength=0;
  float offset=0,speed=0,light=0,phase=0;
  bool enabled=false;
  float slope=0,tilt=0,sleep=0;
  SwimAxis swim,lagoon;
  static constexpr float lagoonScale=.689f;
  float storm=8,breaker=0,shelter=0;
  int heading=1,jellySide=1;
  bool clownLeft=true;
  struct Retreat {
    float cover=0,bank=0,glow=1;
    void update(float age,float start,float hidden,float leave,float clear){
      // Ease into cover, hold through the second impact, then climb out.
      cover=smooth((age-start)/(hidden-start))*smooth((clear-age)/(clear-leave));
      bank=(age<leave?4.f:-4.f)*cover*(1-cover);
      glow=1-.89f*smooth((cover-.53f)/.46f);
    }
  } rayRetreat,jellyRetreat;
  void surge(int dir,float jellyX,float rayX){
    if(storm<7)return;
    storm=0;heading=dir;spin=7;
    // Choose once per storm. Near the centre, prefer the side away from the ray.
    jellySide=jellyX-120+.24f*(jellyX-rayX)<0?-1:1;
  }
  // y increases downwards. The side that is lowered gains water.
  float level(float x)const{
    return 10+std::fabs(slope)*120-slope*(x-120);
  }
  void setTilt(bool active,float dx,float dz){
    enabled=active;
    tilt=active?clamp(dx/std::max(.45f,dz),-.41f,.41f):0;
    if(!active){slope=0;swim={};lagoon={};offset=speed=light=0;for(auto &w:waves)w.age=5;}
  }
  void drive(float p,float v,float energy){
    offset=p;speed=v;light=energy;
  }
  void shake(int sign){ waves[slot]={0,sign};slot=(slot+1)%3; }
  void vortex(int sign){if(spin>=6&&storm>=7){spin=0;hand=sign;}}
  float drift(float lag)const{
    float value=(offset-speed*lag*.55f)/(1+lag*2);
    for(auto w:waves)if(w.age>lag&&w.age<4.4f){
      float a=w.age-lag;
      value+=w.sign*fastSin(a*7.7f)*std::exp(-a*.95f)*smooth((4.4f-w.age)/.9f);
    }
    return clamp(value+.68f*breaker,-1,1);
  }
  void update(float dt){
    phase=std::fmod(phase+dt*6,kTau);
    slope+=(tilt-slope)*(1-std::exp(-dt*10));
    // Follow the smoothed horizon, not each passing wavelet. In the lagoon
    // the visible sky takes some of the vertical travel available for tilt.
    swim.set(-slope);
    lagoon.set(-slope*lagoonScale);
    if(storm<8)storm+=dt;
    shelter=smooth(storm/.87f)*smooth((6.7f-storm)/2.25f);
    rayRetreat.update(storm,.015f,.93f,4.97f,6.43f);
    jellyRetreat.update(storm,.14f,1.22f,5.36f,6.70f);
    float returnFlow=1-1.75f*smooth((storm-2.68f)/.94f);
    breaker=heading*shelter*returnFlow*(.59f+.51f*fastSin(storm*5.4f));
    for(auto &w:waves)if(w.age<4.4f)w.age+=dt;
    sway=drift(0);
    if(spin<6)spin+=dt;
    strength=smooth(spin/.9f)*smooth((6-spin)/1.6f);
  }
  Point move(float x,float y,float lag,float margin,bool submerged=true)const{
    float s=drift(lag);
    Point p{x+s*clamp(std::min(x,240-x)-margin,0,18),y+s*(.075f*(x-120)+3*fastSin(y*.09f))};
    if(enabled&&submerged&&margin>8){
      // Keep swimming subjects just below the free surface even on a long lean.
      float floor=level(p.x)+std::min(margin,27.f)+4;
      p.y=std::max(p.y,floor);
    }
    if(strength>0){
      float phase=hand*kTau*smooth(spin/6);
      float dx=p.x-120,dy=(p.y-103)*1.24f;
      float r=std::sqrt(dx*dx+dy*dy);
      float start=std::atan2(dy,dx);
      float a=start+phase;
      float radius=clamp(r*.7f+18,24,104-margin*.55f);
      Point orbit{120+radius*fastCos(a),103+radius*.76f*fastSin(a)};
      p=p+(orbit-p)*strength;
    }
    return p;
  }
  // Display-only paths. Never interrupt the original swimming simulation.
  Point swimmer(float x,float depth,float lag,float margin)const{
    return move(x,depth+swim.rise(x),lag,margin);
  }
  Point rayPosition(const Swimmer &a)const{
    Point p=swimmer(a.x,a.y,.14f,54);
    p.y=clamp(p.y,level(p.x)+31+std::fabs(swim.si)*34,180.f);
    if(sleep>0)p=p+(Point{126,137}-p)*sleep;
    auto &r=rayRetreat;
    if(r.cover<=0)return p;
    Point stone{120-9.f*jellySide+1.6f*breaker,209+1.1f*fastSin(3.4f*storm)};
    // On the way out, rise above the small fish before rejoining the patrol.
    float lift=r.bank<0?1+.26f*r.bank:1;
    p.y+=(stone.y-p.y)*r.cover*lift;
    p.x+=(stone.x-p.x)*r.cover-jellySide*(r.bank>0?9.f:20.f)*std::fabs(r.bank);
    if(enabled)p.y=std::max(p.y,level(p.x)+31);
    return p;
  }
  Point jellyPosition(const Jelly &a)const{
    Point p=swimmer(a.x,a.y,.18f,24);
    p.y=std::min(p.y,190.f);
    auto &r=jellyRetreat;
    if(r.cover<=0)return p;
    Point coral{120+49.f*jellySide+1.8f*breaker,194+1.8f*fastSin(3.8f*storm)};
    p=p+(coral-p)*r.cover;
    // Drift up the outside of the coral. Leave space for the two fish
    // returning through the centre and taper the bow near the glass.
    float room=std::max(0.f,96.f-jellySide*(p.x-120));
    float bow=r.bank>0?7.f+3.f*fastSin(storm*6):38.f;
    p.x+=jellySide*std::fabs(r.bank)*std::min(bow,.91f*room);
    p.y+=r.bank*2.2f*fastSin(storm*9);
    if(enabled)p.y=std::max(p.y,level(p.x)+28);
    return p;
  }
  template<class Pen> void surface(Pen &pen)const{
    if(storm<6.7f)surf::storm(pen.target(),storm,heading,shelter);
    float fade[3]{},sum=0;
    for(int n=0;n<3;n++){
      float a=waves[n].age;
      if(a<4.4f){fade[n]=std::exp(-a*1.05f)*smooth((4.4f-a)/.9f);sum+=fade[n];}
    }
    if(enabled&&shelter<.99f){
      float power=(1-shelter)*std::min(1.f,.19f+std::fabs(slope)*2+sum+1.55f*std::sqrt(light));
      for(int j=0;j<3;j++){
        if(j>0&&power<.23f)break;
        Point prev{};
        for(int i=0;i<=60;i++){
          float u=i/60.f,dy=0;
          for(int n=0;n<3;n++)if(fade[n]>0){
            float a=waves[n].age,d=waves[n].sign>0?u:1-u;
            dy+=fade[n]*(12*fastSin(d*5.5f-a*8+j*.55f)+5*fastSin(u*14+a*5));
          }
          float ripple=std::sqrt(light)*(3.6f*fastSin(u*9-phase+j*.43f)+1.6f*fastSin(u*17+phase*2));
          Point p{240*u,level(240*u)+3.6f*j+dy/std::max(1.f,sum)+sway*9*(u-.5f)
            +offset*17*(u-.5f)+ripple+1.1f*fastSin(u*7-phase*.33f+j*.45f)};
          if(i)pen.line(prev,p,Style{{117,218,255},power*(.75f-.2f*j),.9f,.8f});
          prev=p;
        }
      }
      if(light>.42f)for(int i=0;i<14;i++){
        float x=15+i*16+offset*11,y=level(x)+17+8*fastSin(phase+i*3.1f)+i%5*3;
        pen.line({x,y},{x+1,y+.5f},Style{{203,247,255},light-.42f,.8f,.7f});
      }
      for(int n=0;n<3;n++)if(fade[n]>0)for(int i=0;i<11;i++){
        float a=waves[n].age;
        float x=120+waves[n].sign*(94*fastSin(i*17.f+n)+a*29),y=level(x)+1+i%4*6+a*(12+i%6*4)+fastSin(i+a*6)*4;
        pen.line({x,y},{x+waves[n].sign*1.2f,y+.5f},Style{{203,247,255},fade[n],.8f,.7f});
      }
    }
    if(strength<=0)return;
    // Swirling ribbons spiral down into the throat, with broken glints between them.
    for(int arm=0;arm<7;arm++){
      Point prev{};
      for(int j=0;j<=52;j++){
        float u=j/52.f,r=4+u*u*(87+arm%3*11);
        float a=arm*kTau/7+hand*(spin*3.2f-u*6.7f+.17f*fastSin(spin*4+arm));
        Point p{120+r*fastCos(a),117-40*u+r*.48f*fastSin(a)};
        float light=(.35f+.25f*fastSin(arm+u*19-spin*6))*strength*smooth((1-u)*5);
        if(j)pen.line(prev,p,Style{arm%2?Color{60,168,255}:Color{116,245,249},light,.86f,.75f});
        prev=p;
      }
    }
    for(int i=0;i<82;i++){
      float u=std::fmod(i*.618f+spin*.315f,1.f),r=105-99*u;
      float a=i*13.3f+hand*(spin*2.1f+u*u*7);
      Point p{120+r*fastCos(a),77+40*u+.48f*r*fastSin(a)};
      Point tail{-hand*fastSin(a)*2.6f,hand*fastCos(a)*1.25f};
      pen.line(p,p+tail,Style{{208,248,255},strength*fastSin(kPi*u),1,.9f});
    }
  }
};

