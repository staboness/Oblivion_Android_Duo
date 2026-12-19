'use strict';
// Run with node --test tools/test_journal_rows.js (no dependencies).
const assert = require('node:assert/strict');
const { test } = require('node:test');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

function element() {
  return {
    children: [], attributes: {}, style: { setProperty() {} },
    classList: { toggle() {} }, scrollTop: 0,
    append(...children) { this.children.push(...children); },
    replaceChildren(...children) { this.children = children; },
    setAttribute(key, value) { this.attributes[key] = value; },
    removeAttribute(key) { delete this.attributes[key]; },
    scrollIntoView() {},
  };
}

test('stock journal rows render columns, icons, charge, selection and empty pages', () => {
  const elements = new Map([
    'journal-list', 'journal-columns', 'journal-rows', 'journal-detail'
  ].map(id => [id, element()]));
  const context = {
    window: {},
    document: { getElementById: id => elements.get(id), createElement: element },
    Image: function () { return element(); }
  };
  const script = path.join(__dirname, '../android/app/src/main/obui/common/journal-rows.js');
  vm.runInNewContext(fs.readFileSync(script, 'utf8'), context);
  const view = context.window.createDuoJournalRows({
    button: element, texture: value => value, cleanText: value => (value || '').trim()
  });
  const sword = { name: 'Test', icon: 'icon.dds', equipped: true, charge: { current: 3, max: 5 }, damage: '7' };
  const rows = elements.get('journal-rows');
  const columns = elements.get('journal-columns');
  const detail = elements.get('journal-detail');
  view.render({ section: 1, page: 2, rows: [sword], selected: 0, focus: 0 }, -1);
  assert.equal(columns.children.length, 4);
  assert.equal(rows.children.length, 1);
  assert.equal(rows.children[0].attributes['aria-current'], 'true');
  assert.match(JSON.stringify(rows.children), /Charge 3 \/ 5/);
  assert.match(JSON.stringify(rows.children), /icon\.dds/);
  view.render({ section: 2, page: 1, rows: [{ name: 'Spell', power: '4', magicka: '8' }], selected: 0, detail: 'Details' }, 0);
  assert.match(JSON.stringify(detail.children), /Details/);
  view.render({ section: 3, page: 3, rows: [], selected: -1 }, 0);
  assert.equal(rows.children[0].textContent, 'No entries');
  assert.equal(detail.hidden, true);
  view.render({ section: 1, page: 1, rows: [sword], truncated: true }, -1);
  assert.match(rows.children.at(-1).textContent, /List limit reached/);
});
