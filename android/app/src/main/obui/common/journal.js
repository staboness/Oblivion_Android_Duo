'use strict';

(() => {
  const t = window.duoText;
  const sectionNames = ['Character', 'Inventory', 'Magic', 'Map & Quests'];
  const pageNames = [
    ['Profile', 'Attributes', 'Skills', 'Factions', 'Statistics'],
    ['All', 'Weapons', 'Apparel', 'Alchemy', 'Misc.'],
    ['All', 'Target', 'Touch', 'Self', 'Active Effects'],
    ['Local Map', 'World Map', 'Active Quest', 'Current Quests', 'Completed'],
  ];
  const journal = document.getElementById('duo-journal');
  const live = document.getElementById('live-layout');
  const sections = document.getElementById('journal-sections');
  const pages = document.getElementById('journal-pages');
  const inventoryTitle = document.createElement('strong');
  const carried = document.createElement('output');
  carried.setAttribute('data-aria', 'Carried weight');
  carried.setAttribute('aria-label', t('Carried weight'));
  const list = document.getElementById('journal-list');
  const map = document.getElementById('journal-map');
  const resources = journal.querySelectorAll('header output');
  let port;
  let state = {};
  const cheats = document.getElementById('journal-cheats');
  cheats.addEventListener('click', event => send(10, 0, event));
  // Keep the shared tab atlas ready even when the journal starts hidden.
  const texture = window.duoTextureUrl;
  const tabAtlas = new Image();
  tabAtlas.src = texture('Menus\\Shared\\all_tabs_icons.dds');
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
    label.textContent = t(name);
    tab.append(icon, label);
    return tab;
  }

  function cleanText(value) {
    return (value || '').replace(/<br\s*\/?>/gi, '\n').replace(/<\/?[A-Za-z][^>]*>/g, '').trim();
  }

  const mapView = window.createDuoJournalMap({ button, texture, cleanText, send });
  const rowView = window.createDuoJournalRows({ button, texture, cleanText, send });

  window.updateDuoMapPlayer = delta => {
    if (state.section === 3 && state.page <= 2 && !state.modal) mapView.movePlayer(delta);
  };

  window.renderDuoJournal = next => {
    const previous = state;
    state = next;
    cheats.disabled = !!state.modal || !!state.loot;
    journal.classList.toggle('looting', !!state.loot);
    if (state.loot) {
      inventoryTitle.textContent = t('Inventory');
      carried.textContent = state.weight ? t('Weight') + '  ' + state.weight : '';
    }
    const active = Number.isInteger(state.section);
    journal.hidden = !active;
    live.hidden = active;
    window.placeDuoCompass?.(active && state.live && !state.loot ? journal : null);
    if (!active) {
      rowView.reset();
      return;
    }
    if (previous.section !== state.section || previous.page !== state.page || previous.modal !== state.modal || previous.loot !== state.loot) {
      if (state.loot) sections.replaceChildren(inventoryTitle, carried);
      else sections.replaceChildren(...sectionNames.map(sectionTab));
      pages.replaceChildren(...pageNames[state.section].map((name, index) => button(t(name), 2, index + 1, state.page === index + 1)));
      rowView.resetScroll();
      if (previous.section !== state.section || previous.page !== state.page) {
        mapView.resetView();
      }
    }
    if (state.localMapPreload) mapView.preload(state.localMapPreload);
    const isMap = state.section === 3 && state.page <= 2;
    map.hidden = !isMap;
    list.hidden = isMap;
    if (isMap) {
      mapView.render(state);
      rowView.hideDetail();
    } else rowView.render(state, previous.focus);
  };

  window.updateJournalResources = values => {
    mapView.updateBearing(values[6]);
    resources.forEach((output, index) => {
      const current = values[index * 2];
      const maximum = values[index * 2 + 1];
      const valid = Number.isFinite(current) && Number.isFinite(maximum);
      const label = valid ? Math.round(current) + '/' + Math.round(maximum) : '—';
      if (output.textContent !== label) output.textContent = label;
      const fraction = valid && maximum > 0 ? Math.max(0, Math.min(1, current / maximum)) : 0;
      output.parentElement.style.setProperty('--resource-fill', `${100 * fraction}%`);
    });
  };

})();
