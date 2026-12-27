'use strict';
// Tiny hand-drawn sprites for the lagoon. No images, screen captures or frame
// recordings are input to this generator. A stamp only describes one object.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {round,sin,cos,PI,hypot,abs,min,max,floor}=Math;
const clamp=(x,l,h)=>min(h,max(x,l)),tau=2*PI;
const pal=[0],pixels=[],list=[],names=[];
const col=hex=>{
  const x=parseInt(hex,16),c=((x>>8)&0xf800)|((x>>5)&0x7e0)|((x>>3)&31);
  if(!pal.includes(c))pal.push(c);
  return pal.indexOf(c);
};
const colors=str=>str.split(' ').map(col);
let seed=735813;
function rand(){seed=(Math.imul(1664525,seed)+1013904223)>>>0;return seed/4294967296}
function sheet(){
  const map=new Map();
  const id=(x,y)=>round(x)+500+1000*(round(y)+500);
  const put=(x,y,c)=>map.set(id(x,y),c);
  const get=(x,y)=>map.get(id(x,y))||0;
  function span(x,y,x1,c){for(let i=round(x);i<=round(x1);i++)put(i,y,c)}
  function line(ax,ay,bx,by,c){
    const n=max(1,Math.ceil(max(abs(bx-ax),abs(by-ay))));
    for(let k=0;k<=n;k++)put(ax+(bx-ax)*k/n,ay+(by-ay)*k/n,c);
  }
  function poly(points,c){
    let lo=min(...points.map(p=>p[1])),hi=max(...points.map(p=>p[1]));
    for(let y=Math.ceil(lo);y<=hi;y++){
      let xs=[];
      for(let i=0;i<points.length;i++){
        const [x1,y1]=points[i],[x2,y2]=points[(i+1)%points.length];
        if((y1>y)!==(y2>y))xs.push(x1+(y-y1)*(x2-x1)/(y2-y1));
      }
      xs.sort((a,b)=>a-b);
      for(let n=0;n<xs.length;n+=2)span(xs[n],y,xs[n+1],c);
    }
    for(let i=0;i<points.length;i++)line(...points[i],...points[(i+1)%points.length],c);
  }
  function ellipse(x,y,rx,ry,c){
    for(let j=Math.ceil(y-ry);j<=y+ry;j++){
      const w=rx*Math.sqrt(max(0,1-((j-y)/ry)**2));span(x-w,j,x+w,c);
    }
  }
  function outline(c,bold=false){
    for(const k of [...map.keys()]){
      for(const j of (bold?[-1,1,-1000,1000,999,1001,-999,-1001]:[-1,1,-1000,1000]))
        if(!map.has(k+j))map.set(k+j,c);
    }
  }
  function save(name,eye=0,far=-100,mouth=0){
    const X=[],Y=[];
    for(const k of map.keys()){X.push(k%1000-500);Y.push(floor(k/1000)-500)}
    const x0=min(...X),y0=min(...Y),x1=max(...X),y1=max(...Y);
    const w=x1-x0+1,h=y1-y0+1;
    assert(x0>=-128&&x0<128&&y0>=-128&&y1<240&&w<=240&&h<256);
    names.push(name);
    list.push([pixels.length,x0,y0,w,h,round(eye),round(far),round(mouth)]);
    for(let x=x0;x<=x1;x++)for(let y=y0;y<=y1;y++)pixels.push(get(x,y));
  }
  return {put,get,span,line,poly,ellipse,outline,save};
}
const dark=col('201134'),white=col('fffef0');
const fishColors=[
  colors('8c2831 d33a13 ef4e0e ff740a ff9322 ffc43e ffe581 fff7b0'),
  colors('811641 ae1850 e52962 fe4882 ff71a1 ff99ba ffc4d0 ffe3df'),
  colors('cc5720 ed8212 ffa90d ffc217 ffdf25 fffc5a fff79d ffffc7')
];
const bandWhite=colors('ca8aae f8cfc2 fff2ce fffff7');
const bandBlue=colors('142970 1a46aa 2867ef 349aff');
const finGold=colors('a33116 d45213 f1810b ffa50d ffbf12 ffdb44 fff688 fffcca');
const stroke=col('361231');
const steps=12,faces=4;
function fish(kind,phase,turn){
  // Projection of an ellipsoidal body. The fins keep their own hinges. On
  // a turn the far pectoral fin and the second eye come into view.
  const g=sheet(),[orange,pink,yellow]=[kind===0,kind===1,kind===2];
  const C=fishColors[kind],F=orange?finGold:C;
  const c=cos(turn*PI/2),z=sin(turn*PI/2);
  const s=sin(phase),arch=cos(phase);
  const a=[20,19,16][kind],b=[14,12,13][kind],front=[13,12,9][kind];
  const rx=hypot(c*a,z*front);
  const root=-a*c*.77,beat=sin(phase-.65),tail=sin(phase-1.15);
  const hinge=[-14,-14,-11][kind];
  const move=(x,y)=>{
    const u=clamp((hinge-x)/[22,27,17][kind],0,1);
    return [root+(x-hinge)*c*(1-.16*arch*arch)+u*1.65*z, y*(1+u*.10*beat)+u*(s*2+tail*2.8)+u*u*1.5*beat];
  };
  function fin(points,transform,shade,ribs=[]){
    const m=sheet();
    m.poly(points.map(p=>transform(...p)),1);
    for(const [u,v,d,e,colr] of ribs)m.line(...transform(u,v),...transform(d,e),colr+2);
    for(let y=-32;y<33;y++)for(let x=-49;x<33;x++){
      const v=m.get(x,y);
      if(!v)continue;
      const edge=!m.get(x-1,y)||!m.get(x,y-1)||!m.get(x+1,y)||!m.get(x,y+1);
      const rim=!m.get(x,y-2);
      g.put(x,y,edge?stroke:v>=2?F[v-2]:F[clamp(floor(shade(x,y)+(rim?1.4:0)),0,7)]);
    }
  }
  if(c>.1){
    const pts=orange?
      [[-11,-2],[-19,-5],[-24,-10],[-30,-10],[-34,-8],[-36,-4],[-36,3],[-34,7],[-29,10],[-24,9],[-19,5],[-11,3]]:
      pink?[[-12,-2],[-20,-9],[-23,-15],[-28,-19],[-34,-20],[-40,-19],[-36,-14],[-35,-10],[-38,-6],[-40,-3],[-39,0],[-34,2],[-39,5],[-39,9],[-36,13],[-35,17],[-37,21],[-30,20],[-25,17],[-22,12],[-19,6],[-12,3]]:
      [[-10,-1],[-17,-5],[-23,-10],[-28,-10],[-25,-5],[-24,0],[-26,6],[-29,10],[-23,10],[-17,6],[-10,2]];
    const ribs=orange?[[-18,-3,-31,-8,6],[-17,-2,-34,-5,3],[-17,0,-33,-1,5],[-21,2,-35,3,2],[-22,4,-32,7,3]]:
      pink?[[-19,-4,-32,-17,5],[-18,-4,-35,-10,2],[-18,-2,-37,-5,6],[-19,0,-35,1,1],[-19,2,-37,7,5],[-18,3,-34,13,2],[-20,5,-32,17,5]]:
      [[-13,0,-25,-6,2],[-14,1,-23,0,5],[-16,3,-25,7,2]];
    fin(pts,move,(x,y)=>3.8+sin(.84*y-.11*x+phase)*.7+sin(.24*x)-abs(y)*.037,ribs);
    if(yellow&&c>.67)for(let y=-14;y<15;y++)for(let x=-32;x<-21;x++)
      if(g.get(x,y)&&g.get(x,y)!==stroke&&x<=-24*c*(1-.16*arch*arch)-1)g.put(x,y,bandBlue[2]);
  }
  const crown=(x,y)=>[x*(.31+.69*c)+sin(phase+.15*y)*max(0,abs(y)-12)*.14,y+abs(x)*.04*arch];
  if(orange)fin([[-14,-7],[-13,-14],[-9,-18],[-5,-20],[1,-20],[5,-18],[8,-12],[10,-10]],crown,(x,y)=>2.8+1.7*sin((x+y*.45)*1.11)-.15*(y+11),[[-11,-14,-5,-18,6],[-7,-16,-2,-12,2],[0,-18,3,-14,5]]);
  if(pink)fin([[-15,-6],[-13,-11],[-9,-14],[-12,-19],[-7,-20],[1,-18],[7,-13],[11,-8]],crown,(x,y)=>3.2+1.2*sin(x*.32-y*1.2)-.12*(y+13),[[-8,-17,4,-13,6],[-9,-14,1,-12,2]]);
  if(yellow)fin([[-11,-4],[-9,-12],[-13,-20],[-21,-26],[-14,-26],[-5,-23],[4,-19],[12,-10],[14,-5]],crown,(x,y)=>3.7+1.1*sin(.38*x-y*1.34),[[-14,-24,3,-18,6],[-10,-20,4,-16,2],[-7,-17,5,-14,5]]);
  const underside=(x,y)=>[x*(.35+.65*c)+sin(phase+y*.26)*.24*max(0,y-10),y+.6*s];
  if(orange)fin([[-18,8],[-11,7],[1,10],[-6,16],[-10,17],[-15,16]],underside,()=>3.6);
  if(pink)fin([[-11,7],[0,9],[-4,15],[-12,17],[-9,12]],underside,(x,y)=>3.2+sin(x+y));
  if(yellow)fin([[-10,7],[-9,12],[-13,18],[-21,23],[-15,23],[-3,19],[7,14],[12,8]],underside,(x,y)=>3.7+sin(x*.55+y*1.15),[[-14,21,3,14,2],[-8,16,5,12,5]]);
  if(!yellow)fin([[0,9],[9,10],[6,16],[0,19],[0,15]],underside,()=>3.25);
  else fin([[2,10],[9,11],[3,20],[-4,26],[-1,18]],underside,()=>4.15);
  if(z>.45)fin([[4,-1],[12,0],[18,5+s*3],[17,8+s*2],[13,10+s*2],[6,8]],(x,y)=>[x*z,y],()=>4);
  // Body contour, folded stripes and rim light. u is distance along the
  // spine in the fish's own coordinates, q is distance down its belly.
  for(let y=-b;y<=b;y++)for(let x=-a-1;x<=a+1;x++){
    const q=(y+.2)/b;
    const east=1.0-.36*c*max(0,abs(q)-.26);
    const d=(x/(rx*(x>0?east:1)))**2+q*q;
    if(d>1.027)continue;
    const edge=d>.88||abs(y)>b-1;
    const backEdge=x<0&&abs(y)<4&&c>.65;
    if(edge&&!backEdge){g.put(x,y,stroke);continue}
    const u=x*c+Math.sqrt(max(0,1-d))*z*a;
    let v=4.2-1.7*q-.80*d;
    if(y<-b+3&&x>-11&&x<5)v+=1.7;
    if(y>b*.57+.085*x)v+=2.7;
    if(d>.72&&y>0)v-=1;
    let ink=C[clamp(floor(v),0,7)];
    if(orange){
      const f=u-1.45*q-5*q*q;
      if(abs(f+12.8)<2.40||abs(f+.5)<3.3){
        ink=bandWhite[y>7?1:y>3?2:3];
        if(abs(abs(f+.5)-3.27)<.65||abs(abs(f+12.8)-2.35)<.62)ink=bandWhite[y>4?0:2];
      }
    }
    if(pink){
      if(q>.52-.10*sin(x*.34)&&u>-12)ink=C[y<8?6:7];
      if(hypot(u+3,y+6)<3.12||hypot(u+10,y+2)<1.85)ink=white;
    }
    if(yellow){
      const f=u-2.6*q-4*q*q;
      if(abs(f+3.7)<2.9&&u<6)ink=bandBlue[y>8?0:y>4?1:y<-7?3:2];
    }
    if((x-6*c)**2+2.4*(y+b-4)**2<4&&y<-5&&ink===C[floor(v)])ink=C[6];
    g.put(x,y,ink);
  }
  // Near fin, intentionally independent of the tail and rising with a lag.
  const flap=sin(phase+1.13);
  const pect=(x,y)=>[x*(.8+.2*c)-8*z,y+(3-x)*.21*flap+z*(x+6)*.12];
  if(orange)fin([[3,3],[1,1],[-4,1],[-8,3],[-9,6],[-7,9],[-4,11],[1,10],[3,7]],pect,(x,y)=>3.9+1.5*sin(y*1.3+x*.4),[[-7,5,0,4,6],[-5,9,0,7,3]]);
  if(pink)fin([[5,3],[1,3],[-4,5],[-7,11],[-10,14],[-4,14],[1,12],[5,7]],pect,(x,y)=>3.4+1.3*sin((x+y*.7)*1.23),[[-6,13,1,6,5],[-2,12,2,8,2]]);
  if(yellow)fin([[2,3],[-2,2],[-8,4],[-7,8],[-3,9],[2,6]],pect,(x,y)=>4.3+1.1*sin((x+y*.55)*1.5));
  g.outline(dark);
  const e=[10.8,10.4,8.2][kind],frontEye=[7.5,7,5.3][kind];
  const eye=e*c+frontEye*z*(1-c*.52);
  const far=turn>=.75?round(e*c-frontEye*z):-100;
  const mouth=round([17.75,16.7,14][kind]*c);
  // Keep enough separation for two eyes during the last part of a turn.
  g.save('swim'+kind,eye,far,mouth);
}
for(let kind=0;kind<3;kind++){
  for(let i=0;i<steps;i++)fish(kind,i/steps*tau,0);
  for(let i=1;i<=faces;i++)fish(kind,.35+i*.92,i/faces);
}
// Sky and seabed. Different levels of clouds have separate drifting offsets.
const cloudInk=colors('5cb0fc 84c9ff a9dcff cdeaff e8f8ff ffffff');
function cloud(name,blobs,w){
  let g=sheet();
  for(const [x,y,r] of blobs){
    g.ellipse(x,y,r*1.16,r,cloudInk[1]);
    g.ellipse(x-r*.06,y-1,r*1.055,r*.93,cloudInk[2]);
    g.ellipse(x-r*.09,y-r*.2,r*.98,r*.77,cloudInk[3]);
    g.ellipse(x-r*.13,y-r*.32,r*.94,r*.65,cloudInk[4]);
    g.ellipse(x-r*.19,y-r*.44,r*.84,r*.53,cloudInk[5]);
  }
  // The lower sunlit rolls cast short blue shadows across the cloud bank.
  if(w>=60)for(const [x,y,r] of [[3,-12,10],[15,-14,7],[24,-8,9],[36,-11,7],[44,-8,6],[55,-5,6],[64,-3,4]]){
    g.ellipse(x,y,r*1.16,r,cloudInk[1]);
    g.ellipse(x-.6,y-1,r*1.09,r*.91,cloudInk[2]);
    g.ellipse(x-1,y-r*.29,r*.98,r*.76,cloudInk[3]);
    g.ellipse(x-r*.12,y-r*.47,r*.84,r*.54,cloudInk[5]);
  }
  const shape=sheet();
  for(let x=0;x<w;x++){
    let edge=0;
    for(let y=-54;y<=0;y++){
      let v=g.get(x,y);
      if(v)edge=1;
      if(!edge)continue;
      if(!v)v=cloudInk[1];
      if(y>=-4)v=cloudInk[min(5,max(0,floor((-y+sin(x*.25)*.38)*.65)))];
      shape.put(x,y,v);
    }
  }
  shape.span(0,0,w+5,cloudInk[3]);shape.span(w-12,-1,w+2,cloudInk[4]);
  shape.span(w-15,-2,w-6,cloudInk[5]);shape.save(name);
}
cloud('cloudL',[[0,-9,14],[14,-19,12],[26,-24,15],[38,-19,11],[50,-16,10],[60,-9,7],[70,-6,8],[78,-3,4],[87,-3,6],[92,0,3]],98);
cloud('cloudR',[[0,-24,17],[15,-20,13],[25,-15,10],[34,-19,8],[42,-12,7],[54,-6,6],[61,-2,4]],66);
cloud('wisp',[[4,-2,3],[9,-3,5],[16,-2,3],[22,-1,2]],27);
const coast=colors('ffe793 fff6bd ffe16a ffd345 f9bc29 f4a227 e88723 d57324 c25518');
const flats=colors('ba6040 8a4945 645368 696689 8686b0 a4a7ca c6ccea e2ebfb');
function beach(){
  const g=sheet(),ridge=(x)=>round(4*sin(.047*x-2.4)+2*sin(.114*x)+1.2*cos(.199*x+.13));
  for(let x=0;x<240;x++){
    for(let y=197+ridge(x);y<240;y++){
      const d=y-197-ridge(x);
      const s=y+sin(x*.108+.6)*2.2+cos(x*.144+y*.14)*1.3+sin(x*.38)*.65;
      let v=d<2?1:d<4?2:d<7?3:d<10?4:3;
      if(d>8&&s<231){
        let n=sin(x*.08+y*.7)+cos(x*.054-y*.68)+.32*sin(x*.26+y*.62);
        v=n>1.47?1:n>.74?2:n<-.86?4:3;
        if(y>224&&n<-.8)v=5;
      }
      if(s>=229)v=s<232?4:s<235?5:s<239?6:7;
      if(rand()<.025)v=clamp(v+(rand()>.5?1:-1),1,7);
      g.put(x,y,coast[v]);
    }
  }
  for(let i=0;i<86;i++){
    let x=floor(rand()*236),y=209+floor(rand()*29);
    g.span(x,y,x+floor(rand()*3),y>230?coast[5+floor(rand()*3)]:coast[rand()<.54?2:4]);
  }
  function pebble(x,y,s,c=0){
    g.ellipse(x+1,y,s*1.2,2,coast[5]);g.ellipse(x,y-1,s+1,2,flats[1]);
    g.poly([[-1,0],[-.94,-.4],[-.45,-.83],[0,-.95],[.56,-.74],[1,-.2],[1,0]].map(([u,v])=>[x+u*s,y+v*s]),flats[3+c]);
    g.ellipse(x-1,y-.55*s,s*.6,s*.28,flats[4+c]);
    g.ellipse(x-s*.32,y-s*.59,s*.36,s*.15,flats[5+c]);
    g.span(x-s*.45,y-s*.74,x-s*.24,flats[6+c]);
    g.span(x-s*.9,y,x+s,flats[2]);
  }
  pebble(14,225,4);pebble(53,227,6);pebble(162,221,8,1);pebble(216,225,5);
  const pink=colors('923335 d94650 ee6076 fa8193 ffacbb ffd8ca fff3db');
  const shell=colors('94442b c76438 e18d59 f0b375 ffd597 ffe4b7 fff7db');
  const sh=sheet();
  g.ellipse(34,221,15,2.6,coast[5]);
  for(let j=-3;j<=3;j++){
    const u=j*.335;
    let x=32+sin(u)*11,y=218-cos(u)*12;
    sh.poly([[30,220],[x-3,y],[x+3,y],[34,220]],pink[3]);
    sh.ellipse(x,y,3.28,3.4,pink[4]);
  }
  for(let j=-3;j<=3;j++){
    const u=j*.335,x=32+sin(u)*12,y=218-cos(u)*13;
    sh.line(32,219,x,y,pink[1]);sh.line(33,218,x+1,y,pink[5]);
    sh.line(x,y,x+1,y+1,pink[6]);
  }
  sh.span(28,220,36,pink[1]);sh.outline(pink[0]);
  for(let y=197;y<=222;y++)for(let x=15;x<49;x++)if(sh.get(x,y))g.put(x,y,sh.get(x,y));
  g.ellipse(193,218,16,3,coast[5]);
  g.ellipse(192,213,12,6,shell[0]);
  for(let i=3;i>=0;i--){
    let x=186+4*i,y=211-i;
    g.ellipse(x,y,8.6,8.8,shell[0]);
    g.ellipse(x+.6,y-1,7.8,7.8,shell[3]);
    g.ellipse(x+.5,y-2,7.2,7,shell[5]);
    g.ellipse(x-.8,y-3,5.8,6,shell[2]);
    g.ellipse(x+.5,y-4,5,4,shell[6]);
  }
  g.ellipse(186,211,7.3,7,shell[4]);
  for(let i=0;i<109;i++){
    let t=i*.104,r=7.27-i*.060,x=186+cos(t)*r,y=211+sin(t)*r;
    g.put(x,y+1,shell[3]);g.put(x,y,shell[1]);
  }
  g.save('seabed');
}
beach();

assert(pal.length<=256);
const rows=(array,n)=>Array.from({length:Math.ceil(array.length/n)},(_,i)=>'  '+array.slice(i*n,i*n+n).join(',')+',').join('\n');
const header=[
  '// Generated by tools/pixel-art.cjs. Edit the control points there.',
  '#pragma once','#include <stdint.h>','namespace motion::pixelArt {',
  'struct Stamp {uint32_t offset;int16_t x,y;uint8_t width,height;int8_t eye,far,mouth;};',
  'constexpr int strokes='+steps+',turns='+faces+',perFish=strokes+turns;',
  'constexpr uint16_t palette[]={',rows(pal,16),'};',
  'constexpr Stamp fish[]={',...list.slice(0,(steps+faces)*3).map(a=>'  {'+a.join(',')+'},'),'};',
  ...list.slice((steps+faces)*3).map((a,i)=>'constexpr Stamp '+names[(steps+faces)*3+i]+'={'+a.join(',')+'};'),
  'alignas(4) constexpr uint8_t dots[]={',rows(pixels,32),'};','}',''
].join('\n');
const output=path.resolve(__dirname,'../PixelArt.h');
if(process.argv.includes('--check'))assert(fs.readFileSync(output,'utf8').replace(/\r\n/g,'\n')===header);
else if(!fs.existsSync(output)||fs.readFileSync(output,'utf8')!==header)fs.writeFileSync(output,header);
console.log('Lagoon art',list.length,'objects / poses,',pixels.length,'indices,',pal.length,'colors');
for(let k=0;k<3;k++)console.log('species',k,'side / front',list[k*16],list[k*16+15]);
