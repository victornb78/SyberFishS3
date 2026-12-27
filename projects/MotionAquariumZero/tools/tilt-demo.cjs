'use strict';
// Synchronized 240 × 240 program frames. The three instances get the same IMU data.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const sharp=require('sharp'),Sim=require('./Simulator.js');
const root=path.resolve(__dirname,'../../..'),tmp=path.join(root,'.build/motion-tests');
const dir=path.join(root,'outputs/motion-aquarium'),bytes=fs.readFileSync(path.join(tmp,'aquarium.wasm'));
const step=50,n=210,width=728,height=240,stride=width*height*3;
const tanks=['reef','symbol','pixel'].map((id,i)=>{
  const s=new Sim(bytes,[245,182142,73321][i]);
  s.request('/api/scene',{id});s.step([16000,750,2500][i]);
  assert.equal(s.state().scene,id);
  return s;
});
function ease(x){return .5-.5*Math.cos(Math.PI*Math.min(1,Math.max(0,x)))}
function lean(t){return .43*(ease((t-600)/1100)-2*ease((t-3650)/2200)+ease((t-8030)/1320))}
async function render(){
  fs.mkdirSync(dir,{recursive:true});
  const data=Buffer.allocUnsafe(stride*n);
  data.fill(Buffer.from([23,44,64]));
  for(let k=0;k<n;k++){
    const t=k*step;
    tanks.forEach((s,j)=>{
      s.setAxis(lean(t),0);
      s.step(step);
      const v=s.state();
      assert(!v.storm&&!v.resting&&!v.spin&&v.game==='off');
      if(k===55)assert(v.tiltX>20);
      if(k===136)assert(v.tiltX<-20);
      if(k===209)assert(Math.abs(v.tiltX)<=1);
      const image=s.rgba(),tile=k*stride+3*j*244;
      for(let y=0,src=0;y<240;y++){
        let dst=tile+3*y*width;
        for(let x=0;x<240;x++){
          data[dst++]=image[src++];data[dst++]=image[src++];data[dst++]=image[src++];src++;
        }
      }
    });
  }
  const file=path.join(dir,'water-tilt.gif');
  await sharp(data,{raw:{width,height:height*n,pageHeight:height,channels:3}})
    .gif({loop:0,delay:Array(n).fill(step),effort:5,colours:256,dither:0,interFrameMaxError:1,keepDuplicateFrames:true}).toFile(file);
  const m=await sharp(file,{animated:true}).metadata();
  assert(m.width===width&&m.pageHeight===height&&m.pages===n&&m.delay.every(t=>t===step));
  for(const [page,tag] of [[55,'r'],[136,'l']]){
    await sharp(file,{page}).png().toFile(path.join(tmp,'tilt-'+tag+'.png'));
  }
  console.log('Tilt OK',n,'frames',m.width,m.pageHeight,n*step,'ms',fs.statSync(file).size,'bytes');
}
render().catch(e=>{console.error(e);process.exitCode=1});
