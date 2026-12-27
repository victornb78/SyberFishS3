#pragma once
#include "Light.h"

namespace motion {
// The symbol tank has four swimmers with distinct body lengths.
struct TankSchool {
  struct Fish {
    Point p,v,to;
    float phase=0,wait=0,chew=0,turn=.2f;
    int target=-1,dir=1,side=1;
    bool inner=false;
  } fish[4];
  struct Bit {float origin=0,x=0,y=0,speed=0,phase=0;bool active=false;} bits[24];
  struct Crumb {Point p,v;float life=0;} crumbs[48];
  struct Bubble {float x,y,speed;} bubbles[10];
  reef::Random rng,fx;
  int count=0,meals=0,missed=0,nextCrumb=0;
  float time=0;
  int rescue=-1;
  float reconsider=0;
  static constexpr int size(){return 4;}
  float half(int i)const{
    constexpr float widths[]={23,46,16,19};
    return widths[i];
  }
  void clearFood(){
    for(auto &b:bits)b.active=false;
    for(auto &f:fish){f.target=-1;f.chew=0;f.wait=0;}
    for(auto &c:crumbs)c.life=0;
    count=0;rescue=-1;reconsider=0;
  }
  void reset(uint32_t seed){
    rng.state=seed;fx.state=seed^0x512af7u;
    clearFood();time=0;meals=missed=nextCrumb=0;
    const Point start[]={{66,62},{161,102},{69,146},{170,166}};
    for(int i=0;i<size();++i){
      auto &f=fish[i];f=Fish{};f.p=start[i];
      f.to=f.p;f.side=f.dir=(i&1)?-1:1;f.phase=rng.range(0,kTau);
    }
    for(auto &b:bubbles)b={rng.range(13,227),rng.range(24,226),rng.range(8,19)};
  }
  void burst(Point p,int n){
    for(int i=0;i<n;i++){
      float a=kTau*i/n,v=fx.range(11,32);
      crumbs[nextCrumb]={p,{fastCos(a)*v,fastSin(a)*v-6},.32f};
      nextCrumb=(nextCrumb+1)%48;
    }
  }
  void feed(){
    if(count>16)return;
    float x=fx.range(108,132);
    int added=0;
    for(auto &b:bits)if(!b.active){
      // Alternate banks, then send a second pair through the middle.
      constexpr float lane[]={-52,47,-24,14,-38,57,-9,31};
      float p=x+lane[added]+fx.range(-6,6);
      b={p,p,-2.f-6.f*added,fx.range(21,30),fx.range(0,kTau),true};
      ++count;if(++added==8)break;
    }
    burst({x,5},9);
  }
  void shelter(){
    for(const auto &b:bits)if(b.active&&b.y>=1)burst({b.x,b.y},3);
    for(auto &b:bits)b.active=false;
    for(int i=0;i<size();i++){
      auto &f=fish[i];f.target=-1;f.wait=0;f.chew=0;
      // Assign fixed refuges on the first wave, no side switching at mid-storm.
      int rank=0;
      for(int j=0;j<size();++j)
        rank+=fish[j].p.x<f.p.x||(fish[j].p.x==f.p.x&&j<i);
      f.side=rank<size()/2?-1:1;
      // Each bank has two depths. Keep the long turquoise glyph on the
      // inner ledge even when a smaller fish happens to be nearer the centre.
      f.inner=(rank==1||rank==2);
    }
    if(!fish[1].inner){
      for(int i=0;i<size();++i)if(i!=1&&fish[i].side==fish[1].side)fish[i].inner=false;
      fish[1].inner=true;
    }
    count=0;
  }
  float cover(int i,const reef::Water &w)const{
    float delay=i*.065f;
    return smooth((w.storm-delay)/.84f)*smooth((6.65f-w.storm)/(1.38f+delay*3));
  }
  // Steering and avoidance operate in water-relative depth. Long glyphs
  // can now run parallel to the water without a second tip clearance.
  float ground(const reef::Water &w)const{
    return std::max(26.f,(w.enabled?w.level(120):0)+13.f+std::fabs(w.swim.si)*19);
  }
  Point position(int i,const reef::Water &w)const{
    const auto &f=fish[i];
    Point p=w.move(f.p.x,f.p.y,.045f,half(i)+3,false);
    float bob=fastSin(time*3+f.phase)*1.6f;
    p.x=clamp(p.x,half(i)+2,238-half(i));
    p.y+=bob+w.swim.rise(p.x)*(1-w.strength);
    if(w.enabled)p.y=clamp(p.y,ground(w)-2+w.swim.rise(p.x),218-half(i)*std::fabs(w.swim.si));
    const Point rest[]={{58,179},{155,155},{99,197},{187,193}};
    p=p+(rest[i]-p)*w.sleep;
    Point nook{120+f.side*(f.inner?57.f:85.f)+w.breaker*2,f.inner?210.f:184.f};
    return p+(nook-p)*cover(i,w);
  }
  Point foodPosition(const Bit &b,const reef::Water &w)const{
    return w.move(b.x,b.y,.045f,20,false);
  }
  Point mouth(int i,const reef::Water &w)const{
    const auto &f=fish[i];
    float reach=half(i)*f.dir;
    return position(i,w)+w.swim.turn({reach,0});
  }
  void turn(Fish &f,int d){
    if(d!=f.dir&&f.turn>=.19f){f.dir=d;f.turn=0;}
  }
  void update(float dt,const reef::Water &w){
    int steps=std::max(1,int(std::ceil(dt*60)));
    for(int n=0;n<steps;n++)step(dt/steps,w);
  }
  float height(int i)const{
    constexpr float radii[]={5,9,11,5};
    return radii[i];
  }
  void separate(float dt,const reef::Water &w){
    // Look ahead by roughly a fin stroke, then slide one swimmer under the
    // other. The long cyan glyph needs more space than the small orange one.
    for(int i=1;i<size();i++)for(int j=0;j<i;j++){
      int a=fish[i].p.y<fish[j].p.y?i:j,b=a==i?j:i;
      auto &top=fish[a];auto &low=fish[b];
      float dx=std::fabs(top.p.x-low.p.x);
      float current=std::fabs(w.sway);
      float space=half(a)+half(b)+22+9*current-dx;
      if(space<=0)continue;
      float gap=(height(a)+height(b)+4+current*(3+.076f*dx))*smooth(space/20);
      float overlap=gap-(low.p.y-top.p.y);
      if(overlap<=0)continue;
      float push=std::min(180*dt,overlap);
      float roof=ground(w);
      float rise=clamp(push*.45f,0,std::max(0.f,top.p.y-roof));
      float fall=std::min(push-rise,std::max(0.f,201-w.swim.rise(low.p.x)-low.p.y));
      rise=push-fall;
      if(count&&(top.target>=0||low.target>=0)){
        // On a slant an idle swimmer can block an entire lane all the way
        // to the sand. Yield to a feeding fish; allow a brief pass if both
        // swimmers are pursuing different pellets at the same depth.
        float yield=smooth(std::fabs(w.swim.grade)*5.f);
        if(top.target>=0)rise*=1-.96f*yield;
        if(low.target>=0)fall*=1-.96f*yield;
      }
      top.p.y-=rise;low.p.y+=fall;
    }
  }
  void step(float dt,const reef::Water &w){
    time=std::fmod(time+dt,1200.f);
    for(auto &b:bubbles){
      b.y-=b.speed*dt;
      if(b.y<-4){b.y=226;b.x=rng.range(10,230);}
    }
    const bool orbit=w.strength>.035f;
    if(!orbit)for(auto &b:bits)if(b.active){
      b.y+=dt*b.speed;
      b.x=b.origin+4*fastSin(b.phase+b.y*.062f);
      if(b.y>208){b.active=false;--count;++missed;}
    }
    for(auto &c:crumbs)if(c.life>0){c.p=c.p+c.v*dt;c.v.y+=32*dt;c.life-=dt;}
    // On a long lean a fish can be stuck above a neighbour chasing a
    // different pellet. Give the deepest morsel to the nearest lower mouth.
    int lowest=-1;
    for(int j=0;j<24;j++)if(bits[j].active&&bits[j].y>78&&
      (lowest<0||bits[j].y>bits[lowest].y))lowest=j;
    reconsider-=dt;
    if(lowest!=rescue||(lowest>=0&&reconsider<=0)){
      rescue=lowest;
      reconsider=.48f;
      if(lowest>=0){
        auto &b=bits[lowest];
        float best=1e6f;int leader=-1,orientation=1;
        for(int i=0;i<size();++i){
          auto &f=fish[i];
          if(f.target==lowest)f.target=-1;
          for(int d:{-1,1}){
            float r=half(i),x=b.x-d*r*w.swim.co;
            if(x<r+5||x>235-r)continue;
            float score=std::fabs(f.p.x-x)*.43f+std::fabs(f.p.y+w.swim.rise(b.x)-b.y)-f.p.y*1.25f+
              f.chew*58+(d==f.dir?0:8);
            if(score<best){best=score;leader=i;orientation=d;}
          }
        }
        if(leader>=0){fish[leader].target=lowest;fish[leader].side=orientation;}
      }
    }
    bool claimed[24]{};
    for(int i=0;i<size();++i){
      int &id=fish[i].target;
      if(id>=0&&!bits[id].active)id=-1;
      if(id>=0)claimed[id]=true;
    }
    for(int i=0;i<size();i++){
      auto &f=fish[i];
      f.turn=std::min(.2f,f.turn+dt);f.chew=std::max(0.f,f.chew-dt);f.wait-=dt;
      if(orbit||w.shelter>.01f)continue;
      float r=half(i),margin=r+4;
      if(f.target<0&&f.chew<=0&&count){
        float best=1000;
        for(int j=0;j<24;j++){
          const auto &b=bits[j];
          if(!b.active||claimed[j]||b.y<-21)continue;
          for(int d:{-1,1}){
            float x=b.x-d*r*w.swim.co;
            if(x<margin+4||x>236-margin)continue;
            float score=length(Point{x,std::max(ground(w),b.y-w.swim.rise(b.x))}-f.p)-b.y*.66f;
            if((b.x-f.p.x)*d<0)score+=40;
            if(f.dir!=d)score+=10;
            if(w.sway*d<0&&(x<margin+14||x>226-margin))score+=36;
            if(score<best){best=score;f.target=j;f.side=d;}
          }
        }
        if(f.target>=0)claimed[f.target]=true;
      }
      const bool hunt=f.target>=0;
      if(hunt){
        auto &b=bits[f.target];turn(f,f.side);
        f.to={b.x-r*f.side*w.swim.co,b.y-w.swim.rise(b.x)+2};
        // Match the visible pellet even where the side wall limits drift.
        Point offset=foodPosition(b,w)-Point{b.x,b.y};
        Point body=w.move(f.to.x,f.to.y,.045f,r+3,false);
        f.to=f.to+offset-(body-f.to);
        f.wait=0;
      }else if(f.wait<0||length(f.to-f.p)<6){
        // Stagger the four cruising lanes, keeping room for the large cyan fish.
        float y=46+38.f*i+18*fastSin(time*.53f+f.phase);
        f.to={rng.range(margin,240-margin),y};f.wait=rng.range(2.6f,5.7f);
      }
      f.to.x=clamp(f.to.x,margin,240-margin);
      f.to.y=clamp(f.to.y,ground(w),199-w.swim.rise(f.to.x));
      Point delta=f.to-f.p;
      float vmax=hunt?109.f-i*3:18.f+3*i;
      Point aim=delta*std::min(hunt?11.f:4.f,vmax/std::max(.01f,length(delta)));
      f.v=f.v+(aim-f.v)*std::min(1.f,dt*(hunt?13:5));
      if(!hunt&&std::fabs(f.v.x)>4)turn(f,f.v.x>0?1:-1);
      f.p=f.p+f.v*dt;
      f.p.x=clamp(f.p.x,margin,240-margin);
      f.p.y=clamp(f.p.y,ground(w),200-w.swim.rise(f.p.x));
    }
    if(orbit||w.shelter>.01f)return;
    separate(dt,w);separate(dt,w);
    if(w.sleep>=.05f)return;
    for(int i=0;i<size();i++){
      auto &f=fish[i];
      if(f.chew<=0&&f.turn>=.19f&&count){
        const Point tip=mouth(i,w);
        for(auto &b:bits)if(b.active&&b.y>0){
          if(length(tip-foodPosition(b,w))<5.6f){
            burst({b.x,b.y},8);b.active=false;--count;++meals;
            f.chew=.21f;f.target=-1;f.wait=0;f.v=f.v*.36f;
            break;
          }
        }
      }
    }
  }
  void food(Frame &frame,const reef::Water &w)const{
    for(const auto &b:bits)if(b.active&&b.y>=0){
      Point p=foodPosition(b,w);
      float light=smooth((208-b.y)/12);
      frame.halo(p,5,{252,141,41},.5f*light);
      frame.halo(p,2.6f,{255,186,47},1.55f*light);
      frame.point({p.x-.2f,p.y-.3f},0xfff5,light);
    }
    for(const auto &c:crumbs)if(c.life>0)
      frame.point(w.move(c.p.x,c.p.y,.045f,19,false),0xfe47,c.life*3.6f);
  }
};
}
