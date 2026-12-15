"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");

const bytes = fs.readFileSync(path.join(__dirname, "index.html"));
const html = new TextDecoder("utf-8", { fatal: true }).decode(bytes);

test("Polish speech is selected by the document language, not the browser default", () => {
  const root = html.match(/<html\b[^>]*>/i)?.[0] ?? "";
  const languages = [...root.matchAll(/\s+lang\s*=\s*(["'])([^"']*)\1/gi)];
  assert.equal(languages.length, 1, "declare one language on the root element");
  assert.match(languages[0][2], /^pl(?:-PL)?$/i, "identify the Polish interface");
});

test("the source declares UTF-8 early enough to preserve Polish interface text", () => {
  const prefix = bytes.subarray(0, 1024).toString("latin1");
  assert.match(prefix, /<meta\s+charset\s*=\s*["']utf-8["']\s*\/?\s*>/i);
  assert.match(html, /Nawigacja główna/);
});
