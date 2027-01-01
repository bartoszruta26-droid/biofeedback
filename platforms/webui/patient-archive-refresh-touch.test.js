const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const read = file => fs.readFileSync(path.join(__dirname, file), "utf8");

test("the patient archive refresh shares the scalable archive button rule", () => {
  const css = read("styles.css").replace(/\/\*[\s\S]*?\*\//g, "");
  const rule = [...css.matchAll(/([^{}]+)\{([^{}]*)\}/g)].find(([, selectors]) =>
    ["#refreshPatients", "#refreshMeasurements", "#refreshTraining"].every(id =>
      selectors.trim().split(/\s*,\s*/).includes(id)));
  assert.ok(rule, "the same rule should cover all three archive refresh buttons");
  assert.match(rule[2], /min-block-size:\s*44px\s*;/);
  assert.match(rule[2], /max-inline-size:\s*100%\s*;/);
  assert.match(rule[2], /overflow-wrap:\s*anywhere\s*;/);
  assert.doesNotMatch(rule[2], /white-space:\s*nowrap/);
});

test("the scoped refresh remains a named button for the patient archive", () => {
  const html = read("index.html");
  const control = html.match(/<button\b[^>]*\bid="refreshPatients"[^>]*>/);
  assert.ok(control);
  assert.match(control[0], /\baria-label="Odśwież karty pacjentów"/);
  assert.match(control[0], /\baria-controls="patientRecords"/);
  assert.match(html, /\bid="patientRecords"/);
});
