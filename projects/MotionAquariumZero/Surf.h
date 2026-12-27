#pragma once
// Included by Water.h inside namespace reef. All geometry is in the moving
// wave's frame. Reflect the resulting points once for the other shake direction.
namespace surf {
struct Section {
  Point back,face;
  Point at(float v)const{return back+(face-back)*v;}
};
struct Lit {Point p;float light;};

// Shade a curved sheet directly into the reef framebuffer. Rows share
// vertices, including the two sides of the overhanging lip.
template<class Canvas> class Breaker {
  static constexpr int n=40;
  Canvas &frame;
  int direction;
  float t,clock,size,alpha,origin,rise,roll,fall,base;
  Section rows[n+1];
  uint16_t palette[128];

  float travel(float u)const{
    return -42+u*(421+u*(-292+134*u))-(1-size)*40;
  }
  static inline float random01(int i,int channel){
    uint32_t x=(uint32_t(i+1)*0x9e3779b1u)^(uint32_t(channel+1)*0x85ebca77u);
    x=(x^(x>>16))*0x7feb352du;
    x=(x^(x>>15))*0x846ca68bu;
    return float((x^(x>>16))>>16)*(1.f/65536.f);
  }
  static float fract(float a){return a-std::floor(a);}
  Point pos(float x,float y)const{
    x=origin+x*size;
    return {direction>0?x:239-x,base+(y-182)*rise*size};
  }
  Point offset(Point p,float x,float y)const{return {p.x+direction*size*x,p.y+size*y};}
  Section section(float u)const{
    float f=clamp(u,0,.99999f)*n;
    int k=int(f);
    const Section &a=rows[k],&b=rows[k+1];
    return {a.back+(b.back-a.back)*(f-k),a.face+(b.face-a.face)*(f-k)};
  }
  void geometry(){
    // A broad swell, a hollow barrel, then a lip that folds *back* as it falls.
    // The trough moves while the water mass above it is still climbing.
    const float flat=1-roll, d=fall;
    Point back[]={{-246,192},{-136,178},{-119,102},{-80,61},
                  {-43,21},{16,8},{45,41+12*d},
                  {63,61+20*d},{69,82+50*d},{50-9*d,97+71*d}};
    Point face[]={{215,192},{136,138},{-1+110*flat,193},{-20+92*flat,110},
                  {-31+94*flat,61},{16+39*flat,45},{37+13*flat,74+12*d},
                  {44-5*d+6*flat,84+19*d},{38-16*d,90+53*d},{50-9*d,97+71*d}};
    for(int i=0;i<=n;i++){
      int start=i<17?0:(i<32?17:32), end=i<17?17:(i<32?32:n);
      int k=i<17?0:(i<32?3:6);
      float u=float(i-start)/(end-start);
      auto bend=[&](Point p,float side){
        float f=float(i);
        p.y+=1.35f*fastSin(.55f*f-clock*4.3f+side)+.83f*fastSin(1.42f*f-clock*6.2f+side);
        p.x+=1.65f*fastSin(.41f*f+clock*3.5f-side);
        p.x+=(139-p.y)*(.16f*roll-.11f*flat+.033f*fastSin(clock*3.6f));
        p.y+=3.8f*fastSin(clock*3.4f-f*.235f)*smooth(f/16);
        return pos(p.x,p.y);
      };
      rows[i]={bend(cubic(back+k,u),0),bend(cubic(face+k,u),1.9f*(1-i/float(n)))};
    }
  }
  void colors(){
    // Deep indigo in the base, electric blue inside the barrel, sea glass
    // at the lip. Keep the animal outlines brighter than most of the water.
    constexpr Color stops[]={{0,0,0},{1,8,29},{2,23,65},{1,53,110},
                             {0,92,147},{0,145,181},{20,201,213},{103,237,247},{230,255,255}};
    for(int i=0;i<128;++i){
      Color c=mix(stops[i/16],stops[i/16+1],(i%16)*(1.f/16));
      palette[i]=rgb565({uint8_t(c.r*alpha),uint8_t(c.g*alpha),uint8_t(c.b*alpha)});
    }
  }

  void triangle(Lit a,Lit b,Lit c){
    if(a.p.y>b.p.y)std::swap(a,b);
    if(a.p.y>c.p.y)std::swap(a,c);
    if(b.p.y>c.p.y)std::swap(b,c);
    if(c.p.y<=0||a.p.y>239||c.p.y-a.p.y<.0001f)return;
    float inv=1/(c.p.y-a.p.y);
    float sx=(c.p.x-a.p.x)*inv,sl=(c.light-a.light)*inv;
    auto half=[&](const Lit &p,const Lit &q){
      int first=std::max(0,int(std::ceil(p.p.y))),end=std::min(240,int(std::ceil(q.p.y)));
      if(first>=end)return;
      float h=1/(q.p.y-p.p.y);
      float dx=(q.p.x-p.p.x)*h,dl=(q.light-p.light)*h;
      for(int y=first;y<end;++y){
        float l=a.p.x+sx*(y-a.p.y),r=p.p.x+dx*(y-p.p.y);
        float s=a.light+sl*(y-a.p.y),e=p.light+dl*(y-p.p.y);
        if(l>r){std::swap(l,r);std::swap(s,e);}
        int from=std::max(0,int(std::ceil(l))),to=std::min(240,int(std::ceil(r)));
        if(from>=to)continue;
        // Incremental 12-bit interpolation. A subpixel sliver can cover
        // at most one column; bound its slope before float to int conversion.
        float gain=(e-s)/std::max(.001f,r-l);
        int delta=int(4096*gain),ink=int(4096*(s+(from-l)*gain));
        for(int x=from;x<to;x++,ink+=delta){
          int j=std::max(0,std::min(127,ink>>12));
          frame.glow(x,y,palette[j],256);
        }
      }
    };
    half(a,b);half(b,c);
  }
  void sheet(){
    constexpr float sections[]={0,.07f,.21f,.38f,.56f,.69f,.82f,.91f,.96f,1};
    constexpr float light[]={64,44,30,21,28,38,33,49,68,85};
    Lit strip[10];
    for(int i=0;i<=n;++i){
      const float u=float(i)/n;
      float build=smooth(u*3.45f),cap=smooth((u-.38f)*1.85f);
      Lit prev{},corner{};
      for(int j=0;j<10;j++){
        float v=sections[j];
        float shine=5*fastSin(v*25+u*3-clock*1.6f)+3*fastSin(v*55-u*6+clock*2.1f);
        Lit p={rows[i].at(v),build*(light[j]+shine+cap*35)};
        if(i&&j){
          triangle(corner,prev,p);
          triangle(corner,p,strip[j]);
        }
        if(i)corner=strip[j];
        strip[j]=prev=p;
      }
    }
  }

  // Air trails curve into the front face. Concentrate the longest, lit
  // streaks inside the barrel and leave gaps of dark water between them.
  void thread(Point a,Point b,uint16_t ink,float k){
    if(k<.01f)return;
    Point delta=b-a;
    int count=1+int(1.42f*std::max(std::fabs(delta.x),std::fabs(delta.y)));
    delta=delta*(1.f/count);
    for(int l=0;l<count;l++,a=a+delta)frame.point(a,ink,k);
  }
  void currents(){
    for(int i=0;i<54;i++){
      float bank=random01(i,6);
      float v=i<17?.966f-.32f*bank:(i<31?.05f+.27f*bank:.19f+.59f*bank);
      float flow=fract(random01(i,1)+clock*(.17f+.12f*bank));
      float start=v>.64f?.93f-flow:.94f*flow-.13f;
      float span=.14f+.34f*random01(i,5);
      float k=(i<17?.81f:.55f)*alpha*fastSin(kPi*flow);
      uint16_t ink=i%3?0x15fe:0x6f9f;
      Point prev{};
      for(int j=0;j<=16;j++){
        float u=start+span*j/16;
        float slip=.014f*fastSin(i+clock*1.45f+u*10)+.006f*fastSin(42*u-clock*4+i);
        Point p=section(u).at(v+slip);
        if(j&&u>0&&u<1){
          float shine=k*fastSin(j*(kPi/16))*smooth(u*5)*(.91f+.27f*fastSin(j*.68f+i+clock*4));
          thread(prev,p,ink,shine);
        }
        prev=p;
      }
    }
    for(int i=0;i<175;i++){
      float u=fract(random01(i,9)+clock*(.18f+.24f*random01(i,7)));
      Point p=section(u).at(.08f+.88f*random01(i,13));
      float k=alpha*fastSin(u*kPi)*(.54f+.67f*random01(i,17));
      if((i%9)==0)frame.halo(p,3.6f,{76,219,255},.48f*k);
      frame.point(p,0x6fff,k);
    }
  }
  void tuft(Point p,float r,float brightness){
    if(brightness<.01f||p.x<-15||p.x>254||p.y<-15||p.y>254)return;
    float radius=r*size;
    frame.halo(p,1.2f+1.78f*radius,{17,193,246},brightness*.56f);
    frame.halo(p,.58f+radius,{152,248,255},brightness*1.13f);
    frame.point(offset(p,-.2f*r,-.25f*r),0xe7ff,brightness);
  }
  void ribbon(const Lit &a,const Lit &b,const Lit &c,const Lit &d){
    triangle(a,b,c);triangle(a,c,d);
  }
  // A continuous crest with an irregular, advected edge. The outer fringe
  // spills down in thinner streams where the water rolls over the lip.
  void lace(){
    Lit prev[4]{};
    for(int i=0;i<=117;i++){
      float u=.13f+i*(.87f/117);
      float swell=smooth((u-.16f)*2.12f);
      Point c=section(u).back;
      Point tangent=section(u+.006f).back-section(u-.006f).back;
      float len=std::sqrt(tangent.x*tangent.x+tangent.y*tangent.y);
      Point out=Point{tangent.y,-tangent.x}*(size*direction/std::max(.01f,len));
      float q=u-.29f*clock;
      float lace=.5f+.5f*fastSin(q*42+1.1f*fastSin(q*19+1.4f*clock));
      float lobe=fastSin(q*93+1.35f*fastSin(q*64+clock))+fastSin(q*201-clock*.8f)*.66f;
      float width=(1+8.3f*swell)*(.60f+.58f*lace+.19f*lobe);
      float white=smooth((u-.13f)*3.6f)*(.85f+.1f*lace+.055f*lobe);
      float tail=.5f+.5f*fastSin(q*76+1.6f*fastSin(q*37)+clock);
      Lit line[]={{c+out*(width+.9f*lobe),88*white},
                  {c+out*(width*.54f),128*white},
                  {c-out*(width*.27f),104*white},
                  {c-out*(width*(.9f+1.4f*tail)),46*white}};
      if(i)for(int j=1;j<4;j++)ribbon(prev[j-1],prev[j],line[j],line[j-1]);
      for(int j=0;j<4;j++)prev[j]=line[j];
      if(i%2)frame.halo(c+out*width,5*size,{24,187,251},.35f*alpha*white);
      frame.point(c+out*(width+.9f*lobe),0xe7ff,1.25f*white*alpha);
    }
  }
  // Thin jets span the gap between the crest and the airborne spray.
  void jet(Point a,Point b,Point c,float radius,float power){
    if(power<.01f)return;
    Point prev=a,lo=a,hi=a;
    for(int i=0;i<=8;i++){
      float f=i*.125f;
      Point p=a*((1-f)*(1-f))+b*(2*f*(1-f))+c*(f*f);
      Point d=(b-a)*(1-f)+(c-b)*f;
      float amp=radius*size*(1-f)/std::max(.1f,std::sqrt(d.x*d.x+d.y*d.y));
      Point normal={d.y*amp,-d.x*amp};
      if(i){
        ribbon({lo,64*power},{hi,114*power},{p+normal,122*power},{p-normal,82*power});
        thread(prev,p,0xcfff,alpha*power);
      }
      lo=p-normal;hi=p+normal;prev=p;
    }
    tuft(c,1.8f,alpha*power);
  }
  void foam(){
    lace();
    for(int i=0;i<19;i++){
      float age=fract(random01(i,9)+clock*(.48f+random01(i,3)*.26f));
      float u=.38f+.56f*random01(i,7)+.058f*age;
      Point a=section(u).back;
      float dx=(random01(i,2)-.29f)*(22+17*age);
      float dy=(8+11*random01(i,1))*fastSin(age*kPi);
      jet(a,offset(a,dx*.29f,-dy*1.67f),offset(a,dx,-dy*.86f+age*7),
          2+3*random01(i,4),fastSin(age*kPi));
    }
    for(int i=0;i<165;i++){
      float life=fract(random01(i,2)+clock*.32f);
      float u=.21f+.79f*life;
      float group=.5f+.5f*fastSin(u*38-clock*6+1.5f*fastSin(27*u+clock*3.2f));
      float width=2.f+smooth((u-.33f)*2.6f)*(6+7*group);
      float edge=alpha*smooth(life*4)*smooth((1-life)*12);
      Point p=section(u).back;
      float dx=width*(random01(i,4)-.31f),dy=width*(random01(i,8)-.76f);
      p=offset(p,dx,dy);
      float r=1.1f+width*(.10f+.24f*random01(i,11));
      tuft(p,r,edge*(.60f+.58f*random01(i,15)));
      for(int j=0;j<3;j++){
        float s=(random01(i,j+28)-.5f)*4.1f;
        Point fragment=offset(p,r*s,r*(random01(i,j+34)-.71f)*4);
        frame.point(fragment,0xd7ff,edge*(.71f+.55f*random01(i,j+40)));
      }
    }
    for(int i=0;i<119;i++){
      float u=fract(random01(i,23)-clock*.32f);
      float w=alpha*smooth(u*5)*smooth((1-u)*12);
      Point p=section(u).face;
      float lip=smooth((u-.78f)*6);
      float dy=2*random01(i,10)-1;
      p=offset(p,dy*2,dy*(2+lip*6));
      if(u<.30f||u>.65f)tuft(p,(1.1f+lip*3)*(.7f+random01(i,19)),w);
      else frame.point(p,0xd7ff,w*.95f);
    }
    Point end=rows[n].back;
    for(int i=0;i<38;i++){
      float u=fract(random01(i,29)+clock*.86f);
      Point p=offset(end,(random01(i,26)-.5f)*(10+19*u),u*(10+12*random01(i,27))-5);
      tuft(p,1.4f+4*random01(i,25),alpha*(1-u)*roll);
    }
  }
  void spray(){
    // Ballistic droplets. Each launch has its own origin, speed and lifetime.
    // Subpixel shading keeps the direction change at the apex continuous.
    for(int i=0;i<147;i++){
      float age=fract(random01(i,1)+clock*(.69f+random01(i,17)*.46f));
      float strength=random01(i,5);
      float u=.42f+.55f*random01(i,7);
      Point launch=section(u).back;
      float vx=-51+108*random01(i,9)+44*(u-.56f);
      float vy=-34-93*strength;
      float accel=109+102*random01(i,11);
      Point p=offset(launch,vx*age,age*(vy+age*accel));
      float white=alpha*fastSin(age*kPi)*(.44f+.72f*random01(i,4));
      if(i%9==1)tuft(p,1.5f+strength,white);
      else{
        frame.point(p,0xbfff,white);
        if(i%3)frame.point(offset(p,-vx*.011f,-(vy+age*2*accel)*.011f),0x46ff,white*.64f);
      }
    }
  }

  void impact(){
    if(t<.609f)return;
    // A fixed impact location releases a fan and a long, low sheet of foam.
    // Only the spray rises, the wash stretches out along the trough.
    float progress=(t-.609f)/.391f;
    float contact=travel(.656f)+39*size;
    Point hit{direction>0?contact:239-contact,base-18*size};
    // The splash spreads faster than the falling sheet. Shape its skirt
    // with a minimum at the edges and break it up into tapered streamers.
    float burst=smooth(progress*7.3f)*smooth((1-progress)*1.6f);
    float reach=11+218*progress;
    Lit prev[3]{};
    for(int i=0;i<=74;i++){
      float u=i/74.f;
      float f=u*61+progress*11;
      float x=reach*(1.45f*u-1);
      float w=burst*smooth(6*u)*smooth(6*(1-u));
      float y=w*(18+5*fastSin(.4f*f)+4*fastSin(f)+3*fastSin(2.42f*f));
      Point p=offset(hit,x,progress*17-2);
      Lit line[]={{offset(p,0,22),3*w},{offset(p,0,-y*.60f),82*w},{offset(p,0,-y),121*w}};
      if(i)for(int j=1;j<3;j++)ribbon(prev[j-1],prev[j],line[j],line[j-1]);
      for(int j=0;j<3;j++)prev[j]=line[j];
      tuft(line[2].p,2+5*random01(i,5),w*alpha);
    }
    for(int i=0;i<23;i++){
      float f=(progress-.34f*random01(i,4))*(2.5f+1.2f*random01(i,9));
      if(f<=0||f>=1)continue;
      float dx=(random01(i,2)-.63f)*(15+51*f);
      float dy=(12+39*random01(i,8))*fastSin(kPi*f);
      Point a=offset(hit,(random01(i,5)-.57f)*reach*.72f,-5);
      jet(a,offset(a,dx*.32f,-dy*.78f),offset(a,dx,-dy+f*4),
          3+6*random01(i,7),fastSin(f*kPi));
    }
    for(int i=0;i<246;i++){
      float age=(progress-random01(i,3)*.27f)*1.36f;
      if(age<=0||age>=1)continue;
      float dx=(random01(i,19)-.68f)*304;
      float h=random01(i,6);
      float s=smooth(age*13)*(1-age);
      if(i<159){
        float k=.52f+random01(i,4)*.84f;
        float dy=-h*77*4*age*(1-age);
        Point p=offset(hit,dx*age+13*(k-1),dy+17*age);
        float power=alpha*s*k;
        if(i%4==0)tuft(p,1.5f,power);
        frame.point(p,0xefff,power);
        frame.point(offset(p,-dx*.009f,2.5f*h*(1-2*age)),0x3eff,power*.8f);
      }else{
        float dx2=dx*(.08f+age*1.64f);
        Point p=offset(hit,dx2,-h*(27+12*fastSin(dx2*.11f+clock*7))+age*13);
        tuft(p,1+2.6f*random01(i,14),alpha*s);
      }
    }
  }

 public:
  explicit Breaker(Canvas &canvas):frame(canvas){}
  void draw(float age,int sign,bool returning){
    if(age<=0||age>=1)return;
    direction=sign;
    t=age;clock=age*3.72f+(returning?11.f:0.f);
    size=returning?.675f:1.f;
    alpha=smooth(t*6)*smooth((1-t)*4.6f)*(returning?.79f:1.f);
    origin=travel(t);
    roll=smooth((t-.05f)*3.12f);
    float drop=clamp((t-.454f)*4.7f,0,1);
    fall=drop*drop;
    rise=(.36f+.62f*smooth(t*2.66f))*(.075f+.925f*smooth((.96f-t)*3.45f));
    base=181+4*fastSin(clock*3.4f)-(returning?6:0);
    geometry();colors();sheet();currents();foam();spray();impact();
  }
};

// Attenuate the surf alone behind a swimming animal so the foam never
// whites out its outline. No extra color or coverage buffer is needed.
template<class Canvas> void behind(Canvas &frame,Point p,float w,float h,float amount){
  int x0=std::max(0,int(p.x-w)),x1=std::min(239,int(p.x+w));
  float sx=1/(w*w),sy=1/(h*h);
  for(int y=std::max(0,int(p.y-h));y<=std::min(239,int(p.y+h));++y){
    float row=1-(y-p.y)*(y-p.y)*sy;
    for(int x=x0;x<=x1;++x){
      float f=row-(x-p.x)*(x-p.x)*sx;
      if(f<=0)continue;
      uint16_t c=frame.getPixel(x,y);
      if(c)frame.drawPixel(x,y,frame.shade(c,256-int(amount*185*smooth(f*1.34f))));
    }
  }
}

template<class Canvas> void storm(Canvas &frame,float t,int sign,float shelter){
  Breaker<Canvas> swell(frame);
  swell.draw(t/3.72f,sign,false);
  swell.draw((t-2.68f)/3.31f,-sign,true);
  // Deeper, slower backwash persists after the white water clears.
  for(int i=0;i<124;i++){
    float speed=.26f+(i%13)*.023f;
    float u=t*speed+i*.618034f;
    u-=std::floor(u);
    float life=fastSin(kPi*u);
    float rx=22+u*(81+3*(i%23))+7*fastSin(kTau*u+i);
    float x=std::fmod(457+i*73.f-rx+20*fastSin(t*2+i),240.f);
    float y=222-(29+i%11*6)*life+6*fastSin(i+t*5);
    Point p{sign>0?x:239-x,y};
    float k=shelter*life*(.40f+.44f*fastSin(11*i+u*8));
    if(k>.02f){
      uint16_t ink=i%4?0x557f:0xfe6e;
      frame.point(p,ink,k);
      frame.point({p.x+sign*1.5f,p.y+.5f},ink,k*.5f);
    }
  }
}
}  // namespace surf
