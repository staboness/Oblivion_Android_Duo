'use strict';

// Optional layouts for format-1 packages. Data and actions remain in the
// existing HUD/journal modules, including the native generation guard.
(() => {
  const root = document.documentElement;
  const css = getComputedStyle(root);
  const option = (name, allowed) => {
    const value = css.getPropertyValue('--' + name).trim();
    return allowed.includes(value) ? value : '';
  };
  const hud = option('hud-layout', ['classic', 'ring', 'tablets', 'navigation', 'manuscript', 'spheres']);
  if (!hud) return; // Original parchment and older custom packages.
  const journalLayout = option('journal-layout', ['classic', 'tablets', 'bottom', 'chapters', 'glass']) || 'classic';
  root.dataset.obui = option('material', ['glass', 'dark', 'plain', 'stone', 'console', 'book', 'liquid']) || 'plain';
  root.dataset.hud = hud;
  root.dataset.journal = journalLayout;
  const byId = id => document.getElementById(id);
  const t = key => window.duoText(key);
  const gameHud = byId('game-hud'), journal = byId('duo-journal');
  const sections = byId('journal-sections'), sheet = journal.querySelector('.journal-sheet');
  const effects = byId('hud-effects');
  const create = (tag, cls, text) => {
    const node = document.createElement(tag);
    if (cls) node.className = cls;
    if (text !== undefined) node.textContent = text;
    return node;
  };
  const svg = (tag, attributes) => {
    const node = document.createElementNS('http://www.w3.org/2000/svg', tag);
    for (const [key, value] of Object.entries(attributes)) node.setAttribute(key, value);
    return node;
  };
  const setText = (node, value) => { if (node.textContent !== value) node.textContent = value; };
  const readValue = n => Number.isFinite(n) ? String(Math.round(n)) : '—';
  const fraction = (n, max) => Number.isFinite(n) && Number.isFinite(max) && max > 0
    ? Math.max(0, Math.min(1, n / max)) : 0;

  // Separate numeric labels and meters so large values cannot resize an
  // adjacent stat. Only these nodes change when resource values change.
  const gauges = hud === 'classic' ? [] : Array.from(gameHud.querySelectorAll('.vital'), row => {
    const gauge = create('div', 'collection-gauge');
    const current = create('output', 'collection-current', '—');
    const maximum = create('span', 'collection-max', '/ —');
    const numbers = create('div', 'collection-numbers');
    numbers.append(current, maximum);
    const fill = create('div', 'collection-liquid');
    let arc;
    if (hud === 'ring') {
      const ring = svg('svg', { viewBox:'0 0 100 100', 'aria-hidden':'true' });
      ring.classList.add('collection-ring');
      const attributes = {cx:50, cy:50, r:46, fill:'none', 'stroke-width':3, pathLength:100};
      ring.append(svg('circle', {...attributes, class:'ring-track'}));
      arc = svg('circle', {...attributes, class:'ring-fill', 'stroke-dasharray':'100', 'stroke-dashoffset':'100', transform:'rotate(-90 50 50)'});
      ring.append(arc);
      gauge.append(ring);
    } else if (hud === 'spheres') gauge.append(fill);
    gauge.append(numbers);
    row.append(gauge);
    if (hud==='manuscript') {
      row.querySelector('.vital-label').append(maximum);
    }
    return {row, current, maximum, arc};
  });

  const instruments=window.createDuoInstruments({hud, journalLayout, gameHud, journal, effects, svg, create});
  const updateHud = window.updateHud;
  window.updateHud = state => {
    updateHud(state);
    const values=state.ready ? state.values || [] : [];
    gauges.forEach(({row,current,maximum,arc},i)=>{
      const a=values[i*2], b=values[i*2+1], part=fraction(a,b);
      setText(current,readValue(a));
      const prefix=hud==='manuscript'?t('Maximum')+' ':hud==='tablets'?t('Max')+' ':'/ ';
      setText(maximum,prefix+readValue(b));
      if (hud!=='ring') current.classList.toggle('long-stat',current.textContent.length>3);
      if (hud==='tablets'||hud==='navigation') row.style.setProperty('--level',String(part));
      else row.style.setProperty('--fill',100*part+'%');
      if (arc) arc.setAttribute('stroke-dashoffset',100*(1-part));
    });
    instruments.dial?.(state);
  };

  // The journal currently uses fixed menu actions rather than remapped
  // world actions (X opens details; shoulder buttons switch sections).
  // Use the journal's real family, not the gameplay binding for Cast/Jump.
  const glyphs = {
    0:['↑','↓','Enter','Esc',''],
    1:['LB','RB','A','B','X'],
    2:['L','R','B','A','Y'],
    3:['L1','R1','×','○','□']
  };
  const roman=['I','II','III','IV'];
  const footer=create('div','collection-actions');
  footer.hidden=true;
  const actionLabels = ['Select','Selection details','Back'];
  const hints=actionLabels.map(label=>{
    const hint=create('span','collection-hint');
    const glyph=create('b','');
    const caption=create('span','',label);
    hint.append(glyph,caption); footer.append(hint);
    return {hint,glyph,caption,label};
  });
  sheet.append(footer);
  const names=['Character','Inventory','Magic','Map & Quests'];
  let lastSection=-1, expanded=false, header, lastLayout='';
  const full = create('button','collection-expand','⛶');
  full.type='button';
  full.setAttribute('aria-label','Expand map');
  byId('journal-map').querySelector('.journal-zoom').prepend(full);
  function expand(value) {
    expanded=value;
    journal.classList.toggle('map-expanded',value);
    full.textContent=value?'↙':'⛶';
    full.setAttribute('aria-label',t(value?'Restore map':'Expand map'));
  }
  full.addEventListener('click',()=>expand(!expanded));
  function navButton(direction,state) {
    const node=create('button','collection-step');
    node.type='button';
    node.disabled=!!state.modal;
    const arrow=create('span','',direction<0?'‹':'›');
    const legend=create('small','collection-shoulder');
    node.append(arrow,legend);
    node.setAttribute('aria-label',t(names[(state.section+direction+4)%4]));
    node.addEventListener('click',()=>sections.querySelectorAll('.collection-section')[(state.section+direction+4)%4]?.click());
    return node;
  }
  // Heading and chapter markers are rebuilt only when native tabs change.
  const renderJournal=window.renderDuoJournal;
  window.renderDuoJournal=state=>{
    renderJournal(state);
    if (!Number.isInteger(state.section)) {lastSection=-1;expand(false);return;}
    const isMap=state.section===3 && state.page<=2;
    journal.classList.toggle('collection-map-page',isMap);
    if (!isMap && expanded) expand(false);
    full.disabled=!!state.modal;
    const tabs=Array.from(sections.children).filter(el=>el.tagName==='BUTTON' && !el.classList.contains('collection-step'));
    const carousel=journalLayout==='tablets'||journalLayout==='chapters';
    const titleNeeded=carousel||journalLayout==='glass'||journalLayout==='bottom';
    if (!state.loot && tabs.length===4 && !tabs[0].classList.contains('collection-section')) {
      tabs.forEach((tab,i)=>{
        tab.classList.add('collection-section');
        tab.setAttribute('aria-label',t(names[i]));
        if(journalLayout==='chapters') tab.hidden=true;
      });
      if(titleNeeded) {
        header=create('div','collection-section-heading');
        const title=create('div','collection-title',t(names[state.section]));
        if(carousel) {
          const label=create('small','collection-chapter', t(journalLayout==='tablets'?'Tablet':'Chapter')+' '+roman[state.section]);
          header.append(navButton(-1,state));
          const center=create('div','collection-chapter-title');
          center.append(label,title);
          header.append(center,navButton(1,state));
          sections.append(header);
        } else {
          header.append(title);
          // Heading stays above the list even when the main tabs are below.
          sheet.querySelector('.collection-section-heading')?.remove();
          sheet.prepend(header);
        }
        if(lastSection!==state.section && !isMap && carousel) {
          const moving=header.querySelector('.collection-chapter-title');
          moving.animate(journalLayout==='chapters'
            ? [{opacity:.55,transform:'perspective(450px) rotateY(-12deg)'},{opacity:1,transform:'perspective(450px) rotateY(0deg)'}]
            : [{opacity:.4,transform:'translateX(10px)'},{opacity:1,transform:'translateX(0)'}], {duration:180,easing:'ease-out'});
        }
      }
      instruments.tabs(tabs,header);
    }
    if(state.loot) sheet.querySelector('.collection-section-heading')?.remove();
    const layout=state.layout===4 ? state.padLayout : state.layout;
    const keys=glyphs[layout]||glyphs[state.padLayout]||glyphs[0];
    const hintKey=String(layout)+':'+!!state.live+':'+!!state.loot;
    footer.hidden=!!state.live || !!state.loot || !!state.modal || layout===4;
    hints.forEach((hint,i)=>{
      setText(hint.glyph,keys[[2,4,3][i]]);
      setText(hint.caption,t(hint.label));
      hint.hint.hidden=!hint.glyph.textContent || (i===1 && (isMap || state.section===0));
    });
    if(header && (lastLayout!==hintKey || lastSection!==state.section || !header.dataset.hints)) {
      const legends=header.querySelectorAll('.collection-shoulder');
      legends.forEach((legend,i)=>setText(legend,state.live||state.loot?'':keys[i]));
      header.dataset.hints=hintKey;
    }
    lastLayout=hintKey;lastSection=state.section;
    // Keep details on demand rather than a permanent side panel. Existing
    // native row inspection/drop actions and list scroll state are unchanged.
  };
})();
