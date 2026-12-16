"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const from = source.indexOf("  function setRefreshPending(");
const to = source.indexOf("\n  function bindRefreshButton(", from);
assert.ok(from >= 0 && to > from);

for (const id of ["refreshMeasurements", "refreshTraining"]) {
  test(id + " stays keyboard-reachable while a refresh is marked pending", () => {
    const tag = html.match(new RegExp('<button\\b[^>]*\\bid="' + id + '"[^>]*>'))?.[0];
    assert.ok(tag, id);
    assert.doesNotMatch(tag, /\sdisabled(?:\s|=|>)/i);
    assert.doesNotMatch(tag, /\stabindex\s*=\s*["']?-1/i);

    const updates = [];
    const button = {
      setAttribute(name, value) { updates.push(["set", name, value]); },
      removeAttribute(name) { updates.push(["remove", name]); },
      set disabled(value) { updates.push(["native disabled", value]); },
      set tabIndex(value) { updates.push(["tabIndex", value]); },
      blur() { updates.push(["blur"]); }
    };
    const pending = vm.runInNewContext(source.slice(from, to) + "\nsetRefreshPending", {
      document: {getElementById(name) { assert.equal(name, id); return button; }}
    });
    pending(id, true);
    pending(id, false);
    assert.deepEqual(updates, [["set", "aria-disabled", "true"], ["remove", "aria-disabled"]]);
  });
}

test("the shared button focus indicator is not reset by the pending button rule", () => {
  const busy = css.match(/button:disabled\s*,\s*button\[aria-disabled="true"\]\s*\{([^}]+)\}/)?.[1];
  assert.ok(busy);
  assert.doesNotMatch(busy, /(?:^|;)\s*outline(?:-[\w-]+)?\s*:/);
  const focus = css.match(/button:focus-visible\s*,[^{]*\{([^}]+)\}/)?.[1];
  assert.ok(focus);
  assert.match(focus, /(?:^|;)\s*outline\s*:\s*2px\s+solid\s+var\(--accent\)/);
});
