'use strict';
const {spawnSync}=require('node:child_process');
const fs=require('node:fs'),path=require('node:path');
const root=path.resolve(__dirname,'../../..');
const dest=path.resolve(root,'.build/motion-tests');
const local=path.join(root,'.build/wasm-tools/ziglang',process.platform==='win32'?'zig.exe':'zig');
const zig=process.env.ZIG || (fs.existsSync(local)?local:'zig');
fs.mkdirSync(dest,{recursive:true});
function run(args){
  const p=spawnSync(zig,args,{cwd:root,stdio:'inherit',windowsHide:true});
  if(p.error)throw p.error;
  if(p.status!==0)throw Error('Zig failed');
}
const file='.build/motion-tests/aquarium';
const common=['-target','wasm32-wasi','-O3','-DNDEBUG'];
// The renderer uses only header-only C++ helpers. Link WASI libc without
// any of libc++'s thread runtime.
run(['c++',...common,'-std=c++17','-fno-rtti','-fno-exceptions','-c','projects/MotionAquariumZero/tests/preview.cpp','-o',file+'.o']);
run(['cc',...common,'-mexec-model=reactor','-Wl,--strip-all',file+'.o','-o',file+'.wasm']);
const bytes=fs.readFileSync(path.resolve(root,file+'.wasm'));
const m=new WebAssembly.Module(bytes);
console.log('WASM',bytes.length,WebAssembly.Module.imports(m),WebAssembly.Module.exports(m).map(o=>o.name));
