"use strict";
const { test } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

test("compass follows objectives across north and clears inactive targets", () => {
  const node = () => ({
    children: [], style: {}, classList: { toggle() {} }, setAttribute() {},
    appendChild(n) { this.children.push(n); }, querySelector: node,
    prepend(n) { this.children.unshift(n); n.parentElement = this; },
  });
  const compass = node(), journal = node(), game = node();
  game.prepend(compass);
  const document = {
    createElement: node, querySelector: node,
    getElementById: id => id === "compass" ? compass : id === "game-hud" ? game : node(),
    querySelectorAll: selector => selector === ".item" ? [node(), node()] : [],
  };
  const window = { duoText: x => x, createDuoHudEffects: () => () => {} };
  const script = path.join(__dirname, "../android/app/src/main/obui/common/hud.js");
  vm.runInNewContext(fs.readFileSync(script, "utf8"), { document, window });
  const update = (heading, goals, doors) => window.updateHud({
    ready: true, values: [1, 1, 1, 1, 1, 1, heading], questBearings: goals, questThroughDoors: doors,
  });
  update(359, [1, 260, 100]);
  const [ahead, left, right] = compass.children;
  assert.equal(ahead.style.left, "51%");
  assert.match(left.className, /behind-left/);
  assert.match(right.className, /behind-right/);
  update(1, [359]);
  assert.equal(ahead.style.left, "49%");
  assert.ok(left.hidden && right.hidden);
  window.placeDuoCompass(journal);
  window.placeDuoCompass(journal);
  assert.deepEqual(journal.children, [compass]);
  update(15, [15, 20], [true, false]);
  assert.equal(ahead.style.left, "50%");
  assert.doesNotMatch(ahead.className, /local-goal/);
  assert.match(left.className, /local-goal/);
  update(15, [15], [false]);
  assert.match(ahead.className, /local-goal/);
  window.placeDuoCompass(null);
  assert.equal(compass.parentElement, game);
  window.updateHud({ ready: false });
  assert.ok(ahead.hidden);
  update(15, [15], [true]);
  assert.doesNotMatch(ahead.className, /local-goal/);
  update(15);
  assert.ok(ahead.hidden);
  assert.equal(compass.children.length, 3);
});

test("live journal keeps its compass and viewport across a canceled travel dialog", () => {
  const node = () => ({
    classList: { toggle() {} }, style: { setProperty() {} },
    setAttribute() {}, append() {}, replaceChildren() {}, addEventListener() {},
    querySelectorAll: () => [],
  });
  const nodes = new Map();
  const document = { createElement: node, getElementById(id) {
    if (!nodes.has(id)) nodes.set(id, node());
    return nodes.get(id);
  }};
  let compassParent, resets = 0;
  const window = {
    addEventListener() {}, duoText: s => s, duoTextureUrl: s => s,
    placeDuoCompass(parent) { compassParent = parent; },
    createDuoJournalMap: () => ({ render() {}, resetView() { resets++; } }),
    createDuoJournalRows: () => ({ hideDetail() {}, resetScroll() {}, reset() {} }),
  };
  const script = path.join(__dirname, "../android/app/src/main/obui/common/journal.js");
  vm.runInNewContext(fs.readFileSync(script, "utf8"), { document, window, Image: function() {} });
  for (const modal of [0, 1001, 1, 0]) {
    window.renderDuoJournal({ section: 3, page: 2, live: true, modal });
    assert.equal(compassParent, nodes.get("duo-journal"));
    assert.equal(nodes.get("live-layout").hidden, true);
    assert.equal(nodes.get("journal-map").hidden, false);
    assert.equal(resets, 1);
  }
  window.renderDuoJournal({ section: 3, page: 2, live: false });
  assert.equal(compassParent, null);
  window.renderDuoJournal({});
  assert.equal(nodes.get("live-layout").hidden, false);
});
