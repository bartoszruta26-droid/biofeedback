"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app-navigation.test.js"), "utf8");
const first = source.indexOf("function loadMenu(");
const last = source.indexOf('\ntest("menu button', first);
assert.ok(first >= 0 && last > first);
const loadMenu = vm.runInNewContext(source.slice(first, last) + "\nloadMenu",
  { fs, path, vm, __dirname });

test("cached dashboard restoration redirects a newly hidden shortcut without changing route", () => {
  const view = loadMenu(undefined, "#dashboard");
  view.module.focus();
  const original = view.active();
  const hash = view.window.location.hash;
  view.viewport(false, false);  // No media-query change event while the page is suspended.
  view.showPage(false);
  assert.equal(view.active(), original);

  view.showPage(true);
  assert.equal(view.active(), "nav-measurements");
  assert.equal(view.window.location.hash, hash);
  assert.equal(view.dashboard.classList.contains("active"), true);

  view.showPage(true);
  assert.equal(view.active(), "nav-measurements", "another restore must keep the visible anchor");
  assert.equal(view.window.location.hash, hash);
});
