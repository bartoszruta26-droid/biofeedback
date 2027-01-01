"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const fs = require("node:fs");
const path = require("node:path");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const match = source.match(/  function updateThemeControls\(\) \{[\s\S]*?\n  \}/);
assert.ok(match, "theme control renderer");
const render = new Function("root", "themeButton", "themeStatus",
  `${match[0]}; return updateThemeControls;`);

test("theme controls skip equal DOM writes and still correct stale or missing values", () => {
  const root = { dataset: { theme: "light" } };
  let label = "", pressed, labelWrites = 0, attributeWrites = 0;
  const themeButton = {
    getAttribute(name) { assert.equal(name, "aria-pressed"); return pressed ?? null; },
    setAttribute(name, value) { assert.equal(name, "aria-pressed"); pressed = value; attributeWrites++; }
  };
  const themeStatus = {
    get textContent() { return label; },
    set textContent(value) { label = value; labelWrites++; }
  };
  const update = render(root, themeButton, themeStatus);
  update();
  assert.deepEqual([pressed, label, attributeWrites, labelWrites], ["true", "Jasny", 1, 1]);
  for (let i = 0; i < 10; i++) update();
  assert.deepEqual([pressed, label, attributeWrites, labelWrites], ["true", "Jasny", 1, 1]);
  delete root.dataset.theme;
  update();
  assert.deepEqual([pressed, label, attributeWrites, labelWrites], ["false", "Ciemny", 2, 2]);
  pressed = undefined;
  update();
  assert.deepEqual([pressed, label, attributeWrites, labelWrites], ["false", "Ciemny", 3, 2]);
  label = "Stary opis";
  update();
  assert.deepEqual([pressed, label, attributeWrites, labelWrites], ["false", "Ciemny", 3, 3]);
  assert.doesNotThrow(render(root, null, null));
});
