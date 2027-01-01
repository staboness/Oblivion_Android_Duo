'use strict';

// Cluster only ordinary location pins. Quest, player, selected and focused pins
// remain independent. At full zoom every location is reachable.
window.duoMapClusters = (markers, width, height, scale, selected, focused) => {
  const groups = new Map(), grid = new Map(), radius = 30;
  if (scale >= 4.99 || !width || !height) return groups;
  for (let index = 0; index < markers.length; ++index) {
    const pin = markers[index];
    if (pin.player || pin.objective || !pin.crop || index === selected || index === focused) continue;
    const px = pin.x * width * scale, py = pin.y * height * scale;
    const gx = Math.floor(px / radius), gy = Math.floor(py / radius);
    let representative = -1;
    for (let x = gx - 1; x <= gx + 1 && representative < 0; ++x) {
      for (let y = gy - 1; y <= gy + 1 && representative < 0; ++y) {
        for (const candidate of grid.get(x + ':' + y) || []) {
          const other = markers[candidate];
          if (Math.hypot((pin.x - other.x) * width * scale,
                         (pin.y - other.y) * height * scale) < radius) {
            representative = candidate;
            break;
          }
        }
      }
    }
    if (representative < 0) {
      const key = gx + ':' + gy;
      if (!grid.has(key)) grid.set(key, []);
      grid.get(key).push(index);
    } else {
      if (!groups.has(representative)) groups.set(representative, [representative]);
      groups.get(representative).push(index);
    }
  }
  return groups;
};

// Reuse nodes and decoded sprites as snapshots update. No atlas decode or DOM
// replacement is necessary just because the player moved or turned.
window.createDuoMapMarkers = ({ container, texture, activate }) => {
  const sources = new Map(), sprites = new Map();
  let pins = [], state = {}, bearing = -1, groups = new Map();
  const supportsTranslate = window.CSS?.supports?.('translate', '1px 1px');
  let player = -1, lastLayout = '', mapWidth = 0, mapHeight = 0;

  function sourceFor(path) {
    if (!sources.has(path)) {
      if (sources.size >= 128) sources.delete(sources.keys().next().value);
      sources.set(path, new Promise((resolve, reject) => {
        const image = new Image();
        image.onload = () => resolve(image);
        image.onerror = reject;
        image.src = texture(path);
      }).catch(() => null));
    }
    return sources.get(path);
  }

  function spriteFor(marker, key) {
    if (!sprites.has(key)) {
      if (sprites.size >= 256) sprites.delete(sprites.keys().next().value);
      sprites.set(key, sourceFor(marker.icon).then(source => {
        if (!source) return '';
        const [left, top] = marker.crop || [0, 0];
        const width = marker.crop ? 32 : source.naturalWidth;
        const height = marker.crop ? 32 : source.naturalHeight;
        const canvas = document.createElement('canvas');
        canvas.width = width; canvas.height = height;
        const context = canvas.getContext('2d');
        context.drawImage(source, left, top, width, height, 0, 0, width, height);
        if (marker.tint) {
          context.globalCompositeOperation = 'multiply';
          context.fillStyle = `rgb(${marker.tint.join(',')})`;
          context.fillRect(0, 0, width, height);
          context.globalCompositeOperation = 'destination-in';
          context.drawImage(source, left, top, width, height, 0, 0, width, height);
        }
        return canvas.toDataURL();
      }).catch(() => ''));
    }
    return sprites.get(key);
  }

  function createPin(index) {
    const pin = document.createElement('button');
    pin.type = 'button';
    pin.dataset.marker = index;
    const image = new Image();
    image.alt = '';
    image.onerror = () => { image.hidden = true; pin.classList.toggle('fallback', true); };
    image.onload = () => { image.hidden = false; pin.classList.toggle('fallback', false); };
    image.draggable = false;
    const badge = document.createElement('span');
    badge.className = 'map-cluster-count';
    badge.hidden = true;
    pin.append(image, badge);
    // Pointer activation is handled by the map's captured pointer gesture.
    pin.addEventListener('click', event => { if (event.detail === 0) activate(index, event); });
    container.append(pin);
    return { pin, image, badge, visual: '' };
  }

  function updateAngle(entry, marker) {
    const angle = marker.player && bearing >= 0 ? bearing * Math.PI / 180 : marker.angle || 0;
    entry.image.style.transform = angle ? `rotate(${angle}rad)` : '';
  }

  function update(next) {
    state = next;
    lastLayout = '';
    player = -1;
    const rows = state.rows || [];
    while (pins.length > rows.length) pins.pop().pin.remove();
    rows.forEach((marker, index) => {
      if (marker.player) player = index;
      const entry = pins[index] || (pins[index] = createPin(index));
      const { pin, image } = entry;
      pin.className = 'map-marker' + (marker.player ? ' player' : '') +
        (marker.objective ? ' objective' : '') + (index === state.focus ? ' focused' : '');
      pin.style.transition = '';
      if (supportsTranslate) pin.style.translate = '';
      entry.originX = marker.x;
      entry.originY = marker.y;
      pin.style.left = (marker.x * 100) + '%';
      pin.style.top = (marker.y * 100) + '%';
      pin.disabled = !!state.modal;
      if (index === state.selected) pin.setAttribute('aria-current', 'true');
      else pin.removeAttribute('aria-current');
      updateAngle(entry, marker);
      const key = JSON.stringify([marker.icon, marker.crop, marker.tint]);
      if (entry.visual !== key) {
        entry.visual = key;
        image.removeAttribute('src');
        image.hidden = true;
        if (marker.icon && (marker.crop || marker.tint)) {
          spriteFor(marker, key).then(url => {
            if (entry.visual === key && url) { image.src = url; image.hidden = false; }
          });
        } else if (marker.icon) {
          image.src = texture(marker.icon);
          image.hidden = false;
        }
      }
      if (marker.objective && image.hidden) pin.classList.toggle('fallback', true);
    });
  }

  // The map layer applies pan and zoom. Move the local pin in its unscaled
  // coordinate system so position updates never trigger layout or reflow.
  function translatePlayer(entry, marker, smooth) {
    const dx = (marker.x - entry.originX) * mapWidth;
    const dy = (marker.y - entry.originY) * mapHeight;
    entry.pin.style.transition = smooth ? 'translate 85ms linear' : '';
    entry.pin.style.translate = dx + 'px ' + dy + 'px';
  }

  // The player never participates in location clusters. Update only its
  // existing node, without measuring the viewport or rebuilding pin sprites.
  function movePlayer({ movePlayer: index, x, y, angle }) {
    if (index !== player || !pins[index] || !Number.isFinite(x) || !Number.isFinite(y)) return;
    const entry = pins[index], marker = state.rows[index];
    const smooth = Math.abs(marker.x - x) + Math.abs(marker.y - y) < .15;
    if (state.page === 1 && mapWidth && mapHeight && supportsTranslate) {
      translatePlayer(entry, { x, y }, smooth);
    } else {
      entry.pin.style.transition = smooth && state.page === 2 ? 'left 620ms linear, top 620ms linear' : '';
      if (marker.x !== x) entry.pin.style.left = (x * 100) + '%';
      if (marker.y !== y) entry.pin.style.top = (y * 100) + '%';
    }
    Object.assign(marker, { x, y, angle });
    updateAngle(entry, marker);
  }

  function layout(width, height, scale) {
    const key = [width, height, scale].join('/');
    if (lastLayout === key) return;
    lastLayout = key;
    mapWidth = width;
    mapHeight = height;
    if (state.page === 1 && supportsTranslate && pins[player]) {
      translatePlayer(pins[player], state.rows[player], false);
    }
    groups = state.page === 2 ? window.duoMapClusters(state.rows || [], width, height, scale, state.selected, state.focus) : new Map();
    const hidden = new Set();
    groups.forEach(indices => indices.slice(1).forEach(i => hidden.add(i)));
    pins.forEach(({ pin, badge }, index) => {
      const count = groups.get(index)?.length || 0;
      const marker = state.rows[index];
      const name = marker.objective && window.duoText ? window.duoText(marker.name) : marker.name;
      pin.classList.toggle('cluster-hidden', hidden.has(index));
      badge.hidden = count === 0;
      badge.textContent = count || '';
      pin.title = count ? name + ' · ' + count + ' locations — zoom in' : name;
      pin.setAttribute('aria-label', pin.title);
    });
  }

  return {
    update,
    layout,
    movePlayer,
    cluster(index) { return groups.get(index); },
    updateBearing(value) {
      if (bearing === value) return;
      bearing = value;
      if (pins[player]) updateAngle(pins[player], state.rows[player]);
    }
  };
};
