'use strict';
const assert = require('node:assert/strict');
const { test } = require('node:test');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

test('Journal language keeps resource output, translates only UI captions and falls back to English', () => {
  const content = fs.readFileSync(path.join(__dirname, '../android/app/src/main/obui/common/language.js'), 'utf8');
  const resource = { dataset: { caption: 'Health' }, firstChild: {}, childElementCount: 1, output: '82/100' };
  const compass = Array.from({ length: 8 }, () => ({}));
  const window = {}, document = { documentElement: {}, querySelectorAll: selector =>
    selector === '[data-caption]' ? [resource] : compass };
  vm.runInNewContext(content, { window, document });
  const inventory = ['Inventory', 'Инвентарь', 'Inventar', 'Inventaire', 'Inventario', 'Inventario', 'Ekwipunek'];
  for (const [i, locale] of ['en', 'ru', 'de', 'fr', 'es', 'it', 'pl'].entries()) {
    window.setDuoLanguage(locale);
    assert.equal(document.documentElement.lang, locale);
    assert.equal(window.duoText('Inventory'), inventory[i]);
    assert.equal(window.duoText('Mod Title'), 'Mod Title');
    assert.equal(resource.output, '82/100');
    assert.ok(resource.firstChild.nodeValue.endsWith(' '));
    if (locale === 'ru') {
      assert.equal(resource.firstChild.nodeValue, 'Здоровье ');
      assert.equal(compass[2].textContent, 'В');
    }
  }
  window.setDuoLanguage('unknown');
  assert.equal(document.documentElement.lang, 'en');
  assert.equal(window.duoText('Charge'), 'Charge');
});

test('Localized inventory preserves tap targets, resource meters, loot and section ids', () => {
  const folder = path.join(__dirname, '../android/app/src/main/obui/common');
  const elements = new Map(), events = {}, sent = [];
  function node() {
    return {
      children: [], classList: { toggle() {} }, style: { setProperty() {} },
      setAttribute() {}, append(...children) { this.children.push(...children); },
      replaceChildren(...children) { this.children = children; },
      addEventListener(key, callback) { this[key] = callback; },
      querySelectorAll: () => outputs,
    };
  }
  const outputs = Array.from({ length: 3 }, () => ({ parentElement: node() }));
  const document = {
    documentElement: {}, createElement: node, querySelectorAll: () => [],
    getElementById(id) {
      if (!elements.has(id)) elements.set(id, node());
      return elements.get(id);
    },
  };
  const window = {
    addEventListener(key, fn) { events[key] = fn; },
    duoTextureUrl: path => path,
    createDuoJournalMap: () => ({ resetView() {}, updateBearing() {}, render() {} }),
    createDuoJournalRows: () => ({ reset() {}, resetScroll() {}, hideDetail() {}, render() {} }),
  };
  const context = { window, document, Image: function () {} };
  for (const script of ['language.js', 'journal.js'])
    vm.runInNewContext(fs.readFileSync(path.join(folder, script), 'utf8'), context);
  events.message({ data: 'oblivion-duo-journal', ports: [{ start() {}, postMessage(s) { sent.push(JSON.parse(s)); } }] });
  for (const lang of ['en', 'fr', 'it', 'es', 'de', 'pl', 'ru']) {
    window.setDuoLanguage(lang);
    window.renderDuoJournal({});
    for (let section = 0; section < 4; ++section) {
      window.renderDuoJournal({ section, page: 1, generation: 7 });
      const top = elements.get('journal-sections').children;
      const tabs = elements.get('journal-pages').children;
      assert.equal(top.length, 4);
      assert.equal(tabs.length, 5);
      assert.ok(tabs.every(tab => tab.textContent));
      top[1].click({ pointerType: 'touch' });
      tabs[4].click({ pointerType: 'touch' });
      assert.deepEqual(sent.splice(0), [[1,1,7,true],[2,5,7,true]]);
    }
    window.renderDuoJournal({ section: 1, page: 2, loot: true, weight: '35/100' });
    const [label, weight] = elements.get('journal-sections').children;
    assert.equal(label.textContent, window.duoText('Inventory'));
    assert.ok(weight.textContent.endsWith('35/100'));
    window.updateJournalResources([7,90,25,40,16,75,0]);
    assert.deepEqual(outputs.map(x => x.textContent), ['7/90', '25/40', '16/75']);
  }
});

test('Generated equipment and stat labels use the selected UI language without rewriting item lore', () => {
  const script = path.join(__dirname, '../android/app/src/main/obui/common/language.js');
  const window = {}, document = { documentElement: {}, querySelectorAll: () => [] };
  vm.runInNewContext(fs.readFileSync(script, 'utf8'), {window, document});
  const strength = ['Strength', 'Сила', 'Stärke', 'Force', 'Fuerza', 'Forza', 'Siła'];
  for (const [i, locale] of ['en', 'ru', 'de', 'fr', 'es', 'it', 'pl'].entries()) {
    window.setDuoLanguage(locale);
    assert.equal(window.duoStat('Strength:'), strength[i] + ':');
    assert.equal(window.duoItemDetail('Blade of an unknown hero'), 'Blade of an unknown hero');
    assert.equal(window.duoItemDetail('Attack speed: 0.9; Reach: 1.2'),
      window.duoText('Attack speed') + ' 0.9 · ' + window.duoText('Reach') + ' 1.2');
  }
  window.setDuoLanguage('ru');
  assert.equal(window.duoItemDetail('Equipment slot: Head, Hands'), 'Слот · Голова, Кисти рук');
  assert.equal(window.duoText('Blade - One Hand'), 'Одноручный клинок');
  assert.equal(window.duoText('constructor'), 'constructor');
});
