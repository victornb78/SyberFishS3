'use strict';
// Record the same RGB565 framebuffer as the S3 would push to the display.
// All effects use the 200 Hz sensor adapter. Only the 90s idle wait is skipped.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const sharp=require('sharp'),Simulator=require('./Simulator.js');
const root=path.resolve(__dirname,'../../..'),tmp=path.join(root,'.build/motion-tests');
const dest=path.join(root,'outputs/motion-aquarium'),file=path.join(dest,'pixel-fish.gif');
const wasm=fs.readFileSync(path.join(tmp,'aquarium.wasm'));
const delay=50,n=670,width=480,height=480,size=width*height*3;
function act(s,t){
  if(t===1250)s.trigger('wave');
  if(t>=1500&&t<=3250)s.setAxis(Math.sin((t-1500)*Math.PI/875)*.36,0);
  if(t===3950)s.trigger('tap');
  if(t===9200)s.trigger('storm');
  if(t===16400)s.trigger('spin');
  if(t===24000)s.trigger('sleep');
  if(t===31000)s.setAxis(-.23,0);
  if(t===31500)s.setAxis(0,0);
}
(async()=>{
  const sim=new Simulator(wasm,171717);
  sim.request('/api/scene',{id:'pixel'});
  const raw=Buffer.allocUnsafe(n*size);
  for(let k=0;k<n;k++){
    const t=k*delay;
    act(sim,t);sim.step(delay);
    const v=sim.state();assert.equal(v.scene,'pixel');
    if(t===1850)assert(v.tiltX>12);
    if(t===2700)assert(v.tiltX< -12);
    if(t===4250)assert.equal(v.food,8);
    if(t===9050)assert.equal(v.meals,8);
    if(t===10600)assert(v.storm);
    if(t===16400)assert(!v.storm);
    if(t===19000)assert(v.spin);
    if(t===23900)assert(!v.spin);
    if(t===30000)assert(v.resting);
    if(t===32200)assert(!v.resting);
    const frame=sim.rgba();
    // Each LCD pixel covers an exact 2x2 block, no interpolation.
    let dst=k*size,src=0;
    for(let y=0;y<240;y++){
      const row=dst;
      for(let x=0;x<240;x++,src+=4){
        for(let a=0;a<2;a++){
          raw[dst++]=frame[src];raw[dst++]=frame[src+1];raw[dst++]=frame[src+2];
        }
      }
      raw.copy(raw,dst,row,dst);dst+=width*3;
    }
  }
  fs.mkdirSync(dest,{recursive:true});
  sharp.concurrency(3);
  await sharp(raw,{raw:{width,height:height*n,pageHeight:height,channels:3}})
    .gif({loop:0,delay:Array(n).fill(delay),effort:4,colours:256,dither:0,interFrameMaxError:1,keepDuplicateFrames:true}).toFile(file);
  const m=await sharp(file,{animated:true}).metadata();
  assert(m.width===width&&m.pageHeight===height&&m.pages===n&&m.delay.every(t=>t===delay));
  // Read checkpoints from the exported animation, including transitions.
  const small=await sharp(file,{animated:true}).resize(240,240,{kernel:'nearest'}).removeAlpha().raw().toBuffer();
  assert.equal(small.length,n*240*240*3);
  const samples=[0,37,54,91,105,137,210,242,290,324,360,421,479,528,613,648];
  const panel=samples.map((frame,i)=>({
    input:small.subarray(frame*172800,(frame+1)*172800),raw:{width:240,height:240,channels:3},left:i%4*242,top:Math.floor(i/4)*242
  }));
  await sharp({create:{width:966,height:966,channels:3,background:'#172f42'}}).composite(panel).png().toFile(path.join(tmp,'pixel-samples.png'));
  console.log('Pixel GIF verified',m.pages,'frames',width,height,n*delay,'ms',fs.statSync(file).size,'bytes');
})().catch(e=>{console.error(e);process.exitCode=1});
