#pragma once
#include "Light.h"

namespace motion {
// Curves adapted from the project's reef-tilt-stars/stars.js. The tail, fins,
// dorsal line, belly grooves and star fountain have separate phases.
class Whale {
  Frame &frame;
  Pen &pen;
  Point center;
  Point *vertices;
  int n=0;
  float power,co,si;
  Point map(Point p)const{return center+Point{p.x*co-p.y*si,p.x*si+p.y*co};}
  void move(Point p){n=1;vertices[0]=map(p);}
  void curve(Point b,Point c,Point d,int segments=12){
    Point controls[]={vertices[n-1],map(b),map(c),map(d)};
    for(int i=1;i<=segments;i++)vertices[n++]=reef::cubic(controls,float(i)/segments);
  }
  void quad(Point b,Point c){
    Point start=vertices[n-1],control=map(b),end=map(c);
    for(int i=1;i<=11;i++){
      float u=i/11.f,v=1-u;
      vertices[n++]=start*(v*v)+control*(2*u*v)+end*(u*u);
    }
  }
  void ink(float gain,bool fill=false){
    if(fill){
      Style shade{{20,53,106},power*.10f,.4f,.3f,true,power,true};
      shade.gradient={map({0,-30}),map({0,32}),3,{{0,{31,70,133}},{.53f,{7,26,70}},{1,{30,109,128}}}};
      pen.draw(vertices,n,shade);
    }
    Style edge{{164,237,255},power*gain,1.1f,1.0f};
    edge.gradient={map({-85,0}),map({90,-21}),3,{{0,{102,255,246}},{.48f,{132,189,255}},{1,{217,128,255}}}};
    pen.draw(vertices,n,edge);
  }
 public:
  Whale(Frame &f,Pen &p,reef::Scratch &scratch):frame(f),pen(p),vertices(scratch.points){}
  void render(float elapsed){
    power=smooth(elapsed/.86f);
    if(power<.005f)return;
    float t=std::fmod(elapsed,120*kPi);
    center={116+10*fastCos(.5f*t),101+8*fastSin(1.1f*t)};
    float a=.065f*fastSin(t*1.4f)-.095f;
    float zoom=.76f+.24f*smooth(elapsed/1.5f);
    co=zoom*fastCos(a);si=zoom*fastSin(a);
    float tail=11*fastSin(t*2.6f),fin=7*fastSin(t*2.3f-.9f);
    frame.halo(map({-12,0}),106,{35,104,255},.28f*power);
    move({11,8});quad({37,36},{45,27});quad({26,18},{25,6});quad({17,8},{11,8});ink(.68f,true);
    move({-85,2});
    curve({-86,-24},{-51,-37},{-12,-29},23);
    quad({9,-25},{17,-31});quad({19,-26},{15,-23});
    curve({41,-12},{56,-8+tail},{66,-22+tail});
    curve({54,-24+tail},{50,-30+tail},{48,-44+tail});
    quad({64,-41+tail},{71,-30+tail});quad({82,-42+tail},{96,-39+tail});
    quad({90,-23+tail},{74,-21+tail});
    curve({64,9+tail*.68f},{31,23},{-8,27},20);
    curve({-49,30},{-82,24},{-85,2},22);ink(.97f,true);
    move({-84,5});quad({-66,15},{-41,9});ink(.69f);
    move({-70,-12});quad({-50,-29},{-12,-25});ink(.48f);
    for(int i=0;i<6;i++){
      move({-79+i*7.f,8+2.9f*fastSin(i*.65f)});
      quad({-68+i*8.f,21+i*.68f},{-53+i*10.f,23+i*.7f});ink(.46f);
    }
    move({-22,10});curve({-19,24},{2,47+fin},{27,44+fin},17);
    quad({15,27+fin},{6,11});ink(.91f,true);
    move({-14,17});quad({1,34+fin},{19,41+fin});ink(.4f);
    frame.halo(map({-43,1}),8,{150,255,255},power*.74f);
    frame.star(map({-43,1}),2.3f,{253,255,255},power);
    for(int i=0;i<46;i++){
      float x=-60.f+i*37%107,y=float(i*23%21)-15+std::max(0.f,x)*.17f;
      if(i%8==0)frame.halo(map({x,y}),4,{213,192,122},.42f*power);
      frame.star(map({x,y}),i%8==0?2.65f:.85f,i%8==0?Color{255,244,184}:Color{145,252,255},
                 power*(.75f+.27f*fastSin(i+t*2)));
    }
    for(int i=0;i<20;i++){
      float u=std::fmod(t*.60f+i/20.f,1.f);
      Point p=map({-32+u*u*(i%2?1:-1)*(11+i),-29-75*u+46*u*u});
      frame.star(p,1.8f-u,{144,236,255},power*fastSin(u*kPi));
    }
  }
};
}
