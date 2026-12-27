#pragma once
#include "TankSchool.h"

namespace motion {
// Five-column, seven-row ASCII, matching the four silhouettes in SymbolScene.h.
// Render glyphs directly in 240px coordinates. Never turn the complete display
// (or the type) into a resampled texture when the water moves.
struct SymbolTank {
  static void text(Frame &f,int x,int y,const char *s,uint16_t color,int scale,int light,
                   int cx,int cy,const reef::SwimAxis &axis){
    static constexpr char alphabet[]="><=-()o{}~:/\\";
    static constexpr uint8_t letters[][5]={
      {0,65,34,20,8},{0,8,20,34,65},{20,20,20,20,20},{8,8,8,8,8},
      {0,28,34,65,0},{0,65,34,28,0},{56,68,68,68,56},{0,8,54,65,0},
      {0,65,54,8,0},{2,1,2,4,2},{0,0,20,0,0},{32,16,8,4,2},{2,4,8,16,32}
    };
    static_assert(sizeof(alphabet)-1==sizeof(letters)/5);
    int col=0;
    for(;*s;s++){
      const char *key=std::strchr(alphabet,*s);
      if(!key)continue;
      const auto &glyph=letters[key-alphabet];
      for(int i=0;i<5*scale;i++)for(int j=0;j<7*scale;j++)if(glyph[i/scale]&(1u<<(j/scale))){
        int sx=x+(col+i)*10/9,sy=y+j*10/9;
        for(int dy=0;dy<((j+1)*10/9-j*10/9);dy++)
          for(int dx=0;dx<((col+i+1)*10/9-(col+i)*10/9);dx++){
            if(axis.grade==0){f.glow(sx+dx,sy+dy,color,light);continue;}
            // Fractional coverage keeps single-pixel symbols legible as
            // they rotate. The fins and the body share the same pivot.
            Point d=axis.turn({float(sx+dx-cx),float(sy+dy-cy)});
            f.point({cx+d.x,cy+d.y},color,light/208.f);
          }
      }
      col+=6*scale;
    }
  }
  static void ring(Frame &f,Point p,int radius,uint16_t c,int light){
    for(int i=0;i<radius*6;i++){
      float a=i*kTau/(radius*6);
      f.point({p.x+radius*fastCos(a),p.y+radius*fastSin(a)},c,light/256.f);
    }
  }
  static void floor(Pen &pen,Frame &f,const TankSchool &school,const reef::Water &w){
    auto line=[&](Point a,Point b,uint16_t ink,float k=1.f){
      pen.line(a,b,Style{reef::rgb888(ink),k,1.06f,.3f});
    };
    constexpr int rock[][5]={{14,230,10,4,0x420C},{54,228,15,5,0x42AC},{80,232,8,3,0x53AC},
      {121,230,14,4,0x320D},{159,233,7,3,0x5251},{203,231,17,5,0x42CC},{224,228,8,3,0x39AC}};
    for(const auto &r:rock){
      float x=r[0],y=r[1],x1=x+r[2],h=y-r[3];
      Point a{x+float(r[2])/3,h},b{x1-2,h+1};
      line({x,y},a,r[4]);line(a,b,r[4]);line(b,{x1,y},r[4]);line({x+1,y},{x1-1,y},0x2107);
      f.point(a,0x7410,1);
    }
    for(int j=0;j<7;j++){
      float x=28+29*j+(j*11)%9,y=235-j%3;
      f.point({x,y},0x420c,1);f.point({x+4,y-2},0x31c9,1);
    }
    line({66,227},{64,211},0xab17);line({65,219},{57,213},0xab17);
    line({57,213},{55,206},0xab17);line({65,217},{70,209},0xab17);
    line({70,209},{69,204},0xab17);line({70,209},{75,205},0xab17);
    line({168,229},{171,218},0x72f3);line({171,218},{170,211},0x72f3);
    line({170,222},{164,217},0x72f3);line({171,218},{177,213},0x72f3);
    for(int plant=0;plant<4;plant++){
      float x=plant<2?24+plant*16:184+(plant-2)*17;
      float height=20+plant%3*7;
      Point last{x,228};
      for(int i=1;i<=5;i++){
        float u=i*.2f;
        Point p{x+u*(6*fastSin(school.time*1.4f+plant+i*.65f)+u*(9*w.sway+14*w.breaker+6*w.hand*w.strength)),
                228-height*u+u*std::fabs(w.breaker)*5};
        line(last,p,0x5f6d);
        if(i==2||i==4)line(p,{p.x+((plant+i)%2?6:-6),p.y-6},0x5f6d);
        last=p;
      }
    }
  }
  static void render(Frame &f,reef::Scene &scene,const TankSchool &s){
    const auto &w=scene.water;
    Pen pen(f,scene.scratch);f.fillScreen(0);w.surface(pen);
    for(int i=0;i<10;i++){
      const auto &b=s.bubbles[i];
      auto p=w.move(b.x+2*fastSin(s.time+b.y*.04f),b.y,.09f,4);
      if(p.y<(w.enabled?w.level(p.x)+6:5)||p.y>231)continue;
      if(i%3==0)f.point(p,0x47ff,1);
      else{
        int r=i%4==1?3:2;
        ring(f,p,r,r==3?0x4b75:0x34d7,205);
        f.point({p.x-1,p.y-r},0x7edf,1);
      }
    }
    s.food(f,w);
    for(int i=0;i<4;i++){
      auto &a=s.fish[i];
      float cover=s.cover(i,w);
      Point p=s.position(i,w);
      int scale=i==1?2:1,dir=a.dir;
      if(cover>.12f)dir=a.side*(w.storm<4.75f?1:-1);
      const bool right=dir>0,tail=fastSin(s.time*(s.count?11:7)+a.phase)>0;
      const char *shape;
      if(i==2)shape=right?(tail?"><=o>":"~<=o>"):(tail?"<o=><":"<o=>~");
      else if(i==3)shape=right?(tail?"{~~:o>":"~--:o>"):(tail?"<o:~~}":"<o:--~");
      else shape=right?(tail?"><(((o>":"--(((o>"):(tail?"<o)))><":"<o)))--");
      constexpr uint16_t colors[]={0xfcb7,0x47ff,0xfdd1,0xbe1f};
      int cx=int(p.x+.5f),cy=int(p.y+.5f);
      int x=cx-int(s.half(i)),y=cy-4*scale;
      int light=int(256*(1-.90f*smooth((cover-.52f)/.48f)));
      if(i==2){
        int fin=x+(right?11:10);
        text(f,fin,y-7,"/\\",0xdbaf,1,light,cx,cy,w.swim);
        text(f,fin,y+7,"\\/",0xb329,1,light,cx,cy,w.swim);
      }
      text(f,x,y,shape,colors[i],scale,light,cx,cy,w.swim);
      if(a.chew>0)ring(f,s.mouth(i,w),2,0xffe0,230);
    }
    floor(pen,f,s,w);
  }
};
}
