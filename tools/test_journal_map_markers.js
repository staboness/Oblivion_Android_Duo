'use strict';
const assert = require('node:assert/strict');
const { test } = require('node:test');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const context = { window: {} };
vm.runInNewContext(fs.readFileSync(path.join(__dirname,
  '../android/app/src/main/obui/common/journal-map-markers.js'), 'utf8'), context);
const cluster = context.window.duoMapClusters;
const pin = (x, y) => ({ x, y, crop: [0, 0] });

test('overlapping ordinary map pins form a group, protected pins stay visible', () => {
  const pins = [pin(.5,.5), pin(.51,.51), pin(.52,.52), { ...pin(.501,.501), player: true },
    { x: .502, y: .502 }, pin(.9,.9), { ...pin(.501, .501), objective: true }];
  const groups = cluster(pins, 1000, 1000, 1, 2, -1);
  assert.equal(groups.size, 1);
  assert.deepEqual(Array.from(groups.get(0)), [0, 1]);
  assert.equal(cluster(pins, 1000, 1000, 5, -1, -1).size, 0);
});

test('zoom separates neighboring locations', () => {
  const pins = [pin(.1,.1), pin(.125,.1)];
  assert.equal(cluster(pins, 1000, 1000, 1, -1, -1).size, 1);
  assert.equal(cluster(pins, 1000, 1000, 2, -1, -1).size, 0);
});

test('moving the player and selecting a row reuse existing pin nodes and images', () => {
  function element() {
    return {
      children: [], style: {}, dataset: {}, attributes: {},
      classList: { toggle() {} },
      append(...nodes) { this.children.push(...nodes); },
      addEventListener() {},
      setAttribute(key, value) { this.attributes[key] = value; },
      removeAttribute(key) { delete this.attributes[key]; },
      remove() {},
    };
  }
  context.document = { createElement: element };
  context.Image = function () { return element(); };
  const host = element();
  context.window.CSS = { supports: name => name === 'translate' };
  const controller = context.window.createDuoMapMarkers({
    container: host, texture: value => value, activate() {}
  });
  const first = { page: 2, rows: [
    { name: 'Player', icon: 'arrow.dds', player: true, x: .3, y: .4 },
    { name: 'Location', icon: 'pin.dds', x: .8, y: .9 },
  ] };
  controller.update(first);
  controller.layout(1000, 1000, 1);
  const old = host.children[0], image = old.children[0];
  controller.update({ ...first, selected: 1, rows: [
    { ...first.rows[0], x: .35 }, first.rows[1],
  ] });
  controller.layout(1000, 1000, 1);
  controller.updateBearing(90);
  assert.equal(host.children.length, 2);
  assert.equal(host.children[0], old);
  assert.equal(old.children[0], image);
  assert.equal(old.style.left, '35%');
  assert.equal(image.style.transform, 'rotate(1.5707963267948966rad)');
  assert.equal(host.children[1].attributes['aria-current'], 'true');
  // A motion-only packet must never invalidate a location node or cluster.
  Object.freeze(host.children[1].style);
  const oldClusters = context.window.duoMapClusters;
  context.window.duoMapClusters = () => { throw Error('reclustered on player movement'); };
  for (let frame = 0; frame < 180; ++frame) {
    controller.movePlayer({ movePlayer: 0, x: .35 + frame / 1000, y: .5, angle: 0 });
    controller.layout(1000, 1000, 1);
  }
  controller.movePlayer({ movePlayer: 1, x: 0, y: 0 });
  assert.equal(host.children[1].style.left, '80%');
  assert.equal(old.style.top, '50%');
  assert.equal(host.children[0].children[0], image);
  // Local movement uses only compositor translations, including after resize.
  controller.update({page: 1, rows: [{ player: true, x: .25, y: .5, icon: 'arrow.dds' }]});
  controller.layout(1024, 512, 1);
  for (let frame = 0; frame <= 128; frame++) {
    controller.movePlayer({ movePlayer: 0, x: .25 + frame / 1024, y: .5 - frame / 1024 });
    assert.equal(old.style.left, '25%');
    assert.equal(old.style.top, '50%');
  }
  assert.equal(old.style.translate, '128px -64px');
  assert.match(old.style.transition, /^translate /);
  controller.layout(512, 256, 2);
  assert.equal(old.style.translate, '64px -32px');
  context.window.duoMapClusters = oldClusters;
  controller.update({rows: [{ x: .25, y: .41, objective: true, name: 'Quest target', icon: 'goal.dds' }]});
  assert.match(old.className, /objective/);
  assert.equal(old.style.translate, '');
  assert.equal(old.style.top, '41%');
  assert.equal(image.src, 'goal.dds');
  controller.update(first);
  assert.doesNotMatch(old.className, /objective/);
});
