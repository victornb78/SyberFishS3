'use strict';
// The reef and its three game views are drawn in real time.
const sharp=require('sharp');
const fs=require('node:fs'),path=require('node:path');
const Simulator=require('./Simulator.js');
const root=path.resolve(__dirname,'../../..');
const tmp=path.join(root,'.build/motion-tests'),out=path.join(root,'outputs/motion-aquarium');
const wasm=fs.readFileSync(path.join(tmp,'aquarium.wasm'));
const effects=process.argv.includes('--effects');
const tanks=[effects?245:171717,182143,872031,1284].map(seed=>new Simulator(wasm,seed));
const [reef,game,sand,neptune]=tanks;
// Start on a patrol with all four animals visible and room to see both dives.
if(effects)reef.step(16000);
game.request('/api/game',{action:'start'});
sand.request('/api/game',{id:'sand',action:'start'});
neptune.request('/api/game',{id:'neptune',action:'start'});
const views=effects?[reef,sand]:tanks;
const width=498,height=effects?252:498,n=200,delay=effects?50:80;
const data=Buffer.alloc(width*height*3*n);
const bg=Buffer.alloc(width*height*3);
bg.fill(Buffer.from([13,27,42]));
let storm=false,asleep=false;
function overview(frame,t){
  if(t<2.24)reef.setAxis(.30*Math.sin(2*Math.PI*t/2.24),0);
  else reef.setAxis(0,0);
  if(frame===30)reef.trigger('storm');
  if(frame===126)reef.trigger('sleep');
  if(frame===11)game.autoplay=true;
  if(t>4.5&&t<=8.5)sand.setAxis(.22,.1);
  else if(t>8.5&&t<=13.5)sand.setAxis(-.31,.12);
  else if(t>13.5)sand.setAxis(-.16,-.33);
  const theta=t*Math.PI/5;
  neptune.setAxis(-.34*Math.sin(theta),.32*Math.sin(.86*theta+.23));
}
function closeup(frame,t){
  if(frame===28)reef.trigger('storm');
  if(t<4.2)sand.setAxis(0,0);
  else if(t<7)sand.setAxis(.32,.08);
  else if(t<9.5)sand.setAxis(-.22,-.25);
  else sand.setAxis(0,0);
}
for(let frame=0;frame<n;frame++){
  const t=frame*delay/1000,offset=frame*width*height*3;
  bg.copy(data,offset);
  if(effects)closeup(frame,t);else overview(frame,t);
  views.forEach((s,index)=>{
    s.step(delay);
    const src=s.rgba();
    const ox=6+246*(index%2),oy=6+246*(index>>1);
    for(let y=0;y<240;y++){
      let at=offset+((oy+y)*width+ox)*3;
      for(let x=0,i=y*960;x<240;x++,i+=4){
        data[at++]=src[i];data[at++]=src[i+1];data[at++]=src[i+2];
      }
    }
  });
  storm=storm||reef.state().storm;
  asleep=asleep||reef.state().resting;
}
if(!storm||(!effects&&(!asleep||!game.state().won)))throw Error('Missing demo beat');
(async()=>{
  const file=path.join(out,effects?'effects.gif':'motions.gif');
  const image=sharp(data,{raw:{width,height:height*n,pageHeight:height,channels:3}});
  await image.gif({loop:0,delay:Array(n).fill(delay),effort:5,colours:effects?256:192,dither:.06,interFrameMaxError:effects?2:5,keepDuplicateFrames:true}).toFile(file);
  let m=await sharp(file,{animated:true}).metadata();
  console.log(m.pages,m.width,m.pageHeight,m.delay.reduce((x,y)=>x+y,0),fs.statSync(file).size);
  if(m.pages!==n||m.width!==width||m.pageHeight!==height||m.delay.some(d=>d!==delay))throw Error('Bad animation');
  for(const page of (effects?[20,47,68,89,124,151,158,193]:[14,56,94,193]))await sharp(file,{page}).png().toFile(path.join(tmp,(effects?'pair-':'sample-')+page+'.png'));
  if(effects){
    const size=width*height*3;
    await sharp(data.subarray(68*size,69*size),{raw:{width,height,channels:3}}).png().toFile(path.join(out,'effects.png'));
    // Resize individual frames before stacking; a square crop of a raw
    // multi-page strip can otherwise discard all but the middle frame.
    const reefOnly=Buffer.alloc(360*360*3*n);
    for(let i=0;i<n;i++){
      const raw=data.subarray(i*size,(i+1)*size);
      const enlarged=await sharp(raw,{raw:{width,height,channels:3}}).extract({left:6,top:6,width:240,height:240})
        .resize(360,360).raw().toBuffer();
      enlarged.copy(reefOnly,i*360*360*3);
    }
    const solo=path.join(out,'shelter.gif');
    await sharp(reefOnly,{raw:{width:360,height:360*n,pageHeight:360,channels:3}})
      .gif({loop:0,delay:Array(n).fill(delay),effort:6,colours:256,dither:.03,interFrameMaxError:2,keepDuplicateFrames:true}).toFile(solo);
    const check=await sharp(solo,{animated:true}).metadata();
    if(check.pages!==n||check.width!==360||check.pageHeight!==360||check.delay.some(d=>d!==delay))throw Error('Bad shelter animation');
    console.log('Reef only',check.pages,check.width,check.pageHeight,n*delay,fs.statSync(solo).size);
  }
})().catch(e=>{console.error(e);process.exitCode=1});
