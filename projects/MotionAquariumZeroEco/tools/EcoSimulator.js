class EcoSimulator extends Simulator {
  constructor(bytes,seed){
    super(bytes,seed);
    // The shared simulator generates readings for the original mounting.
    // Simulate this build's flipped board, then use the real firmware input.
    const c=this.core;
    this.core={...c,advance:c.ecoAdvance,reading:(ax,ay,az,gx,gy,gz)=>
      c.mountedReading(-ax,-ay,az,-gx,-gy,gz)};
  }
  state(){
    this.core.ecoState();
    const s=this.parse();
    if(s.error)throw Error(s.error);
    return s;
  }
  request(path,params={}){
    if(path!=='/api/rotation'&&path!=='/api/effect'){
      const state=super.request(path,params);
      if(path==='/api/scene'||path==='/api/game')this.core.resetTilt();
      return state;
    }
    this.io.fill(0);
    const field=path==='/api/rotation'?params.degrees:params.action;
    const value=this.encoder.encode(String(field??''));
    if(value.length>=64)throw Error('invalid_argument');
    this.io.set(this.encoder.encode(path));
    this.io.set(value,64);
    if(this.core.ecoRequest())throw Error(this.parse().error);
    return this.state();
  }
}
