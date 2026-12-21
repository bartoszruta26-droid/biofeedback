"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const html = fs.readFileSync(require.resolve("./index.html"), "utf8");

function nav(id) {
  const match = [...html.matchAll(/<nav\b([^>]*)>([\s\S]*?)<\/nav>/g)]
    .filter(([, attrs]) => attrs.includes('id="' + id + '"'));
  assert.equal(match.length, 1, "one navigation landmark: " + id);
  return match[0];
}

test("the two navigation landmarks have distinct, nonempty names", () => {
  const [, primary] = nav("sidebar");
  const [, quick, contents] = nav("quickModules");
  const primaryName = primary.match(/\baria-label="([^"]+)"/)?.[1]?.trim();
  const headingId = quick.match(/\baria-labelledby="([^"\s]+)"/)?.[1];
  assert.ok(primaryName, "persistent navigation needs its own name");
  assert.ok(headingId, "shortcuts need a heading reference");
  assert.doesNotMatch(quick, /\baria-label="/, "no competing direct label for shortcuts");
  const heading = [...contents.matchAll(/<h2\b([^>]*)>([^<]*)<\/h2>/g)]
    .filter(([, attrs]) => attrs.includes('id="' + headingId + '"'));
  assert.equal(heading.length, 1, "shortcut name must come from its own visible heading");
  assert.doesNotMatch(heading[0][1], /\bhidden\b/);
  const quickName = heading[0][2].trim();
  assert.ok(quickName);
  assert.notEqual(quickName.toLocaleLowerCase("pl"), primaryName.toLocaleLowerCase("pl"));
});

test("shortcut labels exclude both decorative arrows and icons", () => {
  const [, , contents] = nav("quickModules");
  const links = [...contents.matchAll(/<a\b[^>]*\bdata-open="([^"]+)"[^>]*>([\s\S]*?)<\/a>/g)];
  assert.ok(links.length > 0);
  for (const [, route, body] of links) {
    assert.match(body, /<span[^>]*class="module-icon[^"]*"[^>]*aria-hidden="true"/, route);
    assert.match(body, /<em[^>]*aria-hidden="true"[^>]*>/, route);
    assert.match(body, /<b>[\p{L}][^<]*<\/b>/u, route);
  }
});
