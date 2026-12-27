#pragma once
#include "Light.h"
#include "PixelArt.h"

namespace motion {
// Pixel coordinates live in the undisturbed lagoon. The same projection is
// used when choosing bait, testing mouth contact and drawing on the glass.
struct PixelLagoon {
  struct Fish {
    Point p,v;
    float beat=0,bob=0,turn=.28f,pitch=0,chew=0,blink=0,blinkIn=1,exhale=0;
    float height=0,depth=0,cruise=0,roam=0,snack=0,patrol=0;
    int dir=1,target=-1,side=1,bites=0,bank=0,lane=0;
  } fish[3];
  struct Pellet {
    float x=0,y=0,base=0,speed=0,phase=0;
    bool alive=false,wet=false;
  } bits[24];
  struct Bubble {Point p;float r=0,life=0,angle=0;} air[24];
  struct Spark {Point p,v;float life=0;uint8_t kind=0;} spray[56];
  reef::Random random,foam;
  float t=0,surfaceClock=0;
  int count=0,meals=0,missed=0,bubbleCursor=0,sparkCursor=0;
  static constexpr float duration=.28f;
  static float reach(int i){return i==0?19.f:i==1?18.f:15.f;}
  static float wing(int i){return i==2?28.f:23.f;}
  static float radius(int i){return i==2?32.f:i==0?38.f:42.f;}
  static float high(int i){return i==0?166.f:161.f;}
  static float low(int i){return i==2?81.f:75.f;}
  static float heading(const Fish &a){return smooth(a.turn/duration)*2-1;}
  void clearFood(){
    for(auto &b:bits)b.alive=false;
    for(auto &a:fish){a.chew=0;a.target=-1;a.snack=0;}
    for(auto &d:spray)d.life=0;
    count=0;
  }
  void reset(uint32_t seed){
    random.state=seed;foam.state=seed^0x942fa8e1u;
    t=surfaceClock=0;meals=missed=bubbleCursor=sparkCursor=0;
    clearFood();
    for(auto &b:air)b.life=0;
    const Point home[]={{65,82},{171,103},{94,150}};
    for(int i=0;i<3;++i){
      Fish &a=fish[i];a=Fish{};
      a.p=home[i];a.dir=i==1?-1:1;
      a.height=a.depth=a.p.y;a.bob=i*2.22f;
      a.cruise=i==0?14.f:i==1?18.f:31.f;a.v.x=a.cruise*a.dir;
      a.roam=random.range(1.1f,2.2f);a.exhale=random.range(.95f,2.45f);
      a.blinkIn=random.range(1.65f,4.5f);a.beat=a.bob;
      a.bank=i==0?-1:i==1?1:0;
      for(int j=0;j<3;j++){
        float dx=reach(i)+5+j*3.f;
        float y=home[i].y-5-j*8.f;
        if(y>52)air[bubbleCursor++]={{home[i].x+a.dir*dx,y},j*.85f+1.45f,5.f,a.bob+j};
      }
    }
  }
  // The surge submerges the whole view before its crest rolls across it.
  // Keep the sky outside the frame through both breakers and ease it back.
  static constexpr float riseTime=.48f,returnTime=6.f;
  static float flood(const reef::Water &w){
    return smooth(w.storm/riseTime)*smooth((6.7f-w.storm)/(6.7f-returnTime));
  }
  static float surfTime(float t){
    // Wait for the last surface glint to clear. Rejoin the common storm
    // clock before impact so the backwash and the fish return stay in sync.
    return t-riseTime*(1-smooth((t-riseTime)/1.50f));
  }
  float still(float x,const reef::Water &w)const{
    return 46+w.lagoon.rise(x)+(w.enabled?.067f*w.sway*(x-120):0);
  }
  float surface(float x,const reef::Water &w)const{
    float f=x*.084f+surfaceClock;
    float tide=1.74f*fastSin(f)+.94f*fastSin(f*1.54f-surfaceClock*2.14f);
    float chop=w.enabled?std::fabs(w.sway)*3.f+w.light*1.2f:0;
    float d=still(x,w)+tide+chop*fastSin(.052f*x-surfaceClock*3.4f);
    float calm=clamp(d+w.strength*5*fastCos((x-120)*.036f),7,100);
    return calm-(calm+26)*flood(w);
  }
  float roof(int i,float x,const reef::Water &w)const{
    // The fins now run parallel to the surface. Leave a little extra room
    // for their tips at the crest of a passing ripple.
    float chop=std::fabs(.067f*w.sway)*(i==1?27:19);
    return still(x,w)+wing(i)/w.lagoon.co+6+chop+3*std::fabs(w.sway);
  }
  static float hiding(int i,const reef::Water &w){
    float start=.025f+.073f*i;
    return smooth((w.storm-start)/(.89f+i*.095f))*smooth((6.66f-w.storm)/(1.5f+.30f*i));
  }
  Point position(int i,const reef::Water &w)const{
    const Fish &a=fish[i];
    float flow=w.drift(.075f+.05f*i);
    float bob=(1.7f*fastSin(a.bob)+.6f*fastSin(a.beat))*(a.target>=0?.29f:1.f);
    Point p{a.p.x+flow*12,a.p.y+w.lagoon.rise(a.p.x)+bob+flow*(a.p.x-120)*.072f};
    const Point bed[]={{52,158},{182,160},{119,153}};
    p=p+(bed[i]-p)*w.sleep;
    p.y+=1.7f*fastSin(t*2+i)*w.sleep;
    if(w.strength>0){
      // Follow different orbits with a time lag, while the fish paddle.
      float ph=kTau*(i/3.f+w.hand*smooth(w.spin/6))-.39f+i*.18f;
      Point q{120+(65+i*4)*fastCos(ph),118+39*fastSin(ph)};
      p=p+(q-p)*w.strength;
    }
    float r=radius(i);
    p.x=clamp(p.x,r+1,239-r);
    p.y=clamp(p.y,roof(i,p.x,w),high(i));
    float hide=hiding(i,w);
    if(hide>0){
      float peek=smooth((w.storm-2.65f-i*.48f)/.72f);
      float height=197+3*fastSin(i*3.8f+w.storm*3.2f)-peek*(8.f+i*1.8f);
      Point safe{120.f+a.bank*(117-r)+2*w.breaker,height};
      p=p+(safe-p)*hide;
      p.x=clamp(p.x,r,240-r);
    }
    return p;
  }
  Point mouth(int i,const reef::Water &w)const{
    const Fish &a=fish[i];
    float dx=a.dir*heading(a)*reach(i);
    return position(i,w)+w.lagoon.turn({dx,2+a.pitch*dx});
  }
  Point foodPos(const Pellet &b,const reef::Water &w)const{
    Point p{b.x,b.y};
    if(b.wet){
      p.x+=w.drift(.06f)*9;
      if(w.strength>0){
        float phase=b.phase+w.hand*kTau*smooth(w.spin/6);
        float r=36+18*fastSin(b.phase);
        p=p+(Point{120+fastCos(phase)*r,115+.5f*r*fastSin(phase)}-p)*w.strength;
      }
    }
    return p;
  }
  void burst(Point at,int n,int kind){
    for(int j=0;j<n;j++){
      float a=(j+foam.value()*.54f)*kTau/n,v=foam.range(12,45);
      auto &d=spray[sparkCursor];sparkCursor=(sparkCursor+1)%56;
      d={at,{v*fastCos(a),v*fastSin(a)-(kind==0?21:9)},.38f,uint8_t(kind)};
    }
  }
  void feed(){
    if(count>16)return;
    if(!count)for(int i=0;i<3;i++){
      int rank=-1;
      for(int j=0;j<3;j++)rank+=fish[j].p.x<fish[i].p.x||(fish[j].p.x==fish[i].p.x&&j<i);
      fish[i].lane=rank;
    }
    constexpr float slots[]={-52,51,-3,13,-44,46,-9,1};
    float origin=random.range(116,124);
    int n=0;
    for(auto &b:bits)if(!b.alive){
      float x=clamp(origin+slots[n]+random.range(-4,4),65,175);
      b={x,-3-13.f*n,x,random.range(17,22),random.range(0,kTau),true,false};
      ++count;
      if(++n==8)break;
    }
  }
  void shelter(){
    clearFood();
    for(int i=0;i<3;++i){
      auto &a=fish[i];int rank=-1;
      for(int j=0;j<3;j++)rank+=fish[j].p.x<a.p.x||(fish[j].p.x==a.p.x&&j<i);
      a.bank=rank;
      burst(a.p,5,2);
    }
  }
  void breathe(Point p,float r){
    air[bubbleCursor]={p,r,6.f,foam.range(0,kTau)};
    bubbleCursor=(bubbleCursor+1)%24;
  }
  void effects(float dt,const reef::Water &w){
    for(auto &d:spray)if(d.life>0){d.p=d.p+d.v*dt;d.v.y+=77*dt;d.life-=dt;}
    for(auto &b:air)if(b.life>0){
      b.angle+=dt*3.2f;b.p.x+=dt*(fastSin(b.angle)*6+15*w.sway);
      b.p.y-=dt*(14+b.r*5);b.life-=dt;
      if(b.p.y<surface(b.p.x,w)+b.r+1||b.p.x<0||b.p.x>=240)b.life=0;
    }
    for(auto &b:bits)if(b.alive){
      if(b.wet&&w.strength>.02f)continue;
      b.y+=dt*(b.wet?b.speed+2*fastSin(t*3+b.phase):115.f);
      b.x=b.base+fastSin(b.y*.057f+b.phase)*(b.wet?4:1);
      if(!b.wet&&b.y>=surface(b.x,w)){
        b.wet=true;burst({b.x,b.y},5,0);breathe({b.x,b.y+7},1.6f);
      }
      if(b.y>192){b.alive=false;--count;++missed;burst({b.x,191},3,1);}
    }
  }
  void turn(Fish &a,int sign){
    if(a.dir!=sign&&a.turn>=duration){a.dir=sign;a.turn=0;a.patrol=1.35f;}
  }
  void arrive(Fish &a,Point dest,float pace,float dt){
    Point diff=dest-a.p;
    float len=std::max(.01f,length(diff));
    Point goal=diff*std::min(9.f,pace/len);
    a.v=a.v+(goal-a.v)*std::min(1.f,dt*11);
  }
  void roam(int i,float dt,const reef::Water &w){
    Fish &a=fish[i];a.roam-=dt;
    float r=radius(i),future=a.p.x+a.v.x*.23f;
    if(future<r+5)turn(a,1);
    if(future>235-r)turn(a,-1);
    if(a.roam<=0){
      a.cruise=random.range(16.f,32.f)*(i==1?.83f:1.f);
      a.roam=random.range(1.65f,3.45f);
      a.depth=83+i*35+random.range(-9,9);
      if(a.patrol<=0&&a.p.x>85&&a.p.x<155&&random.value()<.11f)turn(a,-a.dir);
    }
    // Lift deep patrols on a sustained lean instead of flattening their
    // trajectory against the stationary sand at one end of the tank.
    float limit=high(i)-std::fabs(w.lagoon.grade)*(116-r);
    float patrol=w.lagoon.grade?std::min(limit,a.depth):a.depth;
    a.height+=(patrol-a.height)*dt*1.32f;
    float vx=a.dir*a.cruise*(.97f+.21f*fastSin(a.bob)+.1f*fastCos(a.beat))*heading(a);
    float vy=clamp(2*(a.height+fastSin(t*1.53f+i*2.2f)*5-a.p.y),-23,23);
    a.v.x+=(vx-a.v.x)*dt*7.6f;
    a.v.y+=(vy-a.v.y)*dt*4.85f;
  }
  void assign(const reef::Water &w){
    // Pair the deepest pieces first. Two fish can approach from opposite
    // sides of a cluster without turning into each other on every tick.
    bool taken[24]{};
    for(int i=0;i<3;i++){
      auto &a=fish[i];
      if(a.target>=0&&!bits[a.target].alive)a.target=-1;
      if(a.target>=0)taken[a.target]=true;
    }
    for(int round=0;round<3;round++){
      int m=-1,n=-1,dir=1;float best=1e8f;
      for(int j=0;j<24;j++)if(bits[j].alive&&!taken[j]&&bits[j].y>6){
        Point p=foodPos(bits[j],w);
        for(int i=0;i<3;i++){
          auto &a=fish[i];
          if(a.target>=0||a.chew>.06f)continue;
          for(int d:{-1,1}){
            float x=p.x-d*reach(i)*w.lagoon.co;
            if(x<radius(i)+2||x>238-radius(i))continue;
            float dx=x-a.p.x,dy=std::max(roof(i,x,w),p.y)-a.p.y-w.lagoon.rise(x);
            float v=std::fabs(dx)+.64f*std::fabs(dy)-p.y*1.85f+(d==a.dir?0:18);
            if((p.x-a.p.x)*d<0)v+=30;
            float slot=a.lane*54+120.f;
            v+=std::fabs(p.x-slot)*1.25f;
            if(d==a.lane)v+=60;
            for(int k=0;k<3;k++)if(k!=i&&fish[k].target>=0){
              const auto &other=fish[k];
              auto q=foodPos(bits[other.target],w);
              float room=std::fabs(x-(q.x-reach(k)*other.side*w.lagoon.co));
              v+=std::max(0.f,59-room)*1.2f;
            }
            if(a.snack>.3f)v+=24;
            if(v<best){m=i;n=j;dir=d;best=v;}
          }
        }
      }
      if(m<0)break;
      auto &a=fish[m];a.target=n;a.side=dir;taken[n]=true;
    }
  }
  void spread(){
    // Keep a pocket of open water between patrols. When the three routes
    // converge by a wall, the first swimmer turns back into the open water.
    int left=0,right=0;
    for(int i=1;i<3;i++){
      if(fish[i].p.x<fish[left].p.x)left=i;
      if(fish[i].p.x>fish[right].p.x)right=i;
    }
    auto &l=fish[left];auto &r=fish[right];
    if(r.p.x-l.p.x<78){
      if(l.p.x+r.p.x>248&&l.v.x>0&&l.patrol<=0)turn(l,-1);
      else if(l.p.x+r.p.x<232&&r.v.x<0&&r.patrol<=0)turn(r,1);
    }
  }
  void space(float dt,const reef::Water &w){
    for(int i=1;i<3;i++)for(int j=0;j<i;j++){
      Point p=position(i,w),q=position(j,w);
      // Measure patrol spacing along the fish and across its fins. During
      // a chase keep the aisles aligned with the vertical falling pellets.
      float dx=p.x-q.x,dy=p.y-q.y;
      if(!count){
        dx=(p.x-q.x)*w.lagoon.co+(p.y-q.y)*w.lagoon.si;
        dy=(p.y-q.y)*w.lagoon.co-(p.x-q.x)*w.lagoon.si;
      }
      float width=std::fabs(dx);
      float gap=(i==2?45.f:40.f)*smooth((68-width)/34.f)-std::fabs(dy);
      if(gap<=0)continue;
      float sep=std::min(148*dt,count?gap:gap/w.lagoon.co);
      if(!count){
        // Split the correction between both swimmers, using any available
        // vertical room before either one is pushed toward the glass.
        int top=dy<0?i:j,bot=dy<0?j:i;
        Point u=dy<0?p:q,v=dy<0?q:p;
        float up=std::max(0.f,u.y-roof(top,u.x,w)),down=std::max(0.f,high(bot)-v.y);
        float rise=std::min(up,std::max(sep*.48f,sep-down));
        float fall=std::min(down,sep-rise);
        fish[top].p.y=std::max(low(top),fish[top].p.y-rise);
        fish[bot].p.y=std::min(high(bot)-w.lagoon.rise(v.x),fish[bot].p.y+fall);
        continue;
      }
      // A fish lining up its mouth keeps priority. The other one yields
      // sideways near the surface where a vertical pass would stall.
      int first=i,second=j;
      auto priority=[&](int k){
        auto &f=fish[k];
        return f.target<0?0.f:10+bits[f.target].y;
      };
      if(priority(i)<priority(j)){first=j;second=i;}
      auto &u=fish[first];auto &v=fish[second];
      float push=(v.p.y>=u.p.y?1.f:-1.f);
      float prev=v.p.y;
      auto fit=[&](int which,float y){
        float x=fish[which].p.x,rise=w.lagoon.rise(x);
        return clamp(y,roof(which,x,w)-rise,high(which)-rise);
      };
      v.p.y=fit(second,v.p.y+push*sep);
      float rest=std::max(0.f,sep-std::fabs(prev-v.p.y));
      // On a slope a fish can reach the sand while still above a nearby
      // target. Allow it to give way sideways instead of blocking the bite.
      if(width<45||(rest>0&&u.target>=0&&w.lagoon.grade!=0)){
        float offset=dx<0?-1.f:1.f;
        float r=radius(second)+1,sign=second==i?offset:-offset;
        float slide=rest+sep*.23f;
        float now=v.p.x;
        v.p.x=clamp(v.p.x+sign*slide,r,240-r);
        u.p.y=fit(first,u.p.y-push*std::max(0.f,rest-std::fabs(now-v.p.x)));
      }else u.p.y=fit(first,u.p.y-push*rest);
    }
  }
  void step(float dt,const reef::Water &w){
    t=std::fmod(t+dt,1800.f);
    surfaceClock=std::fmod(surfaceClock+dt*1.5f,10*kTau);
    effects(dt,w);
    bool busy=w.strength>.03f||w.storm<6.7f||w.sleep>.09f;
    if(count&&!busy)assign(w);
    if(!count&&!busy)spread();
    for(int i=0;i<3;i++){
      auto &a=fish[i];
      float cover=hiding(i,w);
      a.turn=std::min(duration,a.turn+dt);
      a.patrol=std::max(0.f,a.patrol-dt);
      a.snack=std::max(0.f,a.snack-dt);a.chew=std::max(0.f,a.chew-dt);
      a.blink=std::max(0.f,a.blink-dt);a.blinkIn-=dt;
      if(a.blinkIn<=0){a.blink=.117f;a.blinkIn=foam.range(2.5f,5.5f);}
      a.exhale-=dt;
      if(a.exhale<=0&&w.sleep<.48f&&cover<.5f){
        Point m=mouth(i,w)+Point{4.f*a.dir,-1};
        breathe(m,foam.range(2.1f,3.45f));breathe(m-Point{0,7},1.28f);
        a.exhale=foam.range(2.1f,4.5f);
      }
      float pitch=0;
      if(cover>.05f){
        int sign=a.bank==0?(i==2?-1:1):a.bank;
        turn(a,w.storm<4.5f?sign:-sign);
        pitch=a.dir*(w.storm<4.5f?1:-1)*.31f*(1-cover);
      }else if(w.strength>.03f){
        float ph=kTau*(i/3.f+w.hand*smooth(w.spin/6))-.39f+i*.18f;
        float vx=-w.hand*fastSin(ph);
        if(std::fabs(vx)>.16f)turn(a,vx>0?1:-1);
        pitch=a.dir*w.hand*fastCos(ph)*.27f;
      }else if(!busy){
        if(a.target>=0&&!bits[a.target].alive)a.target=-1;
        if(a.target<0)roam(i,dt,w);
        else{
          const auto &b=bits[a.target];
          Point dest=foodPos(b,w);
          int side=a.side;
          float r=radius(i)+1;
          auto tip=[&](int d){return w.lagoon.turn({reach(i)*d,2+a.pitch*d*reach(i)});};
          Point offset=tip(side);
          float x=dest.x-offset.x;
          if(x<r-4||x>244-r){side=-side;a.side=side;offset=tip(side);x=dest.x-offset.x;}
          turn(a,side);
          dest.x=x-w.drift(.075f+.05f*i)*12;
          // Keep the existing two-pixel biting allowance under rotation.
          float lift=offset.y-2;
          dest.y=clamp(dest.y-lift,roof(i,x,w),high(i))-w.lagoon.rise(dest.x);
          arrive(a,dest,76+4*i,dt);
        }
        a.p=a.p+a.v*dt;
        float r=radius(i)+1;
        a.p.x=clamp(a.p.x,r,240-r);
        a.p.y=clamp(a.p.y,low(i),high(i)-w.lagoon.rise(a.p.x));
        pitch=clamp(a.v.y*.004f,-.29f,.29f)*a.dir;
      }
      a.pitch+=(pitch-a.pitch)*dt*8;
      a.bob=std::fmod(a.bob+dt*(2.3f-.21f*i),kTau);
      float speed=std::fabs(a.v.x)+.56f*std::fabs(a.v.y);
      float rate=5.85f+.052f*speed+(a.target>=0?3:0)+4*w.strength+std::fabs(w.sway)*2;
      if(cover>0)rate+=7*fastSin(kPi*cover);
      a.beat=std::fmod(a.beat+dt*rate,kTau);
    }
    if(busy)return;
    space(dt,w);
    if(!count)return;
    for(int i=0;i<3;i++){
      Fish &a=fish[i];if(a.chew>0||a.turn<.26f)continue;
      Point p=mouth(i,w);
      for(auto &b:bits)if(b.alive&&b.wet){
        Point q=foodPos(b,w);Point d=p-q;
        if(d.x*d.x+d.y*d.y<31){
          b.alive=false;--count;++meals;++a.bites;
          a.target=-1;a.snack=.54f;a.chew=.225f;a.v=a.v*.29f;
          burst(q,9,1);break;
        }
      }
    }
  }
  void update(float dt,const reef::Water &w){
    int n=std::max(1,int(std::ceil(dt*60)));
    for(int i=0;i<n;i++)step(dt/n,w);
  }
  void render(Frame &frame,const reef::Water &w)const;
};
}
#include "PixelView.h"
