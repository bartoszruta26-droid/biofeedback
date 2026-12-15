/* SPDX-License-Identifier: MIT */
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

for (const [id, table, description] of [
  ["patientSearch", "patientRecords", "kartach pacjentów"],
  ["measurementSearch", "measurementRecords", "sesjach"],
  ["trainingHistorySearch", "trainingSessions", "historii treningów i gier"]
]) {
  test(id + " has an explicit visible label naming the search scope", () => {
    const field = html.match(new RegExp('<input\\b[^>]*\\bid="'+id+'"[^>]*>'))?.[0];
    const labels = [...html.matchAll(new RegExp('<label\\b[^>]*\\bfor="'+id+'"[^>]*>([^<]+)</label>','g'))];
    assert.ok(field);
    assert.match(field, /\btype="search"/);
    assert.match(field, /\bdisabled(?:\s|>)/);
    assert.equal(labels.length,1);
    assert.ok(labels[0][1].includes(description));
    const controls = field.match(/\baria-controls="([^"]+)"/)?.[1]?.split(/\s+/);
    assert.ok(controls?.includes(table));
  });
}
