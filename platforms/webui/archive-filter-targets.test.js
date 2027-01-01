"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");
const source = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function page(id) {
  const pages = [...source.matchAll(/<section\b[^>]*\bclass="page(?: [^"]*)?"[^>]*\bid="(page-[\w-]+)"/g)];
  const index = pages.findIndex(match => match[1] === id);
  assert.ok(index >= 0, id);
  return source.slice(pages[index].index, pages[index + 1]?.index);
}

function checkControls(pageId, controls, targets) {
  const area = page(pageId);
  for (const [kind, id] of controls) {
    const element = area.match(new RegExp('<' + kind + '\\b[^>]*\\bid="' + id + '"[^>]*>'));
    assert.ok(element, id + " is in its own page");
    const refs = element[0].match(/\baria-controls="([^"]+)"/)?.[1].trim().split(/\s+/);
    assert.ok(refs, id + " exposes controlled lists");
    assert.deepEqual(refs.sort(), [...targets].sort(), id + " points to exactly its result lists");
  }
  for (const target of targets) {
    const list = area.match(new RegExp('<[^>]+\\bid="' + target + '"[^>]*>'));
    assert.ok(list, target + " remains on the same page");
    assert.match(list[0], /\bclass="[^"]*\bresource-list\b/);
    assert.doesNotMatch(list[0], /\brole="status"/);
  }
}

test("measurement filtering and sorting control only the measurement records", () => {
  checkControls("page-measurements",
    [["input", "measurementSearch"], ["select", "measurementSort"]], ["measurementRecords"]);
});

test("training filtering and sorting control all four result lists and no status text", () => {
  checkControls("page-training",
    [["input", "trainingHistorySearch"], ["select", "trainingHistoryOrder"]],
    ["trainingSessions", "trainingResults", "gameSessions", "gameResults"]);
});
