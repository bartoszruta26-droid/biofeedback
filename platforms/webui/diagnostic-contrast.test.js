"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");

const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
const palette = block => Object.fromEntries(
  [...block.matchAll(/--([\w-]+):\s*(#[a-f\d]{3,6})(?=;|$)/gi)].map(([, name, value]) => [name, value])
);
const dark = palette(css.match(/:root\{([^}]+)\}/)[1]);
const light = { ...dark, ...palette(css.match(/:root\[data-theme="light"\]\{([^}]+)\}/)[1]) };

function luminance(hex) {
  let digits = hex.slice(1);
  if (digits.length === 3) digits = [...digits].map(c => c.repeat(2)).join("");
  const [r,g,b] = digits.match(/../g).map(c => parseInt(c,16)/255)
    .map(v => v <= 0.04045 ? v/12.92 : ((v+0.055)/1.055)**2.4);
  return 0.2126*r + 0.7152*g + 0.0722*b;
}
function contrast(a,b) {
  const [low,high] = [luminance(a),luminance(b)].sort((x,y) => x-y);
  return (high + 0.05)/(low + 0.05);
}

test("each small diagnostic status uses a readable foreground on its actual panel color", () => {
  const panel = css.match(/\.metric-card\s*,\s*\.panel\s*\{([^}]+)\}/)[1];
  const background = panel.match(/\bbackground:\s*var\(--([\w-]+)\)/)[1];
  const states = Object.create(null);
  // Status classes first share a default; exact follow-up selectors may override it.
  for (const [, group, body] of css.matchAll(/([.]status-(?:ok|pending|unavailable)(?:\s*,\s*[.]status-(?:ok|pending|unavailable))*)\s*\{([^}]+)\}/g)) {
    const foreground = body.match(/(?:^|;)\s*color:\s*var\(--([\w-]+)\)/)?.[1];
    if (foreground) for (const name of group.split(/\s*,\s*/)) states[name] = foreground;
  }
  for (const [theme, colors] of [["dark", dark], ["light", light]]) {
    for (const name of [".status-ok", ".status-pending", ".status-unavailable"]) {
      assert.ok(colors[states[name]], theme + " " + name + " foreground missing");
      const ratio = contrast(colors[states[name]], colors[background]);
      assert.ok(ratio >= 4.5, theme + " " + name + ": " + ratio.toFixed(2));
    }
  }
});
