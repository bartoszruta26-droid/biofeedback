/* SPDX-License-Identifier: MIT */
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function assertApiCard(source) {
  const dashboard = source.match(/<section\b[^>]*\bid="page-dashboard"[^>]*>([\s\S]*?)<section\b[^>]*\bid="page-measurements"/)?.[1];
  assert.ok(dashboard, "dashboard exists");
  const cards = [...dashboard.matchAll(/<article\b([^>]*)>([\s\S]*?)<\/article>/g)];
  const card = cards.find(([, , body]) => body.includes('id="apiSummary"'));
  assert.ok(card, "API summary exists in a dashboard card");
  const [, attributes, body] = card;
  assert.match(attributes, /\baria-live="polite"/);
  assert.match(attributes, /\baria-atomic="true"/);
  assert.match(body, /<small\b[^>]*\bid="apiSummaryDetail"/);
  assert.match(body, /<span\b[^>]*class="metric-icon[^"]*"[^>]*aria-hidden="true"/);
}

test("dashboard API state and explanation share one polite atomic announcement", () => {
  assertApiCard(html);
});

test("a missing live attribute or hidden decoration is detected", () => {
  const card = /(<article\b[^>]*aria-atomic="true"[^>]*>)([\s\S]*?id="apiSummary"[\s\S]*?)<\/article>/;
  const partial = html.replace(card, (full) => full.replace(' aria-atomic="true"', ""));
  const exposed = html.replace(card, (full) => full.replace(' aria-hidden="true"', ""));
  assert.throws(() => assertApiCard(partial), /aria-atomic/);
  assert.throws(() => assertApiCard(exposed), /aria-hidden/);
});
