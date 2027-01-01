'use strict';

window.createDuoInstruments = ({hud, journalLayout, gameHud, journal, effects, svg, create}) => {
  const root=document.documentElement;
  const material=root.dataset.obui;
  const compass=document.getElementById('compass');
  const inventory=gameHud.querySelector('.equipment');
  const resources=journal.querySelectorAll('.journal-resources > span');
  const shortNames=['HP','MP','FP'];
  const dial=hud==='navigation'?window.createNavigatorDial(gameHud,effects,svg,create):null;
  const carve=(hud==='tablets'||journalLayout==='tablets')?window.createStoneRelief(svg):null;
  const tracks=material==='stone'||material==='liquid'||material==='dark';
  const compactResources=['tablets','bottom','glass','chapters'].includes(journalLayout);
  if(tracks) compass.dataset.scale='graduated';
  if(['glass','dark','liquid','stone','book'].includes(material)){
    inventory.classList.add('paired-gear');
    const clasp=create('i','gear-clasp');
    clasp.setAttribute('aria-hidden','true');
    inventory.append(clasp);
  }

  if(hud==='tablets') {
    carve(gameHud,'frame');
    carve(compass,'compass');
    const icons=[
      'M16 28 5 17C-3 7 9 0 16 9 23 0 35 7 27 17Z',
      'M16 1 20 12 31 16 20 20 16 31 12 20 1 16 12 12Z M16 7 25 16 16 25 7 16Z',
      'M19 1 5 19 14 19 12 31 27 12 18 12Z'
    ];
    gameHud.querySelectorAll('.vital').forEach((row,i)=>{
      carve(row,'vital');
      const illustration=row.querySelector('svg');
      illustration.replaceChildren(svg('path',{d:icons[i]}));
    });
    inventory.querySelectorAll('.item').forEach(node=>carve(node,'gear'));
  }
  if(hud==='navigation') {
    gameHud.querySelectorAll('.vital-label span').forEach((label,i)=>{
      label.dataset.caption=shortNames[i];
      label.textContent=shortNames[i];
    });
  }
  if(compactResources || material==='glass' || material==='dark') {
    resources.forEach((value,i)=>{
      value.dataset.aria=value.dataset.caption;
      value.dataset.caption=shortNames[i];
      value.firstChild.nodeValue=shortNames[i]+' ';
      if(journalLayout==='tablets') carve(value,'stat');
    });
  }
  if(compactResources) {
    const refresh=window.updateJournalResources;
    window.updateJournalResources=values=>{
      refresh(values);
      resources.forEach((node,i)=>{
        const output=node.querySelector('output');
        const current=Number.isFinite(values[2*i])?String(Math.round(values[2*i])):'—';
        const limit=Number.isFinite(values[2*i+1])?'/'+Math.round(values[2*i+1]):'';
        if(output.dataset.current!==current) output.dataset.current=current;
        if(output.dataset.limit!==limit) output.dataset.limit=limit;
      });
    };
  }
  const outlines=[
    'M8 7a4 4 0 1 0 8 0 4 4 0 1 0-8 0M4 21a8 8 0 0 1 16 0',
    'M9 5V3h6v2 M5 21V10a7 5 0 0 1 14 0v11Z M8 21v-7h8v7M9 10h6 M8 17h8',
    'M11 3 14 10 21 13 14 16 11 23 8 16 1 13 8 10Z M19 2v5M16.5 4.5h5',
    'M2 5 9 3 15 6 22 4V19L15 21 9 18 2 20Z M9 3V18M15 6v15'
  ];
  function tabs(nodes,header) {
    if(journalLayout==='tablets') carve(header?.querySelector('.collection-chapter-title'),'title');
    if(!['tablets','bottom','glass'].includes(journalLayout))return;
    nodes.forEach((tab,i)=>{
      const stamp=tab.querySelector('.journal-tab-icon');
      const art=svg('svg',{viewBox:'0 0 24 24',fill:'none',stroke:'currentColor',
        'stroke-width':1.65,'stroke-linecap':'round','stroke-linejoin':'round'});
      art.append(svg('path',{d:outlines[i]}));
      stamp.classList.add('section-emblem');
      stamp.append(art);
    });
  }
  return {dial,tabs};
};
