#pragma once
#include <cstdio>
#include "AquariumEngine.h"

namespace motion {
enum class Imu:uint8_t {Offline,Calibrating,Ready};
enum class Result:uint8_t {Ok,Invalid,Unavailable,Busy};
inline bool equal(const char* a,const char* b){return a&&b&&std::strcmp(a,b)==0;}
inline const char *sceneName(SceneId id){
  if(id==SceneId::Pixel)return "pixel";
  return id==SceneId::Symbol?"symbol":"reef";
}
inline const char *gameName(GameId id){
  return id==GameId::Stars?"stars":id==GameId::Sand?"sand":id==GameId::Neptune?"neptune":"off";
}
inline const char *imuName(Imu status){
  return status==Imu::Ready?"ready":status==Imu::Calibrating?"calibrating":"offline";
}
inline const char *errorCode(Result r){
  return r==Result::Unavailable?"imu_unavailable":r==Result::Busy?"busy":"invalid_argument";
}
// The HTTP handler and the offline simulator use the same mutations.
inline Result command(AquariumEngine &e,Imu imu,const char *path,const char *arg,const char *value=""){
  if(equal(path,"/api/scene")){
    if(equal(arg,"reef"))e.select(SceneId::Reef);
    else if(equal(arg,"symbol"))e.select(SceneId::Symbol);
    else if(equal(arg,"pixel"))e.select(SceneId::Pixel);
    else return Result::Invalid;
  }else if(equal(path,"/api/game")){
    if(equal(arg,"stop")){
      e.stopGame();
    }else if(equal(arg,"start")||equal(arg,"restart")){
      GameId id=equal(arg,"restart")&&e.game!=GameId::Off?e.game:GameId::Stars;
      if(equal(value,"sand"))id=GameId::Sand;
      else if(equal(value,"neptune"))id=GameId::Neptune;
      else if(equal(value,"stars"))id=GameId::Stars;
      else if(!equal(value,""))return Result::Invalid;
      if(id==GameId::Stars&&imu!=Imu::Ready)return Result::Unavailable;
      e.startGame(id);
    }else return Result::Invalid;
  }else if(equal(path,"/api/settings")){
    if(!equal(value,"0")&&!equal(value,"1"))return Result::Invalid;
    Option opt;
    if(equal(arg,"wave"))opt=Wave;
    else if(equal(arg,"tsunami"))opt=Tsunami;
    else if(equal(arg,"sleep"))opt=Sleep;
    else return Result::Invalid;
    e.configure(opt,equal(value,"1"));
  }else if(equal(path,"/api/feed")){
    if(!e.canFeed())return Result::Busy;
    e.handle(Action::Feed);
  }else if(equal(path,"/api/wake")){
    e.wake();
  }else return Result::Invalid;
  return Result::Ok;
}
inline const char *flag(bool b){return b?"true":"false";}
inline int stateJson(char *out,size_t capacity,const AquariumEngine &e,Imu imu,const Attitude &pose,int fps10){
  const bool stars=e.game==GameId::Stars;
  return std::snprintf(out,capacity,
    "{\"scene\":\"%s\",\"game\":\"%s\",\"score\":%d,\"won\":%s,"
    "\"wave\":%s,\"tsunami\":%s,\"sleep\":%s,\"resting\":%s,\"storm\":%s,"
    "\"spin\":%s,\"food\":%d,\"meals\":%d,\"canFeed\":%s,"
    "\"imu\":\"%s\",\"tiltX\":%d,\"tiltY\":%d,\"fps10\":%d}",
    sceneName(e.scene),gameName(e.game),stars?e.stars.score:0,flag(stars&&e.stars.score==5),
    flag(e.settings&Wave),flag(e.settings&Tsunami),flag(e.settings&Sleep),
    flag(e.inTank()&&e.rest>.01f),flag(e.inTank()&&e.reefScene.water.storm<6.7f),
    flag(e.inTank()&&e.reefScene.water.spin<6),e.inTank()?e.foodCount():0,e.meals(),flag(e.canFeed()),
    imuName(imu),int(std::lround(std::asin(clamp(pose.x,-1,1))*180/kPi)),
    int(std::lround(std::asin(clamp(pose.y,-1,1))*180/kPi)),fps10);
}
}
