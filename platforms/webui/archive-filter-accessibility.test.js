"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

const measurementTargets = ["measurementRecords"];
const trainingTargets = ["trainingSessions", "trainingResults", "gameSessions", "gameResults"];
const controls = [
  ["measurementSearch", "input", measurementTargets],
  ["measurementSort", "select", measurementTargets],
  ["trainingHistorySearch", "input", trainingTargets],
  ["trainingHistoryOrder", "select", trainingTargets],
];

for (const [id, element, expectedTargets] of controls) {
  test(id + " has a visible label and references its own archive lists", () => {
    const label = html.match(new RegExp('<label\\b[^>]*\\bfor="' + id + '"[^>]*>([^<]+)</label>'));
    assert.ok(label?.[1].trim(), "the filter needs a visible label, not just a placeholder");
    const control = html.match(new RegExp("<" + element + '\\b[^>]*\\bid="' + id + '"[^>]*>'))?.[0];
    const targets = control?.match(/\baria-controls="([^"]+)"/)?.[1].trim().split(/\s+/);
    assert.deepEqual(targets, expectedTargets);
    for (const target of expectedTargets) {
      const nodes = [...html.matchAll(new RegExp('<[^>]+\\sid="' + target + '"[^>]*>', "g"))];
      assert.equal(nodes.length, 1, "each target must exist and have a unique ID");
      assert.match(nodes[0][0], /\bclass="[^"]*\bresource-list\b[^"]*"/);
    }
  });
}
