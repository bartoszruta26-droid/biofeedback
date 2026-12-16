"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");
const vm = require("node:vm");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");

test("the theme toggle has a fixed accessible name and a real scope description", () => {
  const button = html.match(/<button\b[^>]*\bid="themeToggle"[^>]*>/);
  assert.ok(button);
  assert.match(button[0], /\baria-label="Jasny motyw"/);
  assert.match(button[0], /\baria-describedby="themeToggleScope"/);
  assert.equal((html.match(/\bid="themeToggleScope"/g) ?? []).length, 1);
  assert.match(html, /<span\b[^>]*id="themeToggleScope"[^>]*>Zmienia wygląd tylko interfejsu webowego\.<\/span>/);
});

test("toggling changes the pressed state and visible status, not the accessible name", () => {
  const attrs = new Map([["aria-label", "Jasny motyw"], ["aria-describedby", "themeToggleScope"]]);
  const context = {
    root: { dataset: {} },
    themeButton: { setAttribute: (key, value) => attrs.set(key, value) },
    themeStatus: {},
    window: { localStorage: { setItem() {} } },
  };
  const start = source.indexOf("  function updateThemeControls(");
  const end = source.indexOf("  function restoreThemePreference(", start);
  assert.ok(start >= 0 && end > start);
  vm.runInNewContext(source.slice(start, end) + "\nupdateThemeControls();", context);
  for (const [theme, pressed, visible] of [["dark", "false", "Ciemny"],
    ["light", "true", "Jasny"], ["dark", "false", "Ciemny"]]) {
    assert.equal(context.root.dataset.theme ?? "dark", theme);
    assert.equal(attrs.get("aria-pressed"), pressed);
    assert.equal(attrs.get("aria-label"), "Jasny motyw");
    assert.equal(attrs.get("aria-describedby"), "themeToggleScope");
    assert.equal(context.themeStatus.textContent, visible);
    vm.runInNewContext("toggleTheme()", context);
  }
});
