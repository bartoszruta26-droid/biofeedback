"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");

function media(maxWidth) {
  const pattern = new RegExp("@media\\s*\\(\\s*max-width\\s*:\\s*" + maxWidth + "px\\s*\\)\\s*\\{", "g");
  const groups = [];
  for (const match of css.matchAll(pattern)) {
    let depth = 1, end = match.index + match[0].length;
    const start = end;
    while (depth && end < css.length) {
      if (css[end] === "{") depth++;
      if (css[end] === "}") depth--;
      end++;
    }
    assert.equal(depth, 0, "balanced CSS media block");
    groups.push(css.slice(start, end - 1));
  }
  return groups.flatMap(block => Array.from(block.matchAll(/([^{}]+)\{([^{}]+)\}/g),
    ([, selector, declarations]) => [selector.trim(), declarations]));
}

test("the smallest toolbar hides only the breadcrumb prefix, not its focus destination", () => {
  const crumb = html.match(/<div\s+class="breadcrumbs">([\s\S]*?)<\/div>/)?.[1];
  assert.ok(crumb);
  const title = crumb.match(/<strong\b([^>]*)>([^<]+)<\/strong>/);
  assert.ok(title);
  assert.match(title[1], /\bid="breadcrumb"/);
  assert.match(title[1], /\btabindex="-1"/);
  assert.doesNotMatch(title[1], /\bhidden\b|\binert\b/);
  assert.ok(title[2].trim());
  const hidden = media(390)
    .filter(([, values]) => /\bdisplay\s*:\s*none\b/.test(values))
    .flatMap(([selectors]) => selectors.split(","))
    .map(x => x.trim().replace(/\s*>\s*/g, ">"))
    .filter(x => x.includes("breadcrumbs") || x.includes("#breadcrumb"));
  assert.deepEqual(hidden.toSorted(), [".breadcrumbs>b", ".breadcrumbs>span"]);
});

test("on the compact toolbar the remaining breadcrumb can shrink and wrap", () => {
  const row = media(700).filter(([selector]) => selector === ".breadcrumbs")
    .map(([, values]) => values).join(";");
  assert.match(row, /\bmin-width\s*:\s*0(?:\s*;|\s*$)/);
  assert.match(row, /\boverflow-wrap\s*:\s*anywhere(?:\s*;|\s*$)/);
  assert.doesNotMatch(row, /\bwhite-space\s*:\s*nowrap\b/);
});
