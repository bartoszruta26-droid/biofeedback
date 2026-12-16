"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(require.resolve("./app.js"), "utf8");

function observePageShow(compactLayout) {
  const start = source.indexOf('  window.addEventListener("pageshow",');
  const end = source.indexOf('  document.addEventListener("focusin",', start);
  assert.ok(start >= 0 && end > start);
  const calls = [];
  let onPageShow;
  vm.runInNewContext(source.slice(start, end), {
    compactLayout,
    window: {
      addEventListener(event, callback) {
        assert.equal(event, "pageshow");
        onPageShow = callback;
      }
    },
    restoreThemePreference: () => calls.push("theme"),
    reconcileHistoryPage: () => calls.push("route"),
    handleCompactLayoutChange: () => calls.push("layout")
  });
  return { show: persisted => onPageShow({ persisted }), calls };
}

test("normal pageshow leaves the active navigation alone; a cached restore reconciles it", () => {
  for (const matches of [true, false]) {
    const view = observePageShow({ matches });
    view.show(false);
    assert.deepEqual(view.calls, []);
    view.show(true);
    assert.deepEqual(view.calls, ["theme", "route", "layout"]);
  }
});

test("a cached restore still reconciles route and theme when viewport support is unavailable", () => {
  const view = observePageShow(undefined);
  view.show(false);
  assert.deepEqual(view.calls, []);
  view.show(true);
  assert.deepEqual(view.calls, ["theme", "route"]);
});
