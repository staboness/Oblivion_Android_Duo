'use strict';

// The physical bezel, lubber mark and needle are fixed. Bearings are absolute
// degrees clockwise from north. Only the dial and its targets turn together.
window.createNavigatorDial = (parent, effects, svg, create) => {
  const panel = create('div', 'collection-navigation');
  const chamber = create('div', 'dial-chamber');
  const face = svg('svg', {viewBox:'0 0 240 240', preserveAspectRatio:'xMidYMid meet', role:'img'});
  face.classList.add('collection-dial');
  const gradient = (type,id,stops,attributes={}) => {
    const node=svg(type,{id,...attributes});
    for (const [offset,color] of stops) node.append(svg('stop',{offset,'stop-color':color}));
    return node;
  };
  const defs=svg('defs',{});
  defs.append(
    gradient('radialGradient','nav-well',[[0,'#303a40'],[.6,'#1e262b'],[1,'#0e1418']]),
    gradient('linearGradient','nav-steel',[[0,'#849191'],[.35,'#454e52'],[.7,'#657073'],[1,'#30393f']],{x2:'80%',y2:'100%'}),
    gradient('linearGradient','nav-brass',[[0,'#ffe9b8'],[.55,'#d8c29a'],[1,'#947c53']],{x2:'100%',y2:'75%'})
  );
  face.append(defs);
  const circle = (r,fill,stroke,width) => svg('circle',{cx:120,cy:120,r,fill,stroke,'stroke-width':width});
  face.append(circle(114,'url(#nav-well)','url(#nav-steel)',3.2),
    circle(109,'none','#0c1012',5),circle(106,'none','#546064',1.25),
    circle(68,'none','#444f56',1.1));
  const moving=svg('g',{});
  for(let i=0;i<36;i++) {
    const major=i%9===0;
    moving.append(svg('line',{x1:120,y1:18,x2:120,y2:major?37:26,
      transform:'rotate('+i*10+' 120 120)',class:major?'dial-major':'dial-tick'}));
  }
  const targets=svg('g',{});
  moving.append(targets);
  const labels=Array.from({length:4},(_,i)=>svg('text',{'text-anchor':'middle',
    'dominant-baseline':'central',class:'dial-label'+(i===0?' dial-north':'')}));
  face.append(moving,...labels,
    svg('path',{d:'M120 75 L140 145 L120 134 L100 145 Z',fill:'#13191c',stroke:'#121618','stroke-width':2}),
    svg('path',{d:'M120 73 L139 142 L120 131 L101 142 Z',fill:'url(#nav-brass)',stroke:'#bca47b','stroke-width':1}),
    svg('path',{d:'M120 74 L120 131 L101 142 Z',fill:'#a99065'}),
    svg('path',{d:'M120 74 L137 139 L120 130 Z',fill:'#e5d0a6'}),
    circle(5.3,'#f3dfb8','#d4bf96',1),
    svg('path',{d:'M109 1 L131 1 L120 17 Z',fill:'url(#nav-brass)',stroke:'#453d30','stroke-width':.5}));
  const readout=create('output','collection-bearing','—');
  const caption=(block,key)=>{
    const h=create('h2','instrument-title',key);
    h.dataset.caption=key;
    block.prepend(h);
  };
  caption(parent.querySelector('.vitals'),'Vitals');
  caption(panel,'Navigation');
  caption(parent.querySelector('.equipment'),'Equipped');
  const benefits=create('div','dial-effects');
  caption(benefits,'Active benefits');
  benefits.append(effects);
  chamber.append(face);
  panel.append(chamber,readout,benefits);
  parent.insertBefore(panel,parent.querySelector('.equipment'));

  const names=document.querySelectorAll('#compass-ticks span:not(.minor)');
  const pins=[];
  let previous, language;
  return state => {
    const sample=state.ready ? state.values?.[6] : null;
    const valid=Number.isFinite(sample) && sample>=0;
    const bearing=valid?sample%360:0;
    const locale=document.documentElement.lang;
    const heading=valid?bearing:null;
    if(previous!==heading || language!==locale) {
      previous=heading;
      language=locale;
      moving.setAttribute('transform','rotate('+(-bearing)+' 120 120)');
      labels.forEach((label,i)=>{
        const theta=(i*90-bearing)*Math.PI/180;
        label.setAttribute('x',120+74*Math.sin(theta));
        label.setAttribute('y',120-74*Math.cos(theta));
        const text=names[2*i].textContent;
        if(label.textContent!==text) label.textContent=text;
      });
      const value=valid ? names[Math.round(bearing/45)%8].textContent+' · '+String(Math.round(bearing)%360).padStart(3,'0')+'°' : '—';
      if (readout.textContent!==value) readout.textContent=value;
      face.setAttribute('aria-label',valid?window.duoText('Bearing')+' '+value:window.duoText('Compass unavailable'));
    }
    let count=0;
    const goals=valid?state.questBearings||[]:[];
    for(let i=0;i<goals.length;i++){
      const angle=goals[i];
      if(!Number.isFinite(angle)) continue;
      if(!pins[count]){
        const pin=svg('path',{d:'M120 15 L128 24 L120 33 L112 24 Z'});
        pins.push(pin);
        targets.append(pin);
      }
      const pin=pins[count++];
      const rotation='rotate('+angle+' 120 120)';
      const cls=state.questThroughDoors?.[i]===false?'dial-local':'dial-goal';
      if(pin.getAttribute('transform')!==rotation) pin.setAttribute('transform',rotation);
      if(pin.getAttribute('class')!==cls) pin.setAttribute('class',cls);
    }
    while(pins.length>count) pins.pop().remove();
  };
};
