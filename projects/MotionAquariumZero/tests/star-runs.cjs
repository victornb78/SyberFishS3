'use strict';
const assert=require('node:assert/strict');
const fs=require('node:fs'),path=require('node:path');
const Simulator=require('../tools/Simulator.js');
const bytes=fs.readFileSync(path.resolve(__dirname,'../../../.build/motion-tests/aquarium.wasm'));
const sim=new Simulator(bytes,732001);
const q=sim.core.goal;
let minDist=1e6,longest=0,hits=0,time=0;
let previous='',completions=0;
const expected=200;
for(let round=0;round<expected;round++){
  const state=sim.request('/api/game',{action:round?'restart':'start'});
  assert.equal(state.score,0);
  assert.equal(state.game,'stars');
  const stars=[];
  for(let i=0;i<5;i++){
    const x=q(10+3*i),y=q(11+3*i);
    assert.ok(x>=26&&x<=214&&y>=24&&y<=176);
    assert.ok(Math.hypot(x-120,y-106)>32);
    for(const [a,b] of stars)minDist=Math.min(minDist,Math.hypot(x-a,y-b));
    stars.push([x,y]);assert.equal(q(12+i*3),0);
  }
  assert.notEqual(previous,JSON.stringify(stars));previous=JSON.stringify(stars);
  sim.step(300);
  assert.equal(q(4),0);
  sim.autoplay=true;
  const start=sim.t;
  let score=0,remaining=new Set([0,1,2,3,4]);
  while(sim.t-start<20000&&score<5){
    sim.step([20,40,80,105,120][round%5]);
    assert.ok(q(0)>=23&&q(0)<=217&&q(1)>=19&&q(1)<=193);
    let removed=0;
    for(let i=0;i<5;i++){
      const gone=q(12+3*i);
      if(!remaining.has(i))assert.equal(gone,1);
      if(gone&&remaining.delete(i)){
        const [sx,sy]=stars[i];
        // Allow for movement since contact in long desktop frames.
        assert.ok(Math.hypot(q(0)-sx,q(1)-sy)<=25);
        hits++;removed++;
      }
    }
    assert.equal(q(4),score+removed);
    score=q(4);
    assert.equal(q(9),0);
  }
  const elapsed=sim.t-start;
  longest=Math.max(elapsed,longest);time+=elapsed;
  assert.equal(score,5,'No whale at round '+round);
  assert.equal(remaining.size,0);assert.ok(sim.state().won);
  sim.step(1800);sim.rgba();assert.ok(q(5)>=1.79);
  assert.equal(sim.state().resting,false);
  completions++;
}
assert.ok(minDist>32);
sim.step(110000);
assert.equal(sim.state().won,true);
assert.equal(sim.state().resting,false);
sim.request('/api/game',{action:'stop'});
assert.equal(sim.state().score,0);
assert.equal(sim.state().game,'off');
console.log({completions,hits,minDist,longest,average:time/completions});
