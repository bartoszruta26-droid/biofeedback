"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const read = name => fs.readFileSync(path.join(__dirname, name), "utf8");
const css = read("styles.css").replace(/\/\*[\s\S]*?\*\//g, "");
function rules(selector) {
  return [...css.matchAll(/([^{}]+)\{([^{}]*)\}/g)]
    .filter(([, key]) => key.trim() === selector).map(([,, declarations]) => declarations);
}
test("footer text can wrap within either flex column or row even for an unbroken version ID", () => {
  const footer = read("index.html").match(/<footer class="footer">([\s\S]*?)<\/footer>/);
  assert.ok(footer, "WebUI footer exists");
  assert.match(footer[1], /^\s*<span>[^<]+<\/span>\s*<span>[^<]+<\/span>\s*$/);
  const items = Object.fromEntries(rules(".footer > span").flatMap(block => block.trim()
    .split(";").filter(value => value.trim()).map(value => value.split(":").map(part => part.trim()))));
  assert.equal(items["min-inline-size"], "0");
  assert.equal(items["max-inline-size"], "100%");
  assert.equal(items["overflow-wrap"], "anywhere");
  assert.doesNotMatch(JSON.stringify(items), /nowrap|ellipsis/);
});
test("footer leaves room between its labels and keeps the existing compact column layout", () => {
  const footer = rules(".footer");
  assert.ok(footer.some(body => /(?:^|;)\s*gap\s*:\s*\.75rem\b/.test(body)));
  assert.ok(footer.some(body => /flex-direction\s*:\s*column/.test(body)));
});
