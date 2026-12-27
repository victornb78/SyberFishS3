'use strict';
const sharp=require('sharp');
const fs=require('node:fs'),path=require('node:path');
const Simulator=require('../tools/Simulator.js');
const out=path.resolve(__dirname,'../../../.build/motion-tests');
const bytes=fs.readFileSync(path.join(out,'aquarium.wasm'));
const s=new Simulator(bytes,171717);
const snaps=[];
const raw={width:240,height:240,channels:4};
function snap(name){
  const input=Buffer.from(s.rgba());
  let i=snaps.length;
  snaps.push({input,raw,left:8+(i%4)*248,top:8+Math.floor(i/4)*248});
  console.log(name,s.state().score,s.state().storm,s.state().resting);
  return sharp(input,{raw}).png().toFile(path.join(out,name+'.png'));
}
(async()=>{
  s.step(800);await snap('reef');
  s.setAxis(.30,0);s.step(1300);await snap('lean');
  s.setAxis(0,0);s.step(1200);s.trigger('storm');s.step(2090);await snap('surge');
  s.step(6000);s.trigger('sleep');s.step(7000);await snap('sleep');
  s.request('/api/game',{action:'start'});s.step(40);await snap('game');
  s.autoplay=true;
  for(let i=0;i<400&&s.core.goal(4)<1;i++)s.step(40);
  s.step(180);await snap('contact');
  for(let i=0;i<400&&s.core.goal(4)<5;i++)s.step(40);
  s.step(520);await snap('finale');s.step(1200);await snap('whale');
  s.request('/api/game',{id:'sand',action:'start'});s.step(60);await snap('sand-start');
  s.step(8500);await snap('sand-fall');s.step(21000);await snap('sand-end');
  s.setAxis(.30,-.26);s.step(7000);await snap('sand-turn');
  s.setAxis(0,0);s.step(2400);s.request('/api/game',{id:'neptune',action:'start'});s.step(250);await snap('neptune');
  s.setAxis(-.38,.45);s.step(2300);await snap('orbit1');s.setAxis(.27,-.35);s.step(2100);await snap('orbit2');s.setAxis(0,.19);s.step(8000);await snap('orbit3');
  await sharp({create:{width:1000,height:1000,channels:4,background:'#192334'}}).composite(snaps).png().toFile(path.join(out,'gallery.png'));
})().catch(e=>{console.error(e);process.exitCode=1});
