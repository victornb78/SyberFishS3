#pragma once
#include "Whale.h"

namespace motion {
struct StarGuide {
  struct Target {Point pos{};bool eaten=false;float flash=0;} stars[5];
  struct Spark {Point pos,vel;float age=0,life=0;uint8_t hue=0;} sparks[136];
  int slot=0,score=0;
  float elapsed=0,finale=0,pitch=0;
  reef::Swimmer clown;
  Point velocity{};
  reef::Random rng;
  void start(uint32_t seed){
    rng.state=seed;
    elapsed=finale=pitch=0;score=slot=0;velocity={};
    clown=reef::Swimmer{};clown.x=120;clown.y=106;clown.facing=1;
    for(auto &p:sparks)p.life=0;
    // Five different positions every round. Reject overlap with the fish,
    // another star or the coral. Always terminate even for a poor seed.
    for(int i=0;i<5;i++){
      float best=-1;
      Point choice{};
      for(int attempt=0;attempt<64;attempt++){
        Point pos{rng.range(26,214),rng.range(24,176)};
        if(pos.x<70||pos.x>170)pos.y=std::min(pos.y,151.f);
        float space=length(pos-Point{120,106})*.95f;
        for(int j=0;j<i;j++)space=std::min(space,length(pos-stars[j].pos));
        if(space>best){choice=pos;best=space;}
        if(space>=49)break;
      }
      stars[i]={choice,false,0};
    }
  }
  void burst(Point pos,int count,float size){
    for(int i=0;i<count;i++){
      auto &p=sparks[slot];slot=(slot+1)%136;
      float angle=kTau*(i+rng.value()*.78f)/count,speed=rng.range(21,83)*size;
      p={pos,{speed*fastCos(angle),speed*fastSin(angle)-6},0,rng.range(.43f,.91f)*std::sqrt(size),uint8_t(i%5)};
    }
  }
  // Collision is the dilated silhouette of the actual swimming pose, with
  // a much narrower front view during the short turn. Step at <=1/60 s.
  bool touching(Point p)const{
    float ca=fastCos(pitch),sa=fastSin(pitch);
    Point d=p-Point{clown.x,clown.y};
    float x=d.x*ca+d.y*sa,y=d.y*ca-d.x*sa;
    float turn=clown.turning?fastSin(kPi*clown.turnElapsed/.19f):0;
    float rx=23-12*turn,ry=13-1.5f*turn;
    return x*x/(rx*rx)+y*y/(ry*ry)<=1;
  }
  void step(float dt,Point axis){
    elapsed=std::fmod(elapsed+dt,120*kPi);
    for(auto &p:sparks)if(p.age<p.life){
      p.age+=dt;p.pos=p.pos+p.vel*dt;
      p.vel=p.vel*(1-dt*1.65f);p.vel.y+=18*dt;
    }
    for(auto &s:stars)if(s.flash>0)s.flash=std::max(0.f,s.flash-dt);
    if(score==5){finale+=dt;return;}
    float mag=length(axis);
    float speed=123*clamp((mag-.032f)/.283f,0,1);
    Point target=axis*(speed/std::max(.001f,mag));
    velocity=velocity+(target-velocity)*(1-std::exp(-dt*(speed<1?12:7.6f)));
    clown.x=clamp(clown.x+velocity.x*dt,23,217);
    clown.y=clamp(clown.y+velocity.y*dt,19,193);
    if((clown.x<=23&&velocity.x<0)||(clown.x>=217&&velocity.x>0))velocity.x=0;
    if((clown.y<=19&&velocity.y<0)||(clown.y>=193&&velocity.y>0))velocity.y=0;
    int direction=velocity.x>8?1:velocity.x<-8?-1:clown.facing;
    if(!clown.turning&&direction!=clown.facing){
      clown.turning=true;clown.turnFrom=clown.facing;clown.turnTo=direction;clown.turnElapsed=0;
    }
    if(clown.turning&&(clown.turnElapsed+=dt)>=.19f){clown.facing=clown.turnTo;clown.turning=false;}
    int dir=clown.turning&&clown.turnElapsed>.095f?clown.turnTo:clown.facing;
    pitch+=(clamp(velocity.y*.0078f,-.78f,.78f)*dir-pitch)*(1-std::exp(-dt*11));
    clown.clock+=dt*(.62f+length(velocity)/66);
    for(auto &s:stars)if(!s.eaten&&touching(s.pos)){
      s.eaten=true;s.flash=.30f;burst(s.pos,28,1.18f);
      if(++score==5){burst({117,99},85,1.92f);velocity={};}
    }
  }
  void update(float dt,Point axis){
    int steps=std::max(1,int(std::ceil(dt*60)));
    for(int i=0;i<steps;i++)step(dt/steps,axis);
  }
  void render(Frame &frame,reef::Scene &reef){
    frame.fillScreen(0);
    Pen pen(frame,reef.scratch);
    reef.playfield(pen);
    if(score<5){
      reef.player(pen,clown,pitch);
      for(int i=0;i<5;i++)if(!stars[i].eaten){
        Point p=stars[i].pos;
        float pulse=fastSin(elapsed*4+i*1.3f);
        float r=6.2f+.50f*pulse;
        frame.halo(p,21+2*pulse,{83,230,255},.53f+.07f*pulse);
        Point prev{p.x+r,p.y};
        Style line{{154,255,247},.83f,.9f,.94f};
        for(int j=1;j<=25;j++){
          Point end=p+Point{r*fastCos(j*kTau/25),r*fastSin(j*kTau/25)};
          pen.line(prev,end,line);prev=end;
        }
        frame.star(p,4.3f+.32f*pulse,{220,255,255},1);
      }
    }else{
      frame.dim(1-.67f*smooth(finale/.83f));
      Whale whale(frame,pen,reef.scratch);
      whale.render(finale);
    }
    static constexpr Color palette[]={{135,251,255},{255,238,156},{255,144,213},{173,151,255},{226,251,255}};
    for(const auto &s:stars)if(s.flash>0){
      float power=s.flash/.30f;
      frame.halo(s.pos,29-12*power,{80,230,255},.60f*power);
    }
    for(const auto &p:sparks)if(p.age<p.life){
      float a=1-p.age/p.life;
      frame.point(p.pos-p.vel*.027f,rgb565(palette[p.hue]),.55f*a);
      frame.star(p.pos,.7f+1.85f*a,palette[p.hue],std::min(1.f,1.85f*a));
    }
  }
};
}
