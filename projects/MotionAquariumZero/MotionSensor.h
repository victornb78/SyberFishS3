#pragma once
#include <Wire.h>
#include <atomic>
#include "Control.h"

// Raw IMU access matches the tested Zero wiring in ../ReefTapZero/wiring.
// Only the acquisition task owns the Wire bus and the gesture recognizer.
namespace sensor {
constexpr int sda=8,scl=9;
struct Snapshot {
  Attitude pose{};
  motion::Imu state=motion::Imu::Offline;
  uint32_t at=0;
};
class Inertial {
  struct Event {uint32_t view;Action action;};
  std::atomic<uint32_t> view{0};
  QueueHandle_t messages=nullptr,actions=nullptr;
  uint8_t address=0,chip=0;
  Motion::Mount mount=Motion::Mount::Standard;
  bool writeReg(uint8_t reg,uint8_t value){
    Wire.beginTransmission(address);Wire.write(reg);Wire.write(value);
    return Wire.endTransmission()==0;
  }
  bool readReg(uint8_t reg,uint8_t *buf,size_t n){
    Wire.beginTransmission(address);Wire.write(reg);
    if(Wire.endTransmission(false)!=0||Wire.requestFrom(address,n)!=n)return false;
    return Wire.readBytes(buf,n)==n;
  }
  bool probe(){
    for(address=0x68;address<=0x69;address++){
      Wire.beginTransmission(address);
      if(Wire.endTransmission()!=0||!readReg(0x75,&chip,1))continue;
      Serial.printf("IMU address=0x%02X WHO_AM_I=0x%02X\n",address,chip);
      if(chip!=0x68&&chip!=0x70)continue;
      if(!writeReg(0x6B,1))continue;
      delay(100);
      if(chip==0x70&&!writeReg(0x1D,2))continue;
      // ±2000 °/s, ~94 Hz DLPF, 200 samples/s, ±4g.
      if(writeReg(0x1B,0x18)&&writeReg(0x1A,2)&&writeReg(0x19,4)&&writeReg(0x1C,8))return true;
    }
    return false;
  }
  void run(){
    for(;;){
      Snapshot s{};
      xQueueOverwrite(messages,&s);
      if(!Wire.begin(sda,scl,100000)){Serial.println("I2C init failed");delay(3000);continue;}
      Wire.setTimeOut(22);
      if(!probe()){
        Wire.end();
        Serial.println("IMU offline SDA8 SCL9. Retrying in 3s.");
        delay(3000);continue;
      }
      Motion detector;
      uint32_t active=view.load();
      TickType_t next=xTaskGetTickCount();
      for(;;){
        uint32_t current=view.load();
        if(current!=active){detector.newView();active=current;}
        uint8_t buf[14];
        if(!readReg(0x3B,buf,sizeof buf)){Serial.println("IMU read failed");break;}
        auto value=[&](int i){return int16_t((buf[i]<<8)|buf[i+1]);};
        const uint32_t now=millis();
        Action a=detector.sample(value(0)/8192.f,value(2)/8192.f,value(4)/8192.f,
            value(8)/16.4f,value(10)/16.4f,value(12)/16.4f,now,mount);
        s.pose=detector.pose;s.at=now;
        s.state=s.pose.ready?motion::Imu::Ready:motion::Imu::Calibrating;
        xQueueOverwrite(messages,&s);
        if(a!=Action::None){Event event{active,a};xQueueSend(actions,&event,0);}
        vTaskDelayUntil(&next,pdMS_TO_TICKS(5));
      }
      Wire.end();delay(90);
    }
  }
 public:
  bool begin(Motion::Mount orientation=Motion::Mount::Standard){
    mount=orientation;
    messages=xQueueCreate(1,sizeof(Snapshot));
    actions=xQueueCreate(10,sizeof(Event));
    if(!messages||!actions)return false;
    return xTaskCreatePinnedToCore([](void *arg){static_cast<Inertial*>(arg)->run();},
              "imu",4608,this,2,nullptr,0)==pdPASS;
  }
  Snapshot latest(){
    Snapshot s{};
    if(messages&&xQueuePeek(messages,&s,0)==pdTRUE&&millis()-s.at<=200)return s;
    return {};
  }
  void newView(){++view;}
  void deliver(motion::AquariumEngine &engine){
    Event event;
    while(actions&&xQueueReceive(actions,&event,0)==pdTRUE){
      if(event.view!=view.load())continue;
      Action action=event.action;
      if(Serial)Serial.printf("gesture=%d\n",int(action));
      engine.handle(action);
    }
  }
};
}
