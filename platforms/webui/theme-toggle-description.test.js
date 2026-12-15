"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function byId(id) {
  const pattern = new RegExp('<(\\w+)\\b([^>]*\\bid="' + id + '"[^>]*)>([\\s\\S]*?)</\\1>', "g");
  const matches = [...html.matchAll(pattern)];
  assert.equal(matches.length, 1, id + " must exist once");
  return { tag: matches[0][1], attrs: matches[0][2], text: matches[0][3].trim() };
}

test("theme toggle describes its WebUI-only scope separately from its name", () => {
  const control = byId("themeToggle");
  const scope = byId("themeToggleScope");
  assert.equal(control.tag, "button");
  assert.match(control.attrs, /\baria-label="[^"]+"/);
  assert.match(control.attrs, /\baria-describedby="themeToggleScope"/);
  assert.match(scope.text, /tylko interfejsu webowego/i);
  assert.match(scope.attrs, /(?:^|\s)hidden(?:\s|$)/);
});

test("theme status in Settings points to the visible instructions for the toolbar", () => {
  const status = byId("themeStatus");
  const help = byId("themeSettingsHelp");
  assert.match(status.attrs, /\baria-describedby="themeSettingsHelp"/);
  assert.match(help.text, /przełącznikiem na górnym pasku/i);
  assert.doesNotMatch(help.attrs, /(?:^|\s)hidden(?:\s|$)/);
});
