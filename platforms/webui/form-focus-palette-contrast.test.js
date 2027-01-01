"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");

function luminance(hex) {
  let digits = hex.replace(/^#/, "");
  if (digits.length === 3) digits = [...digits].map(v => v + v).join("");
  assert.match(digits, /^[a-f0-9]{6}$/i);
  const c = digits.match(/../g).map(v => parseInt(v, 16) / 255)
    .map(v => v <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4);
  return c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722;
}
function contrast(a, b) {
  const x = luminance(a), y = luminance(b);
  return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05);
}
const themes = [
  ["dark", /:root\s*\{([^}]+)\}/],
  ["light", /:root\[data-theme="light"\]\s*\{([^}]+)\}/],
];
const focus = css.match(/button:focus-visible,\s*input:focus-visible,\s*select:focus-visible,\s*textarea:focus-visible\s*\{([^}]+)\}/)?.[1];
assert.ok(focus, "shared focus outline should exist");
const token = focus.match(/outline\s*:[^;]+var\((--[a-z0-9]+)\)/)?.[1];
assert.ok(token, "focus outline color is a theme token");
for (const [label, pattern] of themes) {
  const palette = css.match(pattern)?.[1];
  assert.ok(palette, label + ": palette exists");
  const values = new Map([...palette.matchAll(/(--[a-z0-9]+)\s*:\s*(#[0-9a-f]{6}|#[0-9a-f]{3})(?=\s*[;}\n]|$)/gi)]
    .map(([, key, value]) => [key, value]));
  for (const surface of ["--bg", "--surface", "--surface2"]) {
    test(label + " plain surface " + surface + " contrasts with the focus outline", () => {
      assert.ok(values.has(token) && values.has(surface));
      const ratio = contrast(values.get(token), values.get(surface));
      assert.ok(ratio >= 3, label + " " + surface + " has ratio " + ratio.toFixed(2));
    });
  }
}
