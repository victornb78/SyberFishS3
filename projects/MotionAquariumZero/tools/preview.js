;(()=>{
 const $=id=>document.getElementById(id);
 const canvas=$('view'),ctx=canvas.getContext('2d',{alpha:false});
 function fail(text){
   $('guide').textContent=text;
   $('guide').style.color='#ffbf9b';
   window.preview={request(){throw Error('offline')},attach(){}};
 }
 let sim;
 try{
   const binary=Uint8Array.from(atob('@@wasm@@'),c=>c.charCodeAt(0));
   sim=new Simulator(binary,crypto.getRandomValues(new Uint32Array(1))[0]);
   const requested=new URLSearchParams(location.search).get('scene');
   if(['pixel','symbol'].includes(requested))sim.request('/api/scene',{id:requested});
 }catch(e){fail('模拟器没有启动，请用最新版 Chrome 或 Edge 打开。');console.error(e);return}
 const rgba=new ImageData(sim.image,240,240);
 function paint(){sim.rgba();ctx.putImageData(rgba,0,0)}
 paint();
 let previous=0,paused=false,pointer=null,keys=new Set(),autoTime=0,pendingTap=null;
 const names={reef:'荧光鱼缸',symbol:'符号鱼缸',pixel:'像素小鱼',sand:'星空沙漏',neptune:'掌心观星'};
 const hints={reef:'按住画面或使用方向键模拟倾斜，松开回正',sand:'按住画面任意方向，观察星尘滑落、堆积和回流',neptune:'按住画面，前后左右移动视角，观察星环与卫星'};
 function play(){
   paused=false;previous=performance.now();$('paused').hidden=true;
   $('pause').querySelector('path').setAttribute('d','M8 5v14M16 5v14');
   $('pause').setAttribute('aria-label','暂停动画');$('pause').title='暂停动画';
 }
 function reset(){
   keys.clear();pointer=null;sim.setAxis(0,0);$('puck').hidden=true;
 }
 function aim(x,y){
   sim.autoplay=false;
   const m=Math.max(1,Math.hypot(x,y));
   sim.setAxis(x*.50/m,y*.50/m);
   $('puck').style.left=50+48*x/m+'%';$('puck').style.top=50+48*y/m+'%';$('puck').hidden=false;
 }
 function pointerMove(e){
   if(pointer!==e.pointerId)return;
   const r=canvas.getBoundingClientRect();
   aim((e.clientX-r.left)/r.width*2-1,(e.clientY-r.top)/r.height*2-1);
 }
 canvas.onpointerdown=e=>{
   if(pointer!==null)return;
   if(paused)play();
   pointer=e.pointerId;canvas.setPointerCapture(pointer);pointerMove(e);
 };
 canvas.onpointermove=pointerMove;
 canvas.onlostpointercapture=canvas.onpointercancel=canvas.onpointerup=e=>{if(e.pointerId===pointer)reset()};
 const arrows=['ArrowUp','ArrowDown','ArrowLeft','ArrowRight'];
 function steer(){
   if(!keys.size){reset();return}
   const x=Number(keys.has('ArrowRight'))-Number(keys.has('ArrowLeft'));
   const y=Number(keys.has('ArrowDown'))-Number(keys.has('ArrowUp'));
   aim(x*.58,y*.58);
 }
 window.addEventListener('keydown',e=>{
   if($('settings').open||!arrows.includes(e.key)||e.defaultPrevented)return;
   e.preventDefault();if(paused)play();keys.add(e.key);steer();
 });
 window.addEventListener('keyup',e=>{
   if(!keys.has(e.key))return;
   keys.delete(e.key);steer();
 });
 window.addEventListener('blur',reset);
 document.addEventListener('visibilitychange',()=>{reset();previous=0});
 $('pause').onclick=()=>{
   if(paused){play();return}
   paused=true;reset();$('paused').hidden=false;
   $('pause').querySelector('path').setAttribute('d','M7 5l11 7-11 7Z');
   $('pause').setAttribute('aria-label','继续动画');$('pause').title='继续动画';
 };
 const controls=[...document.querySelectorAll('[data-effect]')];
 function sync(s){
   const stars=s.game==='stars',tank=s.game==='off';
   canvas.style.imageRendering=tank&&s.scene==='pixel'?'pixelated':'auto';
   const suffix=s.resting?' · 睡眠':s.storm?' · 海啸':s.spin?' · 漩涡':s.food?' · 进食':'';
   $('nowPlaying').textContent=stars?s.won?'星光鲸':('星光引鱼 · '+s.score+' / 5'):tank?names[s.scene]+suffix:names[s.game];
   $('guide').textContent=stars?s.won?'五颗星已集齐，重新开始可再玩一轮':sim.autoplay?'自动演示中，按住画面可以接管':'按住想游去的方向，松开减速':hints[tank?'reef':s.game];
   $('tryEffects').hidden=!tank;
   $('auto').querySelector('span').textContent=sim.autoplay?'停止演示，自己游':'自动演示一轮';
   for(const b of controls){
     const effect=b.dataset.effect;
     const on=effect==='wave'?s.wave:effect==='storm'?s.tsunami:effect==='sleep'?s.sleep:true;
     b.disabled=!on||(s.storm&&effect!=='wave')||((s.resting||s.spin)&&effect==='sleep')||
       (effect==='spin'&&s.spin)||(effect==='tap'&&!s.canFeed);
     b.title=on?'':'请先在功能设置中开启';
   }
 }
 function attach(mutate,toast,refresh){
   $('auto').onclick=()=>{
     if(sim.autoplay){sim.autoplay=false;reset();refresh();return}
     mutate('/api/game',{action:'restart',id:'stars'},null,()=>{sim.autoplay=true;autoTime=sim.t;refresh()});
   };
   for(const b of controls)b.onclick=()=>{
     if(paused)play();
     const id=b.dataset.effect;
     const q=sim.core.goal;
     if(id==='sleep'&&(q(9)>0||q(7)<6.7)){toast('请等鱼群平静后再试');return}
     if(id==='sleep'&&(Math.abs(sim.base[0])+Math.abs(sim.base[1])>.05||sim.effect)){
       toast('请先松开画面，等水面平稳后再试');return
     }
     if(id==='storm'&&q(7)<7.8){toast('海浪正在平复，请稍后再试');return}
     pendingTap=null;
     if(id==='tap'){
       const before=sim.state();
       pendingTap={at:sim.t+420,check(){
         const after=sim.state();
         if(!after.storm&&after.meals+after.food<=before.meals+before.food){
           toast('这次轻敲被过滤了。等水面平稳再敲，或点「投喂一次」');
         }
       }};
     }
     reset();sim.trigger(id);
     if(id==='sleep')toast('已模拟静置 90 秒，画面将逐渐变暗');
     else if(id==='storm')toast('模拟连续左右摇晃');
     else if(id==='spin')toast('模拟旋转一整圈，约 1 秒后形成漩涡');
     else if(id==='tap')toast('模拟轻敲底座');
     else toast('模拟轻晃');
   };
 }
 window.preview={
   attach,sync,
   request(path,params){
     if(path!=='/api/state'){
       if(paused)play();
       pendingTap=null;
       if(path==='/api/scene'||path==='/api/game')reset();
     }
     const result=sim.request(path,params);
     if(path==='/api/scene'||path==='/api/game')paint();
     return result;
   }
 };
 function draw(now){
   if(!paused&&!document.hidden&&(!previous||now-previous>=30)){
     const dt=previous?Math.min(160,now-previous):30;previous=now;
     sim.step(dt);
     if(pendingTap&&sim.t>=pendingTap.at){pendingTap.check();pendingTap=null}
     if(sim.autoplay&&sim.t-autoTime>24000){sim.autoplay=false;reset()}
     paint();
   }
   requestAnimationFrame(draw);
 }
 requestAnimationFrame(draw);
})();
