'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const {pathToFileURL}=require('node:url'),{chromium}=require('playwright');
const root=path.resolve(__dirname,'../../..');
const base=path.join(root,'outputs/motion-zero-eco/index.html');
const bytes=fs.readFileSync(path.join(root,'.build/motion-zero-eco-preview/eco.wasm'));
const out=path.resolve(process.argv[2]||path.join(root,'.build/motion-zero-eco-preview'));
fs.mkdirSync(out,{recursive:true});
function simulate(){
  const Sim=require('../../MotionAquariumZero/tools/Simulator.js');
  const create=new Function('Simulator',fs.readFileSync(path.join(__dirname,'../tools/EcoSimulator.js'),'utf8')+'\nreturn EcoSimulator;');
  const Eco=create(Sim);
  // Drive the exported WASM entry with raw converted GY-521 data, independent
  // of the preview's pointer adapter, and read the actual fish position.
  for(const [x,y] of [[1,0],[-1,0],[0,1],[0,-1]]){
    const sim=new Eco(bytes,1408);
    sim.request('/api/game',{action:'start',id:'stars'});
    const e=sim.core;
    const dx=e.goal(0),dy=e.goal(1);
    for(let j=0;j<120;j++){
      e.mountedReading(x*.3,-y*.3,Math.sqrt(.91),0,0,0);
      e.ecoAdvance(5);
    }
    assert((e.goal(0)-dx)*x+(e.goal(1)-dy)*y>28);
    assert(sim.state().tiltX*x+sim.state().tiltY*y>12);
  }
  for(const [sign,seq] of [[1,['reef','symbol','pixel','reef']],[-1,['reef','pixel','symbol','reef']]]){
    const s=new Eco(bytes,11);
    for(let i=0;i<3;i++){
      s.setAxis(0,0);s.step(650);s.setAxis(sign*.6,0);
      s.step(1920);assert.equal(s.state().scene,seq[i]);
      s.step(500);assert.equal(s.state().scene,seq[i+1]);
      s.step(2480);assert.equal(s.state().scene,seq[i+1]);assert.equal(s.core.hotspotCount(),i);
      s.step(800);assert.equal(s.core.hotspotCount(),i+1);s.step(7100);
      assert.equal(s.core.hotspotCount(),i+1);assert.equal(s.state().scene,seq[i+1]);
    }
    for(const game of ['stars','sand','neptune']){
      s.request('/api/game',{id:game,action:'start'});s.step(750);
      s.setAxis(.6*sign,0);s.step(3400);assert.equal(s.state().game,game);assert.equal(s.state().scene,'reef');
      assert.equal(s.request('/api/game',{action:'stop'}).scene,'reef');
      s.setAxis(.6*sign,0);s.step(3100);assert.equal(s.state().scene,'reef');
    }
  }
  const s=new Eco(bytes,732001);
  for(let i=0;i<200;i++){
    s.request('/api/game',{action:i?'restart':'start',id:'stars'});
    s.step(300);s.autoplay=true;const t0=s.t;
    while(s.t-t0<20000&&s.core.goal(4)<5)s.step([20,40,80,105,120][i%5]);
    assert.equal(s.state().won,true);assert.equal(s.core.hotspotCount(),0);
  }
  console.log('PASS Eco WASM: 4 raw directions, 6 tank changes, 6 long holds, games isolated, 200/200 star rounds completed without radio activation.');
}
async function browse(){
  const browser=await chromium.launch({headless:true,executablePath:process.env.EDGE_PATH});
  try{
    const page=await browser.newPage({viewport:{width:1200,height:810},locale:'zh-CN'});
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('request',r=>{if(/^https?:/.test(r.url()))errors.push(r.url())});
    const state=()=>page.evaluate(()=>window.preview.request('/api/state'));
    const sleep=ms=>page.waitForTimeout(ms);
    const hold=key=>page.keyboard.down('Arrow'+key);
    const release=key=>page.keyboard.up('Arrow'+key);
    await page.goto(pathToFileURL(base).href);await page.waitForSelector('#sceneAction:enabled');
    await sleep(300);await hold('Right');await sleep(1650);
    assert.equal((await state()).scene,'reef');
    await page.waitForSelector('[data-scene="symbol"][aria-pressed="true"]',{timeout:2100});
    assert((await state()).tiltX>=30);
    await page.waitForSelector('#toast:has-text("已模拟长倾开启热点")',{timeout:5500});
    assert.equal((await state()).scene,'symbol');
    await page.screenshot({path:path.join(out,'held-tilt.png')});
    await release('Right');await sleep(700);await hold('Left');
    await page.waitForSelector('[data-scene="reef"][aria-pressed="true"]',{timeout:4000});
    await release('Left');await sleep(600);
    await page.click('#playTab');await page.click('[data-game="stars"]');
    await sleep(500);await hold('Right');await sleep(2750);
    assert.equal((await state()).scene,'reef');assert.equal((await state()).game,'stars');
    await page.screenshot({path:path.join(out,'steer-right.png')});await release('Right');
    await page.click('#stopGame');await sleep(380);
    assert.equal((await state()).scene,'reef');
    assert.deepEqual(errors,[]);
    console.log('PASS keyboard and browser: reef -> symbol, 5s simulated hotspot, return left, stars kept playing, no network access.');
  }finally{await browser.close()}
}
simulate();browse().catch(e=>{console.error(e);process.exitCode=1});
