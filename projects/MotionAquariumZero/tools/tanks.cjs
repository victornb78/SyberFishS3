'use strict';
// Render the three complete engines under identical 200 Hz sensor input.
// The labels sit outside each 240x240 view. The views themselves are unedited.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const sharp=require('sharp'),{chromium}=require('playwright');
const Sim=require('./Simulator.js');
const root=path.resolve(__dirname,'../../..');
const dir=path.join(root,'outputs/motion-aquarium'),tmp=path.join(root,'.build/motion-tests');
const bytes=fs.readFileSync(path.join(tmp,'aquarium.wasm'));
const width=752,height=284,header=36,size=width*height*3;
const delay=50,n=24000/delay;
const tracks=['reef','symbol','pixel'].map((id,i)=>{
  const s=new Sim(bytes,[245,182142,872031][i]);s.request('/api/scene',{id});
  s.step([16000,750,650][i]);return s;
});
function sample(s,t){
  if(t===0)s.trigger('wave');
  if(t<=1700)s.setAxis(.29*Math.sin(t*2*Math.PI/1700),0);
  if(t===2400)s.trigger('tap');
  if(t===7800)s.trigger('storm');
  if(t===15500)s.trigger('spin');
  s.step(50);
}

async function headers(){
  const exe=process.env.EDGE_PATH||'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe';
  const browser=await chromium.launch(fs.existsSync(exe)?{executablePath:exe,headless:true}:{headless:true});
  try{
    const page=await browser.newPage();
    const rows=await page.evaluate(({width,header})=>{
      const c=document.createElement('canvas');c.width=width;c.height=header;
      const ctx=c.getContext('2d');
      return ['轻晃与倾斜','轻敲喂食','海底海啸','回游','旋转一圈','漩涡','恢复巡游'].map(stage=>{
        ctx.fillStyle='#0b1522';ctx.fillRect(0,0,width,header);
        ctx.textBaseline='middle';
        ['荧光鱼缸','符号鱼缸','像素小鱼'].forEach((s,i)=>{
          const x=8+i*248;
          ctx.fillStyle=['#56e4e1','#88bbff','#f9a5ce'][i];
          ctx.beginPath();ctx.arc(x+6,19,3,0,Math.PI*2);ctx.fill();
          ctx.fillStyle='#edf7ff';ctx.font='600 14px "Microsoft YaHei",sans-serif';
          ctx.textAlign='left';ctx.fillText(s,x+17,19);
          ctx.font='12px "Microsoft YaHei",sans-serif';ctx.textAlign='right';
          ctx.fillStyle='#a4bbcf';ctx.fillText(stage,x+236,19);
        });
        return c.toDataURL('image/png').split(',')[1];
      });
    },{width,header});
    return Promise.all(rows.map(row=>sharp(Buffer.from(row,'base64')).removeAlpha().raw().toBuffer()));
  }finally{await browser.close()}
}
(async()=>{
  const labels=await headers();
  const file=path.join(dir,'tanks.gif');
  const data=Buffer.allocUnsafe(n*size),background=Buffer.alloc(size);
  background.fill(Buffer.from([11,21,34]));
  for(let k=0;k<n;k++){
    const t=k*delay,first=k*size;
    background.copy(data,first);
    const stage=t<2400?0:t<7800?1:t<13100?2:t<15500?3:t<16550?4:t<22550?5:6;
    labels[stage].copy(data,first);
    for(let j=0;j<3;j++){
      const s=tracks[j];sample(s,t);
      if(t===2750)assert.equal(s.state().food,8);
      if(t===7600)assert.equal(s.state().meals,8);
      if(t===9000)assert(s.state().storm);
      if(t===18000)assert(s.state().spin);
      if(t===23500)assert(!s.state().storm&&!s.state().spin);
      const img=s.rgba();
      for(let y=0,src=0;y<240;y++){
        let dst=first+((y+header)*width+8+j*248)*3;
        for(let x=0;x<240;x++){
          data[dst++]=img[src++];data[dst++]=img[src++];data[dst++]=img[src++];src++;
        }
      }
    }
  }
  fs.mkdirSync(dir,{recursive:true});
  await sharp(data,{raw:{width,height:height*n,pageHeight:height,channels:3}})
    .gif({loop:0,delay:Array(n).fill(delay),effort:5,colours:256,dither:.03,interFrameMaxError:2,keepDuplicateFrames:true}).toFile(file);
  const m=await sharp(file,{animated:true}).metadata();
  assert(m.width===width&&m.pageHeight===height&&m.pages===n&&m.delay.every(d=>d===delay));
  const samples=[8,78,183,278,390,475];
  const sheet=await sharp(file,{animated:true}).removeAlpha().raw().toBuffer();
  const cuts=samples.map(k=>sheet.subarray(k*size,(k+1)*size));
  await sharp(Buffer.concat(cuts),{raw:{width,height:height*cuts.length,channels:3}}).png().toFile(path.join(tmp,'tanks-samples.png'));
  console.log('Tanks OK',n,'frames',m.width,m.pageHeight,m.delay.reduce((a,b)=>a+b,0),'ms',fs.statSync(file).size,'bytes');
})().catch(e=>{console.error(e);process.exitCode=1});
