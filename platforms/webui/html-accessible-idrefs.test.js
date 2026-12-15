"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const source = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function tags(html) {
  const clean = html.replace(/<!--[\s\S]*?-->/g, "");
  return Array.from(clean.matchAll(/<([a-z][\w-]*)(\s+(?:"[^"]*"|'[^']*'|[^"'>])*)?\s*\/?>/gi),
    ([, name, raw = ""]) => ({
      name: name.toLowerCase(), attrs: new Map(
        Array.from(raw.matchAll(/(?:^|\s)([^\s=]+)\s*=\s*(?:"([^"]*)"|'([^']*)')/g),
          ([, key, double, single]) => [key.toLowerCase(), double ?? single]))
    }));
}
function idsOf(nodes) {
  const ids = new Map();
  for (const node of nodes) {
    if (!node.attrs.has("id")) continue;
    const id = node.attrs.get("id");
    assert.ok(id && !/\s/.test(id), "HTML IDs must be nonempty and contain no spaces");
    assert.ok(!ids.has(id), "Duplicate HTML ID: " + id);
    ids.set(id, node);
  }
  return ids;
}

test("all static accessible names, descriptions and controlled fragments have unique targets", () => {
  const nodes = tags(source);
  const ids = idsOf(nodes);
  const keys = ["aria-labelledby", "aria-describedby", "aria-controls"];
  const counts = Object.fromEntries(keys.map(key => [key, 0]));
  for (const node of nodes) {
    for (const key of keys) {
      if (!node.attrs.has(key)) continue;
      counts[key]++;
      const refs = node.attrs.get(key).trim().split(/\s+/);
      for (const id of refs) {
        assert.ok(ids.has(id), "Unknown " + key + " target: " + id);
      }
    }
  }
  for (const key of keys) assert.ok(counts[key] > 0, "No references tested for " + key);
});

test("explicit labels point to a form control, not a title or a list", () => {
  const nodes = tags(source);
  const ids = idsOf(nodes);
  const labels = nodes.filter(node => node.name === "label" && node.attrs.has("for"));
  assert.ok(labels.length > 0, "No explicit labels tested");
  for (const node of labels) {
    const id = node.attrs.get("for");
    const control = ids.get(id);
    assert.ok(control && ["button", "input", "meter", "output", "progress", "select", "textarea"].includes(control.name),
      "Label does not target a form control: " + id);
    assert.notEqual(control.attrs.get("type"), "hidden", "Label targets a hidden input: " + id);
  }
});
