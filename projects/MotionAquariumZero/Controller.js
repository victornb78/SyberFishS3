'use strict';
(()=>{
  const el=id=>document.getElementById(id),all=s=>Array.from(document.querySelectorAll(s));
  const demo=window.preview;
  const names={reef:'荧光鱼缸',symbol:'符号鱼缸',pixel:'像素小鱼'};
  const games={stars:'星光引鱼',sand:'星空沙漏',neptune:'掌心观星'};
  const replay={stars:'重新开始',sand:'重新散开',neptune:'重置轨道'};
  const featureNames={wave:'摇晃水面',tsunami:'海底海啸',sleep:'睡眠模式'};
  const errors={
    imu_unavailable:'传感器尚未就绪，请放平静置并检查接线。',
    busy:'请等待本轮动作结束后重试。',
    save_failed:'设置没有保存成功，请重试。',
    invalid_argument:'参数有误，请刷新控制台。',
    offline:'连接中断，请确认手机仍连接着 MotionZero 热点。'
  };
  let state=null,writing=false,reading=false,revision=0,backoff=0,timeout,toastTimer;
  function toast(msg){
    const box=el('toast');
    box.textContent=msg;box.hidden=false;
    clearTimeout(toastTimer);toastTimer=setTimeout(()=>box.hidden=true,2100);
  }
  function switchTab(play){
    el('scenes').hidden=play;el('play').hidden=!play;
    for(const [key,active] of [['scenesTab',!play],['playTab',play]]){
      el(key).setAttribute('aria-selected',String(active));el(key).tabIndex=active?0:-1;
    }
  }
  el('scenesTab').onclick=()=>switchTab(false);
  el('playTab').onclick=()=>switchTab(true);
  document.querySelector('nav').onkeydown=e=>{
    if(!['ArrowLeft','ArrowRight'].includes(e.key))return;
    e.preventDefault();const play=el('play').hidden;switchTab(play);el(play?'playTab':'scenesTab').focus();
  };
  const dialog=el('settings');
  el('openSettings').onclick=()=>dialog.showModal();
  el('closeSettings').onclick=()=>dialog.close();
  dialog.addEventListener('click',e=>{
    const b=dialog.getBoundingClientRect();
    if(e.target===dialog&&(e.clientX<b.left||e.clientX>b.right||e.clientY<b.top||e.clientY>b.bottom))dialog.close();
  });
  function enable(){
    const disabled=writing||!state||backoff>0;
    all('[data-setting],[data-scene],[data-game],#restartGame,#stopGame,#sceneAction,#auto').forEach(b=>b.disabled=disabled);
    if(!disabled){
      el('startGame').disabled=state.imu!=='ready';
      el('restartGame').disabled=state.game==='stars'&&state.imu!=='ready';
      el('sceneAction').disabled=state.game==='off'&&!state.resting&&!state.canFeed;
      if(demo)el('auto').disabled=state.imu!=='ready';
    }
  }
  function render(s){
    const first=!state,game=s.game!=='off',stars=s.game==='stars';
    state=s;backoff=0;
    el('connection').classList.add('ok');
    el('connection').textContent=demo?'离线试玩 · 模拟姿态':'设备在线 · '+(game?games[s.game]:names[s.scene]);
    el('issue').hidden=true;
    if(first&&game)switchTab(true);
    all('[data-scene]').forEach(b=>b.setAttribute('aria-pressed',String(!game&&s.scene===b.dataset.scene)));
    all('[data-game]').forEach(b=>{
      const active=s.game===b.dataset.game;
      b.setAttribute('aria-pressed',String(active));
      b.querySelector('use').setAttribute('href',active?'#okIcon':'#arrowIcon');
    });
    all('[data-setting]').forEach(b=>b.setAttribute('aria-checked',String(s[b.dataset.setting])));
    const [text,hint,icon]=game?['返回玩法',games[s.game]+'进行中，选场景可退出','game']:
      s.resting?['唤醒鱼缸','轻移底座也能唤醒','moon']:
      s.storm?['海浪经过中','正在躲避海浪','storm']:
      !s.canFeed?['等待进食','鱼食已满，稍等片刻','feed']:
      [s.food?'再投喂一次':'投喂一次',s.food?'剩余 '+s.food+' 粒鱼食':s.imu==='ready'?'也可以轻敲底座':'可使用按钮投喂','feed'];
    el('sceneAction').querySelector('span').textContent=text;
    el('sceneAction').querySelector('use').setAttribute('href','#'+icon+'Icon');
    el('sceneHint').textContent=hint;
    el('inGame').hidden=!game;
    el('gameActions').hidden=!game;
    el('restartGame').querySelector('span').textContent=replay[s.game]||'重新开始';
    el('stopGame').textContent='返回'+names[s.scene];
    el('progress').hidden=!stars;
    if(demo)el('auto').hidden=!stars;
    el('score').textContent=s.won?'5 / 5 · 星光鲸已出现':s.score+' / 5';
    all('#stars i').forEach((b,i)=>b.classList.toggle('on',i<s.score));
    const noImu=s.imu!=='ready';
    el('gameHint').textContent=!game?(noImu?'传感器尚未就绪。沙漏和观星可先观看，星光引鱼需连接 GY-521。':'点选玩法即可开始，退出后回到'+names[s.scene]+'。'):
      noImu?(stars?'请放平设备，等待 GY-521 就绪后继续引鱼。':'当前按平放状态演示，传感器就绪后可倾斜控制。'):
      s.game==='sand'?'轻轻倾斜，观察星尘沿重力方向飘落。点「重新散开」可再来一次。':
      s.game==='neptune'?'向四周轻轻倾斜，观察海王星的星环和卫星。':
      s.won?'星光鲸会一直陪着你。重新开始时，五颗星会出现在新的位置。':
      demo?'在画面上按住想游去的方向，松开减速。也可以使用方向键。':'向想游去的方向轻轻倾斜，放平后减速。让小丑鱼碰到每一颗星。';
    el('imu').textContent=demo?'模拟倾角':s.imu==='ready'?'GY-521 在线':s.imu==='calibrating'?'正在校准，请静置':'传感器离线，请检查接线';
    el('axes').textContent=s.imu==='ready'?'X '+s.tiltX+'°   Y '+s.tiltY+'°':'—';
    if(demo)demo.sync(s);
    enable();
  }
  async function send(path,params){
    if(demo)return demo.request(path,params);
    const signal=new AbortController();
    const guard=setTimeout(()=>signal.abort(),3900);
    try{
      const opts={cache:'no-store',signal:signal.signal};
      if(params){opts.method='POST';opts.body=new URLSearchParams(params)}
      const response=await fetch(path,opts);
      const data=await response.json();
      if(!response.ok)throw Error(data.error||'offline');
      if(!Object.hasOwn(names,data.scene)||(data.game!=='off'&&!Object.hasOwn(games,data.game)))throw Error('offline');
      return data;
    }finally{clearTimeout(guard)}
  }
  function report(error){
    const msg=errors[error.message]||errors.offline;
    if(dialog.open)el('saveNote').textContent=msg;
    if(msg===errors.offline){
      backoff=Math.min(5,backoff+1);
      el('connection').classList.remove('ok');el('connection').textContent='等待重连';
      el('issue').querySelector('span').textContent=msg;el('issue').hidden=false;
    }else toast(msg);
    enable();
  }
  function schedule(){
    clearTimeout(timeout);
    if(document.hidden)return;
    timeout=setTimeout(refresh,demo?150:backoff?Math.min(20000,1000*(1<<backoff)):state&&((state.game==='stars'&&!state.won)||state.food||state.storm||state.resting)?650:3200);
  }
  async function refresh(){
    if(writing||reading||document.hidden)return;
    const token=revision;
    reading=true;
    try{
      const data=await send('/api/state');
      if(token===revision)render(data);
    }catch(e){if(token===revision)report(e)}
    finally{reading=false;schedule()}
  }
  async function mutate(path,fields,msg,done){
    if(writing)return;
    revision++;writing=true;enable();
    try{
      const s=await send(path,fields);render(s);
      if(done)done(s);
      if(msg&&!dialog.open)toast(msg);
    }catch(e){report(e)}
    finally{writing=false;enable();schedule()}
  }
  all('[data-scene]').forEach(b=>b.onclick=()=>{
    const id=b.dataset.scene;
    if(state.scene===id&&state.game==='off'&&!state.resting){toast('正在显示'+names[id]);return}
    mutate('/api/scene',{id},names[id]+'已就绪');
  });
  all('[data-setting]').forEach(b=>b.onclick=()=>{
    const key=b.dataset.setting,enabled=state[key]?'0':'1';
    el('saveNote').textContent='正在保存…';
    mutate('/api/settings',{key,enabled},null,s=>{
      el('saveNote').textContent=featureNames[key]+'已'+(s[key]?'开启':'关闭')+(demo?' · 仅本次试玩':' · 已保存');
    });
  });
  function start(id){
    const again=state.game===id;
    mutate('/api/game',{action:again?'restart':'start',id},again?
      ({stars:'五颗星已就位',sand:'星尘已重新散开',neptune:'轨道已重置'})[id]:games[id]+'已开启');
  }
  all('[data-game]').forEach(b=>b.onclick=()=>{
    const id=b.dataset.game;
    if(state.game===id){toast('正在体验'+games[id]+'，可点「'+replay[id]+'」重来');return}
    start(id);
  });
  el('restartGame').onclick=()=>start(state.game);
  el('stopGame').onclick=()=>mutate('/api/game',{action:'stop'},'已返回'+names[state.scene],()=>switchTab(false));
  el('sceneAction').onclick=()=>{
    if(state.game!=='off')switchTab(true);
    else if(state.resting)mutate('/api/wake',{},'正在唤醒');
    else mutate('/api/feed',{},'鱼食已落下');
  };
  if(demo){
    el('saveNote').textContent='仅本次试玩有效，不会写入开发板';
    demo.attach(mutate,toast,refresh);
  }
  el('retry').onclick=refresh;
  document.addEventListener('visibilitychange',()=>{if(!document.hidden)refresh();else clearTimeout(timeout)});
  enable();refresh();
})();
