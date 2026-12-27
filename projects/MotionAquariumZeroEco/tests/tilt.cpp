#include "../TiltControl.h"
#include "../ManualEffects.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>

namespace {
using namespace motion;
using Event=eco::SideTilt::Event;
AquariumEngine engine;
constexpr auto tanks={SceneId::Reef,SceneId::Symbol,SceneId::Pixel};
constexpr auto games={GameId::Stars,GameId::Sand,GameId::Neptune};

// With this installed module the original mapping was reversed on both axes.
// x=right edge down, y=near edge down. Frame coordinates grow right and down.
Attitude mounted(float x,float y){
  Motion detector,original;
  const float z=std::sqrt(1-x*x-y*y);
  for(unsigned i=1;i<=240;i++){
    const unsigned t=i*5;
    detector.sample(x,-y,z,0,0,0,t,eco::baseMount);
    original.sample(x,-y,z,0,0,0,t);
  }
  const auto &p=detector.pose;
  assert(p.ready&&original.pose.ready);
  assert(std::fabs(p.x-x)<.001f&&std::fabs(p.y-y)<.001f);
  assert(std::fabs(original.pose.x+x)<.001f&&std::fabs(original.pose.y+y)<.001f);
  assert(std::fabs(p.z-z)<.001f);
  char message[384];
  assert(eco::consoleState(message,sizeof message,engine,Imu::Ready,p,100,{}));
  char expected[50];
  std::snprintf(expected,sizeof expected,"\"tiltX\":%d,\"tiltY\":%d",
    int(std::lround(std::asin(x)*180/kPi)),int(std::lround(std::asin(y)*180/kPi)));
  assert(std::strstr(message,expected));
  return p;
}

void fourDirections(){
  for(Point d: {Point{1,0},Point{-1,0},Point{0,-1},Point{0,1}}){
    Attitude pose=mounted(d.x*.35f,d.y*.35f);
    for(auto tank:tanks){
      engine.init(810);engine.select(tank);
      for(int n=0;n<20;++n)engine.update(30,pose);
      auto &w=engine.reefScene.water;
      // The surface is higher (smaller Y) on the lowered side. A purely
      // fore-aft lean must leave the left and right edges level.
      float delta=tank==SceneId::Pixel?
        engine.lagoon.still(220,w)-engine.lagoon.still(20,w):w.level(220)-w.level(20);
      if(d.x){
        assert(delta*d.x<-35.f);
        assert(w.swim.grade*d.x<0&&w.lagoon.grade*d.x<0);
      }else assert(std::fabs(delta)<.01f);
    }
    for(auto game:games){
      engine.init(810);engine.startGame(game);
      for(int n=0;n<24;++n)engine.update(25,pose);
      if(game==GameId::Stars){
        const auto &c=engine.stars.clown;
        assert((c.x-120)*d.x+(c.y-106)*d.y>40);
        assert(std::fabs((c.x-120)*d.y-(c.y-106)*d.x)<.01f);
      }else if(game==GameId::Neptune){
        const Point c=engine.planet.center();
        assert((c.x-119.5f)*d.x+(c.y-119.5f)*d.y>6);
      }else{
        const auto g=engine.sand.gravity;
        assert(g.x*d.x+g.y*d.y>.90f);
        float drift=0;
        for(const auto &p:engine.sand.grains)drift+=p.vel.x*d.x+p.vel.y*d.y;
        assert(drift>Hourglass::count);
      }
    }
  }
  std::puts("PASS 4 directions from mounted raw IMU to console angles, 3 waterlines and swim axes, clown, sand velocity and Neptune");
}

void dynamicAxes(){
  Motion ref,rot;
  bool feed=false,spin=false,surge=false;
  for(int i=1;i<=2700;++i){
    float x=0,y=0,z=1,gx=0,gy=0,gz=0;
    if(i>=360&&i<363)z=1.34f;
    if(i>=650&&i<815){
      x=.52f*std::sin((i-650)*.09424778f);
      y=.04f*std::cos((i-650)*.1f);
      gx=14*std::cos(i*.09f);gy=40*std::sin(i*.07f);
    }
    if(i>=1060&&i<1280)gz=350;
    if(i==901||i==1495){ref.newView();rot.newView();}
    auto a=ref.sample(x,y,z,gx,gy,gz,i*5);
    auto b=rot.sample(-x,-y,z,-gx,-gy,gz,i*5,eco::baseMount);
    assert(a==b);
    assert(ref.pose.x==rot.pose.x&&ref.pose.y==rot.pose.y&&ref.pose.z==rot.pose.z);
    assert(ref.pose.flow.displacement==rot.pose.flow.displacement);
    assert(ref.pose.flow.velocity==rot.pose.flow.velocity);
    assert(ref.pose.activeAt==rot.pose.activeAt);
    feed|=b==Action::Feed;spin|=b==Action::SpinLeft;
    surge|=b==Action::SurgeLeft||b==Action::SurgeRight;
  }
  assert(feed&&spin&&surge);
  std::puts("PASS 2700 paired samples: gyro fusion, liquid flow, tap, tsunami, spin and motion timing");
}

void hold(){
  for(int sign:{-1,1})for(auto start:{100u,0xfffffe00u}){
    eco::SideTilt h;
    const auto step=sign>0?Event::Next:Event::Previous;
    auto sample=[&](unsigned dt,float x,bool ready=true,float z=.8f){
      return h.sample(start+dt,ready,x*sign,z);
    };
    assert(sample(0,.6f)==Event::None&&sample(6000,.6f)==Event::None);
    assert(sample(6100,0)==Event::None&&sample(6200,.50f)==Event::None);
    assert(sample(8199,.47f)==Event::None);
    assert(sample(8200,.47f)==step);
    for(unsigned dt=8201;dt<=11200;dt++)assert(sample(dt,.52f)==Event::None);
    assert(sample(11201,.55f)==Event::Hotspot);
    assert(sample(24000,.55f)==Event::None&&sample(30000,-.60f)==Event::None);
    assert(sample(30100,0)==Event::None&&sample(30200,.6f)==Event::None);
    assert(sample(32150,.6f,false)==Event::None&&sample(32200,.6f)==Event::None&&sample(40000,.6f)==Event::None);
    assert(sample(40100,0)==Event::None&&sample(40200,.6f)==Event::None);
    assert(sample(42000,-.6f)==Event::None&&sample(42200,-.6f)==Event::None);
    assert(sample(44000,-.6f)==(sign>0?Event::Previous:Event::Next));
    // A small dip below the hold threshold must not trigger another tank.
    assert(sample(44100,-.44f)==Event::None&&sample(44200,-.60f)==Event::None);
    assert(sample(46500,-.60f)==Event::None);
    assert(sample(47000,0)==Event::None&&sample(47100,.6f)==Event::None);
    assert(sample(49000,.6f,true,-.6f)==Event::None&&sample(50500,.6f)==Event::None);
    assert(sample(51000,0)==Event::None&&sample(51100,.6f)==Event::None);
    assert(sample(52000,std::numeric_limits<float>::quiet_NaN())==Event::None);
    assert(sample(54000,.6f)==Event::None&&sample(60000,.6f)==Event::None);
  }
  std::puts("PASS exact 1999/2000/5000/5001 ms, no repeats, flat re-arm, reversal, lost IMU, inversion and millis wrap");
}

void cycle(){
  for(auto tank:tanks){
    const auto id=int(tank);
    for(auto direction:{Event::Previous,Event::Next}){
      engine.init(200);engine.select(tank);engine.handle(Action::Feed);
      assert(engine.foodCount()==8);
      assert(eco::changeTank(engine,direction));
      assert(int(engine.scene)==(id+3+int(direction))%3&&engine.foodCount()==0);
      assert(eco::changeTank(engine,direction)&&eco::changeTank(engine,direction)&&engine.scene==tank);
      assert(!eco::changeTank(engine,Event::Hotspot)&&!eco::changeTank(engine,Event::None));
      for(auto game:games){
        engine.startGame(game);
        assert(!eco::changeTank(engine,direction)&&engine.game==game&&engine.scene==tank);
        engine.stopGame();assert(engine.scene==tank);
      }
    }
  }
  std::puts("PASS previous/next wrap, tank cleanup, 3 games x 3 tanks x 2 directions isolated");
}
}
int main(){engine.init(801);fourDirections();dynamicAxes();hold();cycle();}
