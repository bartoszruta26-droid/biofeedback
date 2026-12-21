"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(require.resolve("./app.js"), "utf8");
const opening = source.indexOf('  document.addEventListener("keydown",');
const closing = source.indexOf('  const authGate', opening);
assert.ok(opening >= 0 && closing > opening);

function menu(open, allowBodyFocus) {
  const body = {};
  const stats = {open, prevented: 0, focusCalls: 0, stateChanges: []};
  let active = body, keydown;
  const mobileMenu = {
    focus() { stats.focusCalls++; if (allowBodyFocus) active = this; }
  };
  const document = {
    body,
    get activeElement() { return active; },
    addEventListener(type, cb) { assert.equal(type, "keydown"); keydown = cb; }
  };
  vm.runInNewContext(source.slice(opening, closing), {
    document, mobileMenu, compactLayout: {matches: true},
    sidebar: {classList: {contains: k => k === "open" && stats.open}, contains: () => false},
    setMobileMenuOpen(value) { stats.stateChanges.push(value); stats.open = value; }
  });
  return {body, mobileMenu, stats, active: () => active, fire(key) {
    keydown({key, preventDefault() { stats.prevented++; }});
  }};
}

test("plain Escape from the document body closes an open menu and restores a keyboard anchor", () => {
  const v = menu(true, true);
  assert.equal(v.active(), v.body);
  v.fire("Escape");
  assert.deepEqual(v.stats, {open: false, prevented: 1, focusCalls: 1, stateChanges: [false]});
  assert.equal(v.active(), v.mobileMenu);
});

test("repeated Escape after dismissal does not reclaim focus if the attempt did not move it", () => {
  const v = menu(true, false);
  v.fire("Escape");
  v.fire("Escape");
  assert.deepEqual(v.stats, {open: false, prevented: 1, focusCalls: 1, stateChanges: [false]});
  assert.equal(v.active(), v.body);
});

test("Escape with focus on the document body leaves a previously closed menu untouched", () => {
  const v = menu(false, true);
  v.fire("Escape");
  assert.deepEqual(v.stats, {open: false, prevented: 0, focusCalls: 0, stateChanges: []});
  assert.equal(v.active(), v.body);
});
