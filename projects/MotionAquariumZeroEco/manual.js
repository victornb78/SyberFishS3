  const effects=all('#manual [data-effect]');
  const labels={shake:'轻晃',tsunami:'海啸',vortex:'漩涡',sleep:'一键静置'};
  const feedback={shake:'水面轻轻晃动',tsunami:'海啸来了，鱼群开始躲避',vortex:'漩涡已形成',sleep:'鱼缸开始渐暗，轻移即可唤醒'};
  Object.assign(errors,{
    wave_off:'请先在功能设置里开启摇晃水面。',
    tsunami_off:'请先在功能设置里开启海底海啸。',
    sleep_off:'请先在功能设置里开启睡眠模式。',
    game_active:'请先退出玩法，回到鱼缸。'
  });
  function enableEffects(disabled){
    for(const b of effects){
      if(!state){b.disabled=true;continue}
      const action=b.dataset.effect;
      const active=(action==='tsunami'&&state.storm)||(action==='vortex'&&state.spin);
      const off=(action==='shake'&&!state.wave)||(action==='tsunami'&&!state.tsunami);
      const sleep=action==='sleep',wake=sleep&&state.restRequested;
      b.disabled=disabled||state.game!=='off'||off||state.effectsBusy||(sleep&&(!state.sleep||state.food>0));
      b.classList.toggle('playing',active||wake);
      b.querySelector('span').textContent=wake?'唤醒鱼缸':sleep&&!state.sleep?'静置已关':
        labels[action]+(active?'中':off?'已关':'');
    }
  }
  function showEffects(s){
    const game=s.game!=='off';
    el('manual').classList.toggle('inGame',game);
    const hint=el('sceneHint');
    if(!game){
      if(s.restRequested)hint.textContent=s.imu==='ready'?'静置中，轻移或点按唤醒':'静置中，点按即可唤醒';
      else if(s.spin)hint.textContent='漩涡消散后可再次触发';
      else if(s.effectsBusy)hint.textContent='海浪平复后可再次触发';
      else if(s.food&&s.sleep)hint.textContent='剩余 '+s.food+' 粒，吃完可静置';
      else if(demo)hint.textContent='点击下方按钮试一试';
      else if(s.imu!=='ready')hint.textContent='传感器离线也能操作';
    }
    const note=el('effectNote');
    const off=[!s.wave&&'摇晃水面',!s.tsunami&&'海底海啸',!s.sleep&&'睡眠模式'].filter(Boolean);
    note.hidden=game||!off.length;
    note.textContent=off.length?'在「功能设置」中开启'+off.join('、')+'后即可使用。':'';
  }
  for(const button of effects)button.onclick=()=>{
    if(button.disabled||!state||writing||backoff)return;
    const action=button.dataset.effect;
    if(action==='sleep'&&state.restRequested)return mutate('/api/wake',{},'正在唤醒');
    mutate('/api/effect',{action},action==='sleep'&&state.imu!=='ready'?'鱼缸开始渐暗，点按即可唤醒':feedback[action]);
  };
