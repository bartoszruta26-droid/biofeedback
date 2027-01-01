"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

test("the dashboard introduction and preview badge stay visible and may reflow independently", () => {
  const panel = html.split('id="page-dashboard"')[1]?.split('class="metric-grid"')[0];
  assert.ok(panel, "dashboard introduction exists");
  assert.match(panel, /<div class="page-heading">\s*<div>[\s\S]*?<h1 id="pageTitle"[^>]*>Pulpit<\/h1>[\s\S]*?<\/div>\s*<span class="demo-chip">TRYB PODGLĄDU[^<]+<\/span>/);
  const rule = css.match(/#page-dashboard\s*>\s*\.page-heading\s*>\s*div,\s*#page-dashboard\s*>\s*\.page-heading\s*>\s*\.demo-chip\s*\{([^}]+)\}/);
  assert.ok(rule, "scope reflow to both dashboard header items");
  assert.match(rule[1], /min-inline-size:\s*0\s*;/);
  assert.match(rule[1], /max-inline-size:\s*100%\s*;/);
  assert.match(rule[1], /overflow-wrap:\s*anywhere\s*;/);
  assert.doesNotMatch(rule[1], /display:\s*none|overflow:\s*hidden|text-overflow:/);
});
