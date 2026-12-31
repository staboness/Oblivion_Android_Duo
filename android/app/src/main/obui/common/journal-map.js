'use strict';

// The engine's world-map X and Y coordinates use the same physical
// tile units. The DDS is drawn using its own aspect ratio, which can differ
// from the engine's logical map rectangle and include unused black rows.
// Cropping artwork must never change the projection of native coordinates.
window.duoMapGeometry = (viewWidth, viewHeight, nativeAspect, textureAspect, paintedHeight, world) => {
  const imageAspect = world ? textureAspect : nativeAspect;
  const crop = world ? paintedHeight : 1;
  const width = Math.max(viewWidth, viewHeight * imageAspect / crop);
  const textureHeight = width / imageAspect;
  return { width, height: textureHeight * crop, textureHeight, markerHeight: width / nativeAspect };
};

// Map artwork, pin rendering, viewport and gestures are independent of journal navigation.
window.createDuoJournalMap = ({ texture, cleanText, send }) => {
  const map = document.getElementById('journal-map');
  const mapLayer = document.getElementById('journal-map-layer');
  let mapImage = document.getElementById('journal-map-image');
  const mapMarkers = document.getElementById('journal-markers');
  const mapLabel = document.getElementById('journal-map-label');
  let mapPath = '';
  const mapImages = new Map();
  let mapContentHeight = 1;
  let displayedMapCell = 0;
  let scale = 1, offsetX = 0, offsetY = 0;
  let moved = false;
  let markerTarget, markerGeneration;
  const pointers = new Map();

  let state = {};

  // Decode the stock world map ahead of the first map-tab visit.
  // The actual worldspace path in each snapshot remains authoritative.
  const stockWorldMap = texture('Menus\\Map\\World\\cyrodiil_resized.dds');
  getMapImage(stockWorldMap, true);
  const markers = window.createDuoMapMarkers({ container: mapMarkers, texture, activate: activateMarker });

  function activateMarker(index, event) {
    if (state.modal) return;
    const group = markers.cluster(index);
    if (!group) { send(3, index, event); return; }
    // Zoom toward the group without activating a fast-travel destination.
    const marker = state.rows[index];
    scale = Math.min(5, scale * 1.8);
    offsetX = (0.5 - marker.x) * mapLayer.offsetWidth * scale;
    offsetY = (mapLayer.offsetHeight * .5 - marker.y * mapMarkers.offsetHeight) * scale;
    transformMap();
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
    const pin = state.rows[state.selected];
    const label = cleanText(pin?.objective ? window.duoText(pin.name) : pin?.name || state.location);
    mapLabel.textContent = key ? label : [label, window.duoText('Map unavailable')].filter(Boolean).join(' · ');
    markers.update(state);
    transformMap();
  }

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
    const nativeAspect = state.mapAspect || 1;
    const textureAspect = mapImage.naturalWidth && mapImage.naturalHeight
      ? mapImage.naturalWidth / mapImage.naturalHeight : nativeAspect;
    const { width, height, textureHeight, markerHeight } = window.duoMapGeometry(
      map.clientWidth, map.clientHeight, nativeAspect, textureAspect, mapContentHeight, state.page === 2);
    mapLayer.style.width = width + 'px';
    mapLayer.style.height = height + 'px';
    mapImage.style.height = textureHeight + 'px';
    mapMarkers.style.height = markerHeight + 'px';
    const extraX = Math.max(0, width * scale - map.clientWidth) / 2;
    const extraY = Math.max(0, height * scale - map.clientHeight) / 2;
    offsetX = Math.max(-extraX, Math.min(extraX, offsetX));
    offsetY = Math.max(-extraY, Math.min(extraY, offsetY));
    mapLayer.style.transform = 'translate(-50%, -50%) translate(' + offsetX + 'px, ' + offsetY + 'px) scale(' + scale + ')';
    mapLayer.style.setProperty('--pin-scale', 1 / scale);
    markers.layout(width, markerHeight, scale);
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
      markerGeneration = state.generation;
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
    if (!pointers.size && !moved && markerTarget !== undefined && markerGeneration === state.generation
        && event.type === 'pointerup') {
      activateMarker(Number(markerTarget), event);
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
  return {
    render(next) { state = next; drawMap(); },
    movePlayer(delta) { markers.movePlayer(delta); },
    preload(revision) { getMapImage('/journal-local/' + revision, false); },
    resetView() { scale = 1; offsetX = 0; offsetY = 0; },
    updateBearing(bearing) { markers.updateBearing(bearing); }
  };
};
