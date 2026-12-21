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

test("external theme changes keep the current compact navigation item focused", () => {
  const view = loadMenu("dark", "#measurements");
  view.menu.focus();
  view.menu.click();
  const focusCalls = [...view.focusCalls];
  assert.equal(view.active(), view.nav.id);
  assert.equal(view.nav.getAttribute("aria-current"), "page");

  view.receivePreference("biofeedback-theme", "light");
  assert.equal(view.themeState(), "light");
  assert.equal(view.themeStatus.textContent, "Jasny");
  // An old storage event cannot override the latest stored value or alter navigation.
  view.deliverQueuedPreference("biofeedback-theme", "dark");
  assert.equal(view.themeState(), "light");
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.sidebar.classList.contains("open"), true);
  assert.equal(view.nav.getAttribute("aria-current"), "page");
  assert.equal(view.active(), view.nav.id);
  assert.deepEqual([...view.focusCalls], focusCalls);
  assert.equal(view.themeWrites(), 0);

  assert.equal(view.key("Escape").defaultPrevented, true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), view.menu.id);
  assert.equal(view.nav.getAttribute("aria-current"), "page");
});
