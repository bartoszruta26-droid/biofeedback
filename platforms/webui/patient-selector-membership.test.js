"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const first = source.indexOf("  function populatePatientSelectors(");
const last = source.indexOf("  // Field groups remain locked", first);
assert.ok(first >= 0 && last > first);

function restore(values) {
  let comparisons = 0;
  const selects = values.map(value => ({
    value, options: [],
    replaceChildren(option) { this.options = [option]; this.value = option.value; },
    add(option) { this.options.push(option); },
  }));
  const rows = [0, 1, 2].map(id => ({
    id: { toString() { ++comparisons; return String(id); } },
  }));
  const apply = vm.runInNewContext(source.slice(first, last) + "\npopulatePatientSelectors", {
    document: { getElementById(id) { return selects[id === "trainingPatient" ? 0 : 1]; } },
    // The test counts string conversions in labels, option construction and membership checks.
    Option: function (label, id) { this.label = label; this.value = String(id); },
    patientDisplayName: () => "Fikcyjna nazwa",
  });
  apply(rows);
  return { selects, comparisons };
}

test("equal saved choices only search once and retain separate selector options", () => {
  const { selects, comparisons } = restore(["2", "2"]);
  const [training, game] = selects;
  assert.equal(comparisons, 12); // 9 conversions for UI options, 3 for one lookup.
  assert.equal(training.value, "2");
  assert.equal(game.value, "2");
  assert.deepEqual(training.options.map(option => option.value), ["", "0", "1", "2"]);
  assert.deepEqual(game.options, training.options);
  assert.notEqual(game.options[1], training.options[1]);
});

test("unequal, stale and single visible choices keep the same results", () => {
  for (const [before, after] of [
    [["0", "2"], ["0", "2"]],
    [["missing", "missing"], ["", ""]],
    [["missing", "1"], ["", "1"]],
    [["0"], ["0"]],
  ]) assert.deepEqual(restore(before).selects.map(s => s.value), after);
});
