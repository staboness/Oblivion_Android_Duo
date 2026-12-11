'use strict';

(() => {
  const sectionNames = ['Character', 'Inventory', 'Magic', 'Map & Quests'];
  const pageNames = [
    ['Profile', 'Attributes', 'Skills', 'Factions', 'Statistics'],
    ['All', 'Weapons', 'Apparel', 'Alchemy', 'Misc.'],
    ['All', 'Target', 'Touch', 'Self', 'Active Effects'],
    ['Local Map', 'World Map', 'Active Quest', 'Current Quests', 'Completed'],
  ];
  const controlHints = [
    '↑ ↓  Sections   ·   ← →  Tabs   ·   Enter  Confirm',
    'A  Confirm   ·   B  Back   ·   X  Inspect   ·   Y  Next tab',
    'B  Confirm   ·   A  Back   ·   Y  Inspect   ·   X  Next tab',
    '×  Confirm   ·   ○  Back   ·   □  Inspect   ·   △  Next tab',
    '',
  ];
  const journal = document.getElementById('duo-journal');
  const live = document.getElementById('live-layout');
  const sections = document.getElementById('journal-sections');
  const pages = document.getElementById('journal-pages');
  const rows = document.getElementById('journal-rows');
  const detail = document.getElementById('journal-detail');
  const hints = document.getElementById('journal-hints');
  const close = document.getElementById('journal-close');
  const map = document.getElementById('journal-map');
  const mapLayer = document.getElementById('journal-map-layer');
  const mapImage = document.getElementById('journal-map-image');
  const mapMarkers = document.getElementById('journal-markers');
  const mapLabel = document.getElementById('journal-map-label');
  const resources = journal.querySelectorAll('header output');
  let port;
  let state = {};
  let rowFingerprint = '';
  let mapPath = '';
  let scale = 1, offsetX = 0, offsetY = 0;
  let moved = false;
  let markerTarget;
  const pointers = new Map();

  window.addEventListener('message', event => {
    if (event.data !== 'oblivion-duo-journal' || event.ports.length !== 1 || port) return;
    port = event.ports[0];
    port.start();
  });

  function send(op, arg = 0, event) {
    port?.postMessage(JSON.stringify([op, arg, state.generation || 0, event?.pointerType === 'touch']));
  }

  function button(label, type, value, active) {
    const element = document.createElement('button');
    element.type = 'button';
    element.textContent = label;
    element.disabled = !!state.modal;
    if (active) element.setAttribute('aria-current', 'true');
    element.addEventListener('click', event => send(type, value, event));
    return element;
  }

  function cleanText(value) {
    return (value || '').replace(/<br\s*\/?>/gi, '\n').replace(/<\/?[A-Za-z][^>]*>/g, '').trim();
  }

  function texture(path) {
    return '/journal-texture/' + encodeURIComponent(path);
  }

  function renderRows() {
    const data = state.rows || [];
    const key = JSON.stringify([state.section, state.page, data, !!state.modal]);
    if (key !== rowFingerprint) {
      rowFingerprint = key;
      rows.replaceChildren();
      if (!data.length) {
        const empty = document.createElement('p');
        empty.className = 'journal-empty';
        empty.textContent = 'No entries';
        rows.append(empty);
      }
      data.forEach((value, index) => {
        const line = button('', 3, index, false);
        line.className = 'journal-row';
        if (value.icon) {
          const image = new Image();
          image.alt = '';
          image.loading = 'lazy';
          image.src = texture(value.icon);
          image.onerror = () => { image.hidden = true; };
          line.append(image);
        }
        const label = document.createElement('span');
        label.textContent = cleanText(value.name);
        line.append(label);
        const info = document.createElement('small');
        info.textContent = [value.equipped ? 'Equipped' : '', cleanText(value.detail).split('\n').slice(0, 3).join('\n')]
          .filter(Boolean).join('\n');
        if (info.textContent) line.append(info);
        rows.append(line);
      });
    }
    const selected = rows.children[state.selected];
    const focused = rows.children[state.focus];
    for (const row of rows.children) {
      row.classList.toggle('focused', row === focused);
      if (row === selected) row.setAttribute('aria-current', 'true');
      else row.removeAttribute('aria-current');
    }
    if (focused && state.focus !== state.previousFocus) focused.scrollIntoView({ block: 'nearest' });
  }

  function drawMap() {
    const key = state.mapRevision ? '/journal-local/' + state.mapRevision : state.map ? texture(state.map) : '';
    if (key !== mapPath) {
      mapPath = key;
      mapImage.hidden = !key;
      if (key) mapImage.src = key;
      else mapImage.removeAttribute('src');
    }
    mapLabel.textContent = state.location || '';
    mapMarkers.replaceChildren(...state.rows.map((marker, index) => {
      const pin = button(marker.player ? '▲' : marker.action ? '◆' : '◇', 3, index, index === state.selected);
      pin.className = 'map-marker' + (index === state.focus ? ' focused' : '');
      pin.style.left = (marker.x * 100) + '%';
      pin.style.top = (marker.y * 100) + '%';
      pin.dataset.marker = index;
      pin.title = marker.name;
      pin.setAttribute('aria-label', marker.name);
      return pin;
    }));
    transformMap();
  }

  function renderDetail() {
    const entry = state.rows[state.selected];
    detail.hidden = !entry;
    detail.replaceChildren();
    if (!entry) return;
    const title = document.createElement('strong');
    title.textContent = cleanText(entry.name);
    const description = document.createElement('p');
    description.textContent = cleanText(state.detail || entry.detail);
    detail.append(title, description);
  }

  window.renderDuoJournal = next => {
    const previous = state;
    state = next;
    const active = Number.isInteger(state.section);
    journal.hidden = !active;
    live.hidden = active;
    if (!active) {
      rowFingerprint = '';
      return;
    }
    if (previous.section !== state.section || previous.page !== state.page || previous.modal !== state.modal) {
      sections.replaceChildren(...sectionNames.map((name, index) => button(name, 1, index, state.section === index)));
      pages.replaceChildren(...pageNames[state.section].map((name, index) => button(name, 2, index + 1, state.page === index + 1)));
      rows.scrollTop = 0;
      if (previous.section !== state.section || previous.page !== state.page) {
        scale = 1; offsetX = 0; offsetY = 0;
      }
    }
    const isMap = state.section === 3 && state.page <= 2;
    map.hidden = !isMap;
    rows.hidden = isMap;
    if (isMap) drawMap();
    else {
      state.previousFocus = previous.focus;
      renderRows();
    }
    renderDetail();
    const waiting = state.modal || (state.selected >= 0 && state.rows[state.selected]?.action);
    hints.textContent = waiting ? 'Confirm on the top screen' : controlHints[state.layout] || '';
    close.disabled = !!state.modal;
    const closeGlyph = ['Tab', 'B', 'A', '○'][state.layout];
    close.textContent = closeGlyph && !waiting ? closeGlyph + '  Close' : 'Close';
  };

  window.updateJournalResources = values => {
    resources.forEach((output, index) => {
      const current = values[index * 2];
      const maximum = values[index * 2 + 1];
      output.textContent = Number.isFinite(current) && Number.isFinite(maximum) ? Math.round(current) + '/' + Math.round(maximum) : '—';
    });
  };

  close.addEventListener('click', event => send(5, 0, event));
  mapImage.onerror = () => { mapImage.hidden = true; };

  function transformMap() {
    const aspect = state.mapAspect || 1;
    const width = Math.min(map.clientWidth, map.clientHeight * aspect);
    const height = width / aspect;
    mapLayer.style.width = width + 'px';
    mapLayer.style.height = height + 'px';
    const extraX = Math.max(0, width * scale - map.clientWidth) / 2;
    const extraY = Math.max(0, height * scale - map.clientHeight) / 2;
    offsetX = Math.max(-extraX, Math.min(extraX, offsetX));
    offsetY = Math.max(-extraY, Math.min(extraY, offsetY));
    mapLayer.style.transform = 'translate(-50%, -50%) translate(' + offsetX + 'px, ' + offsetY + 'px) scale(' + scale + ')';
  }
  new ResizeObserver(transformMap).observe(map);

  function zoom(factor) {
    scale = Math.max(1, Math.min(5, scale * factor));
    transformMap();
  }

  function span() {
    const [a, b] = Array.from(pointers.values());
    return a && b ? Math.hypot(a.x - b.x, a.y - b.y) : 0;
  }

  map.addEventListener('pointerdown', event => {
    if (state.modal || event.target.closest('.journal-zoom')) return;
    if (!pointers.size) {
      moved = false;
      markerTarget = event.target.closest('[data-marker]')?.dataset.marker;
    }
    if (pointers.size === 1) moved = true;
    pointers.set(event.pointerId, { x: event.clientX, y: event.clientY });
    map.setPointerCapture(event.pointerId);
  });
  map.addEventListener('pointermove', event => {
    const previous = pointers.get(event.pointerId);
    if (!previous) return;
    const before = span();
    const dx = event.clientX - previous.x;
    const dy = event.clientY - previous.y;
    pointers.set(event.pointerId, { x: event.clientX, y: event.clientY });
    if (Math.abs(dx) + Math.abs(dy) > 2) moved = true;
    if (before > 0) zoom(span() / before);
    else if (moved) {
      offsetX += dx;
      offsetY += dy;
      transformMap();
    }
  });
  function release(event) {
    if (!pointers.delete(event.pointerId)) return;
    if (!pointers.size && !moved && markerTarget !== undefined && event.type === 'pointerup') {
      send(3, Number(markerTarget), event);
    }
  }
  map.addEventListener('pointerup', release);
  map.addEventListener('pointercancel', release);
  map.addEventListener('wheel', event => {
    event.preventDefault();
    zoom(event.deltaY < 0 ? 1.15 : 1 / 1.15);
  }, { passive: false });
  map.querySelector('.journal-zoom').addEventListener('click', event => {
    if (event.target.dataset.scale) zoom(event.target.dataset.scale === 'in' ? 1.3 : 1 / 1.3);
  });
})();
