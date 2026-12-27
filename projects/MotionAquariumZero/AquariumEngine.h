#pragma once
#include "Tap.h"
#include "StarGuide.h"
#include "Hourglass.h"
#include "Neptune.h"
#include "SymbolTank.h"
#include "PixelLagoon.h"

namespace motion {
enum class SceneId:uint8_t {Reef,Symbol,Pixel};
enum class GameId:uint8_t {Off,Stars,Sand,Neptune};
enum Option:uint8_t {Wave=1,Tsunami=2,Sleep=4};
constexpr uint8_t defaults=Wave|Tsunami|Sleep;
constexpr float sleepAfter=90;

struct AquariumEngine {
  reef::Scene reefScene;
  StarGuide stars;
  Hourglass sand;
  Neptune planet;
  SceneId scene=SceneId::Reef;
  reef::Random random;
  uint8_t settings=defaults;
  GameId game=GameId::Off;
  TankSchool school;
  PixelLagoon lagoon;
  float quiet=0,rest=0,gameTime=0;
  uint32_t lastMovement=0;
  void init(uint32_t seed,uint8_t flags=defaults){
    random.state=seed;settings=flags&defaults;
    scene=SceneId::Reef;game=GameId::Off;
    lastMovement=0;school.reset(seed^0x57b17u);
    reefScene.reset(seed);
    quiet=rest=gameTime=0;
  }
  uint32_t newSeed(){
    random.value();
    return random.state;
  }
  bool inTank()const{return game==GameId::Off;}
  int foodCount()const{
    if(scene==SceneId::Pixel)return lagoon.count;
    return scene==SceneId::Reef?reefScene.world.count:school.count;
  }
  bool canFeed()const{return inTank()&&reefScene.water.storm>=6.7f&&foodCount()<=16;}
  int meals()const{
    if(scene==SceneId::Pixel)return lagoon.meals;
    const auto &w=reefScene.world;
    return scene==SceneId::Reef?w.eaten[0]+w.eaten[1]:school.meals;
  }
  void wake(){quiet=0;}
  void clearEffects(){
    reefScene.water=reef::Water{};wake();rest=0;
  }
  void select(SceneId id){
    game=GameId::Off;clearEffects();
    if(scene==id)return;
    // A new tank never inherits another tank's food, pursuit or cooldowns.
    if(scene==SceneId::Reef){
      auto &r=reefScene.world;
      r.count=0;r.eaten[0]=r.eaten[1]=0;
      for(auto &p:r.sparks)p.life=0;
      for(auto &h:r.hunt){h.target=false;h.depart=0;h.rest=0;}
    }else if(scene==SceneId::Pixel)lagoon.clearFood();
    else school.clearFood();
    scene=id;
    if(id==SceneId::Pixel)lagoon.reset(newSeed());
    else if(id==SceneId::Symbol)school.reset(newSeed());
  }
  void startGame(GameId id=GameId::Stars){
    clearEffects();game=id;gameTime=0;
    if(game==GameId::Stars)stars.start(newSeed());
    if(game==GameId::Sand)sand.reset(newSeed());
    if(game==GameId::Neptune)planet={};
  }
  void stopGame(){game=GameId::Off;clearEffects();}
  void configure(Option opt,bool active){
    settings=active?(settings|opt):(settings&~opt);
    wake();
    auto &water=reefScene.water;
    if(!active&&opt==Wave)water.setTilt(false,0,1);
    if(!active&&opt==Tsunami){water.storm=8;water.update(0);}
  }
  void handle(Action a){
    if(a==Action::None||!inTank())return;
    auto &water=reefScene.water;
    wake();
    if(a==Action::Feed){
      auto &world=reefScene.world;
      if(!canFeed())return;
      if(scene==SceneId::Reef)world.feed(world.fx.range(80,160));
      else if(scene==SceneId::Pixel)lagoon.feed();
      else school.feed();
    }else if(a==Action::SpinLeft||a==Action::SpinRight){
      water.vortex(a==Action::SpinLeft?-1:1);
    }else if(a==Action::SurgeLeft||a==Action::SurgeRight){
      if((settings&Tsunami)&&water.storm>=7){
        int direction=a==Action::SurgeLeft?-1:1;
        if(scene!=SceneId::Reef){
          if(scene==SceneId::Pixel)lagoon.shelter();
          else school.shelter();
          water.surge(direction,85,150);
          return;
        }
        auto &world=reefScene.world;
        water.clownLeft=world.fish[0].x<world.fish[1].x;
        for(int i=0;i<world.count;i++){
          const auto &p=world.food[i];
          if(!p.gone&&p.y>0)world.splash(p.x,p.y,3,1.5f);
        }
        world.count=0;
        water.surge(direction,world.jelly.x,world.ray.x);
      }
    }else if(settings&Wave)water.shake(a==Action::ShakeLeft?-1:1);
  }
  void update(uint32_t ms,const Attitude &pose){
    float dt=std::min(250u,unsigned(ms))*.001f;
    Point axis=pose.ready?Point{pose.x,pose.y}:Point{};
    if(game==GameId::Stars){
      gameTime+=dt;
      stars.update(dt,axis);return;
    }
    if(game==GameId::Sand){sand.update(dt,axis);return;}
    if(game==GameId::Neptune){planet.update(dt,axis);return;}
    auto &w=reefScene.water;
    if(pose.ready&&pose.activeAt!=lastMovement){
      lastMovement=pose.activeAt;wake();
    }
    if((settings&Sleep)&&!foodCount()&&w.storm>=6.7f&&w.spin>=6)
      quiet=std::min(quiet+ms*.001f,sleepAfter+1);
    else quiet=0;
    rest=reef::approach(rest,quiet>=sleepAfter?1:0,dt*(quiet>=sleepAfter?.175f:1.7f));
    w.sleep=smooth(rest);
    w.setTilt((settings&Wave)!=0,axis.x,pose.ready?pose.z:1);
    if(w.enabled&&pose.ready)w.drive(pose.flow.displacement,pose.flow.velocity,pose.flow.energy);
    else w.drive(0,0,0);
    w.update(dt);
    if(scene==SceneId::Pixel){
      lagoon.update(dt*(1-.74f*w.sleep),w);
      return;
    }
    if(scene==SceneId::Symbol){
      school.update(dt*(1-.90f*w.sleep),w);
      return;
    }
    reefScene.world.surfaceLeft=w.enabled?w.level(0):0;
    reefScene.world.surfaceSlope=w.slope;
    reefScene.world.swim=w.swim;
    reefScene.world.advance(dt*(1-.90f*w.sleep));
  }
  void render(Frame &frame){
    if(game==GameId::Stars){
      // Advance bubbles and grass only. No hidden swimmer, food or collision updates.
      auto &world=reefScene.world;
      double t=world.time,g=world.grassClock;
      world.time+=gameTime;world.grassClock+=gameTime;
      stars.render(frame,reefScene);
      world.time=t;world.grassClock=g;
    }else if(game==GameId::Sand)sand.render(frame);
    else if(game==GameId::Neptune)planet.render(frame);
    else if(scene==SceneId::Pixel)lagoon.render(frame,reefScene.water);
    else if(scene==SceneId::Reef){
      reefScene.render(frame);
      if(rest>0){
        auto &j=reefScene.world.jelly;
        float f=reefScene.water.sleep;
        frame.dim(1-.80f*f);
        // Leave the jellyfish luminous, with a slow breathing glow.
        Point pos=reefScene.water.jellyPosition(j);
        float light=.71f+.26f*fastSin(float(j.bellClock)*4.8f);
        frame.halo(pos,30,{208,74,192},.25f*light*f);
        reefScene.nightLight(frame,light*f);
      }
    }else{
      auto &w=reefScene.water;
      SymbolTank::render(frame,reefScene,school);
      if(w.sleep>0){
        frame.dim(1-.80f*w.sleep);
        frame.halo(school.position(1,w),34,{69,224,255},(.12f+.06f*fastSin(w.phase))*w.sleep);
      }
    }
  }
};
}
