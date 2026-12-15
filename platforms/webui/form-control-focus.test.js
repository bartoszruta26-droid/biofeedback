/* SPDX-License-Identifier: MIT */
"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");

const rules = [...css.matchAll(/([^{}]+)\{([^{}]*)\}/g)].map(([,selectors,declarations]) => ({
  selectors:selectors.trim().split(",").map(selector => selector.trim()), declarations
}));

for (const tag of ["button","input","select","textarea"]) {
  test("native " + tag + " has an offset keyboard focus outline", () => {
    const rule = rules.find(r => r.selectors.includes(tag + ":focus-visible") &&
      /(?:^|;)\s*outline:\s*2px\s+solid\s+var\(--accent\)\s*(?:;|$)/.test(r.declarations));
    assert.ok(rule, tag + " needs a visible focus outline");
    assert.match(rule.declarations, /(?:^|;)\s*outline-offset:\s*2px\s*(?:;|$)/);
  });
}
