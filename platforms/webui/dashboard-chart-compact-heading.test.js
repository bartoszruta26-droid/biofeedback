const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");

const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");

function compactRule(selector) {
  for (const media of css.matchAll(/@media\s*\(\s*max-width:\s*700px\s*\)\s*\{/g)) {
    const start = media.index + media[0].length;
    let depth = 1, end = start;
    for (; end < css.length && depth; end++) {
      if (css[end] === "{") depth++;
      if (css[end] === "}") depth--;
    }
    const rules = css.slice(start, end - 1);
    for (const [, name, declarations] of rules.matchAll(/([^{}]+)\{([^{}]*)\}/g)) {
      if (name.trim().replace(/\s+/g, " ") === selector) return declarations;
    }
  }
  assert.fail("Missing compact rule for " + selector);
}

test("compact dashboard chart header lets the text and the badge occupy separate rows", () => {
  const block = compactRule(".chart-panel > .panel-heading");
  assert.match(block, /\bflex-wrap:\s*wrap\s*;/);
  const title = compactRule(".chart-panel > .panel-heading > div");
  assert.match(title, /\bmin-inline-size:\s*0\s*;/);
  assert.match(title, /\boverflow-wrap:\s*anywhere\s*;/);
});

test("compact chart badge can wrap without widening the panel", () => {
  const badge = compactRule(".chart-panel > .panel-heading > .live-tag");
  assert.match(badge, /\bmax-inline-size:\s*100%\s*;/);
  assert.match(badge, /\boverflow-wrap:\s*anywhere\s*;/);
});
