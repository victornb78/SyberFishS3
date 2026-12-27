#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <new>

// Native C++ port of tools/aquarium-live-v9.js. No Arduino, heap or frame tables.
namespace reef {
constexpr float kPi=3.14159265358979323846f, kTau=2*kPi, kDt=1.0f/60;
inline float clamp(float x,float a,float b){return std::max(a,std::min(b,x));}
inline float smooth(float x){x=clamp(x,0,1);return x*x*(3-2*x);}
inline float approach(float a,float b,float d){return a+clamp(b-a,-d,d);}
inline float wrap(float a){return std::atan2(std::sin(a),std::cos(a));}
inline float wave(double a){return std::sin(static_cast<float>(std::remainder(a,static_cast<double>(kTau))));}
inline float cosine(double a){return std::cos(static_cast<float>(std::remainder(a,static_cast<double>(kTau))));}
struct Point {float x=0,y=0;};
inline Point operator+(Point a,Point b){return {a.x+b.x,a.y+b.y};}
inline Point operator-(Point a,Point b){return {a.x-b.x,a.y-b.y};}
inline Point operator*(Point a,float s){return {a.x*s,a.y*s};}
inline float length(Point a){return std::hypot(a.x,a.y);}
// Keep swimming depth relative to a level through the middle of the tank.
// A fixed depth therefore traces a line parallel to the surface. Rotate the
// actual silhouette rigidly about its centre, without shearing its shape.
struct SwimAxis {
 float grade=0,co=1,si=0;
 void set(float dy){
   grade=std::fabs(dy)<.0003f?0.f:dy;
   co=1/std::sqrt(1+grade*grade);si=grade*co;
 }
 float rise(float x)const{return grade*(x-120);}
 Point turn(Point d)const{return {d.x*co-d.y*si,d.y*co+d.x*si};}
};
inline Point cubic(const Point *c,float u){const float v=1-u;return c[0]*(v*v*v)+c[1]*(3*v*v*u)+c[2]*(3*v*u*u)+c[3]*(u*u*u);}
inline Point derivative(const Point *c,float u){const float v=1-u;return (c[1]-c[0])*(3*v*v)+(c[2]-c[1])*(6*v*u)+(c[3]-c[2])*(3*u*u);}
struct Random {
 uint32_t state=1,calls=0;
 float value(){++calls;uint32_t t=(state+=0x6D2B79F5u);t=(t^(t>>15))*(t|1u);t^=t+((t^(t>>7))*(t|61u));return static_cast<double>(t^(t>>14))/4294967296.0;}
 float range(float a,float b){return a+(b-a)*value();}
};
inline float noise(uint32_t seed,int slot,int generation,int salt=0){
 uint32_t x=seed^(uint32_t(slot+1)*0x9e3779b1u)^(uint32_t(generation+1)*0x85ebca6bu)^uint32_t(salt);
 x=(x^(x>>16))*0x7feb352du;x=(x^(x>>15))*0x846ca68bu;return static_cast<double>(x^(x>>16))/4294967296.0;
}
struct Swimmer {
 float x=0,y=0,heading=0,yawRate=0,speed=0,cruise=0,rate=1,rateTarget=1;
 double clock=0,next=0,turnCooldown=0;
 Point path[4]{},pathDirection{1,0};float pathLengths[97]{},pathDistance=0,pathHeading=0;
 int pathSide=1,facing=1,direction=1,segments=0,turns=0;
 bool hasPath=false,turning=false;float turnElapsed=0;int turnFrom=1,turnTo=1;
 float pitch=.04f,pitchRate=0,roll=.74f;
};
struct Jelly {
 float x=178,y=76,vx=0,vy=0,goalX=66,goalY=148,cruise=1.8f;
 double next=80,bellClock=0,clocks[8]{};
 float bellRate=1,bellTarget=1,rates[8]{},targets[8]{},angle=0;
};
struct BubbleState {float x,y,speed,radius,phase,age;};
class World {
 public:
 uint32_t seed=1,steps=0;Random rng;double time=0,accumulator=0,grassClock=0,currentNext=0;
 float cx=0,cy=0,tx=.2f,ty=0,grassRate=1,grassTarget=1;
 Swimmer ray,fish[2];Jelly jelly;BubbleState legacyBubbles[9]{};
// Port of outputs/reef-interactions/interaction.js. Independent FX random stream.
 struct Pellet {float base,x,y,speed,phase,r;bool gone=false;};
 struct Spark {Point pos,vel;float age,life;};
 struct Hunt {bool active=false,target=false;int side=1;float tilt=0;double rest=0,depart=0;Point exit;};
 Random fx;
 Pellet food[24]{};
 Spark sparks[96]{};
 Hunt hunt[2]{};
 int count=0,cursor=0,eaten[2]{};
 float surfaceLeft=0,surfaceSlope=0;
 SwimAxis swim;
 void splash(float x,float y,int n,float power=1){
   for(int i=0;i<n;i++){
     float t=kTau*i/n,v=fx.range(8,27)*power;
     sparks[cursor++%96]={{x,y},{v*std::cos(t),v*std::sin(t)-6},0,fx.range(.32f,.72f)};
   }
   cursor%=96;
 }
 void feed(float x){
   x=clamp(x,59,181);
   if(!count){
     hunt[0].side=fish[0].x<fish[1].x?1:-1;
     hunt[1].side=-hunt[0].side;
   }
   for(int i=0;i<8&&count<24;i++){
     float b=clamp(x+(i%2?1:-1)*fx.range(4,37),44,196);
     food[count++]={b,b,-3.f-i*3,fx.range(20,29),fx.range(0,6.28f),fx.range(1.05f,1.7f)};
   }
   splash(x,6,10,1.3f);
 }
 void updateFood(){
   int old=count;count=0;
   for(int i=0;i<old;i++){
     auto p=food[i];
     p.y+=kDt*(p.speed+3*wave(time*3+p.phase));
     p.x=p.base+std::sin(p.phase+p.y*.065f)*4;
     if(!p.gone&&p.y<206)food[count++]=p;
   }
   if(old&&!count)for(int i=0;i<2;i++){
     auto &h=hunt[i];auto &a=fish[i];
     if(!h.target)continue;
     h.target=false;h.depart=time+1.12;
     h.exit={clamp(a.x-53*h.side,31,209),clamp(a.y+(i?52:22),40,176)};
   }
   for(auto &p:sparks)if(p.age<p.life){
     p.age+=kDt;p.pos=p.pos+p.vel*kDt;p.vel.y-=12*kDt;
   }
 }
 bool chase(int i){
   auto &a=fish[i];auto &h=hunt[i];auto &other=fish[1-i];
   Point pos{a.x,a.y},goal;int side=h.side;float pace=0;
   Pellet *bait=nullptr;
   if(!count&&time<h.depart){side=-side;goal=h.exit;pace=48;}
   else if(count&&time<h.rest&&h.target){goal={a.x-side*5,a.y+6};pace=27;}
   else if(time>=h.rest){
     float best=1000;
     for(int j=0;j<count;j++){
       auto &p=food[j];if(p.y<4||p.gone)continue;
       float score=length(Point{p.x,p.y-swim.rise(p.x)}-pos)+.6f*(206-p.y);
       if(score<best){best=score;bait=&p;}
     }
     if(bait){
       h.target=true;
       float depth=surfaceLeft-120*surfaceSlope;
       float localY=bait->y-swim.rise(bait->x);
       goal={bait->x-18*side*swim.co,clamp(std::max(depth+20,localY),29,186-swim.rise(bait->x))};pace=i?83:91;
       if(hunt[1-i].target&&std::fabs(other.y-a.y)<23){
         float limit=other.x-side*33;
         if((goal.x-limit)*side>0)goal.x=clamp(limit,26,214);
       }
     }
   }
   if(!pace){
     if(h.active){
       a.hasPath=false;a.pathSide=a.x>153?-1:a.x<87?1:a.facing;
       a.pathDirection={float(a.pathSide),0};h.active=false;a.speed=23;
     }
     h.tilt*=std::exp(-kDt*8);h.target=false;return false;
   }
   h.active=true;Point delta=goal-pos;float d=length(delta);
   if(!a.turning&&a.facing!=side){a.turning=true;a.turnFrom=a.facing;a.turnTo=side;a.turnElapsed=0;}
   if(a.turning&&(a.turnElapsed+=kDt)>=.19f){a.facing=a.turnTo;a.turning=false;}
   float speed=std::min(pace,d*6.8f)*(a.turning?.3f:1.f);
   a.heading=a.facing==1?0:kPi;
   h.tilt+=(clamp(delta.y*.022f,-.68f,.68f)*a.facing-h.tilt)*(1-std::exp(-kDt*9));
   a.clock+=kDt*(1+speed/56);
   if(d>.001f){
     a.x=clamp(a.x+delta.x/d*speed*kDt,25,215);
     a.y=clamp(a.y+delta.y/d*speed*kDt,26,194-swim.rise(a.x));
   }
   Point mouth=Point{a.x,a.y+swim.rise(a.x)}+swim.turn({18*a.facing*std::cos(h.tilt),18*a.facing*std::sin(h.tilt)});
   if(!a.turning&&a.facing==side&&bait&&bait->y>=surfaceLeft-bait->x*surfaceSlope+14&&
      length(mouth-Point{bait->x,bait->y})<5){
     bait->gone=true;h.rest=time+.25;++eaten[i];splash(bait->x,bait->y,7);
   }
   return true;
 }

 void reset(uint32_t s){
  // Reinitialize in place without a multi-kilobyte temporary on the Arduino loop stack.
  new(this) World{};seed=s;fx.state=s^342117u;rng.state=s;grassClock=rng.range(0,10);
  ray.x=90;ray.y=71;ray.heading=.22f;ray.speed=8;ray.next=12;ray.clock=rng.range(0,8);ray.cruise=9;ray.pathDirection={1,.12f};ray.pathHeading=.12f;
  for(int i=0;i<2;i++){auto &a=fish[i];a.x=i?106:70;a.y=i?184:141;a.direction=a.facing=a.pathSide=i?-1:1;a.heading=i?kPi:0;a.cruise=a.speed=i?13:16;a.next=rng.range(2,5);a.clock=rng.range(0,8);a.pathDirection={float(a.direction),0};}
  jelly.bellClock=rng.range(0,8);for(auto &c:jelly.clocks)c=rng.range(0,12);
  for(int i=0;i<8;i++){jelly.rates[i]=1;jelly.targets[i]=rng.range(.83f,1.17f);}
  for(auto &b:legacyBubbles)b=newBubble(true);
 }
 void advance(double seconds){if(!std::isfinite(seconds)||seconds<0)return;accumulator+=seconds;while(accumulator+1e-9>=1.0/60){step();accumulator-=1.0/60;}}
 private:
 BubbleState newBubble(bool initial=false){return {rng.range(10,230),initial?rng.range(8,233):rng.range(240,270),rng.range(3,7),rng.range(.65f,1.55f),rng.range(0,kTau),0};}
 void newPath(Swimmer &a,bool isRay){
  const int side=a.pathSide;const float mid=isRay?110:132;
  Point end{side>0?rng.range(isRay?164:183,isRay?177:198):rng.range(isRay?67:45,isRay?81:60),rng.range(isRay?77:91,isRay?145:164)};
  const float dy=end.y-a.y;Point outgoing{0,std::fabs(dy)>18?(dy>0?1.0f:-1.0f):(end.y>mid?-1.0f:1.0f)};
  float lead=rng.range(isRay?30:40,isRay?40:48),tail=rng.range(isRay?30:36,isRay?40:45);
  if(std::fabs(a.pathDirection.x)>.5f)lead=std::min(lead,std::fabs(end.x-a.x)*.33f);
  a.path[0]={a.x,a.y};a.path[1]=a.path[0]+a.pathDirection*lead;a.path[2]=end-outgoing*tail;a.path[3]=end;
  Point last=a.path[0];a.pathLengths[0]=0;
  for(int i=1;i<=96;i++){Point p=cubic(a.path,i/96.0f);a.pathLengths[i]=a.pathLengths[i-1]+length(p-last);last=p;}
  a.pathDistance=0;a.pathDirection=outgoing;a.pathSide=-side;++a.segments;a.hasPath=true;
 }
 void follow(Swimmer &a,bool isRay=false){
  if(!a.hasPath)newPath(a,isRay);
  a.pathDistance+=a.speed*kDt;
  if(a.pathDistance>=a.pathLengths[96]){float excess=a.pathDistance-a.pathLengths[96];a.x=a.path[3].x;a.y=a.path[3].y;newPath(a,isRay);a.pathDistance=excess;}
  int lo=0,hi=96;while(hi-lo>1){int m=(lo+hi)/2;if(a.pathLengths[m]>a.pathDistance)hi=m;else lo=m;}
  float u=(lo+clamp((a.pathDistance-a.pathLengths[lo])/std::max(1e-6f,a.pathLengths[hi]-a.pathLengths[lo]),0,1))/96;
  Point p=cubic(a.path,u),v=derivative(a.path,u);a.x=p.x;a.y=p.y;a.pathHeading=std::atan2(v.y,v.x);
 }
 void fishStep(int i){
  auto &a=fish[i];if(time>=a.next){a.cruise=rng.range(i?11:13,i?16:19);a.rateTarget=rng.range(.78f,1.22f);a.next=time+rng.range(4,10);}
  float brake=0;const Point others[]={{fish[1-i].x,fish[1-i].y},{ray.x,ray.y},{jelly.x,jelly.y}};
  for(Point o:others){Point d=o-Point{a.x,a.y};float dist=length(d);if(dist<33&&d.x*std::cos(a.heading)+d.y*std::sin(a.heading)>0)brake=std::max(brake,smooth((33-dist)/25));}
  a.speed=approach(a.speed,a.cruise*(1-.2f*brake),2.4f*kDt);float previous=a.heading;follow(a);a.heading+=wrap(a.pathHeading-a.heading);a.yawRate=wrap(a.heading-previous)/kDt;a.direction=std::cos(a.heading)>=0?1:-1;
  if(a.turning){a.turnElapsed+=kDt;if(a.turnElapsed>=.24f-1e-6f){a.facing=a.turnTo;a.turning=false;a.turnCooldown=time+.65;++a.turns;}}
  else if(time>=a.turnCooldown&&std::fabs(std::cos(a.heading))>.12f&&a.direction!=a.facing){a.turning=true;a.turnElapsed=0;a.turnFrom=a.facing;a.turnTo=a.direction;}
  a.rate=approach(a.rate,a.rateTarget,.06f*kDt);a.clock+=double(kDt)*a.rate*(.72f+.28f*a.speed/16);
 }
 void rayStep(){
  auto &a=ray;if(time>=a.next){a.next=time+rng.range(8,15);a.cruise=rng.range(7,10);a.rateTarget=rng.range(.85f,1.15f);}
  a.speed=approach(a.speed,a.cruise,kDt);follow(a,true);float target=std::atan2(std::sin(a.pathHeading)*.8f,std::cos(a.pathHeading)),e=wrap(target-a.heading);
  float wanted=(e<0?-1:1)*std::min(.48f,std::min(std::fabs(e)*1.6f,std::sqrt(2*.66f*std::fabs(e))));
  a.yawRate=approach(a.yawRate,wanted,.66f*kDt);a.heading+=a.yawRate*kDt;
  a.pitchRate=approach(a.pitchRate,clamp((std::sin(a.pathHeading)*.16f-a.pitch)*1.7f,-.11f,.11f),.24f*kDt);a.pitch+=a.pitchRate*kDt;
  a.rate=approach(a.rate,a.rateTarget,.04f*kDt);a.clock+=double(kDt)*a.rate;a.roll+=(.69f-a.yawRate*.6f-a.roll)*(1-std::exp(-kDt*1.5f));
 }
 void jellyStep(){
  auto &a=jelly;float distance=std::hypot(a.goalX-a.x,a.goalY-a.y);
  if(time>=a.next||distance<14){float best=-1e9f;for(int i=0;i<12;i++){float x=rng.range(37,203),y=rng.range(44,180),d=std::hypot(x-a.x,y-a.y),score=d+rng.range(0,35);if(score>best){best=score;a.goalX=x;a.goalY=y;}}
   a.next=time+rng.range(65,100);a.cruise=rng.range(1.5f,2);a.bellTarget=rng.range(.82f,1.18f);for(auto &v:a.targets)v=rng.range(.78f,1.22f);distance=std::hypot(a.goalX-a.x,a.goalY-a.y);}
  float speed=a.cruise*clamp(distance/22,.65f,1),pulse=-.10f*cosine(a.bellClock*kPi/2-.85f);
  a.vx=approach(a.vx,(a.goalX-a.x)/std::max(distance,1.0f)*speed+cx*.16f,.24f*kDt);
  a.vy=approach(a.vy,(a.goalY-a.y)/std::max(distance,1.0f)*speed+cy*.16f+pulse,.24f*kDt);a.x+=a.vx*kDt;a.y+=a.vy*kDt;
  a.bellRate=approach(a.bellRate,a.bellTarget,.035f*kDt);a.bellClock+=double(kDt)*a.bellRate;
  for(int i=0;i<8;i++){a.rates[i]=approach(a.rates[i],a.targets[i],.035f*kDt);a.clocks[i]+=double(kDt)*a.rates[i];}
  a.angle+=(-a.vx*.027f+cx*.04f-a.angle)*(1-std::exp(-kDt*.7f));
 }
 void step(){
  time=double(++steps)/60;
  if(time>=currentNext){tx=rng.range(-.45f,.45f);ty=rng.range(-.22f,.22f);currentNext=time+rng.range(8,19);grassTarget=rng.range(.75f,1.2f);}
  cx+=(tx-cx)*(1-std::exp(-kDt*.18f));cy+=(ty-cy)*(1-std::exp(-kDt*.18f));grassRate=approach(grassRate,grassTarget,.04f*kDt);grassClock+=double(kDt)*grassRate;
  rayStep();updateFood();for(int i=0;i<2;++i)if(!chase(i))fishStep(i);jellyStep();
  // Preserve the prototype's independent startup and RNG consumption order.
  for(auto &b:legacyBubbles){b.age+=kDt;b.y-=b.speed*kDt;b.x+=cx*.35f*kDt;if(b.y<-5)b=newBubble();}
 }
};
} // namespace reef


