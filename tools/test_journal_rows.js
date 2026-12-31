'use strict';
// Run with node --test tools/test_journal_rows.js (no dependencies).
const assert = require('node:assert/strict');
const { test } = require('node:test');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

function element() {
  const classes = new Set(), listeners = {};
  return {
    children: [], attributes: {}, style: { setProperty() {} }, isConnected: true,
    classList: {
      add(name) { classes.add(name); },
      contains(name) { return classes.has(name); },
      toggle(name, on) { if (on) classes.add(name); else classes.delete(name); }
    }, scrollTop: 0,
    append(...children) { this.children.push(...children); },
    replaceChildren(...children) { this.children = children; },
    setAttribute(key, value) { this.attributes[key] = value; },
    removeAttribute(key) { delete this.attributes[key]; },
    addEventListener(name, call) { listeners[name] = call; },
    event(name, props = {}) { listeners[name]?.({ button: 0, pointerId: 1, pointerType: 'touch', clientX: 0, clientY: 0, preventDefault() {}, ...props }); },
    scrollIntoView() {},
  };
}

test('stock journal rows render columns, icons, charge, inspection and empty pages', () => {
  const commands = [];
  let hold;
  const elements = new Map([
    'journal-list', 'journal-columns', 'journal-rows', 'journal-detail'
  ].map(id => [id, element()]));
  const context = {
    window: {},
    setTimeout: fn => { hold = fn; return 1; }, clearTimeout: () => { hold = null; },
    document: { getElementById: id => elements.get(id), createElement: element },
    Image: function () { return element(); }
  };
  const script = path.join(__dirname, '../android/app/src/main/obui/common/journal-rows.js');
  context.document.documentElement = {};
  context.document.querySelectorAll = () => [];
  vm.runInNewContext(fs.readFileSync(path.join(path.dirname(script), 'language.js'), 'utf8'), context);
  vm.runInNewContext(fs.readFileSync(script, 'utf8'), context);
  const view = context.window.createDuoJournalRows({
    button: (label, op, arg) => { const e = element(); e.textContent = label; e.addEventListener('click', () => commands.push([op,arg])); return e; }, texture: value => value, cleanText: value => (value || '').trim(), send: (op,arg) => commands.push([op,arg])
  });
  const sword = { name: 'Test', icon: 'icon.dds', action: true, equipped: true, stolen: true, statusIcon: 'stolen.dds', charge: { current: 3, max: 5 }, damage: '7' };
  const rows = elements.get('journal-rows');
  const columns = elements.get('journal-columns');
  const detail = elements.get('journal-detail');
  view.render({ section: 1, page: 2, rows: [sword], selected: 0, inspected: -1, focus: 0 }, -1);
  assert.equal(columns.children.length, 4);
  assert.equal(rows.children.length, 1);
  assert.equal(rows.children[0].attributes['aria-current'], 'true');
  assert.match(JSON.stringify(rows.children), /Charge 3 \/ 5/);
  assert.match(JSON.stringify(rows.children), /icon\.dds/);
  assert.match(JSON.stringify(rows.children), /Stolen/);
  assert.equal(detail.hidden, true);
  const line = rows.children[0];
  line.event('pointerdown'); line.event('pointerup'); line.event('click');
  assert.deepEqual(commands.pop(), [3,0]);
  line.event('pointerdown'); hold(); line.event('pointerup'); line.event('click');
  assert.deepEqual(commands.pop(), [4,0]);
  assert.equal(commands.length, 0);
  line.event('pointerdown'); line.event('pointermove', {clientY: 30}); line.event('pointerup'); line.event('click');
  assert.equal(commands.length, 0);
  view.render({ section: 1, page: 2, rows: [sword, {name: 'Other', action: true}], selected: 1, inspected: 1 }, 0);
  assert.equal(rows.children[1].attributes['aria-current'], undefined);
  assert.equal(detail.hidden, false);
  assert.match(JSON.stringify(detail.children), /Drop item/);
  detail.children[0].children[0].event('click');
  assert.deepEqual(commands.pop(), [8,1]);
  view.render({ section: 1, page: 1, loot: true, rows: [{ ...sword, action: false }], inspected: 0 }, -1);
  rows.children[0].event('click');
  assert.deepEqual(commands.pop(), [4,0]);
  assert.doesNotMatch(JSON.stringify(detail.children), /Drop item/);
  view.render({ section: 2, page: 1, rows: [{ name: 'Spell', power: '4', magicka: '8' }], selected: 0, inspected: 0, detail: 'Details' }, 0);
  assert.match(JSON.stringify(detail.children), /Details/);
  view.render({ section: 3, page: 3, rows: [], selected: -1 }, 0);
  assert.equal(rows.children[0].textContent, 'No entries');
  assert.equal(detail.hidden, true);
  for (const [section, page] of [[0, 2], [1, 1], [2, 1], [2, 5], [3, 3], [3, 4], [3, 5]]) {
    const entry = { name: section === 3 ? 'Tutorial' : 'Strength', icon: 'icon.dds', questDate: 'Date', detail: 'Date\nOne\nTwo\nThree' };
    const data = { section, page, rows: [entry, entry], focus: 0 };
    view.render(data, -1);
    const first = rows.children[0];
    assert.match(first.className, /\bjournal-row\b/);
    assert.equal(first.classList.contains('focused'), true);
    view.render({ ...data, focus: 1 }, 0);
    assert.equal(first.classList.contains('focused'), false);
    assert.equal(rows.children[1].classList.contains('focused'), true);
    if (section !== 3) continue;
    assert.equal(first.classList.contains('journal-quest'), true);
    assert.equal(first.children[0].className, 'journal-item-icon');
    assert.equal(first.children[1].children[0].textContent, 'Tutorial');
    assert.equal(first.children[1].children[1].textContent, 'Date');
    assert.equal(first.children[2].textContent, 'One\nTwo\nThree');
    first.event('click');
    assert.deepEqual(commands.pop(), [3, 0]);
  }
  const css = fs.readFileSync(path.join(path.dirname(script), 'journal.css'), 'utf8');
  assert.match(css, /\.journal-row:is\(\.focused, :focus-visible\)::after\s*\{[^}]*--glass-rim/);
  assert.match(css, /\.journal-quest\s*\{[^}]*flex-direction: column/);
  assert.doesNotMatch(css, /\.journal-item:is\(\.focused/);
  view.render({ section: 1, page: 1, rows: [sword], truncated: true }, -1);
  assert.match(rows.children.at(-1).textContent, /List limit reached/);
  context.window.setDuoLanguage('ru');
  const title = 'Клинок хранителя забытой крепости';
  view.render({ section: 1, page: 2, rows: [{ ...sword, name: title }], inspected: 0 }, -1);
  assert.match(JSON.stringify(columns.children), /Урон/);
  assert.match(JSON.stringify(rows.children), /Заряд 3 \/ 5/);
  assert.ok(JSON.stringify(rows.children).includes(title));
  assert.match(JSON.stringify(detail.children), /Выбросить/);
  detail.children[0].children[0].event('click');
  assert.deepEqual(commands.pop(), [8,0]);
});
