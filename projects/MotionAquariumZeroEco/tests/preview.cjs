'use strict';
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path');
const {pathToFileURL}=require('node:url');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'../../..');
const url=pathToFileURL(path.join(root,'outputs/motion-zero-eco/index.html')).href;
const out=path.resolve(process.argv[2]||path.join(root,'.build/motion-zero-eco-preview'));
fs.mkdirSync(out,{recursive:true});
(async()=>{
  const options={headless:true,args:['--disable-background-networking','--no-first-run']};
  const edge=process.env.EDGE_PATH||'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe';
  if(fs.existsSync(edge))options.executablePath=edge;
  const browser=await chromium.launch(options);
  try{
    const page=await browser.newPage({viewport:{width:1240,height:830},locale:'zh-CN'});
    const errors=[];
    page.on('pageerror',e=>errors.push(String(e)));
    page.on('request',req=>{if(/^https?:/.test(req.url()))errors.push(req.url())});
    page.setDefaultTimeout(8000);
    const state=()=>page.evaluate(()=>window.preview.request('/api/state'));
    const wait=(key,value)=>page.waitForFunction(([k,v])=>window.preview.request('/api/state')[k]===v,[key,value]);
    const click=action=>page.click('#manual [data-effect="'+action+'"]');
    const shot=name=>page.screenshot({path:path.join(out,name+'.png'),fullPage:true});
    const light=()=>page.evaluate(()=>{
      const p=document.querySelector('canvas').getContext('2d').getImageData(0,0,240,240).data;
      let sum=0;
      for(let i=0;i<p.length;i+=4)sum+=p[i]+p[i+1]+p[i+2];
      return sum;
    });
    await page.goto(url);await page.waitForSelector('#sceneAction:enabled');
    assert.equal((await state()).rotation,90);
    assert.equal((await state()).scene,'reef');
    assert.equal(await page.locator('[data-effect]').count(),4);
    await shot('offline');
    const bright=await light();assert(bright>10000);
    await click('sleep');await wait('restRequested',true);
    await page.waitForFunction(()=>document.querySelector('[data-effect=sleep] span').textContent==='唤醒鱼缸');
    await wait('resting',true);
    await page.waitForFunction(sum=>{
      const p=document.querySelector('canvas').getContext('2d').getImageData(0,0,240,240).data;
      let level=0;for(let i=0;i<p.length;i+=4)level+=p[i]+p[i+1]+p[i+2];
      return level<sum*.45;
    },bright,{timeout:12500});
    await shot('sleep');
    await click('sleep');await wait('resting',false);
    assert((await light())>bright*.65);
    await click('sleep');await wait('resting',true);
    await page.keyboard.down('ArrowLeft');await wait('restRequested',false);await page.keyboard.up('ArrowLeft');
    await wait('resting',false);
    await page.click('#openSettings');await page.click('[data-rotation="180"]');
    assert.equal((await state()).rotation,180);
    assert.equal(await page.locator('#view').evaluate(el=>el.style.transform),'rotate(90deg)');
    await page.click('[data-rotation="90"]');await page.click('#closeSettings');
    for(const id of ['reef','symbol','pixel']){
      await page.click('[data-scene="'+id+'"]');await wait('scene',id);
      await click('shake');
      await page.waitForSelector('#toast:has-text("晃动")');
      await click('vortex');await wait('spin',true);
      assert(await page.locator('#manual [data-effect=tsunami]').isDisabled());
      await page.click('[data-scene="'+(id==='reef'?'pixel':'reef')+'"]');
      await page.click('[data-scene="'+id+'"]');await wait('scene',id);
      await click('tsunami');await wait('storm',true);
      if(id==='reef'){await page.waitForTimeout(1400);await shot('storm')}
      await page.click('[data-scene="'+(id==='reef'?'pixel':'reef')+'"]');
      await page.click('[data-scene="'+id+'"]');await wait('scene',id);
      await page.click('#sceneAction');
      assert((await state()).food>0);
      assert(await page.locator('#manual [data-effect=sleep]').isDisabled());
    }
    await page.click('#playTab');
    for(const id of ['stars','neptune','sand']){
      await page.click('[data-game="'+id+'"]');await wait('game',id);
      assert((await light())>5000);
    }
    await page.click('#stopGame');await wait('game','off');
    await page.reload();
    await page.waitForSelector('#sceneAction:enabled');
    for(const [width,height] of [[390,844],[320,568],[844,390]]){
      await page.setViewportSize({width,height});
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1));
      if(width<=760)assert(await page.evaluate(()=>document.querySelector('#manual').getBoundingClientRect().bottom<=innerHeight));
      await shot('offline-'+width);
    }
    assert.deepEqual(errors,[]);
    console.log('PASS offline browser: actual RGB565 renderer, dimming, button and tilt wake, rotation, 3 tanks, manual effects, feeding, 3 games, no network or JS errors.');
  }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
