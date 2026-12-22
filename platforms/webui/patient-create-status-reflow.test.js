"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const read = file => fs.readFileSync(path.join(__dirname, file), "utf8");

test("patient creation feedback can wrap even a long unbroken status string", () => {
  const css = read("styles.css");
  const rule = css.match(/(?:^|\n)#patientMessage\s*\{([^}]+)\}/);
  assert.ok(rule, "the creation form needs a separately scoped status rule");
  assert.match(rule[1], /min-inline-size:\s*0\s*;/);
  assert.match(rule[1], /overflow-wrap:\s*anywhere\s*;/);
  assert.doesNotMatch(rule[1], /\b(?:display:\s*none|overflow:\s*hidden|white-space:\s*nowrap|text-overflow:\s*ellipsis)/);
});

test("form feedback remains a status in the creation panel, not the editor dialog", () => {
  const html = read("index.html");
  const formEnd = html.indexOf("</form>", html.indexOf('id="patientForm"'));
  const panelEnd = html.indexOf("</article>", formEnd);
  const editor = html.indexOf('<dialog id="patientEditDialog"');
  assert.ok(formEnd >= 0 && formEnd < panelEnd && panelEnd < editor);
  const status = html.slice(formEnd, panelEnd).match(/<p\b[^>]*\bid="patientMessage"[^>]*>/);
  assert.ok(status);
  assert.match(status[0], /\brole="status"/);
  assert.doesNotMatch(status[0], /(?:aria-hidden="true"|\shidden(?:[\s>]|=))/);
});
