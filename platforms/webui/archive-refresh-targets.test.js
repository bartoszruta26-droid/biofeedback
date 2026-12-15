const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");

const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

for (const [id, name] of [["refreshMeasurements","Odśwież pomiary"], ["refreshTraining","Odśwież dane treningu"]]) {
  test(id + " preserves a readable touch target when text wraps", () => {
    const button = html.match(new RegExp('<button\\b[^>]*id="' + id + '"[^>]*>'));
    assert.ok(button, "Use a native button");
    assert.ok(button[0].includes('aria-label="' + name + '"'));
    const rule = [...css.matchAll(/([^{}]+)\{([^{}]+)\}/g)]
      .find(([, selectors]) => selectors.replace(/\/\*[\s\S]*?\*\//g, "").split(",")
        .some(selector => selector.trim() === "#" + id));
    assert.ok(rule, "Keep the archive refresh rule");
    assert.match(rule[2], /\bmin-block-size:\s*44px\s*;/);
    assert.match(rule[2], /\bmax-inline-size:\s*100%\s*;/);
    assert.match(rule[2], /\boverflow-wrap:\s*anywhere\s*;/);
  });
}
