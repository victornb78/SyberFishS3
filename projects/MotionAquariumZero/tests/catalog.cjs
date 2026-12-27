'use strict';
const assert=require('node:assert/strict'),path=require('node:path'),fs=require('node:fs');
const Simulator=require('../tools/Simulator.js');
const root=path.resolve(__dirname,'../../..');
const bytes=fs.readFileSync(path.join(root,'.build/motion-tests/aquarium.wasm'));
const sim=new Simulator(bytes,9177);
const scene=id=>sim.request('/api/scene',{id});
const game=(id,action='start')=>sim.request('/api/game',{id,action});
const toggle=(key,on)=>sim.request('/api/settings',{key,enabled:on?1:0});
const draw=()=>{sim.core.frame();return sim.pixels};
const ids=['reef','symbol','pixel'];
assert.throws(()=>scene('chase'),/invalid_argument/);
assert.equal(sim.state().scene,'reef');
for(const id of ids){
  scene(id);sim.step(650);
  assert.equal(sim.state().scene,id);
  assert.equal(sim.state().game,'off');
  sim.trigger('tap');sim.step(400);
  assert.equal(sim.state().food,8);
  const before=sim.state().meals;
  for(const play of ['stars','sand','neptune']){
    const s=game(play);
    assert.equal(s.scene,id);assert.equal(s.game,play);assert.equal(s.food,0);
    assert.throws(()=>sim.request('/api/feed'),/busy/);
    sim.setAxis(.32,-.13);sim.trigger('storm');sim.step(1210);draw();
    assert.equal(sim.state().storm,false);
    assert.equal(sim.state().meals,before);
    assert.equal(game(play,'restart').game,play);
    const back=sim.request('/api/game',{action:'stop'});
    assert.equal(back.scene,id);assert.equal(back.game,'off');assert.equal(back.food,8);
  }
  sim.step(13500);
  assert(sim.state().meals>before);assert.equal(sim.state().food,0);
  sim.setAxis(.45,0);sim.step(1500);
  assert(sim.state().tiltX>20);draw();
  sim.setAxis(0,0);sim.step(900);sim.trigger('wave');sim.step(135);
  assert.equal(sim.state().storm,false);assert.equal(sim.state().food,0);
  sim.step(600);sim.trigger('spin');sim.step(1400);draw();
  assert.equal(sim.state().spin,true);sim.step(6300);
  assert.equal(sim.state().spin,false);
  sim.request('/api/feed');sim.step(80);
  sim.trigger('storm');sim.step(540);
  assert.equal(sim.state().storm,true);assert.equal(sim.state().canFeed,false);
  assert.equal(sim.state().food,0);assert.throws(()=>sim.request('/api/feed'),/busy/);
  sim.step(7100);draw();assert(sim.state().canFeed);
  sim.step(96000);assert(sim.state().resting);draw();
  sim.setAxis(-.21,.05);sim.step(880);assert(!sim.state().resting);
  sim.setAxis(0,0);sim.step(600);
  toggle('tsunami',false);sim.trigger('storm');sim.step(1800);assert(!sim.state().storm);
  toggle('tsunami',true);
  console.log(id,'IMU + play isolation + clock + wake OK');
}
let cases=0;
for(const from of ids)for(const to of ids){
  if(from===to)continue;
  for(let phase=380;phase<1100;phase+=15){
    scene(from);sim.step(600);sim.trigger('storm');sim.step(phase);
    scene(to);sim.trigger('tap');sim.step(470);
    assert.equal(sim.state().food,8,'Starting from '+from+' storm at '+phase+' ms');
    cases++;
  }
}
assert.equal(cases,288);
console.log('Tap after changing tanks OK across '+cases+' transitions');
