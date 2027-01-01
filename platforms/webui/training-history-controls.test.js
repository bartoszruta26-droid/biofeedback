"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");

const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
const training = html.match(/<section\b[^>]*\bid="page-training"[^>]*>([\s\S]*?)<\/section>/)?.[1];
const resultLists = ["trainingSessions", "trainingResults", "gameSessions", "gameResults"];

for (const [element, id] of [
  ["input", "trainingHistorySearch"],
  ["select", "trainingHistoryOrder"],
]) {
  test(id + " is labelled and points to all four training and game lists", () => {
    assert.ok(training, "training page exists");
    const control = training.match(new RegExp("<" + element + '\\b[^>]*\\sid="' + id + '"[^>]*>'))?.[0];
    assert.ok(control, id + " is a " + element + " in the training page");
    assert.match(training, new RegExp('<label\\b[^>]*\\sfor="' + id + '"[^>]*>\\s*[^<\\s][^<]*</label>'));
    const targets = control.match(/\saria-controls="([^"]+)"/)?.[1].trim().split(/\s+/);
    assert.deepEqual(targets?.sort(), [...resultLists].sort());
    for (const target of resultLists) {
      assert.match(training, new RegExp('<div\\b[^>]*\\sid="' + target + '"[^>]*>'));
    }
  });
}
