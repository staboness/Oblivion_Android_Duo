'use strict';
const assert = require('node:assert/strict');
const { test } = require('node:test');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const context = { window: {} };
vm.runInNewContext(fs.readFileSync(path.join(__dirname, '../android/app/src/main/obui/common/journal-map.js'), 'utf8'), context);
const geometry = context.window.duoMapGeometry;

test('world map projects native tile units against the actual, possibly padded texture', () => {
  const aspect = 1.122951;
  const map = geometry(800, 400, aspect, 1, .817, true);
  assert.equal(map.textureHeight, 800);
  assert.equal(map.height, 800 * .817);
  // Castle Bravil at native Y .537965 lies near texture Y 383, not
  // Y 430 (full image normalization) or Y 352 (cropped normalization).
  const bravil = .537965 * map.markerHeight;
  assert.ok(Math.abs(bravil - 383.25) < 1);
  const leyawiin = .785615 * map.markerHeight;
  assert.ok(Math.abs(leyawiin - 559.68) < 1);
  const newCrop = geometry(800, 400, aspect, 1, .9, true);
  assert.equal(newCrop.markerHeight, map.markerHeight);
});
test('local map image and marker plane stay aligned', () => {
  const map = geometry(500, 300, 1.5, 1, .817, false);
  assert.equal(map.markerHeight, map.textureHeight);
  assert.equal(map.height, map.textureHeight);
});
test('world projection remains identical on narrow, square, tall and wide viewports', () => {
  const nativeAspect = 1.122951, textureAspect = 1, crop = .817;
  for (const [viewWidth, viewHeight] of [[1280,960], [1000,1000], [1080,1240], [1240,1080], [1920,1080], [480,720]]) {
    const map = geometry(viewWidth, viewHeight, nativeAspect, textureAspect, crop, true);
    assert.ok(map.width >= viewWidth - 1e-8);
    assert.ok(map.height >= viewHeight - 1e-8);
    const x = .636083 * map.width / map.width;
    const y = .537965 * map.markerHeight / map.textureHeight;
    assert.ok(Math.abs(x - .636083) < 1e-10);
    assert.ok(Math.abs(y - .537965 / nativeAspect) < 1e-10);
  }
});
test('a custom non-square world texture keeps its own aspect ratio', () => {
  const nativeAspect = 1.4, textureAspect = 1.75, crop = .8;
  const map = geometry(700, 500, nativeAspect, textureAspect, crop, true);
  assert.ok(Math.abs(map.width / map.textureHeight - textureAspect) < 1e-10);
  assert.ok(Math.abs(.4 * map.markerHeight / map.textureHeight - .4 * textureAspect / nativeAspect) < 1e-10);
});
