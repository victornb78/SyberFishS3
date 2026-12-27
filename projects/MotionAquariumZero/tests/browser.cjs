'use strict';
const assert=require('node:assert/strict');
const path=require('node:path'),fs=require('node:fs'),http=require('node:http'),zlib=require('node:zlib');
const {pathToFileURL}=require('node:url');
const {chromium}=require('playwright');
const Simulator=require('../tools/Simulator.js');
const root=path.resolve(__dirname,'../../..'),tmp=path.join(root,'.build/motion-tests');
const wasm=fs.readFileSync(path.join(tmp,'aquarium.wasm'));
const sim=new Simulator(wasm,87291);
const html=fs.readFileSync(path.resolve(__dirname,'../ConsolePage.h'),'utf8');
const gzip=Buffer.from(html.slice(html.indexOf('{')+1,html.indexOf('};')).split(',').filter(a=>a.trim()).map(Number));
assert.equal(zlib.gunzipSync(gzip).toString(),fs.readFileSync(path.join(tmp,'console.html'),'utf8'));
const requestLog=[];
let bad=false,source='ready';
const server=http.createServer((req,res)=>{
  const pathname=req.url;
  if(pathname==='/'){
    res.writeHead(200,{'Content-Type':'text/html; charset=utf-8','Content-Encoding':'gzip'});res.end(gzip);return;
  }
  if(!pathname.startsWith('/api/')){res.writeHead(204);res.end();return;}
  let body='';req.on('data',d=>body+=d);
  req.on('end',()=>{
    const fields=Object.fromEntries(new URLSearchParams(body));
    requestLog.push([pathname,req.method,fields]);
    res.setHeader('Content-Type','application/json');
    if(bad){res.writeHead(503);res.end('{"error":"offline"}');return}
    try{
      const s=sim.request(pathname,fields);
      if(source!=='ready')s.imu=source;
      res.end(JSON.stringify(s));
    }catch(e){res.writeHead(400);res.end(JSON.stringify({error:e.message}))}
  });
});
const launch={headless:true};
const edge=process.env.EDGE_PATH||'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe';
if(fs.existsSync(edge))launch.executablePath=edge;
(async()=>{
  const browser=await chromium.launch(launch);
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  const errors=[];
  const local='http://127.0.0.1:'+server.address().port+'/';
  const demo=pathToFileURL(path.join(root,'outputs/motion-aquarium/index.html')).href;
  const page=await browser.newPage({viewport:{width:1256,height:822}});
  page.setDefaultTimeout(4800);
  page.on('pageerror',e=>errors.push(e.message));
  page.on('request',req=>{if(/^http/.test(req.url())&&!req.url().startsWith(local))errors.push(req.url())});
  async function checkLayout(){
    const metrics=await page.evaluate(()=>[
      document.documentElement.scrollWidth-innerWidth,
      document.querySelectorAll('img').length,
      [...document.images].every(i=>i.complete&&i.naturalWidth>0),
      [...document.querySelectorAll('button')].filter(b=>b.offsetWidth&&b.scrollWidth>b.clientWidth+1).map(b=>b.id||b.textContent)
    ]);
    assert.deepEqual(metrics,[0,6,true,[]]);
  }
  async function screen(name){
    await page.screenshot({path:path.join(tmp,name+'.png'),fullPage:true});
  }
  try{
    await page.goto(demo);await page.waitForSelector('#connection.ok');
    const canvas=page.locator('#view');
    await page.waitForFunction(()=>document.querySelector('#view').getContext('2d').getImageData(0,0,240,240).data.filter((v,i)=>i%4!==3&&v>25).length>1000);
    await checkLayout();await screen('desktop');
    const read=()=>page.evaluate(()=>window.preview.request('/api/state'));
    assert.deepEqual(await page.locator('#scenes [data-scene]').evaluateAll(nodes=>nodes.map(n=>n.dataset.scene)),['reef','symbol','pixel']);
    assert.deepEqual(await page.locator('#play [data-game]').evaluateAll(nodes=>nodes.map(n=>n.dataset.game)),['stars','sand','neptune']);
    await page.click('#openSettings');
    for(const key of ['wave','tsunami','sleep']){
      await page.click('[data-setting="'+key+'"]');
      assert.equal((await read())[key],false);
    }
    await screen('toggles');
    await page.click('#closeSettings');
    assert.equal(await page.locator('#tryEffects button:disabled').count(),3);
    await page.click('#openSettings');
    for(const key of ['wave','tsunami','sleep'])await page.click('[data-setting="'+key+'"]');
    await page.keyboard.press('Escape');
    await page.click('[data-effect=storm]');
    await page.waitForFunction(()=>window.preview.request('/api/state').storm);
    await page.waitForSelector('#sceneAction:disabled');
    await page.click('[data-scene=symbol]');
    assert.equal((await read()).scene,'symbol');
    await page.click('[data-effect=tap]');
    await page.waitForFunction(()=>window.preview.request('/api/state').food>0);
    await page.waitForFunction(()=>window.preview.request('/api/state').meals>0);
    await screen('symbol-feed');
    await page.click('[data-scene=pixel]');
    assert.equal((await read()).scene,'pixel');
    await page.click('#sceneAction');
    await page.waitForFunction(()=>window.preview.request('/api/state').meals>0);
    await screen('pixel-feed');
    await page.click('[data-effect=spin]');
    await page.waitForFunction(()=>window.preview.request('/api/state').spin);
    await page.click('#playTab');await checkLayout();await screen('play-desktop');
    assert.equal((await read()).game,'off');
    await page.click('[data-game=sand]');
    assert.equal((await read()).game,'sand');
    assert.equal((await read()).scene,'pixel');
    await page.waitForSelector('#tryEffects',{state:'hidden'});
    await page.click('#restartGame');assert.equal((await read()).game,'sand');
    const box=await canvas.boundingBox();
    await page.mouse.move(box.x+box.width*.9,box.y+box.height*.3);await page.mouse.down();
    await page.waitForFunction(()=>window.preview.request('/api/state').tiltX>14&&window.preview.request('/api/state').tiltY<0);
    await page.mouse.up();
    await page.waitForFunction(()=>Math.abs(window.preview.request('/api/state').tiltX)<1);
    await page.click('[data-game=neptune]');
    assert.equal((await read()).game,'neptune');
    await page.click('#scenesTab');await page.click('#sceneAction');
    await page.waitForSelector('#restartGame:visible');
    await page.click('#restartGame');assert.equal((await read()).game,'neptune');
    const initial=await canvas.evaluate(c=>c.toDataURL());
    await page.keyboard.down('ArrowLeft');
    await page.waitForFunction(()=>window.preview.request('/api/state').tiltX<-10);
    await page.keyboard.up('ArrowLeft');
    assert.notEqual(await canvas.evaluate(c=>c.toDataURL()),initial);
    await page.click('#pause');
    const paused=await canvas.evaluate(c=>c.toDataURL());
    await page.waitForTimeout(230);assert.equal(paused,await canvas.evaluate(c=>c.toDataURL()));
    await page.click('#pause');await page.click('#playTab');
    await page.click('#startGame');await page.waitForSelector('#stopGame:visible');
    assert.equal((await read()).game,'stars');
    await page.click('#auto');await page.waitForFunction(()=>window.preview.request('/api/state').won,null,{timeout:14000});
    await page.waitForTimeout(1450);await screen('game-won');
    assert.equal(await page.locator('#stars i.on').count(),5);
    await page.click('#startGame');
    assert.equal((await read()).score,5,'Tapping the active card must not erase the win');
    await page.click('#restartGame');
    assert.equal((await read()).score,0);
    await page.click('#stopGame');assert.equal((await read()).scene,'pixel');
    assert.equal((await read()).game,'off');
    await page.click('[data-scene=reef]');
    await page.click('[data-effect=sleep]');await page.waitForFunction(()=>window.preview.request('/api/state').resting);
    await page.waitForFunction(()=>document.querySelector('#sceneAction').innerText.includes('唤醒'));
    await page.click('#sceneAction');await page.waitForFunction(()=>!window.preview.request('/api/state').resting);
    for(const width of [320,375,390,640,768,1024]){
      await page.setViewportSize({width,height:844});await checkLayout();
      await page.click('#playTab');await checkLayout();
      if(width===390)await screen('demo-phone');
      await page.click('#scenesTab');
    }
    console.log('Offline: IMU gesture, switches, idle/wake, stars, responsive layouts, pause OK');
    await page.goto(new URL('pixel.html',demo).href);
    await page.waitForURL(/index\.html\?scene=pixel$/);
    await page.waitForSelector('#connection.ok');
    await page.waitForSelector('[data-scene=pixel][aria-pressed=true]');
    assert.equal((await read()).scene,'pixel');
    assert.equal(await canvas.evaluate(c=>getComputedStyle(c).imageRendering),'pixelated');
    await checkLayout();await screen('pixel-desktop');
    await page.click('[data-effect=wave]');
    await page.waitForTimeout(150);
    await page.click('[data-effect=tap]');
    await page.waitForFunction(()=>document.querySelector('#toast').textContent.includes('被过滤'));
    assert.equal((await read()).food,0);
    await page.waitForTimeout(850);
    await page.click('[data-effect=tap]');
    await page.waitForFunction(()=>window.preview.request('/api/state').food===8);
    await page.waitForFunction(()=>window.preview.request('/api/state').meals>0);
    await page.click('[data-effect=storm]');
    await page.waitForFunction(()=>window.preview.request('/api/state').storm);
    assert.equal((await read()).food,0);
    await page.click('[data-scene=reef]');
    assert.equal(await canvas.evaluate(c=>getComputedStyle(c).imageRendering),'auto');
    await page.click('[data-scene=pixel]');
    await page.setViewportSize({width:390,height:844});
    assert.ok(await canvas.evaluate(c=>c.getContext('2d').getImageData(120,8,1,1).data[2]>185));
    await checkLayout();await screen('pixel-phone');
    await page.click('[data-effect=spin]');
    await page.waitForFunction(()=>window.preview.request('/api/state').spin);
    console.log('Pixel: direct link, crisp canvas, feeding, wave cover, spin, scene return OK');
    await page.goto(local);await page.waitForSelector('#connection.ok');
    assert.equal(await page.locator('#view').count(),0);
    await checkLayout();await screen('controller');
    await page.click('[data-scene=pixel]');await page.waitForSelector('[data-scene=pixel][aria-pressed=true]');
    assert.equal(sim.state().scene,'pixel');
    await page.click('#sceneAction');await page.waitForSelector('#toast:visible');
    assert.equal(sim.state().food,8);
    await page.click('[data-scene=symbol]');await page.waitForSelector('[data-scene=symbol][aria-pressed=true]');
    assert.equal(sim.state().food,0);
    await page.click('#sceneAction');
    await page.waitForSelector('#toast:visible');
    assert.equal(sim.state().food,8);
    await page.click('[data-scene=reef]');await page.waitForSelector('[data-scene=reef][aria-pressed=true]');
    assert.equal(sim.state().food,0);
    await page.click('#playTab');await page.click('#startGame');await page.waitForSelector('#stopGame:visible');
    assert.equal(sim.state().game,'stars');
    await page.click('[data-game=sand]');await page.waitForSelector('[data-game=sand][aria-pressed=true]');
    await page.click('[data-game=neptune]');await page.waitForSelector('[data-game=neptune][aria-pressed=true]');
    await screen('play-controller');
    await page.click('#stopGame');await page.waitForSelector('[data-scene=reef][aria-pressed=true]');
    await page.click('#openSettings');await page.click('[data-setting=wave]');
    await page.waitForSelector('[data-setting=wave][aria-checked=false]');
    assert.equal(sim.state().wave,false);await page.keyboard.press('Escape');
    source='offline';await page.reload();await page.waitForSelector('#connection.ok');
    await page.click('#playTab');assert.ok(await page.isDisabled('#startGame'));
    await page.click('[data-game=sand]');await page.waitForSelector('[data-game=sand][aria-pressed=true]');
    assert.equal(sim.state().game,'sand');await page.click('#stopGame');await page.waitForSelector('#scenes:visible');
    source='ready';bad=true;await page.reload();await page.waitForSelector('#issue:visible');
    assert.ok(await page.isDisabled('[data-scene=reef]'));
    bad=false;await page.click('#retry');await page.waitForSelector('#connection.ok');
    assert.equal(await page.isDisabled('[data-scene=reef]'),false);
    await page.click('[data-scene=reef]');await page.waitForSelector('[data-scene=reef][aria-pressed=true]');
    await page.click('#sceneAction');
    await page.waitForFunction(()=>document.getElementById('toast').textContent.includes('鱼食'));
    assert.equal(sim.core.goal(9),8);
    for(const width of [320,375,430,1024]){
      await page.setViewportSize({width,height:844});await checkLayout();
      await page.click('#openSettings');await checkLayout();
      assert.ok(await page.evaluate(()=>{const d=document.querySelector('dialog');return d.scrollWidth<=d.clientWidth}));
      await page.click('#closeSettings');
    }
    for(const [p,m] of requestLog)assert.equal(m,p==='/api/state'?'GET':'POST');
    assert.deepEqual(errors,[]);
    console.log('Device UI: actual gzip, mock HTTP, errors/retry, disconnected sensor, touch widths OK');
  }finally{await browser.close();server.closeAllConnections();server.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
