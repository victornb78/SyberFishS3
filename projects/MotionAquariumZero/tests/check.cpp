#include "../Control.h"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <limits>

using namespace motion;
namespace {
AquariumEngine engine;
struct Image {
  uint16_t before[128],data[57600],after[128];
  Image(){std::fill_n(before,128,12345);std::fill_n(after,128,34567);}
  void check()const{
    for(auto v:before)assert(v==12345);
    for(auto v:after)assert(v==34567);
  }
  uint64_t sum()const{
    uint64_t total=0;
    for(auto v:data)total+=(v>>11)+((v>>5)&63)+(v&31);
    return total;
  }
} picture;
Frame frame{picture.data};
void draw(){engine.render(frame);picture.check();}

struct Rig {
  Motion m;
  uint32_t t=0;
  int events[8]{};
  void sample(float x,float y,float z,float gx=0,float gy=0,float gz=0){
    auto a=m.sample(x,y,z,gx-6.5f,gy+2.3f,gz-.6f,t);
    if(a!=Action::None)events[int(a)]++;
    t+=5;
  }
  void run(int ms,float x=0,float y=0,float z=1.087f,float yaw=0){
    for(int j=0;j<ms;j+=5)sample(x,y,z,0,0,yaw);
  }
  Rig(){run(1200);assert(m.ready&&m.pose.ready);}
  int count(Action a)const{return events[int(a)];}
  int waves()const{return count(Action::SurgeLeft)+count(Action::SurgeRight);}
};
void sensors(){
  Rig tap;
  tap.run(5,0,0,1.26f);tap.run(25);tap.run(5,0,0,1.27f);tap.run(1000);
  tap.run(5,0,0,1.205f);tap.run(1000);
  assert(tap.count(Action::Feed)==1&&tap.waves()==0);
  Rig angle;
  for(int i=0;i<160;i++){
    float theta=.64f*i/160;
    angle.sample(-1.08f*std::sin(theta),0,1.08f*std::cos(theta),0,.8f*180/kPi);
  }
  angle.run(3400,-.648f,0,.866f);
  for(auto n:angle.events)assert(n==0);
  assert(angle.m.pose.x>.585f&&angle.m.pose.y<.02f);
  Rig lift;lift.run(15,.054f);assert(lift.m.slosh.flow.energy>.06f);
  lift.run(175,.054f);lift.run(4800);
  assert(lift.m.slosh.flow.energy==0&&lift.waves()==0);
  Rig shake;
  for(int i=0;i<640;i++)shake.sample(.52f*std::sin(i*.09f),0,1.087f);
  assert(shake.waves()==1&&shake.count(Action::Feed)==0);
  shake.run(9200);
  for(int i=0;i<320;i++)shake.sample(-.48f*std::sin(i*.09f),0,1.08f);
  assert(shake.waves()==2&&shake.count(Action::Feed)==0);
  Rig gentle;
  for(int i=0;i<700;i++)gentle.sample(.125f*std::sin(i*.09f),0,1.087f);
  assert(gentle.waves()==0&&gentle.count(Action::Feed)==0);
  Rig spin;
  spin.run(1400,0,0,1.08f,139);spin.run(1950);spin.run(1300,0,0,1.08f,140);
  assert(spin.count(Action::SpinLeft)==1&&spin.waves()==0);
  Rig noise;
  uint32_t active=noise.m.pose.activeAt;
  for(int i=0;i<26000;i++){
    noise.sample(.004f+.005f*fastSin(i*.073f),-.009f+.004f*fastSin(i*.318f),1.087f+.006f*fastSin(i*.221f),
                 .35f*fastSin(i*.4f),.32f*fastSin(i*.63f),.25f*fastSin(i*.19f));
  }
  assert(noise.m.pose.activeAt==active);
  for(auto n:noise.events)assert(n==0);
  Rig wrap;
  wrap.t=std::numeric_limits<uint32_t>::max()-250;
  wrap.run(800);
  for(auto n:wrap.events)assert(n==0);
  std::puts("IMU OK: offset, tap, gentle shake, storm, cooldown, sustained tilt, paused 360, rest, rollover");
}
void control(){
  engine.init(1234);
  auto cmd=[](const char *path,const char* arg,const char *v=""){
    return command(engine,Imu::Ready,path,arg,v);
  };
  assert(engine.settings==7&&engine.inTank());
  assert(cmd("/api/scene","saturn")==Result::Invalid&&engine.inTank());
  assert(cmd("/api/scene","chase")==Result::Invalid&&engine.scene==SceneId::Reef);
  assert(cmd("/api/game","flood")==Result::Invalid);
  assert(cmd("/api/settings","sleep","off")==Result::Invalid);
  assert(cmd("/api/settings","invalid","1")==Result::Invalid);
  assert(command(engine,Imu::Offline,"/api/game","start")==Result::Unavailable);
  assert(cmd("/api/scene","neptune")==Result::Invalid);
  assert(cmd("/api/scene","sand")==Result::Invalid);
  assert(cmd("/api/game","start","neptune")==Result::Ok&&!engine.inTank());
  assert(cmd("/api/feed","")==Result::Busy);
  assert(cmd("/api/game","start")==Result::Ok&&engine.game==GameId::Stars);
  auto &w=engine.reefScene.world;
  auto f=w.fish[0];double clock=w.time;
  engine.handle(Action::SurgeLeft);engine.handle(Action::Feed);engine.handle(Action::SpinRight);
  for(int i=0;i<1100;i++)engine.update(100,Attitude{});
  draw();
  assert(w.time==clock&&f.x==w.fish[0].x&&f.y==w.fish[0].y&&!w.count);
  assert(engine.rest==0&&engine.stars.score==0&&engine.reefScene.water.storm>=7);
  assert(cmd("/api/game","stop")==Result::Ok&&engine.scene==SceneId::Reef&&engine.inTank());
  cmd("/api/game","start");cmd("/api/scene","reef");
  assert(engine.inTank());
  auto &water=engine.reefScene.water;
  Attitude pose{.24f,0,.97f,{.5f,1,.7f},2200,true};
  engine.update(250,pose);assert(water.sway>.4f&&water.level(200)<water.level(40));
  assert(water.move(20,3,.045f,21,false).y<14&&water.move(20,3,.045f,21).y>58);
  cmd("/api/settings","wave","0");engine.update(200,pose);
  assert(!water.enabled&&water.slope==0&&water.sway==0);
  engine.handle(Action::Feed);assert(w.count==8);
  engine.handle(Action::SurgeRight);engine.update(250,pose);
  assert(water.shelter>.1f&&water.storm<1&&!w.count);
  for(int j=0;j<70;j++){engine.update(100,pose);draw();}
  assert(w.eaten[0]==0&&w.eaten[1]==0);
  cmd("/api/settings","tsunami","0");cmd("/api/settings","wave","1");
  engine.handle(Action::SurgeRight);engine.update(100,pose);
  assert(water.storm>=7&&water.sway>.4f);
  cmd("/api/settings","sleep","0");
  for(int i=0;i<1200;i++)engine.update(100,Attitude{});
  assert(!engine.rest);
  cmd("/api/settings","sleep","1");
  char json[384];
  draw();auto bright=picture.sum();
  for(int i=0;i<898;i++){
    engine.update(100,Attitude{});
    int size=stateJson(json,sizeof json,engine,Imu::Ready,{},104);
    assert(size>0&&size<int(sizeof json));
  }
  assert(engine.rest==0);
  for(int i=0;i<70;i++)engine.update(100,Attitude{});
  draw();assert(engine.rest==1&&picture.sum()<bright/2);
  pose.activeAt+=1000;engine.update(100,pose);assert(engine.rest<1);
  for(int i=0;i<10;i++)engine.update(100,pose);
  assert(engine.rest==0);
  assert(cmd("/api/feed","")==Result::Ok&&w.count==8);
  std::puts("Control OK: bad requests, offline, return, isolation, switches, 90s idle, wake, feed");
}
void catalog(){
  const char *ids[]={"reef","symbol","pixel"};
  Attitude tilt{.36f,0,.93f,{.6f,1,.72f},2000,true};
  for(const char *id:ids){
    engine.init(700);
    auto cmd=[](const char *path,const char *arg="",const char *v=""){
      return command(engine,Imu::Ready,path,arg,v);
    };
    assert(cmd("/api/scene",id)==Result::Ok&&equal(sceneName(engine.scene),id));
    auto &w=engine.reefScene.water;
    engine.update(120,tilt);draw();assert(w.slope>.22f&&w.sway>.3f);
    engine.configure(Wave,false);engine.update(100,tilt);assert(w.slope==0&&w.sway==0);
    engine.configure(Tsunami,false);engine.handle(Action::SurgeLeft);assert(w.storm>=7);
    engine.configure(Sleep,false);for(int k=0;k<950;k++)engine.update(100,{});
    assert(!engine.rest);engine.configure(Sleep,true);
    engine.configure(Wave,true);engine.configure(Tsunami,true);
    engine.handle(Action::Feed);assert(engine.foodCount()==8);
    assert(cmd("/api/feed")==Result::Ok&&engine.foodCount()==16);
    assert(cmd("/api/feed")==Result::Ok&&engine.foodCount()==24);
    assert(cmd("/api/feed")==Result::Busy&&engine.foodCount()==24);
    engine.update(220,{});draw();
    int meals=engine.meals(),food=engine.foodCount();
    float st=engine.school.time,pt=engine.lagoon.t;
    double wt=engine.reefScene.world.time;
    for(const char *game:{"neptune","stars","sand"}){
      assert(cmd("/api/game","start",game)==Result::Ok);
      assert(equal(gameName(engine.game),game)&&equal(sceneName(engine.scene),id));
      assert(!engine.canFeed()&&cmd("/api/feed")==Result::Busy);
      engine.handle(Action::Feed);engine.handle(Action::SurgeLeft);engine.handle(Action::SpinRight);
      for(int i=0;i<12;++i)engine.update(50,tilt);
      draw();
      assert(w.storm>=7&&w.spin>=6&&!engine.rest&&engine.meals()==meals&&engine.foodCount()==food);
      assert(engine.school.time==st&&engine.reefScene.world.time==wt);
      assert(engine.lagoon.t==pt);
      assert(cmd("/api/game","restart")==Result::Ok&&equal(gameName(engine.game),game));
      assert(cmd("/api/game","stop")==Result::Ok&&engine.inTank()&&equal(sceneName(engine.scene),id));
    }
    for(auto a:{Action::SurgeRight,Action::SurgeLeft}){
      engine.handle(a);
      assert(cmd("/api/feed")==Result::Busy&&engine.foodCount()==0&&w.storm==0);
      for(int i=0;i<148;++i){
        engine.update(50,tilt);draw();
        if(i==42)assert(w.shelter>.99f&&picture.sum()>5000);
      }
      assert(w.storm>=7&&!w.shelter&&engine.meals()==meals);
    }
    engine.handle(Action::SpinRight);
    for(int i=0;i<125;i++){
      engine.update(50,{});draw();
      if(i==49)assert(w.strength>.95f);
    }
    assert(w.spin>=6);
    engine.handle(Action::SurgeLeft);engine.update(250,{});
    engine.configure(Tsunami,false);draw();
    assert(!w.shelter&&w.storm>=7);
    engine.configure(Tsunami,true);
    for(int i=0;i<899;i++)engine.update(100,{});
    assert(engine.rest==0);
    for(int i=0;i<63;i++)engine.update(100,{});
    draw();assert(engine.rest==1&&picture.sum()>100);
    assert(cmd("/api/wake")==Result::Ok);
    for(int i=0;i<10;i++)engine.update(100,{});
    assert(engine.rest==0);
    assert(cmd("/api/game","start","x")==Result::Invalid);
    assert(command(engine,Imu::Offline,"/api/game","start","sand")==Result::Ok);
    assert(command(engine,Imu::Offline,"/api/game","start","neptune")==Result::Ok);
    assert(command(engine,Imu::Offline,"/api/game","start","stars")==Result::Unavailable);
    assert(engine.game==GameId::Neptune);engine.stopGame();
    std::printf("%s: 3 overlays, 2 storms, spin, sleep, wake, feed, settings OK\n",id);
  }
  {
    constexpr auto id=SceneId::Symbol;
    int eaten=0,miss=0,worst=8;
    for(int i=0;i<150;i++){
      engine.init(i+1);engine.select(id);
      auto &school=engine.school;
      for(int n=0;n<i;n++)engine.update(40,{});
      engine.handle(Action::Feed);
      for(int k=0;k<280;k++){
        Attitude a{};
        if(i%3==1)a=tilt;
        if(i%3==2){a=tilt;a.x=-.4f;a.flow.displacement=-.63f;}
        engine.update(50,a);
        if(k%38==0)draw();
        assert(engine.reefScene.world.count==0&&engine.reefScene.world.eaten[0]==0);
      }
      assert(!school.count&&school.meals+school.missed==8);
      worst=std::min(worst,school.meals);eaten+=school.meals;miss+=school.missed;
    }
    std::printf("%s feeding: %d/1200, missed %d, worst %d\n",sceneName(id),eaten,miss,worst);
    assert(eaten>=1188&&worst>=6);
  }
}
void pixelLagoon(){
  auto &l=engine.lagoon;
  auto &w=engine.reefScene.water;
  static_assert(sizeof(PixelLagoon)<3200,"Lagoon state grew too large");
  static_assert(sizeof(pixelArt::fish)/sizeof(pixelArt::Stamp)==3*pixelArt::perFish);
  for(const auto &sprite:pixelArt::fish){
    assert(sprite.offset+sprite.width*sprite.height<=sizeof(pixelArt::dots));
    assert(sprite.width>20&&sprite.height>28);
  }
  for(auto ink:pixelArt::dots)assert(ink<sizeof(pixelArt::palette)/sizeof(uint16_t));
  int ate=0,missed=0,bites[3]{};
  for(int m=0;m<5;m++)for(int seed=1;seed<=200;seed++){
    engine.init(seed);engine.select(SceneId::Pixel);
    Attitude a{0,0,1,{},100,true};
    if(m==1)a={.43f,0,.91f,{},11,true};
    if(m==2)a={-.47f,0,.87f,{},11,true};
    if(m==4)a={.36f,0,.93f,{.6f,1,.72f},11,true};
    for(int n=0;n<seed;n++)engine.update(40,a);
    engine.handle(Action::Feed);
    assert(l.count==8);
    for(const auto &b:l.bits)if(b.alive)assert(!b.wet&&b.y<0);
    for(int n=0;n<360;n++){
      if(m==3){
        a.x=.5f*fastSin(n*.10f);a.z=std::sqrt(1-a.x*a.x);
        a.flow.displacement=.6f*fastCos(n*.25f);
      }
      engine.update(40,a);
      assert(l.count+l.meals+l.missed==8);
      if(seed%50==0&&n%9==0)draw();
      if(n<10)assert(l.meals==0);
      for(int i=0;i<3;i++){
        auto p=l.position(i,w);
        assert(p.x>=l.radius(i)&&p.x<=240-l.radius(i));
        assert(p.y>l.surface(p.x,w)+15&&p.y<=l.high(i));
        if(n>240)for(int j=0;j<i;j++)assert(length(p-l.position(j,w))>=25);
      }
    }
    assert(!l.count&&l.meals>=6);
    ate+=l.meals;missed+=l.missed;
    for(int i=0;i<3;i++)bites[i]+=l.fish[i].bites;
  }
  assert(ate>=7920&&ate+missed==8000);
  for(int n:bites)assert(n>=800);
  engine.init(411);engine.select(SceneId::Pixel);
  int last[3]={-100,-100,-100},facing[3]={1,-1,1};
  float lo[3]={240,240,240},hi[3]{};
  for(int n=0;n<1500;++n){
    engine.update(40,{});
    for(int i=0;i<3;i++){
      auto &a=l.fish[i];
      if(a.dir!=facing[i]){
        assert(n-last[i]>=20);last[i]=n;facing[i]=a.dir;
      }
      lo[i]=std::min(lo[i],a.p.x);hi[i]=std::max(hi[i],a.p.x);
    }
  }
  for(int i=0;i<3;i++)assert(hi[i]-lo[i]>100);
  engine.handle(Action::SurgeLeft);
  for(int n=0;n<177;n++){
    engine.update(40,{});draw();
    for(int i=0;i<3;i++){
      auto p=l.position(i,w);
      if(n==50){
        assert(p.y>190);
        for(int j=0;j<i;j++)assert(std::fabs(p.x-l.position(j,w).x)>68);
      }
      if(n==176)assert(p.y<=l.high(i));
    }
  }
  draw();auto light=picture.sum();
  for(int n=0;n<975;n++)engine.update(100,{});
  draw();assert(engine.rest==1&&picture.sum()<light/2);
  assert(command(engine,Imu::Ready,"/api/wake","","")==Result::Ok);
  for(int n=0;n<20;n++)engine.update(50,{});
  draw();assert(!engine.rest&&picture.sum()>light*.8f);
  std::printf("Pixel OK: %d / 8000 eaten (%d %d %d), patrol, clear water, 3 hideouts, night and wake\n",
    ate,bites[0],bites[1],bites[2]);
}
void swimTilt(){
  auto &w=engine.reefScene.water;
  auto &l=engine.lagoon;
  auto parallel=[](Point a,Point b,float grade){
    assert(std::fabs((b.y-a.y)-(b.x-a.x)*grade)<.001f);
  };
  for(float x:{-.48f,-.145f,0.f,.145f,.48f}){
    for(auto id:{SceneId::Reef,SceneId::Symbol,SceneId::Pixel}){
      engine.init(412);engine.select(id);
      for(int i=0;i<32;i++)engine.update(40,Attitude{x,0,std::sqrt(1-x*x),{},100,true});
      draw();
      const float grade=(w.level(160)-w.level(80))/80;
      assert(x==0?grade==0:x*grade<0);
      assert(std::fabs(w.swim.grade-grade)<.00001f);
      if(id==SceneId::Reef){
        assert(engine.reefScene.world.swim.grade==w.swim.grade);
        parallel(w.swimmer(80,120,.045f,21),w.swimmer(160,120,.045f,21),grade);
        parallel({},w.swim.turn({-18,0}),grade);
      }else if(id==SceneId::Pixel){
        const float g=(l.still(160,w)-l.still(80,w))/80;
        assert(std::fabs(g-grade*reef::Water::lagoonScale)<.00001f);
        for(int i=0;i<3;i++){
          auto &a=l.fish[i];a.p={80,120};a.pitch=0;a.turn=l.duration;
          Point p=l.position(i,w);a.p.x=160;
          parallel(p,l.position(i,w),g);
          for(int d:{-1,1}){
            a.dir=d;Point tip=l.mouth(i,w)-l.position(i,w);
            assert(std::fabs(tip.y*w.lagoon.co-tip.x*w.lagoon.si-2)<.001f);
            assert(std::fabs(tip.x*w.lagoon.co+tip.y*w.lagoon.si-d*l.reach(i))<.001f);
          }
        }
        PixelRotation r;r.set(w.lagoon);
        // Integer rotation must keep one distinct destination per source pixel.
        bool occupied[112][112]{};
        for(int y=-31;y<=31;y++)for(int x=-41;x<=41;x++){
          int u=x,v=y;r.apply(u,v);
          assert(std::abs(u)<56&&std::abs(v)<56&&!occupied[u+56][v+56]);
          occupied[u+56][v+56]=true;
        }
        for(int sign:{-1,1}){
          w.heading=sign;
          for(int step=0;step<=135;step++){
            w.storm=step*.05f;w.update(0);
            PixelView view{frame,l,w,0,0,int(w.shelter*32)};
            view.water();picture.check();
            float age=l.surfTime(w.storm);
            if(age>0&&age<=5.99f){
              assert(l.flood(w)==1);
              // Neither a glint nor an old wave edge may remain at peak flood.
              for(int u=0;u<240;u++){
                assert(view.line[u]<=-22);
                for(int v=0;v<=36;v++)assert(frame.getPixel(u,v)==frame.getPixel(0,0));
              }
            }else if(step==0||step==135){
              for(int u=0;u<240;u++)assert(view.line[u]>=7);
            }
          }
        }
      }else{
        auto &s=engine.school;
        for(int i=0;i<s.size();i++){
          auto &f=s.fish[i];f.p={80,120};f.v={};
          Point p=s.position(i,w);f.p.x=160;
          parallel(p,s.position(i,w),grade);
          for(int d:{-1,1}){f.dir=d;parallel(s.position(i,w),s.mouth(i,w),grade);}
        }
      }
      w.setTilt(false,x,.8f);
      assert(!w.swim.grade&&!w.lagoon.grade);
    }
  }
  std::puts("Tilt OK: 3 tanks, 5 inclinations, both headings, intact pixel grid, 2 breakers and sky return");
}
void tiltedFeeding(){
  for(auto id:{SceneId::Reef,SceneId::Symbol,SceneId::Pixel}){
    int total=0,worst=8;
    for(int mode=0;mode<4;mode++)for(int seed=0;seed<160;seed++){
      engine.init(seed+101);engine.select(id);
      auto advance=[&](int n){
        float x=mode==0?.48f:mode==1?-.48f:mode==2?.4f*fastSin(n*.041f):.26f*fastSin(n*.093f);
        Attitude a{x,0,std::sqrt(1-x*x),{},100,true};
        if(mode==3)a.flow.displacement=.55f*fastSin(n*.091f);
        engine.update(40,a);
      };
      for(int n=-seed;n<=0;n++)advance(n);
      engine.handle(Action::Feed);
      assert(engine.foodCount()==8);
      for(int n=0;n<360;n++)advance(n);
      assert(!engine.foodCount());
      total+=engine.meals();
      worst=std::min(worst,engine.meals());
    }
    std::printf("%s tilted feeding: %d / 5120, worst %d\n",sceneName(id),total,worst);
    assert(total>=5100&&worst>=6);
  }
}
void symbolShelters(){
  engine.init(21);engine.select(SceneId::Symbol);
  auto &w=engine.reefScene.water;
  auto &s=engine.school;
  int perm[]={0,1,2,3};
  do{
    for(int i=0;i<4;i++)s.fish[i].p.x=44+perm[i]*50;
    s.shelter();w.storm=2;w.update(0);
    assert(s.fish[1].inner);
    for(int i=0;i<4;i++){
      Point p=s.position(i,w);
      assert(p.x>s.half(i)&&p.x<240-s.half(i));
      for(int j=0;j<i;j++)assert(length(p-s.position(j,w))>=26);
    }
  }while(std::next_permutation(perm,perm+4));
  std::puts("Symbol tank OK: all 24 refuge orders");
}
void feeding(){
  int food=0;
  for(int i=0;i<100;i++){
    engine.init(i+1);
    auto &world=engine.reefScene.world;
    world.advance(i*.1f);
    world.feed(80+i%81);
    for(int j=0;j<130;j++)engine.update(100,{});
    assert(!world.count&&!world.hunt[0].active&&!world.hunt[1].active);
    food+=world.eaten[0]+world.eaten[1];
  }
  assert(food==800);
  std::printf("Reef OK: 100 rounds, %d pellets eaten\n",food);
}
// Sample the RGB565 image of the water alone. Bubbles and fish must not
// satisfy the coverage checks for the breaker, spray, or return wave.
struct Spray {
  int sheet=0,white=0,top=0,impact=0;
  float x=0,y=0;
};
Spray measure(float age,int direction){
  frame.fillScreen(0);
  reef::surf::storm(frame,age,direction,smooth(age/.87f)*smooth((6.7f-age)/2.25f));
  picture.check();
  Spray p;
  for(int y=0;y<240;y++)for(int x=0;x<240;x++){
    unsigned pixel=frame.getPixel(x,y);
    int b=pixel&31,g=(pixel>>5)&63;
    p.sheet+=b>=5&&g>=2;
    if(g<28||b<16)continue;
    p.x+=direction>0?x:239-x;
    p.y+=y;
    p.white++;
    if(y<72)p.top++;
    if(y>123&&y<190)p.impact++;
  }
  if(p.white){p.x/=p.white;p.y/=p.white;}
  return p;
}
void rollers(){
  for(int sign:{1,-1}){
    auto lift=measure(.87f,sign),peak=measure(1.73f,sign),strike=measure(2.68f,sign);
    auto back=measure(3.72f,sign),last=measure(4.87f,sign);
    std::printf("Breaker %+d: lit area %d, crest %d, splash %d, center %.1f -> %.1f -> %.1f, return %.1f -> %.1f\n",
                sign,peak.sheet,peak.top,strike.impact,lift.x,peak.x,strike.x,back.x,last.x);
    assert(peak.sheet>5500&&peak.top>430&&strike.impact>355);
    assert(peak.x>lift.x+34&&strike.x>peak.x+18&&strike.y>peak.y+48);
    assert(back.x>last.x+45&&last.white>200);
    assert(measure(6.71f,sign).sheet==0);
    engine.init(242);
    engine.handle(sign>0?Action::SurgeRight:Action::SurgeLeft);
    auto &water=engine.reefScene.water;
    for(int i=0;i<185;++i){
      engine.update(40,Attitude{});
      draw();
      if(i==42)assert(water.shelter>.99f&&water.breaker*sign>0);
      if(i==100)assert(water.breaker*sign<0);
    }
    assert(water.shelter==0&&water.storm>7&&water.breaker==0);
  }
}

void retreats(){
  auto &scene=engine.reefScene;
  auto &water=scene.water;
  auto &world=scene.world;
  int sides=0,passes=0;
  for(int sign:{1,-1})for(int round=0;round<14;round++){
    engine.init(493u+round);
    // Start at different points of the actual patrol, with the jelly on
    // either side. A mirrored wave must not swap refuges during the dive.
    for(int i=0;i<round*38;i++)engine.update(200,Attitude{});
    if(round==13){engine.rest=1;water.sleep=1;}
    Point ray=water.rayPosition(world.ray),bell=water.jellyPosition(world.jelly);
    engine.handle(sign<0?Action::SurgeLeft:Action::SurgeRight);
    int side=water.jellySide;
    sides|=side<0?1:2;
    for(int f=1;f<=171;f++){
      engine.update(40,Attitude{});
      Point a=water.rayPosition(world.ray),b=water.jellyPosition(world.jelly);
      assert(water.jellySide==side);
      assert(a.x>=51&&a.x<=189&&a.y>=30&&a.y<215);
      assert(b.x>=24&&b.x<=216&&b.y>=24&&b.y<200);
      assert(length(a-ray)<14&&length(b-bell)<13);
      ray=a;bell=b;
      if(f==9)assert(water.rayRetreat.cover>water.jellyRetreat.cover);
      if(f>=31&&f<=122){
        assert(water.rayRetreat.glow<.13f&&water.jellyRetreat.glow<.13f);
        assert(a.y>207&&b.y>191&&length(a-b)>52);
        assert((b.x-120)*side>45&&(a.x-120)*side<-5);
      }
      if(f==143)assert(water.rayRetreat.cover+.20f<water.jellyRetreat.cover);
      if(f==20||f==48||f==107||f==147||f==170){
        const Point rawRay{world.ray.x,world.ray.y},rawBell{world.jelly.x,world.jelly.y};
        auto old=world.rng.state;
        draw();
        assert(world.ray.x==rawRay.x&&world.ray.y==rawRay.y);
        assert(world.jelly.x==rawBell.x&&world.jelly.y==rawBell.y&&world.rng.state==old);
      }
    }
    assert(water.rayRetreat.glow==1&&water.jellyRetreat.glow==1);
    assert(length(ray-Point{world.ray.x,world.ray.y})<.001f);
    assert(length(bell-Point{world.jelly.x,world.jelly.y})<.001f);
    ++passes;
  }
  assert(sides==3);
  engine.init(644);
  engine.handle(Action::SurgeRight);
  for(int i=0;i<50;i++)engine.update(40,Attitude{});
  assert(water.jellyRetreat.cover==1&&water.rayRetreat.cover==1);
  engine.configure(Tsunami,false);engine.update(40,Attitude{});draw();
  assert(water.jellyRetreat.cover==0&&water.rayRetreat.cover==0);
  std::printf("Shelter OK: %d storms, both sides, sleep, cover, staggered return, cancel\n",passes);
}

void naturalSand(){
  constexpr int n=Hourglass::count;
  static_assert(n>=1000&&sizeof(Hourglass::Grain)<=24,"Grain count or memory regression");
  static Point start[n];
  static float left[n],right[n],speed[n];
  static bool west[n],east[n];
  auto &h=engine.sand;
  int total=0,sway=0,curves=0;
  float slow=0,fast=0;
  for(unsigned seed=1;seed<=10;seed++){
    h.reset(seed*49333u);
    for(int i=0;i<n;i++){
      auto p=h.grains[i].pos;
      left[i]=right[i]=p.x;start[i]=p;
      west[i]=east[i]=false;
    }
    for(int k=0;k<120;k++){
      h.update(1.f/30,{0,0});
      int samples=0;
      for(int i=0;i<n;i++){
        const auto &g=h.grains[i];
        // Exclude wall and floor impacts so those don't count as curves.
        if(start[i].x<40||start[i].x>199||start[i].y>83)continue;
        if(k==59)speed[samples++]=(g.pos.y-start[i].y)*.5f;
        left[i]=std::min(left[i],g.pos.x);
        right[i]=std::max(right[i],g.pos.x);
        west[i]|=g.vel.x<-2.5f;east[i]|=g.vel.x>2.5f;
        if(k==119){
          ++total;
          sway+=right[i]-left[i]>=7;
          curves+=west[i]&&east[i];
        }
      }
      if(k==59){
        assert(samples>200);
        std::sort(speed,speed+samples);
        float p10=speed[samples/10],p90=speed[samples*9/10];
        slow+=p10;fast+=p90;
        assert(p10>1&&p10<11&&p90>16&&p90>2.1f*p10);
      }
    }
    for(int k=0;k<400;k++){
      float rot=k*.027f;
      Point axis{.37f*fastSin(rot),.37f*fastCos(rot)};
      for(int i=0;i<n;i++)start[i]=h.grains[i].pos;
      h.update(1.f/30,axis);
      for(int i=0;i<n;i++){
        const auto &g=h.grains[i];
        assert(g.pos.x>=2&&g.pos.y>=2&&g.pos.x<=237&&g.pos.y<=237);
        assert(length(g.pos-start[i])<4.f);
      }
    }
  }
  std::printf("Star drift OK: %d samples, %.1f%% span 7px, %.1f%% turn both ways, P10/P90 mean %.2f / %.2f px/s\n",
              total,100.f*sway/total,100.f*curves/total,slow*.1f,fast*.1f);
  assert(sway*10>total*6&&curves*10>total*5);
}

void sand(){
  engine.init(121);engine.startGame(GameId::Sand);
  auto average=[](){
    Point p{};
    for(const auto &g:engine.sand.grains){
      assert(g.pos.x>=2&&g.pos.y>=2&&g.pos.x<=237&&g.pos.y<=237);
      assert(std::isfinite(g.vel.x)&&std::isfinite(g.vel.y));
      p=p+g.pos;
    }
    return p*(1.f/Hourglass::count);
  };
  auto move=[](float x,float y,int ticks){
    for(int i=0;i<ticks;i++)engine.update(100,Attitude{x,y,.97f,{},0,true});
    draw();
  };
  Point p=average();assert(length(p-Point{120,120})<2);
  for(int i=0;i<Hourglass::count;++i){
    Point q=engine.sand.grains[i].pos;
    assert(int((q.x-2)*Hourglass::side/236)==i%Hourglass::side);
    assert(int((q.y-2)*Hourglass::side/236)==i/Hourglass::side);
  }
  move(0,0,20);assert(average().y>132&&average().y<160);
  move(0,0,300);auto down=average();assert(down.y>197&&down.y<231);
  move(.27f,0,250);auto right=average();assert(right.x>196);
  move(0,-.29f,250);auto up=average();assert(up.y<45);
  move(-.30f,0,250);auto left=average();assert(left.x<45);
  move(0,0,350);assert(average().y>197);
  std::printf("Sand OK: %d grains, mean after down/right/up/left %.1f %.1f %.1f %.1f\n",
    Hourglass::count,down.y,right.x,up.y,left.x);
}
void orbit(){
  engine.init(90);engine.startGame(GameId::Neptune);
  for(int i=0;i<720;++i){
    engine.update(100,Attitude{.49f*fastSin(i*.055f),.41f*fastCos(i*.045f),.77f,{},0,true});draw();
    Point center=engine.planet.center();
    for(int y=0;y<240;y++)for(int x=0;x<240;x++){
      float a=x-center.x,b=y-center.y;
      if(a*a+b*b<82*82)assert(frame.getPixel(x,y)!=0);
    }
  }
  std::puts("Neptune OK: 720 tilted frames, 72s, no holes, no framebuffer overrun");
}
}
int main(){
  std::printf("Engine %zu bytes, framebuffer %zu bytes\n",sizeof engine,sizeof picture.data);
  sensors();control();catalog();pixelLagoon();swimTilt();tiltedFeeding();symbolShelters();feeding();
  rollers();retreats();sand();naturalSand();orbit();
}
