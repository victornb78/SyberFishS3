'use strict';
// Offline review only. Nothing below (including WASM) enters ConsolePage.h.
const {execFileSync}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib');
const project=path.resolve(__dirname,'..'),root=path.resolve(project,'../..');
const output=path.join(root,'outputs/motion-zero-eco');
const build='.build/motion-zero-eco-preview';
const local=path.join(root,'.build/wasm-tools/ziglang',process.platform==='win32'?'zig.exe':'zig');
const zig=process.env.ZIG||(fs.existsSync(local)?local:'zig');
const run=(file,args)=>execFileSync(file,args,{cwd:root,stdio:'inherit',windowsHide:true});
run(process.execPath,[path.join(__dirname,'bundle.cjs'),'--check']);
fs.mkdirSync(path.join(root,build),{recursive:true});
const flags=['-target','wasm32-wasi','-O3','-DNDEBUG'],file=build+'/eco';
run(zig,['c++',...flags,'-std=c++17','-fno-rtti','-fno-exceptions','-c',
  'projects/MotionAquariumZeroEco/tests/preview.cpp','-o',file+'.o']);
run(zig,['cc',...flags,'-mexec-model=reactor','-Wl,--strip-all',file+'.o','-o',file+'.wasm']);
const wasm=fs.readFileSync(path.join(root,file+'.wasm'));
if(WebAssembly.Module.imports(new WebAssembly.Module(wasm)).length)throw Error('Expected a standalone renderer');
const read=name=>fs.readFileSync(path.resolve(project,name),'utf8').replace(/\r\n/g,'\n');
const shared=name=>read('../MotionAquariumZero/tools/'+name);
const header=read('ConsolePage.h');
const gzip=Buffer.from(header.slice(header.indexOf('{')+1,header.indexOf('};')).split(',').filter(s=>s.trim()).map(Number));
let page=zlib.gunzipSync(gzip).toString('utf8');
function once(source,anchor,value){
  if(source.split(anchor).length!==2)throw Error('Missing preview hook '+anchor);
  return source.replace(anchor,()=>value);
}
// Display the board's default mounting straight on. Inject the five actions
// through the same firmware paths as a phone, not synthetic IMU events.
const [panel,auto]=shared('preview.html').split('<!--AUTO-->');
const preview=panel.replace(/<div id="tryEffects">[\s\S]*?<\/div>/,
  '<div id="tryEffects" style="display:none"></div><small id="panelDirection"></small>');
let player=once(shared('preview.js'),'@@wasm@@',wasm.toString('base64'));
player=once(player,'new Simulator(','new EcoSimulator(');
// A full keyboard tilt should cross the same 30 degree threshold as the IMU.
player=once(player,'aim(x*.58,y*.58);','aim(x*.94,y*.94);');
player=once(player,'sim.setAxis(x*.50/m,y*.50/m);','sim.setAxis(x*.60/m,y*.60/m);');
player=once(player,'按住画面或使用方向键模拟倾斜，松开回正','按住左右方向键 2 秒切缸，松开回正后可再切');
player=once(player,'function attach(mutate,toast,refresh){',[
  'function attach(mutate,toast,refresh){',
  '   let requests=sim.core.hotspotCount();',
  '   onRadio=()=>{',
  '     const next=sim.core.hotspotCount();',
  "     if(requests!==next)toast('已模拟长倾开启热点，离线试玩不会联网');",
  '     requests=next;',
  '   };'
].join('\n'));
player=once(player,'let sim;','let sim,onRadio=()=>{};');
player=once(player,'sim.step(dt);','sim.step(dt);onRadio();');
player=once(player,"document.querySelectorAll('[data-effect]')","document.querySelectorAll('#tryEffects [data-effect]')");
player=once(player,'function sync(s){',[
  'function sync(s){',
  "   canvas.style.transform='rotate('+(s.rotation-90)+'deg)';",
  "   $('panelDirection').textContent='屏幕 '+s.rotation+'°  ·  预览以 90° 为正面';"
].join('\n'));
const styles=shared('preview.css')+
  '\n#panelDirection{display:block;text-align:center;color:#88a5be;margin:5px auto 0;font-size:11px}'+
  '\n@media(max-width:760px){.demo #scenes{display:flex;flex-direction:column}.demo #manual{order:-1;margin:3px 0 6px}}';
page=once(page,'<body class="device">','<body class="demo">');
page=once(page,'</style>',styles+'\n</style>');
page=once(page,'<div class="layout">','<div class="layout">\n'+preview);
page=once(page,'<div class="buttons" id="gameActions"',auto+'\n<div class="buttons" id="gameActions"');
page=once(page,'<script></script>','<script>\n'+shared('Simulator.js')+'\n'+read('tools/EcoSimulator.js')+'\n'+player+'\n</script>');
page=once(page,'<title>掌心鱼缸 · 体感控制台</title>','<title>掌心鱼缸 · 低功耗版离线试玩</title>');
if(page.includes('@@')||!page.includes('class EcoSimulator'))throw Error('Missing preview content');
fs.mkdirSync(output,{recursive:true});
fs.writeFileSync(path.join(output,'index.html'),page);
console.log('Standalone Eco console:',Buffer.byteLength(page),'bytes; renderer:',wasm.length,'bytes');
