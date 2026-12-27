'use strict';
// This adapter generates 200 Hz IMU readings and reads the board's own
// RGB565 canvas. It has no alternative renderer or collision logic.
class Simulator {
  constructor(bytes,seed){
    const instance=new WebAssembly.Instance(new WebAssembly.Module(bytes),{});
    const e=this.core=instance.exports;
    e._initialize();
    e.boot(seed>>>0);
    this.io=new Uint8Array(e.memory.buffer,e.buffer(),512);
    this.pixels=new Uint16Array(e.memory.buffer,e.frame(),57600);
    this.left=0; this.t=0; this.effect=''; this.effectTime=0;
    this.axis=[0,0]; this.base=[0,0,1]; this.autoplay=false;
    this.encoder=new TextEncoder();this.decoder=new TextDecoder();
    this.image=new Uint8ClampedArray(57600*4);
  }
  parse(){return JSON.parse(this.decoder.decode(this.io.subarray(0,this.io.indexOf(0))))}
  state(){this.core.state();return this.parse()}
  request(path,params={}){
    if(path==='/api/state')return this.state();
    this.io.fill(0);
    const game=path==='/api/game';
    [path,game?params.action??'':params.id??params.key??'',game?params.id??'':params.enabled??''].forEach((value,i)=>{
      const bytes=this.encoder.encode(String(value));if(bytes.length>=64)throw Error('invalid_argument');
      this.io.set(bytes,i*64);
    });
    if(this.core.request())throw Error(this.parse().error);
    if(path==='/api/scene'||path==='/api/game'){
      this.autoplay=false;this.setAxis(0,0);this.effect='';
    }
    return this.state();
  }
  setAxis(x,y){
    const m=Math.max(1,Math.hypot(x,y)/.64);
    this.axis=[x/m,y/m];
  }
  trigger(id){
    this.effect=id;this.effectTime=0;
    if(id==='sleep'){this.effect='';this.core.idle()}
  }
  steer(){
    // Autoplay is a feedback controller. It can only tilt the virtual device.
    const q=this.core.goal;
    let target=null,best=Infinity;
    for(let i=10;i<25;i+=3)if(!q(i+2)){
      let dx=q(i)-q(0),dy=q(i+1)-q(1),d=dx*dx+dy*dy;
      if(d<best){best=d;target=[dx,dy]}
    }
    if(!target){this.setAxis(0,0);this.autoplay=false;return}
    const dx=target[0]-.126*q(2),dy=target[1]-.126*q(3),len=Math.max(.01,Math.hypot(dx,dy));
    const gain=Math.min(.31,.045+len*.0067)/len;
    this.setAxis(dx*gain,dy*gain);
  }
  sample(){
    const prev=this.base, a=this.axis;
    const x=prev[0]+(-a[0]-prev[0])*.083;
    const y=prev[1]+(a[1]-prev[1])*.083;
    const z=Math.sqrt(Math.max(0,1-x*x-y*y));
    const scale=200*180/Math.PI;
    let ax=x,az=z;
    let t=this.effectTime;
    if(this.effect==='wave'&&t<.3)ax+=.145*Math.sin(t*Math.PI*2/.30);
    if(this.effect==='storm'&&t<1.05)ax+=.52*Math.sin(t*Math.PI*6);
    if(this.effect==='tap'&&t>=.145&&t<.160)az+=.30;
    const turn=this.effect==='spin'&&t<1.12?342:0;
    if(t>1.12)this.effect='';
    this.core.reading(ax,y,az,(y*prev[2]-z*prev[1])*scale,(z*prev[0]-x*prev[2])*scale,(x*prev[1]-y*prev[0])*scale+turn);
    this.base=[x,y,z];this.effectTime+=.005;
  }
  step(ms){
    this.left+=ms;
    while(this.left>=5){
      const span=Math.min(40,5*Math.floor(this.left/5));
      if(this.autoplay)this.steer();
      for(let i=0;i<span;i+=5)this.sample();
      this.core.advance(span);this.left-=span;this.t+=span;
    }
  }
  rgba(){
    this.core.frame();
    const src=this.pixels,d=this.image;
    for(let i=0,j=0;i<57600;i++){
      const v=src[i];
      d[j++]=(v>>11)*255/31;d[j++]=((v>>5)&63)*255/63;d[j++]=(v&31)*255/31;d[j++]=255;
    }
    return d;
  }
}
if(typeof module!=='undefined')module.exports=Simulator;
