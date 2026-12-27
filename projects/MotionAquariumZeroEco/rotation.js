  const angles=all('[data-rotation]');
  function showAngle(s){
    for(const b of angles)b.setAttribute('aria-pressed',String(s.rotation===Number(b.dataset.rotation)));
  }
  for(const b of angles)b.onclick=()=>{
    if(!state||writing||backoff)return;
    const degrees=b.dataset.rotation,note=el('saveNote');
    if(state.rotation===Number(degrees)){
      note.textContent='当前屏幕方向为 '+degrees+'°';
      return;
    }
    note.textContent='正在旋转屏幕…';
    mutate('/api/rotation',{degrees},null,s=>{
      note.textContent=s.rotation===Number(degrees)?
        '屏幕已旋转至 '+degrees+'°'+(demo?' · 仅本次试玩':' · 已保存'):'未确认新方向，请重试';
    });
  };
