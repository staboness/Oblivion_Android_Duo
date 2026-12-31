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
  });
  const compass = node();
  const document = {
    createElement: node, querySelector: node,
    getElementById: id => id === "compass" ? compass : node(),
    querySelectorAll: selector => selector === ".item" ? [node(), node()] : [],
  };
  const window = { duoText: x => x, createDuoHudEffects: () => () => {} };
  const script = path.join(__dirname, "../android/app/src/main/obui/common/hud.js");
  vm.runInNewContext(fs.readFileSync(script, "utf8"), { document, window });
  const update = (heading, goals) => window.updateHud({
    ready: true, values: [1, 1, 1, 1, 1, 1, heading], questBearings: goals,
  });
  update(359, [1, 260, 100]);
  const [ahead, left, right] = compass.children;
  assert.equal(ahead.style.left, "51%");
  assert.match(left.className, /behind-left/);
  assert.match(right.className, /behind-right/);
  update(1, [359]);
  assert.equal(ahead.style.left, "49%");
  assert.ok(left.hidden && right.hidden);
  update(15, [15]);
  assert.equal(ahead.style.left, "50%");
  update(15);
  assert.ok(ahead.hidden);
  assert.equal(compass.children.length, 3);
});
