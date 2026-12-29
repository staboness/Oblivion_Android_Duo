'use strict';

window.createDuoHudEffects = (list, texture) => {
  const capacity = 8;
  const slots = [];
  const overflow = document.createElement('li');
  overflow.className = 'effect-overflow';
  overflow.hidden = true;
  list.appendChild(overflow);

  function addSlot() {
    const row = document.createElement('li');
    const icon = document.createElement('img');
    const label = document.createElement('span');
    const timer = document.createElement('output');
    icon.alt = '';
    icon.hidden = true;
    icon.onload = () => { icon.hidden = false; };
    icon.onerror = () => { icon.hidden = true; };
    row.append(icon, label, timer);
    list.insertBefore(row, overflow);
    const slot = { row, icon, label, timer, path: '' };
    slots.push(slot);
    return slot;
  }

  function clock(seconds) {
    return Math.floor(seconds / 60) + ':' + String(seconds % 60).padStart(2, '0');
  }

  return effects => {
    const ordered = (effects || []).filter(effect => Number.isFinite(effect.remaining) && effect.remaining > 0);
    if (!ordered.length) {
      list.hidden = true;
      return;
    }
    ordered.sort((a, b) => a.remaining - b.remaining);
    const count = ordered.length > capacity ? capacity - 1 : ordered.length;
    list.hidden = false;
    list.classList.toggle('compact', count > 3);
    overflow.hidden = count === ordered.length;
    if (!overflow.hidden) overflow.textContent = '+' + (ordered.length - count);
    while (slots.length > count) slots.pop().row.remove();
    for (let index = 0; index < count; index++) {
      const slot = slots[index] || addSlot();
      const effect = ordered[index];
      const text = effect.magnitude ? effect.name + ' +' + effect.magnitude : effect.name;
      if (slot.label.textContent !== text) slot.label.textContent = text;
      if (slot.path !== effect.icon) {
        slot.path = effect.icon;
        slot.icon.hidden = true;
        if (slot.path) slot.icon.src = texture(slot.path);
        else slot.icon.removeAttribute('src');
      }
      const time = clock(effect.remaining);
      if (slot.timer.textContent !== time) slot.timer.textContent = time;
    }
  };
};
