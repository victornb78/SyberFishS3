#pragma once
#include <cmath>
#include <stdint.h>

enum class Action : int8_t { None, Feed, ShakeLeft, ShakeRight, SpinLeft, SpinRight, SurgeLeft, SurgeRight };
struct Flow {
  float displacement=0,velocity=0,energy=0;
};
// Filter hand acceleration, then integrate a damped free surface at the IMU rate.
struct Slosh {
  static constexpr float floorG=.018f;
  float sx=0,sy=0,sz=0;
  Flow flow;
  void step(float x,float y,float z,float dt){
    float k=dt/(.009f+dt);
    sx+=k*(x-sx);sy+=k*(y-sy);sz+=k*(z-sz);
    float h=std::sqrt(sx*sx+sy*sy+.42f*sz*sz);
    float force=0;
    if(h>floorG){
      float axis=std::fabs(sx)>=std::fabs(sy)?sx:sy;
      if(.65f*std::fabs(sz)>std::fabs(axis))axis=.65f*sz;
      float amount=(h-floorG)/(h+.08f);
      force=axis>0?-amount:amount;
    }
    float &v=flow.velocity,&p=flow.displacement;
    v+=(175*force-94*p-4.8f*v)*dt;
    p+=v*dt;
    if(std::fabs(p)>1){p=p>0?1:-1;v*=-.18f;}
    float light=std::fabs(force)*2+std::fabs(p)+std::fabs(v)*.08f;
    flow.energy*=1-3*dt;
    if(light>flow.energy)flow.energy=light>1?1:light;
    if(flow.energy<.014f&&force==0)flow={};
  }
};
// Positive x is the lowered right edge. Positive y is the lowered near edge.
// Coordinates are relative to the prism as seen by the viewer.
struct Attitude {
  float x=0,y=0,z=1;
  Flow flow;
  uint32_t activeAt=0;
  bool ready=false;
};

// Integrate short turns, gently correct drift with gravity. A sharp shake
// can move the water but should not instantly rotate the whole sky.
struct Gravity {
  float vx=0,vy=0,vz=1;
  void step(float x,float y,float z,float gx,float gy,float gz,float dt){
    constexpr float rad=.01745329252f;
    const float n=std::sqrt(x*x+y*y+z*z);
    float a=vx+(gz*vy-gy*vz)*dt*rad;
    float b=vy+(gx*vz-gz*vx)*dt*rad;
    float c=vz+(gy*vx-gx*vy)*dt*rad;
    if(n>.6f&&n<1.50f){
      float k=dt==0?1:dt/(.115f+dt);
      if(dt>0&&std::fabs(n-1)>.16f)k*=.12f;
      a+=k*(x/n-a); b+=k*(y/n-b); c+=k*(z/n-c);
    }
    float len=std::sqrt(a*a+b*b+c*c);
    if(len>.01f){vx=a/len;vy=b/len;vz=c/len;}
  }
};

struct Motion {
  enum class Mount : uint8_t { Standard, Turn180 };
  Slosh slosh;
  Attitude pose;
  Gravity gravity;
  static constexpr float threshold=.14f;
  float x=0,y=0,z=0,px=0,py=0,pz=0,delta=0,angle=0,bias=0;
  uint32_t last=0,turnAt=0,moving=0,hitAt=0,candidateAt=0;
  uint32_t shakeAt=0,lobeAt=0,stormAt=0;
  int calibration=0,lobes=0,sign=0;
  float lateral=0,quietX=0,quietY=0;
  float biasX=0,biasY=0;
  bool pending=false,ready=false,hasSurged=false,rebase=false;
  // Keep the IMU bias and gravity estimate across menu changes. Partial
  // turns/taps and the previous tank's surge lockout belong to the old view.
  void newView(){
    pending=hasSurged=false;rebase=true;lobes=sign=0;lateral=angle=0;
    slosh={};pose.flow={};
    shakeAt=last-551u;hitAt=last-651u;moving=last;
  }
  Action sample(float ax,float ay,float az,float gx,float gy,float gz,uint32_t now,
                Mount mount=Mount::Standard){
    // A module turned flat through 180 degrees reverses both horizontal axes.
    // Transform both sensors before fusion, slosh and gesture detection.
    if(mount==Mount::Turn180){
      ax=-ax;ay=-ay;gx=-gx;gy=-gy;
    }
    using A=Action;
    uint32_t gap=now-last;
    last=now;
    // A stopped shake can otherwise leave enough filtered horizontal force
    // to interpret the first quiet samples as a new lobe in the next tank.
    if(rebase){x=px=ax;y=py=ay;z=pz=az;rebase=false;}
    delta=std::sqrt((ax-px)*(ax-px)+(ay-py)*(ay-py)+(az-pz)*(az-pz));
    px=ax;py=ay;pz=az;
    if(!ready||gap>80){
      x=ax;y=ay;z=az;moving=now;pending=false;slosh={};
      sign=lobes=0;lateral=angle=0;
      gravity.step(ax,ay,az,0,0,0,0);
      pose={-gravity.vx,gravity.vy,gravity.vz,{},now,false};
      if(!ready){
        bool changing=calibration&&(std::fabs(gx-biasX)>3||std::fabs(gy-biasY)>3||std::fabs(gz-bias)>3);
        if(gap>80||changing||delta>.05f||std::fabs(gz)>40||std::fabs(gx)>40||std::fabs(gy)>40){
          calibration=0;biasX=biasY=bias=0;
        }else{
          ++calibration;
          biasX+=(gx-biasX)/calibration;
          biasY+=(gy-biasY)/calibration;
          bias+=(gz-bias)/calibration;
          ready=calibration>=120;
        }
      }
      pose.ready=ready;
      return A::None;
    }
    float dz=gz-bias;
    float rollSpeed=std::fabs(gx-biasX)+std::fabs(gy-biasY);
    float k=gap/(85.f+gap);
    x+=(ax-x)*k;y+=(ay-y)*k;z+=(az-z)*k;
    float magnitude=std::sqrt(x*x+y*y+z*z);
    slosh.step(ax-x,ay-y,az-z,(gap>15?15:gap)*.001f);
    gravity.step(ax,ay,az,gx-biasX,gy-biasY,dz,gap*.001f);
    pose.x=-gravity.vx;pose.y=gravity.vy;pose.z=gravity.vz;pose.flow=slosh.flow;
    if(delta>.055f||rollSpeed+std::fabs(dz)>6||std::fabs(pose.x-quietX)+std::fabs(pose.y-quietY)>.048f){
      quietX=pose.x;quietY=pose.y;pose.activeAt=now;
    }
    // Three sustained alternating lobes in under a second. Do not count
    // a vertical tap, a smooth tilt or the constant component of gravity.
    lateral+=gap/(18.f+gap)*((ax-x)-lateral);
    if(now-lobeAt>430){lobes=sign=0;}
    if(std::fabs(lateral)>.19f&&std::fabs(lateral)>std::fabs(ay-y)*.86f&&
       (!hasSurged||now-stormAt>=8500)&&az>.38f){
      int d=lateral>0?1:-1;
      if(d!=sign&&(!lobes||now-lobeAt>=75)){
        sign=d;lobeAt=now;pending=false;shakeAt=now;pose.activeAt=now;
        if(++lobes>=3){
          lobes=sign=0;stormAt=now;hasSurged=true;angle=0;
          return d>0?A::SurgeLeft:A::SurgeRight;
        }
      }
    }
    float side=magnitude>.5f?-x/magnitude:0; // +X points right. Lowering the right edge gives negative X.
    bool upright=z>.70f;
    bool spinning=upright&&std::fabs(dz)>5;
    if(now-turnAt>3000||!upright)angle=0;
    if(spinning){
      turnAt=now;
      angle+=dz*gap*.001f;
      if(std::fabs(angle)>360){
        A event=angle>0?A::SpinLeft:A::SpinRight;
        angle=0;pending=false;moving=now;return event;
      }
    }else if(std::fabs(dz)<1.5f&&rollSpeed<4&&delta<.025f)bias+=dz*.001f;
    bool rotating=std::fabs(dz)>18||rollSpeed>36;
    if(rotating||!upright||std::fabs(side)>.30f){pending=false;moving=now;}
    // Water is continuous. Only sustained motion inhibits the discrete gestures.
    float h=std::hypot(ax-x,ay-y);
    if(h>.085f&&(!pending||now-candidateAt>55)&&delta<.08f){
      shakeAt=now;pending=false;
    }
    if(!pending&&!rotating&&upright&&std::fabs(side)<.30f&&delta>=threshold&&now-moving>100&&now-hitAt>650&&now-shakeAt>550){
      pending=true;candidateAt=now;
    }
    if(pending&&now-candidateAt>65&&(std::fabs(h)>.13f||std::fabs(az-z)>.16f||delta>.10f)){
      pending=false;moving=now;
    }
    if(std::fabs(h)>.12f||std::fabs(az-z)>.13f||delta>.08f)moving=now;
    if(pending&&now-candidateAt>=180){pending=false;hitAt=now;return A::Feed;}
    return A::None;
  }
};

