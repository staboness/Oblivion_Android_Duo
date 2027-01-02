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
  else if(material==='glass') compass.dataset.scale='polished';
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
  // The second path is the enamel detail. All symbols share a 24-unit
  // view box so the same buttons can be used at different display densities.
  const emblems=material==='dark' ? [
    // Hood and eyes
    ['M2 21l1.5-3 4-2.5L5 13C5 7 8 3.5 12 1.8 16 3.5 19 7 19 13l-2.5 2.5 4 2.5L22 21 M5 13c1.7-3 4-5.3 7-6.5 3 1.2 5.3 3.5 7 6.5 M7.5 15.5 12 20l4.5-4.5',
     'M7.8 10.8l3.3 1.2-.5 1.4-2.1-.6zM16.2 10.8 12.9 12l.5 1.4 2.1-.6z'],
    // Leather satchel and diamond clasp
    ['M8.5 6V4a2 2 0 0 1 2-2h3a2 2 0 0 1 2 2v2 M4.5 6h15L22 10l-1 9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2L2 10z M2 10l7 3m6 0 7-3M6.5 12v5.5m11-5.5v5.5',
     'M12 9.5l2.4 3.4-2.4 3.5-2.4-3.5z'],
    // Crescent and spell star
    ['M13 2a10 10 0 1 0 9 12.5C14 18 7 10 13 2Z',
     'M18 1.7l1.35 4.65L23 8l-3.65 1.45L18 14l-1.4-4.55L13 8l3.6-1.65z'],
    // Folded map and waypoint
    ['M8 4 2 6.5V21l6-2.5 7 2.5 7-2.5V8 M8 4v14.5M15 16v5 M11.5 6a4.5 4.5 0 1 1 9 0c0 3-4.5 7.5-4.5 7.5S11.5 9 11.5 6Z',
     'M17.7 6a1.7 1.7 0 1 1-3.4 0 1.7 1.7 0 1 1 3.4 0']
  ] : [
    ['M8 7a4 4 0 1 0 8 0 4 4 0 1 0-8 0M4 21a8 8 0 0 1 16 0'],
    ['M9 5V3h6v2 M5 21V10a7 5 0 0 1 14 0v11Z M8 21v-7h8v7M9 10h6 M8 17h8'],
    ['M11 3 14 10 21 13 14 16 11 23 8 16 1 13 8 10Z M19 2v5M16.5 4.5h5'],
    ['M2 5 9 3 15 6 22 4V19L15 21 9 18 2 20Z M9 3V18M15 6v15']
  ];
  function tabs(nodes,header) {
    if(journalLayout==='tablets') carve(header?.querySelector('.collection-chapter-title'),'title');
    if(!['bottom','glass'].includes(journalLayout))return;
    nodes.forEach((tab,i)=>{
      const stamp=tab.querySelector('.journal-tab-icon');
      const art=svg('svg',{viewBox:'0 0 24 24',fill:'none',stroke:'currentColor',
        'stroke-width':1.65,'stroke-linecap':'round','stroke-linejoin':'round'});
      const [outline,detail]=emblems[i];
      art.append(svg('path',{d:outline}));
      if(detail) art.append(svg('path',{d:detail,stroke:'none',fill:'var(--emblem-detail,currentColor)'}));
      stamp.classList.add('section-emblem');
      stamp.append(art);
    });
  }
  return {dial,tabs};
};
