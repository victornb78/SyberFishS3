'use strict';
// Exercise the actual gzip page against a local HTTP stand-in. The C++ test
// checks the separate firmware persistence and refresh contract.
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),http=require('node:http');
const {chromium}=require('playwright');
const src=fs.readFileSync(path.join(__dirname,'../ConsolePage.h'),'utf8');
const pageBytes=Buffer.from(src.slice(src.indexOf('{')+1,src.indexOf('};')).split(',').filter(s=>s.trim()).map(Number));
const output=path.resolve(process.argv[2]||path.join(__dirname,'../../../.build/zero-rotate-test'));
fs.mkdirSync(output,{recursive:true});
const state={scene:'reef',game:'off',score:0,won:false,wave:true,tsunami:true,sleep:true,resting:false,restRequested:false,effectsBusy:false,storm:false,spin:false,food:0,meals:0,canFeed:true,imu:'offline',tiltX:0,tiltY:0,fps10:101,rotation:90};
const changes=[],errors=[],actions=[];
let fail=false,refuse=false,offline=false;
const server=http.createServer((req,res)=>{
  if(req.url==='/'){
    res.writeHead(200,{'Content-Type':'text/html; charset=utf-8','Content-Encoding':'gzip','Cache-Control':'no-store'});
    return res.end(pageBytes);
  }
  if(!req.url.startsWith('/api/')){res.writeHead(204);return res.end()}
  let body='';req.on('data',b=>{body+=b});
  req.on('end',()=>{
    const send=(status,obj)=>{res.writeHead(status,{'content-type':'application/json','cache-control':'no-store'});res.end(JSON.stringify(obj))};
    const args=Object.fromEntries(new URLSearchParams(body));
    if(offline)return send(503,{error:'offline'});
    if(req.method==='GET'&&req.url==='/api/state')return send(200,state);
    if(req.method!=='POST')return send(405,{error:'invalid_argument'});
    if(req.url==='/api/rotation'){
      changes.push(body);
      if(!['0','90','180','270'].includes(args.degrees))return send(400,{error:'invalid_argument'});
      if(fail)return send(503,{error:'save_failed'});
      state.rotation=Number(args.degrees);
    }else if(req.url==='/api/settings')state[args.key]=args.enabled==='1';
    else if(req.url==='/api/scene')Object.assign(state,{scene:args.id,game:'off',food:0,canFeed:true,spin:false,storm:false,effectsBusy:false,restRequested:false,resting:false});
    else if(req.url==='/api/feed')state.food=8;
    else if(req.url==='/api/game')state.game=args.action==='stop'?'off':args.id;
    else if(req.url==='/api/wake'){actions.push('wake');state.restRequested=false}
    else if(req.url==='/api/effect'){
      if(refuse)return send(409,{error:'busy'});
      actions.push(body);
      if(args.action==='sleep')state.restRequested=true;
      else if(args.action==='tsunami'){state.effectsBusy=state.storm=true;state.canFeed=false}
      else if(args.action==='vortex')state.effectsBusy=state.spin=true;
      else if(args.action!=='shake')return send(400,{error:'invalid_argument'});
    }
    else return send(400,{error:'invalid_argument'});
    send(200,state);
  });
});
(async()=>{
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  let browser;
  try{
    const opts={headless:true,args:['--disable-background-networking','--no-first-run']};
    const edge=process.env.EDGE_PATH||'C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe';
    if(fs.existsSync(edge))opts.executablePath=edge;
    browser=await chromium.launch(opts);
    const url='http://127.0.0.1:'+server.address().port+'/';
    const page=await browser.newPage({viewport:{width:390,height:844},locale:'zh-CN'});
    page.setDefaultTimeout(4500);
    page.on('pageerror',err=>errors.push(err.message));
    page.on('request',r=>{if(/^https?:/.test(r.url())&&!r.url().startsWith(url))errors.push(r.url())});
    const angle=n=>page.locator('[data-rotation="'+n+'"]');
    async function selected(n){
      await page.waitForSelector('[data-rotation="'+n+'"][aria-pressed=true]:enabled');
      assert.equal(await page.locator('[data-rotation][aria-pressed=true]').count(),1);
    }
    await page.goto(url);await page.click('#openSettings');await selected(90);
    for(const n of [0,180,270,0,90]){
      await angle(n).click();await selected(n);
      assert.equal(state.rotation,n);
      assert((await page.textContent('#saveNote')).includes(n+'°'));
      assert.equal(changes.at(-1),'degrees='+n);
    }
    const count=changes.length;
    await angle(90).click();assert.equal(changes.length,count);
    fail=true;
    await angle(180).click();await page.waitForFunction(()=>document.querySelector('#saveNote').innerText.includes('没有保存'));
    await selected(90);assert.equal(state.rotation,90);
    fail=false;
    await page.reload();await page.click('#openSettings');await selected(90);
    await page.click('[data-setting=wave]');await page.waitForSelector('[data-setting=wave][aria-checked=false]');
    await page.click('[data-setting=wave]');await page.waitForSelector('[data-setting=wave][aria-checked=true]');
    await selected(90);
    for(const [width,height] of [[320,568],[844,390],[390,844]]){
      await page.setViewportSize({width,height});
      await page.evaluate(()=>document.querySelector('#settings').scrollTop=0);
      const layout=await page.evaluate(()=>{
        const d=document.querySelector('#settings');
        return [document.documentElement.scrollWidth<=innerWidth,d.scrollWidth<=d.clientWidth+1,
          [...d.querySelectorAll('[data-rotation]')].every(b=>b.clientHeight>=40&&b.scrollWidth<=b.clientWidth+1),
          [...document.images].every(i=>i.complete&&i.naturalWidth>0)];
      });
      assert(layout.every(Boolean),JSON.stringify({width,height,layout}));
      if(width===390)await page.screenshot({path:path.join(output,'rotation-panel.png')});
      await angle(state.rotation===180?90:180).click();
      await page.waitForFunction(()=>!document.querySelector('[data-rotation]').disabled);
    }
    await page.click('#closeSettings');
    const control=name=>page.locator('#manual [data-effect="'+name+'"]');
    const clickEffect=async name=>{
      await control(name).click();
      await page.waitForSelector('[data-scene=reef]:enabled');
      assert.equal(actions.at(-1),'action='+name);
    };
    const reset=async()=>{
      Object.assign(state,{food:0,effectsBusy:false,restRequested:false,resting:false,storm:false,spin:false,canFeed:true});
      await page.reload();await page.waitForSelector('#sceneAction:enabled');
    };
    for(const [width,height] of [[320,568],[844,390],[390,844]]){
      await page.setViewportSize({width,height});
      const fit=await page.evaluate(()=>[...document.querySelectorAll('#manual button')].map(b=>{
        const s=b.querySelector('span'),svg=b.querySelector('svg');
        return b.clientWidth>=44&&b.clientHeight>=44&&b.scrollWidth<=b.clientWidth+1&&
          s.offsetHeight<24&&svg.getBBox().width>8&&b.getBoundingClientRect().right<=innerWidth;
      }));
      assert(fit.length===5&&fit.every(Boolean),JSON.stringify({width,height,fit}));
      await page.screenshot({path:path.join(output,'manual-'+width+'.png'),fullPage:true});
    }
    for(const id of ['reef','symbol','pixel']){
      await page.click('[data-scene='+id+']');
      await page.waitForSelector('[data-scene='+id+'][aria-pressed=true]:enabled');
      await clickEffect('shake');
      await clickEffect('sleep');
      assert.equal(await control('sleep').textContent().then(t=>t.trim()),'唤醒鱼缸');
      assert.equal(await page.locator('#manual button:has-text("唤醒鱼缸")').count(),1);
      await control('sleep').click();await page.waitForSelector('#manual button:has-text("一键静置"):enabled');
      assert.equal(actions.at(-1),'wake');
      await clickEffect('tsunami');
      assert(await control('vortex').isDisabled()&&await control('sleep').isDisabled());
      assert(await page.locator('#sceneAction').isDisabled());await reset();
      await clickEffect('vortex');
      assert(await control('tsunami').isDisabled()&&await control('shake').isDisabled());
      await reset();
    }
    refuse=true;
    await control('sleep').click();
    await page.waitForSelector('#toast:has-text("等待本轮动作结束")');
    assert((await control('sleep').textContent()).includes('一键静置'));
    refuse=false;
    for(const enabled of ['false','true']){
      await page.click('#openSettings');
      for(const key of ['wave','tsunami','sleep']){
        await page.click('[data-setting='+key+']');
        await page.waitForSelector('[data-setting='+key+'][aria-checked='+enabled+']:enabled');
      }
      await page.click('#closeSettings');
      for(const action of ['shake','tsunami','sleep'])assert.equal(await control(action).isEnabled(),enabled==='true');
      assert.equal(await page.locator('#effectNote').isHidden(),enabled==='true');
      assert(await control('vortex').isEnabled());
    }
    await page.click('#playTab');await page.click('[data-game=sand]');
    await page.waitForSelector('#stopGame:visible');await page.click('#scenesTab');
    assert(await control('sleep').isHidden());
    await page.click('#sceneAction');await page.click('#stopGame');
    await page.waitForSelector('#sceneAction:enabled');
    offline=true;await control('shake').click();
    await page.waitForSelector('#issue:visible');assert(await control('sleep').isDisabled());
    offline=false;await page.click('#retry');await page.waitForSelector('#sceneAction:enabled');
    await page.click('[data-scene=pixel]');await page.waitForSelector('[data-scene=pixel][aria-pressed=true]');
    await page.click('#sceneAction');await page.waitForFunction(()=>document.querySelector('#sceneAction').innerText.includes('再投喂'));
    assert.equal(state.food,8);
    assert(await control('sleep').isDisabled());
    assert((await page.textContent('#sceneHint')).includes('吃完可静置'));
    await page.click('#openSettings');await selected(state.rotation);
    await angle(0).click();await selected(0);
    assert.deepEqual(errors,[]);
    console.log('PASS HTTP: 3 scenes, offline IMU, 5 buttons, wake, busy, reconnect, game isolation, rotation persistence, save errors, 320/390/844px layouts, no external requests');
  }finally{if(browser)await browser.close();server.closeAllConnections();server.close()}
})().catch(e=>{console.error(e);process.exitCode=1});
