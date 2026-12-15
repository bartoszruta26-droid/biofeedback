const { test } = require("node:test");
const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const { join } = require("node:path");

// Static regression only: a browser/assistive-technology pass is still needed.
test("WebUI does not reorder native Tab navigation with positive tabindex", () => {
  const html = readFileSync(join(__dirname, "index.html"), "utf8");
  const markup = html.replace(/<!--[\s\S]*?-->/g, "");
  const attributes = [...markup.matchAll(/\s+tabindex\s*=\s*(?:"([^"]*)"|'([^']*)'|([^\s>]+))/gi)];
  assert.ok(attributes.length > 0, "programmatic page focus targets remain present");
  for (const [, quoted, single, bare] of attributes) {
    const value = (quoted ?? single ?? bare).trim();
    assert.match(value, /^(?:-1|0)$/, "only programmatic focus or native source order is allowed");
  }
});
