"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const harness = fs.readFileSync(path.join(__dirname, "app-navigation.test.js"), "utf8");
const start = harness.indexOf("function loadMenu(");
const end = harness.indexOf('\ntest("menu button', start);
assert.ok(start >= 0 && end > start);
const loadMenu = vm.runInNewContext(harness.slice(start, end) + "\nloadMenu", {
  fs, path, vm, __dirname
});

for (const [label, key, foreign] of [
  ["a different preference key", "another-preference", false],
  ["the theme key from another storage area", "biofeedback-theme", true],
  ["a clear notification from another storage area", null, true]
]) {
  test("compact menu ignores " + label + " without rereading the theme", () => {
    const view = loadMenu("light", "#measurements");
    view.menu.focus();
    view.menu.click();
    assert.equal(view.active(), view.nav.id);
    const calls = [...view.focusCalls];
    let reads = 0;
    const getItem = view.window.localStorage.getItem;
    view.window.localStorage.getItem = (...args) => {
      reads++;
      return getItem(...args);
    };
    view.changeStoredTheme("dark");
    view.receivePreference(key, null, foreign ? { getItem: () => "dark" } : view.window.localStorage);
    assert.equal(reads, 0);
    assert.equal(view.themeState(), "light");
    assert.equal(view.menu.getAttribute("aria-expanded"), "true");
    assert.equal(view.nav.getAttribute("aria-current"), "page");
    assert.equal(view.active(), view.nav.id);
    assert.deepEqual([...view.focusCalls], calls);

    view.deliverQueuedPreference("biofeedback-theme", "light");
    assert.equal(reads, 1);
    assert.equal(view.themeState(), "dark");
    assert.equal(view.active(), view.nav.id);
    assert.deepEqual([...view.focusCalls], calls);
    assert.equal(view.themeWrites(), 0);
  });
}
