"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");

function declarations(selector) {
  const clean = css.replace(/\/\*[\s\S]*?\*\//g, "");
  const groups = [...clean.matchAll(/(?:^|[{}])\s*([^{}]+)\{([^{}]*)/g)];
  const result = {};
  for (const [, selectors, body] of groups) {
    if (!selectors.split(",").some(item => item.trim() === selector)) continue;
    for (const line of body.split(";")) {
      const match = /^\s*([^:]+):\s*(.*?)\s*$/.exec(line);
      if (match) result[match[1].trim()] = match[2];
    }
  }
  return result;
}

test("dashboard metric labels can shrink and wrap beside their icon", () => {
  const row = declarations(".metric-top");
  const label = declarations(".metric-top > span:first-child");
  assert.equal(row.display, "flex");
  assert.match(row.gap, /^(?:[1-9]\d*(?:\.\d+)?|0?\.\d*[1-9]\d*)(?:px|rem|em)$/);
  assert.equal(label["min-width"], "0");
  assert.equal(label["overflow-wrap"], "anywhere");
});

test("decorative metric icons retain a fixed footprint while labels wrap", () => {
  const base = declarations(".metric-icon");
  const icon = declarations(".metric-top > .metric-icon");
  assert.match(base.width, /^[1-9]\d*px$/);
  assert.equal(base.width, base.height);
  assert.equal(icon.flex, "none");
});

test("long dashboard metric values may wrap without dropping tabular figures", () => {
  const value = declarations(".metric-value");
  assert.equal(value["overflow-wrap"], "anywhere");
  assert.equal(value["font-variant-numeric"], "tabular-nums");
});
