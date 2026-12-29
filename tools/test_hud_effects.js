'use strict';
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

test('only timed buffs use the HUD strip and countdown reuses its icon', () => {
  const script = path.join(__dirname, '../android/app/src/main/obui/common/hud-effects.js');
  const rows = [], loads = [];
  const document = { createElement: () => ({
    append(...children) { this.children = children; },
    remove() { rows.splice(rows.indexOf(this), 1); }
  }) };
  const window = {};
  vm.runInNewContext(fs.readFileSync(script, 'utf8'), {window, document});
  const list = {
    appendChild(row) { rows.push(row); },
    insertBefore(row, next) { rows.splice(rows.indexOf(next), 0, row); },
    classList: { toggle(_, on) { list.compact = on; } }
  };
  const render = window.createDuoHudEffects(list, file => { loads.push(file); return file; });
  const passive = {name: 'Fortify Skill', remaining: 0};
  const buff = {name: 'Strength', magnitude: 5, remaining: 61, icon: 'strength.dds'};
  render([passive, {remaining: Infinity}, {}]);
  assert.equal(list.hidden, true);
  render([passive, buff]);
  assert.equal(list.hidden, false);
  assert.equal(rows[0].children[1].textContent, 'Strength +5');
  assert.equal(rows[0].children[2].textContent, '1:01');
  render([{...buff, remaining: 59}]);
  assert.equal(rows[0].children[2].textContent, '0:59');
  assert.deepEqual(loads, ['strength.dds']);
  render(Array.from({length: 10}, (_, i) => ({...buff, remaining: 10 - i})));
  assert.equal(list.compact, true);
  assert.equal(rows[0].children[2].textContent, '0:01');
  assert.equal(rows.at(-1).textContent, '+3');
  render([]);
  assert.equal(list.hidden, true);
  render([buff]);
  assert.equal(list.compact, false);
  assert.equal(rows.length, 2);
  assert.equal(rows.at(-1).hidden, true);
});
