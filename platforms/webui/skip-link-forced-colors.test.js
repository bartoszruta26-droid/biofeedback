/* SPDX-License-Identifier: MIT */
const assert = require("node:assert/strict");
const {readFileSync} = require("node:fs");
const {join} = require("node:path");
const {test} = require("node:test");

const css = readFileSync(join(__dirname,"styles.css"),"utf8");
function verify(source) {
  const blocks = [...source.matchAll(/@media\s*\(forced-colors:\s*active\)\s*\{([^{}]*\{[^{}]*\})\s*\}/g)];
  const skip = blocks
    .map(([,rule]) => rule.split("{"))
    .find(([selectors]) => selectors.split(",").map(value => value.trim()).includes(".skip-to-page:focus"));
  assert.ok(skip, "skip control has its own focused selector in forced colors");
  assert.match(skip[1], /\boutline-color\s*:\s*Highlight\s*;/);
  const base = [...source.matchAll(/([^{}]+)\{([^{}]*)\}/g)]
    .find(([,selectors,style]) => selectors.split(",").map(value => value.trim()).includes(".skip-to-page:focus")
      && /\boutline\s*:\s*2px solid var\(--accent\)/.test(style));
  assert.ok(base, "base focus outline keeps its width and style");
}

test("the skip control keeps an outline with a system color under forced colors",()=>verify(css));
