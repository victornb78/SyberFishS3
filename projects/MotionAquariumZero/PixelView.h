#pragma once
// Pixel-aligned drawing on the existing RGB565 frame. Only a short surface
// profile and the sprite palette live in RAM. No secondary bitmap is needed.
namespace motion {
struct PixelView {
  using Stamp=pixelArt::Stamp;
  Frame &f;
  const PixelLagoon &world;
  const reef::Water &w;
  float t;
  int night,storm;
  int8_t line[240]{};
  PixelRotation fishAngle{};
  uint16_t paint[sizeof(pixelArt::palette)/sizeof(uint16_t)]{};
  static constexpr uint16_t color(unsigned a){
    return uint16_t(((a>>8)&0xf800)|((a>>5)&0x7e0)|((a>>3)&31));
  }
  static uint16_t blend(uint16_t a,uint16_t b,int alpha){
    // Carry the red/blue and green components in separate lanes.
    const uint32_t mask=0x07e0f81fu;
    uint32_t v=(a|(uint32_t(a)<<16))&mask,u=(b|(uint32_t(b)<<16))&mask;
    uint32_t z=(v+(((u-v)*unsigned(alpha))>>5))&mask;
    return uint16_t(z|(z>>16));
  }
  static int ir(float x){return int(x<0?x-.5f:x+.5f);}
  uint16_t sky(int y)const{
    int k=std::min(32,y*32/64);
    auto clear=blend(blend(color(0x1099ff),color(0x35dcff),k),blend(color(0x071331),color(0x403869),k),night);
    return storm?blend(clear,color(0x3c6191),storm*3/4):clear;
  }
  void dot(int x,int y,uint16_t ink){
    if(unsigned(x)<240&&unsigned(y)<240)f.data[y*240+x]=ink;
  }
  void tint(int x,int y,uint16_t ink,int k){
    if(k<=0||unsigned(x)>=240||unsigned(y)>=240)return;
    auto &dst=f.data[y*240+x];dst=blend(dst,ink,std::min(32,k));
  }
  void span(int x,int y,int n,uint16_t ink){
    if(unsigned(y)>=240)return;
    int first=std::max(0,x),end=std::min(240,x+n);
    if(end>first)std::fill(f.data+y*240+first,f.data+y*240+end,ink);
  }
  void shine(int x,int y,int r,uint16_t ink){
    span(x-r,y,2*r+1,ink);
    for(int j=-r-1;j<=r+1;j++)dot(x,y+j,ink);
  }
  void stamp(const Stamp &a,int x,int y,int dir=1,float pitch=0,const PixelRotation *rotation=nullptr){
    const uint8_t *src=pixelArt::dots+a.offset;
    for(int i=0;i<a.width;i++,src+=a.height){
      int dx=(i+a.x)*dir,u=x+dx;
      if(rotation&&rotation->v){
        int row=a.y+ir(dx*pitch);
        for(int j=0;j<a.height;j++)if(src[j]){
          int rx=dx,ry=row+j;
          rotation->apply(rx,ry);
          dot(x+rx,y+ry,paint[src[j]]);
        }
        continue;
      }
      if(unsigned(u)>=240)continue;
      int v=y+a.y+ir(dx*pitch);
      int start=std::max(0,-v),end=std::min(int(a.height),240-v);
      for(int j=start;j<end;j++)if(src[j])f.data[(v+j)*240+u]=paint[src[j]];
    }
  }
  void skyAndSun(int base){
    for(int y=0;y<base;y++)span(0,y,240,sky(y));
    for(int i=0;i<31&&night>9;i++){
      int x=(37+73*i)%239,y=3+(17*i+7*i*i)%39;
      int k=ir((night-9)*(.74f+.48f*fastCos(t*4+i*7)));
      tint(x,y,0xffff,k);
      if(k>21&&i%4==0)shine(x,y,1,color(0xfdfad3));
    }
    int x=150+ir(2*fastSin(t*.21f)),y=18;
    uint16_t pale=blend(color(0xffed71),color(0xffffde),night);
    if(night<20&&storm<18)for(int i=0;i<8;i++){
      float a=i*kTau/8;
      int r=13+ir(fastSin(t*2.2f+i)*.7f);
      for(int j=0;j<4;j++){
        int xx=x+ir((r+j)*fastCos(a)),yy=y+ir((r+j)*fastSin(a));
        tint(xx,yy,pale,32-night-storm*2);
        tint(xx+(i%4==0?0:1),yy+(i%4==0?1:0),pale,32-night-storm*2);
      }
    }
    for(int j=-8;j<=8;++j)for(int i=-8;i<=8;i++){
      int d=i*i+j*j;
      if(d>69)continue;
      if(night>13&&(i-5)*(i-5)+(j+4)*(j+4)<(night-12)*3)continue;
      tint(x+i,y+j,i+j>6?blend(color(0xffca42),color(0xffe991),night):pale,32-storm);
    }
    if(storm<16){span(x-4,y-5,3,0xffff);span(x-5,y-4,2,0xffff);dot(x-5,y-3,0xffff);}
    stamp(pixelArt::cloudL,-13+ir(8*fastSin(t*.136f))-ir(w.sway*1.4f),38,1);
    stamp(pixelArt::cloudR,238-storm*2+ir(7*fastCos(t*.157f)),39,-1);
    stamp(pixelArt::wisp,79+storm+ir(15*fastSin(t*.11f)),24);
  }
  void water(){
    int lo=100,hi=0;
    for(int x=0;x<240;x++){
      int y=ir(world.surface(x,w));
      line[x]=int8_t(y);lo=std::min(lo,std::max(0,y));hi=std::max(hi,y);
    }
    if(hi>0)skyAndSun(hi+1);
    uint16_t tone[240];
    auto top=blend(color(0x00edce),color(0x18508e),night);
    auto mid=blend(color(0x00c2eb),color(0x0b3868),night);
    auto deep=blend(color(0x069ef2),color(0x081839),night);
    for(int y=lo;y<240;y++){
      auto c=y<113?blend(top,mid,std::max(0,(y-43)*32/70)):blend(mid,deep,std::min(32,(y-113)*32/85));
      if(y>183)c=blend(c,blend(color(0x30ddf5),color(0x0d3260),night),std::min(32,(y-183)*2));
      if(storm)c=blend(c,color(0x155aca),storm/2);
      tone[y]=c;
      if(y>hi)span(0,y,240,c);
    }
    for(int x=0;x<240;x++)for(int y=std::max(0,int(line[x]));y<=hi;y++)f.data[y*240+x]=tone[y];
    // Narrow and wide shafts get refracted at different phases.
    for(int ray=0;ray<5&&storm<31&&hi>0;ray++){
      int root[]={0,14,36,49,154};
      const float widths[]={19,8,3,12,7};
      float origin=root[ray]+6*fastSin(t*1.24f+ray*.87f)+8*w.sway;
      float rise=.65f+.04f*ray+.06f*fastSin(t*.67f+ray*.56f);
      for(int y=lo;y<177;y+=2){
        int alpha=ir((177-y)*(ray==4?.026f:.082f)*(1-.026f*night)*(1-.03f*storm)*(.82f+.19f*fastCos(ray+t*1.3f)));
        if(alpha<=0)continue;
        int x0=ir(origin+(y-46)*rise),wide=ir(widths[ray]+(y-46)*.023f);
        for(int x=std::max(0,x0);x<std::min(240,x0+wide);x++){
          if(y<line[x]+1)continue;
          uint16_t bright=blend(tone[y],color(0xe4ffe4),alpha);
          dot(x,y,bright);dot(x,y+1,bright);
        }
      }
    }
    if(PixelLagoon::flood(w)<1)ripples();
    rocks();
  }
  void ripples(){
    uint16_t crest=blend(0xffff,color(0x75a9d4),night),foam=blend(color(0x94fff3),color(0x339ad6),night);
    if(storm){
      crest=blend(crest,color(0x28bfd6),storm*3/4);
      foam=blend(foam,color(0x029bdd),storm*3/4);
    }
    for(int x=0;x<240;x++){
      int y=line[x];float u=x*.127f+t*2.08f;
      int depth=4+ir(1.85f*fastSin(u+.6f));
      for(int j=1;j<depth;j++)tint(x,y+j,color(0x049de5),19);
      dot(x,y,crest);
      if(fastSin(u)>.35f)dot(x,y+1,crest);
      if(fastSin(.061f*x-2*t)>.06f)dot(x,y+depth,foam);
      int r=7+ir(1.65f*fastCos(x*.108f-t*1.48f));
      if(fastCos(u*1.38f)>.07f)tint(x,y+r,foam,19);
      if(fastCos(u*.77f)>.24f)tint(x,y+r+4,foam,9);
      if(w.enabled&&std::fabs(w.sway)>.35f&&fastSin(u*2)>.6f){
        int spray=ir((1+fastCos(u*2.27f-t*3))*6*w.sway*w.sway);
        dot(x,y-1-spray,crest);
      }
    }
    for(int i=0;i<23;i++){
      int x=int(std::fmod(i*137.7f+t*(3+i%3),250.f))-5;
      int y=line[std::max(0,x>239?239:x)]+3+(i*19)%15;
      int u=ir((fastSin(t*2.46f+i*5.25f)+1)*3.22f);
      if(u>0)span(x-u,y,2*u,i%3?foam:crest);
      if(u>=6&&i%3==1&&storm<18)shine(x,y,1,crest);
    }
  }
  void rocks(){
    // Low, far-away rock shapes behind the sand.
    for(int x=0;x<240;x++){
      int d1=std::max(0,18-std::abs(x-28)/2);
      int d2=std::max(0,16-std::abs(x-199)/2);
      int h=std::max(d1,d2)+ir(1.5f*fastSin(x*.216f)+fastSin(x*.604f));
      for(int y=188-h;y<=188;++y)
        tint(x,y,color(0x1152aa),(y<191-h||x<29||x>199)?10:7);
      if(x>47&&x<181){
        int h2=std::max(0,ir(2.7f+3*fastCos(.10f*x)+1.9f*fastCos(.27f*x)));
        for(int y=188-h2;y<=188;++y)tint(x,y,color(0x076fbe),12);
      }
    }
  }
  void plants(){
    for(int side:{-1,1}){
      for(int n=0;n<7;n++){
        int root=side==1?5+n*3:234-n*3;
        int high[]={36,55,27,44,32,21,15};
        int lean[]={-13,1,13,9,17,15,13};
        float h=high[n]*(side==1?1.f:.92f)*(1-.28f*w.shelter);
        float force=w.sway*9+w.hand*w.strength*9+w.breaker*14;
        for(int j=0;j<h;j++){
          float u=j/h,v=1-u;
          int x=ir(root+side*(lean[n]*u*u+(n%2?1:-1)*4*fastSin(5*u+n))+u*u*(force+5*fastSin(t*1.85f+n*.95f-j*.073f)));
          int y=209+n%2-j;
          int thick=ir((v*.84f+.16f)*3.78f+.94f*fastSin(u*3));
          int light=ir(27*u);
          uint16_t leaf=blend(color(n%2?0x118e38:0x0cab4b),color(0xd3ff19),light);
          leaf=blend(leaf,color(0x0b3d48),night*7/8);
          span(x-thick,y,thick*2+1,leaf);
          dot(x+side*thick,y,blend(leaf,color(0x007846),12));
          if(thick>0){
            dot(x-side*thick,y,blend(leaf,color(0xcfff37),15-night/3));
            if(n>1&&u<.84f)dot(x,y,blend(leaf,color(0xfffc44),9-night/4));
          }
        }
      }
    }
    for(int j=0;j<11;j++){
      int x=(j*73+9)%222+7,y=207+17*j%20;
      int k=ir(28*fastSin(3.1f*t+j*2.5f))-night;
      if(k>22)shine(x,y,1,color(0xffffd6));
      else if(k>0)tint(x,y,0xffff,k);
    }
  }
  void animal(int i){
    const auto &a=world.fish[i];
    Point p=world.position(i,w);int x=ir(p.x),y=ir(p.y);
    float turn=a.turn/PixelLagoon::duration;
    int sign=turn<.5f?-a.dir:a.dir;
    int front=ir((1-std::fabs(2*turn-1))*pixelArt::turns);
    int swim=int(a.beat*(pixelArt::strokes/kTau)+.5f)%pixelArt::strokes;
    int index=i*pixelArt::perFish+(front?pixelArt::strokes+front-1:swim);
    const auto &s=pixelArt::fish[index];
    float pitch=a.pitch*(1-front*.25f);
    stamp(s,x,y,sign,pitch,&fishAngle);
    auto mark=[&](int dx,int dy,int len,uint16_t ink){
      if(night)ink=blend(ink,color(0x061439),night*19/32);
      for(int k=0;k<len;k++){
        int off=(dx+k)*sign;
        int h=dy+ir(off*pitch);
        fishAngle.apply(off,h);
        dot(x+off,y+h,ink);
      }
    };
    uint16_t edge=color(0x180e38);
    float hiding=world.hiding(i,w);
    bool asleep=night>16,panic=hiding>.06f;
    auto eye=[&](int ex,int side){
      int cx=ex-2*side;
      mark(cx-2,3,5,color(i==1?0xff91af:0xff655b));
      mark(cx-2,4,5,color(i==1?0xff91af:0xff655b));
      mark(cx-1,5,3,color(i==1?0xff779c:0xff8255));
      if(asleep||a.blink>.018f||a.snack>.32f||(hiding>.85f&&w.storm<2.7f+i*.47f)){
        int d=asleep?1:-1;
        mark(ex-3,-2,1,edge);mark(ex+3,-2,1,edge);
        mark(ex-2,-2+d,5,edge);mark(ex-1,-2+2*d,3,edge);
        return;
      }
      for(int j=-3;j<=3;j++){
        int r=std::abs(j)==3?1:std::abs(j)==2?2:3;
        mark(ex-r,j-1,r*2+1,edge);
        if(j==2)mark(ex-1,j-1,3,color(0x383579));
      }
      mark(ex-1,-3,2,0xffff);mark(ex-1,-2,2,0xffff);
      if(panic)mark(ex+1,0,1,0xffff);
    };
    eye(s.eye,1);
    if(s.far!=-100)eye(s.far,-1);
    int u=s.mouth;
    if(asleep){
      mark(u-1,2,3,edge);
    }else if(panic||a.chew>.13f){
      mark(u-1,0,3,edge);mark(u-2,1,5,edge);mark(u-2,2,5,edge);mark(u-1,3,3,edge);
      mark(u-1,2,3,color(0xe53b5e));
    }else if(a.chew>0||a.snack>.28f){
      mark(u-2,1,1,edge);mark(u+2,1,1,edge);mark(u-1,2,3,edge);
    }else{
      mark(u-2,1,5,edge);mark(u-2,2,5,edge);
      mark(u-1,3,3,edge);mark(u-1,4,2,edge);
      mark(u-1,3,2,color(0xff5f76));
    }
    if(a.snack>.02f&&a.snack<.5f&&!panic){
      int cy=y-19-ir((.50f-a.snack)*14),cx=x+sign*8;
      auto pink=color(0xff4674),rim=color(0xac2148);
      span(cx-3,cy-2,3,rim);span(cx+1,cy-2,3,rim);
      span(cx-4,cy-1,9,rim);span(cx-4,cy,9,rim);
      span(cx-3,cy-1,3,pink);span(cx+1,cy-1,3,pink);
      for(int j=0;j<=3;j++){span(cx-4+j,cy+j,9-2*j,rim);span(cx-3+j,cy+j,7-2*j,pink);}
      dot(cx-2,cy-1,0xffff);dot(cx,cy+4,rim);
    }
    if(asleep){
      float k=fastSin(t*4+i*2.1f);
      if(k>.08f){
        int cx=x+8*sign,cy=y-24-ir(8*k);
        auto ink=color(0xbdeefe);
        span(cx,cy,5,ink);span(cx,cy+4,5,ink);
        for(int j=1;j<4;j++)dot(cx+4-j,cy+j,ink);
      }
    }
  }
  void bubblesAndFood(){
    for(auto &a:world.air)if(a.life>0){
      int x=ir(a.p.x),y=ir(a.p.y),r=ir(a.r);
      const auto c=blend(color(0xeaffff),color(0x649fc1),night);
      if(r<=1){
        dot(x-1,y,c);dot(x,y-1,c);dot(x+1,y,c);dot(x,y+1,c);continue;
      }
      int u=r==2?1:2;
      span(x-u+1,y-r,2*u-1,c);span(x-u+1,y+r,2*u-1,c);
      for(int j=-1;j<=1;j+=2){
        for(int m=1-u;m<u;m++)dot(x+r*j,y+m,c);
        for(int k=-1;k<=1;k+=2)dot(x+j*(r-1),y+k*(r-1),c);
      }
      dot(x-1,y-r+1,0xffff);dot(x,y-r+1,c);
    }
    for(const auto &b:world.bits)if(b.alive&&b.y>=-2){
      Point m=world.foodPos(b,w);int x=ir(m.x),y=ir(m.y);
      uint16_t border=color(0x873629);
      for(int j=-2;j<3;j++){
        int r=std::abs(j)<2?2:1;span(x-r,y+j,r*2+1,border);
      }
      span(x-1,y+1,3,color(0xff8825));span(x-1,y,3,color(0xffcc27));
      span(x-1,y-1,3,color(0xffec55));dot(x-1,y-1,0xffff);
      if(!b.wet)tint(x,y-3,0xffff,19);
    }
    for(auto &p:world.spray)if(p.life>0){
      int x=ir(p.p.x),y=ir(p.p.y);
      if(p.kind==1&&p.life>.23f)shine(x,y,1,color(0xffff97));
      else{
        tint(x,y,p.kind==1?color(0xffcb35):0xffff,ir(p.life*130));
        tint(x,y-1,0xffff,ir(p.life*70));
      }
    }
  }
  // Reuse the physical profile, timings, breaking lip and reverse impact of
  // the other aquariums. On bright blue use opaque colour ramps and clusters
  // of white foam rather than additive light, which disappears against cyan.
  struct Foam {
    PixelView &v;
    void glow(int x,int y,uint16_t ink,int){
      int b=ink&31,g=(ink>>5)&63,r=ink>>11;
      if(!b&&!g)return;
      int k=std::min(30,b*2+g/3)*v.storm/32;
      auto c=g<34?blend(color(0x1054bb),color(0x058ae7),g*32/34)
                 :blend(color(0x068de7),color(0x32f5ed),g-32);
      if(r>6)c=blend(c,0xffff,std::min(32,r+1));
      v.tint(x,y,c,k);
    }
    void point(Point p,uint16_t ink,float alpha){
      int x=ir(p.x),y=ir(p.y),k=ir(alpha*29);
      uint16_t c=(ink>>11)>12?0xffff:color(0x77f6ff);
      v.tint(x,y,c,k);
      if(k>19)v.tint(x+1,y,c,k*3/4);
    }
    void halo(Point p,float r,Color c,float alpha){
      int x=ir(p.x),y=ir(p.y),rad=std::min(11,ir(r*.65f));
      int k=ir(alpha*32);if(k<2)return;
      uint16_t ink=c.r>66?color(0xe6ffff):color(0x3be9ff);
      for(int j=-rad;j<=rad;j++){
        int width=rad-(std::abs(j)*3>rad*2?std::abs(j)/2+1:0);
        for(int d=-width;d<=width;d++)v.tint(x+d,y+j,ink,k);
      }
    }
  };
  void vortex(){
    float force=w.strength;
    if(force<=0)return;
    // A wide surface spiral drains into a twisting column and sheds spray.
    const float time=w.spin,hand=w.hand;
    for(int a=0;a<6;a++){
        int px=0,py=0;
      for(int j=0;j<=150;j++){
        float u=j/150.f;
        float angle=hand*(a*kTau/6+time*3.35f-u*8.f);
        float r=4+u*u*(92+a%3*5);
        int x=ir(120+fastCos(angle)*r+fastSin(time*4+u*3)*6);
        int y=ir(154-69*u+fastSin(angle)*(.32f*r));
        float rip=fastSin(angle*4+time*3);
          int k=ir(force*(13+6*rip)*smooth((1-u)*6));
          // Bridge consecutive samples on the wide rim. Never overpaint
          // coincident pixels, so the narrow tip doesn't flash as it moves.
          int n=j?std::max(std::abs(px-x),std::abs(py-y)):0;
          for(int b=0;b<n&&k>0;b++){
            int xx=x+(px-x)*b/n,yy=y+(py-y)*b/n;
            for(int m=1;m<=3;m++)tint(xx,yy+m,color(0x1865cb),k);
            tint(xx,yy,color(0xabefff),k);
            if(rip>.04f)tint(xx,yy-1,0xffff,k+k/3);
          }
          px=x;py=y;
      }
    }
    for(int i=0;i<97;i++){
      float v=std::fmod(i*.619f+time*.31f,1.f);
      float a=i*14.7f+hand*(time*3+v*v*8);
      float r=(1-v)*102+6;
      int x=ir(120+r*fastCos(a)),y=ir(86+v*71+r*.34f*fastSin(a));
      int k=ir(force*32*fastSin(v*kPi));
      tint(x,y,0xffff,k);tint(x-1,y,0xffff,k/2);
    }
  }
  void draw(){
    fishAngle.set(w.lagoon);
    for(unsigned i=0;i<sizeof(paint)/sizeof(*paint);i++){
      uint16_t v=pixelArt::palette[i];
      if(night)v=blend(v,color(0x08164c),night*24/32);
      if(storm)v=blend(v,color(0x114b8e),storm/3);
      paint[i]=v;
    }
    water();
    vortex();
    bubblesAndFood();
    for(int i=2;i>=0;i--)animal(i);
    if(w.storm>PixelLagoon::riseTime&&w.storm<6.7f){
      Foam sheet{*this};reef::surf::storm(sheet,PixelLagoon::surfTime(w.storm),w.heading,w.shelter);
    }
    stamp(pixelArt::seabed,0,0);
    plants();
  }
};
inline void PixelLagoon::render(Frame &f,const reef::Water &w)const{
  PixelView view{f,*this,w,t,PixelView::ir(32*w.sleep),PixelView::ir(32*w.shelter)};
  view.draw();
}
}
