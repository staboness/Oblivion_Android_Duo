'use strict';

window.duoTextureUrl = path => {
  return '/journal-texture/' + encodeURIComponent(path.replace(/\\/g, '/').toLowerCase().replace(/^textures\//, ''));
};
const renderEffects = window.createDuoHudEffects(document.getElementById('hud-effects'), window.duoTextureUrl);

const compass = document.getElementById('compass');
const compassTrack = document.getElementById('compass-ticks');
const gameHud = document.getElementById('game-hud');
const placeholder = document.getElementById('hud-placeholder');
const vitals = Array.from(document.querySelectorAll('.vital'), row => ({
  value: row.querySelector('output'),
  bar: row.querySelector('.meter-fill'),
}));
const items = Array.from(document.querySelectorAll('.item'), row => ({
  name: row.querySelector('strong'),
  picture: row.querySelector('img'),
  symbol: row.querySelector('.symbol'),
}));

const charge = document.querySelector('.weapon-charge');
const directions = ['N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW'];
const compassTicks = Array.from({ length: 16 }, (_, index) => {
  const tick = document.createElement('span');
  tick.textContent = index % 2 ? '·' : directions[index / 2];
  tick.classList.toggle('minor', index % 2 === 1);
  compassTrack.appendChild(tick);
  return tick;
});

// Match the 180-degree ribbon. Goals behind the player become edge arrows.
const goalPins = [];
// Keep the same compass, including the last HUD sample, in both layouts.
window.placeDuoCompass = journal => {
  const parent = journal || gameHud;
  if (compass.parentElement !== parent) parent.prepend(compass);
};
function renderGoals(bearing, goals, doors) {
  const halfWidth = compass.dataset?.scale === 'graduated' ? 44.5 : compass.dataset?.scale === 'polished' ? 44 : 50;
  let count = 0;
  for (let i = 0; i < (goals?.length || 0); ++i) {
    const goal = goals[i];
    if (!Number.isFinite(goal)) continue;
    const delta = (goal - bearing + 540) % 360 - 180;
    let pin = goalPins[count++];
    if (!pin) {
      pin = document.createElement('i');
      pin.setAttribute('aria-hidden', 'true');
      compass.appendChild(pin);
      goalPins.push(pin);
    }
    pin.hidden = false;
    pin.className = 'compass-goal' + (doors?.[i] === false ? ' local-goal' : '') +
        (delta < -90 ? ' behind-left' : delta > 90 ? ' behind-right' : '');
    pin.style.left = Math.max(2, Math.min(98, 50 + delta * halfWidth / 90)) + '%';
  }
  for (; count < goalPins.length; ++count) goalPins[count].hidden = true;
}

function renderCompass(bearing, goals, doors) {
  const available = Number.isFinite(bearing) && bearing >= 0;
  compass.setAttribute('aria-label', available ? window.duoText('Bearing') + ' ' + (Math.round(bearing) % 360) + '°' : window.duoText('Compass unavailable'));
  compassTrack.hidden = !available;
  renderGoals(bearing, available ? goals : null, doors);
  if (!available) return;
  const engraved = compass.dataset?.scale === 'graduated';
  if (engraved) {
    // Eight divisions per 45 degrees. The rail overscans by two at each end.
    const part = (bearing % 5.625) / 5.625;
    compassTrack.style.setProperty('--tick-shift', (-100 * part / 36) + '%');
  }
  compassTicks.forEach((tick, index) => {
    const offset = (index * 22.5 - bearing + 540) % 360 - 180;
    tick.hidden = Math.abs(offset) > 90;
    if (engraved || compass.dataset?.scale === 'polished') tick.classList.toggle('bearing-center',offset >= -22.5 && offset < 22.5);
    tick.style.left = `${50 + offset / 2}%`;
  });
}

window.updateHud = state => {
  gameHud.hidden = !state.ready;
  placeholder.hidden = state.ready;
  renderEffects(state.ready ? state.effects : null);
  if (!state.ready) return renderCompass(-1);

  const { values } = state;
  window.updateJournalResources?.(values);
  renderCompass(values[6], state.questBearings, state.questThroughDoors);
  vitals.forEach((vital, index) => {
    const current = values[index * 2];
    const maximum = values[index * 2 + 1];
    vital.value.textContent = `${Math.round(current)} / ${Math.round(maximum)}`;
    const fraction = maximum > 0 ? Math.max(0, Math.min(1, current / maximum)) : 0;
    vital.bar.style.width = `${100 * fraction}%`;
  });
  items[0].name.textContent = state.weapon || window.duoText('Unarmed');
  charge.hidden = !(state.charge?.max > 0);
  if (!charge.hidden) {
    const { current, max } = state.charge;
    charge.querySelector('.charge-track span').style.width = Math.max(0, Math.min(100, 100 * current / max)) + '%';
    charge.querySelector('output').textContent = Math.round(current) + ' / ' + max;
  }
  items[1].name.textContent = state.spell || window.duoText('No spell selected');
};

window.updateIcon = (slot, source) => {
  const item = items[slot];
  item.picture.hidden = !source;
  item.symbol.hidden = !!source;
  if (source) item.picture.src = source;
  else item.picture.removeAttribute('src');
};
