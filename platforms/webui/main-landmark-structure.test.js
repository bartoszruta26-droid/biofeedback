"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const markup = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function verify(html) {
  const opened = [...html.matchAll(/<main\b[^>]*>/gi)];
  const closed = [...html.matchAll(/<\/main\s*>/gi)];
  assert.equal(opened.length, 1, "one main opening tag");
  assert.equal(closed.length, 1, "one main closing tag");
  const start = opened[0].index;
  const end = closed[0].index;
  assert.ok(start < end && !/\b(?:hidden|aria-hidden\s*=\s*"true")\b/i.test(opened[0][0]));
  const match = (pattern) => {
    const entry = pattern.exec(html);
    assert.ok(entry, String(pattern));
    return entry.index;
  };
  assert.ok(match(/<button\b[^>]*\bid="skipToPage"/) < start);
  assert.ok(match(/<nav\b[^>]*\bid="sidebar"/) < start);
  for (const name of ["dashboard", "measurements", "patients", "training", "devices", "diagnostics", "settings"]) {
    const pos = match(new RegExp('<section\\b[^>]*\\bid="page-' + name + '"'));
    assert.ok(start < pos && pos < end, name + " is inside main");
  }
}

test("one main landmark contains page destinations but not the navigation or skip control", () => verify(markup));
