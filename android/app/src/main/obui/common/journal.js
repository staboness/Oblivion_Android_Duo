'use strict';

(() => {
  const sectionNames = ['Character', 'Inventory', 'Magic', 'Map & Quests'];
  const pageNames = [
    ['Profile', 'Attributes', 'Skills', 'Factions', 'Statistics'],
    ['All', 'Weapons', 'Apparel', 'Alchemy', 'Misc.'],
    ['All', 'Target', 'Touch', 'Self', 'Active Effects'],
    ['Local Map', 'World Map', 'Active Quest', 'Current Quests', 'Completed'],
  ];
  const inventoryColumns = [['armor', 'Armor'], ['damage', 'Damage'], ['weight', 'Weight'], ['value', 'Value']];
  const magicColumns = [['power', 'Power'], ['duration', 'Time', 'Duration'], ['magicka', 'Cost', 'Magicka cost']];
  const journal = document.getElementById('duo-journal');
  const live = document.getElementById('live-layout');
  const sections = document.getElementById('journal-sections');
  const pages = document.getElementById('journal-pages');
  const list = document.getElementById('journal-list');
  const columnHeader = document.getElementById('journal-columns');
  const rows = document.getElementById('journal-rows');
  const detail = document.getElementById('journal-detail');
  const map = document.getElementById('journal-map');
  const mapLayer = document.getElementById('journal-map-layer');
  let mapImage = document.getElementById('journal-map-image');
  const mapMarkers = document.getElementById('journal-markers');
  const mapLabel = document.getElementById('journal-map-label');
  const resources = journal.querySelectorAll('header output');
  let port;
  let state = {};
  const cheats = document.getElementById('journal-cheats');
  cheats.addEventListener('click', event => send(10, 0, event));
  let rowFingerprint = '';
  let mapPath = '';
  const mapImages = new Map();
  let markerFingerprint = '';
  let mapContentHeight = 1;
  let displayedMapCell = 0;
  let playerBearing = -1;
  let scale = 1, offsetX = 0, offsetY = 0;
  let moved = false;
  let markerTarget;
  const pointers = new Map();

  // Keep the shared tab atlas ready even when the journal starts hidden.
  const tabAtlas = new Image();
  tabAtlas.src = texture('Menus\\Shared\\all_tabs_icons.dds');
  // Decode the stock world map ahead of the first map-tab visit.
  // The actual worldspace path in each snapshot remains authoritative.
  const stockWorldMap = texture('Menus\\Map\\World\\cyrodiil_resized.dds');
  getMapImage(stockWorldMap, true);
  sections.style.setProperty('--tab-atlas', 'url("' + tabAtlas.src + '")');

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

  function sectionTab(name, index) {
    const tab = button('', 1, index, state.section === index);
    const icon = document.createElement('span');
    icon.className = 'journal-tab-icon';
    icon.setAttribute('aria-hidden', 'true');
    const label = document.createElement('span');
    label.textContent = name;
    tab.append(icon, label);
    return tab;
  }

  function cleanText(value) {
    return (value || '').replace(/<br\s*\/?>/gi, '\n').replace(/<\/?[A-Za-z][^>]*>/g, '').trim();
  }

  function texture(path) {
    return '/journal-texture/' + encodeURIComponent(path.replace(/\\/g, '/').toLowerCase().replace(/^textures\//, ''));
  }

  function columnsForPage() {
    if (state.section === 1) {
      const { page } = state;
      return inventoryColumns.filter(([key]) => {
        if (key === 'armor') return page === 1 || page === 3;
        if (key === 'damage') return page === 1 || page === 2;
        return true;
      });
    }
    if (state.section === 2) return state.page === 5 ? magicColumns.slice(0, 2) : magicColumns;
    return [];
  }

  function renderRows() {
    const data = state.rows || [];
    const key = JSON.stringify([state.section, state.page, data, !!state.modal]);
    if (key !== rowFingerprint) {
      rowFingerprint = key;
      const columns = columnsForPage();
      list.style.setProperty('--journal-column-count', columns.length);
      columnHeader.hidden = !columns.length || !data.length;
      columnHeader.replaceChildren();
      if (!columnHeader.hidden) {
        const name = state.section === 1 ? 'Item' : state.page === 5 ? 'Effect' : 'Spell';
        const captions = [['name', name], ...columns];
        for (const [, caption, fullName] of captions) {
          const heading = document.createElement('span');
          heading.textContent = caption;
          if (fullName) heading.title = fullName;
          columnHeader.append(heading);
        }
      }
      rows.replaceChildren();
      if (!data.length) {
        const empty = document.createElement('p');
        empty.className = 'journal-empty';
        empty.textContent = 'No entries';
        rows.append(empty);
      }
      data.forEach((value, index) => {
        const line = button('', 3, index, false);
        line.className = columns.length ? 'journal-row journal-row-columns' : 'journal-row';
        const title = document.createElement('span');
        title.className = 'journal-row-title';
        if (value.icon) {
          const image = new Image();
          image.alt = '';
          // Start the first screen immediately, even before the list is laid out.
          if (index < 10) {
            image.fetchPriority = 'high';
            image.decoding = 'sync';
          } else {
            image.loading = 'lazy';
          }
          image.src = texture(value.icon);
          image.onerror = () => { image.hidden = true; };
          title.append(image);
        }
        const label = document.createElement('span');
        label.textContent = cleanText(value.name);
        const count = cleanText(value.count);
        if (count) {
          const quantity = document.createElement('small');
          quantity.className = 'journal-item-count';
          quantity.textContent = '×' + count;
          label.append(quantity);
        }
        if (value.equipped) {
          const status = document.createElement('small');
          status.className = 'journal-equipped';
          status.textContent = 'Equipped';
          label.append(status);
        }
        if (value.charge?.max > 0) {
          const points = document.createElement('small');
          points.className = 'journal-charge';
          points.textContent = 'Charge ' + Math.round(value.charge.current) + ' / ' + value.charge.max;
          label.append(points);
        }
        title.append(label);
        line.append(title);
        if (columns.length) {
          const accessible = [cleanText(value.name), count ? `Quantity ${count}` : '', value.equipped ? 'Equipped' : ''];
          for (const [field, caption, fullName] of columns) {
            const cell = document.createElement('small');
            cell.textContent = cleanText(value[field]) || '-';
            line.append(cell);
            accessible.push(`${fullName || caption} ${cell.textContent}`);
          }
          line.setAttribute('aria-label', accessible.filter(Boolean).join(', '));
        } else {
          const info = document.createElement('small');
          const summary = cleanText(value.detail).split('\n').slice(0, 3).join('\n');
          info.textContent = summary || (state.section === 0 ? '-' : '');
          if (info.textContent) line.append(info);
        }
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

  function drawMapMarker(marker, index) {
    const pin = button('', 3, index, index === state.selected);
    pin.className = 'map-marker' + (marker.player ? ' player' : '') + (index === state.focus ? ' focused' : '');
    pin.style.left = (marker.x * 100) + '%';
    pin.style.top = (marker.y * 100) + '%';
    pin.dataset.marker = index;
    pin.title = marker.name;
    pin.setAttribute('aria-label', marker.name);

    const source = new Image();
    source.alt = '';
    source.draggable = false;
    const angle = marker.angle ?? (marker.player && playerBearing >= 0 ? playerBearing * Math.PI / 180 : 0);
    if (marker.crop || marker.tint) {
      const sprite = document.createElement('canvas');
      if (angle) sprite.style.transform = `rotate(${angle}rad)`;
      source.onload = () => {
        const [left, top] = marker.crop || [0, 0];
        const width = marker.crop ? 32 : source.naturalWidth;
        const height = marker.crop ? 32 : source.naturalHeight;
        sprite.width = width;
        sprite.height = height;
        const context = sprite.getContext('2d');
        context.drawImage(source, left, top, width, height, 0, 0, width, height);
        if (marker.tint) {
          context.globalCompositeOperation = 'multiply';
          context.fillStyle = `rgb(${marker.tint.join(',')})`;
          context.fillRect(0, 0, width, height);
          context.globalCompositeOperation = 'destination-in';
          context.drawImage(source, left, top, width, height, 0, 0, width, height);
        }
        pin.append(sprite);
      };
    } else {
      if (angle) source.style.transform = `rotate(${angle}rad)`;
      pin.append(source);
    }
    if (marker.icon) source.src = texture(marker.icon);
    return pin;
  }

  function getMapImage(key, world) {
    let entry = mapImages.get(key);
    if (entry) return entry;
    const image = new Image();
    image.alt = '';
    image.draggable = false;
    image.hidden = true;
    entry = { image, height: 1, ready: false };
    mapImages.set(key, entry);
    // Keep only the latest local revision and current world texture.
    for (const [other] of mapImages) {
      if (other !== key && other.startsWith('/journal-local/') === key.startsWith('/journal-local/')) {
        mapImages.delete(other);
      }
    }
    image.onload = () => {
      entry.height = world ? paintedMapHeight(image) : 1;
      entry.ready = true;
      if (mapPath === key) showMapImage(entry);
    };
    image.onerror = () => {
      mapImages.delete(key);
      if (mapPath === key) mapPath = '';
    };
    image.src = key;
    return entry;
  }

  function showMapImage(entry) {
    if (mapImage !== entry.image) {
      mapImage.removeAttribute('id');
      mapLayer.replaceChild(entry.image, mapImage);
      mapImage = entry.image;
      mapImage.id = 'journal-map-image';
    }
    mapContentHeight = entry.height;
    mapImage.hidden = !entry.ready;
    displayedMapCell = entry.ready ? (state.mapCell || 0) : 0;
    transformMap();
  }

  function drawMap() {
    const key = state.mapRevision ? '/journal-local/' + state.mapRevision : state.map ? texture(state.map) : '';
    if (key !== mapPath) {
      mapPath = key;
      if (key) {
        const entry = getMapImage(key, !state.mapRevision);
        // Keep the correct cell on screen while the refreshed image decodes.
        // Never keep terrain from a different cell or the world map.
        if (entry.ready || !state.mapRevision || !state.mapCell || displayedMapCell !== state.mapCell) showMapImage(entry);
      } else {
        mapImage.hidden = true;
        displayedMapCell = 0;
        mapContentHeight = 1;
      }
    }
    const label = cleanText(state.rows[state.selected]?.name || state.location);
    mapLabel.textContent = key ? label : [label, 'Map unavailable'].filter(Boolean).join(' · ');
    const fingerprint = JSON.stringify([state.page, state.modal, state.focus, state.selected, state.rows]);
    if (fingerprint !== markerFingerprint) {
      markerFingerprint = fingerprint;
      mapMarkers.replaceChildren(...state.rows.map(drawMapMarker));
    }
    transformMap();
  }

  function renderDetail() {
    const entry = state.rows[state.selected];
    const condition = cleanText(entry?.condition);
    let summary = entry?.detail;
    if (state.section === 1) summary = condition && condition !== '-' ? 'Condition ' + condition : '';
    if (state.section === 2) summary = '';
    const description = entry && [summary, state.detail].map(cleanText).filter(Boolean).join('\n');
    detail.hidden = !entry || (!description && state.section === 1);
    detail.replaceChildren();
    if (detail.hidden) return;
    const title = document.createElement('strong');
    title.textContent = cleanText(entry.name);
    const body = document.createElement('p');
    body.textContent = description || '-';
    detail.append(title, body);
  }

  window.renderDuoJournal = next => {
    const previous = state;
    state = next;
    cheats.disabled = !!state.modal;
    const active = Number.isInteger(state.section);
    journal.hidden = !active;
    live.hidden = active;
    if (!active) {
      rowFingerprint = '';
      return;
    }
    if (previous.section !== state.section || previous.page !== state.page || previous.modal !== state.modal) {
      sections.replaceChildren(...sectionNames.map(sectionTab));
      pages.replaceChildren(...pageNames[state.section].map((name, index) => button(name, 2, index + 1, state.page === index + 1)));
      rows.scrollTop = 0;
      if (previous.section !== state.section || previous.page !== state.page) {
        scale = 1; offsetX = 0; offsetY = 0;
      }
    }
    if (state.localMapPreload) getMapImage('/journal-local/' + state.localMapPreload, false);
    const isMap = state.section === 3 && state.page <= 2;
    map.hidden = !isMap;
    list.hidden = isMap;
    if (isMap) drawMap();
    else {
      state.previousFocus = previous.focus;
      renderRows();
    }
    if (isMap) detail.hidden = true;
    else renderDetail();
  };

  window.updateJournalResources = values => {
    playerBearing = values[6];
    resources.forEach((output, index) => {
      const current = values[index * 2];
      const maximum = values[index * 2 + 1];
      const valid = Number.isFinite(current) && Number.isFinite(maximum);
      output.textContent = valid ? Math.round(current) + '/' + Math.round(maximum) : '—';
      const fraction = valid && maximum > 0 ? Math.max(0, Math.min(1, current / maximum)) : 0;
      output.parentElement.style.setProperty('--resource-fill', `${100 * fraction}%`);
    });
  };

  function paintedMapHeight(image) {
    // The world DDS can have solid black padding below the artwork.
    const strip = document.createElement('canvas');
    strip.width = Math.min(64, image.naturalWidth);
    strip.height = image.naturalHeight;
    const context = strip.getContext('2d', { willReadFrequently: true });
    context.drawImage(image, 0, 0, strip.width, strip.height);
    const pixels = context.getImageData(0, 0, strip.width, strip.height).data;
    const stride = strip.width * 4;
    for (let row = strip.height - 1; row >= 0; --row) {
      for (let i = row * stride; i < (row + 1) * stride; i += 4) {
        if (pixels[i + 3] && (pixels[i] || pixels[i + 1] || pixels[i + 2])) return (row + 1) / strip.height;
      }
    }
    return 1;
  }

  function transformMap() {
    const aspect = state.mapAspect || 1;
    const width = Math.max(map.clientWidth, map.clientHeight * aspect / mapContentHeight);
    const height = width * mapContentHeight / aspect;
    mapLayer.style.width = width + 'px';
    mapLayer.style.height = height + 'px';
    // Keep the engine's marker coordinates aligned with the full map texture.
    mapImage.style.height = mapMarkers.style.height = (100 / mapContentHeight) + '%';
    const extraX = Math.max(0, width * scale - map.clientWidth) / 2;
    const extraY = Math.max(0, height * scale - map.clientHeight) / 2;
    offsetX = Math.max(-extraX, Math.min(extraX, offsetX));
    offsetY = Math.max(-extraY, Math.min(extraY, offsetY));
    mapLayer.style.transform = 'translate(-50%, -50%) translate(' + offsetX + 'px, ' + offsetY + 'px) scale(' + scale + ')';
    mapLayer.style.setProperty('--pin-scale', 1 / scale);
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
