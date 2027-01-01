"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const start = source.indexOf("  function populatePatientSelectors(");
const end = source.indexOf("  // Field groups remain locked", start);
assert.ok(start >= 0 && end > start);

function fixture(first, second) {
  function make(value) {
    return { value, children: [],
      replaceChildren(...options) { this.children = options; this.value = options[0].value; },
      add(option) { this.children.push(option); }
    };
  }
  const training = make(first), games = make(second);
  const rows = Array.from({length: 512}, (_, index) => ({id:"demo-" + index, name:"Próba " + index}));
  let visited = 0;
  Object.defineProperty(rows, "some", { value(fn) {
    return Array.prototype.some.call(this, item => { visited++; return fn(item); });
  } });
  const fill = vm.runInNewContext(source.slice(start,end) + ";populatePatientSelectors", {
    document: { getElementById(id) { return id === "trainingPatient" ? training : games; } },
    Option: function(text,value) { this.text = text; this.value = String(value); },
    patientDisplayName: row => row.name
  });
  fill(rows);
  assert.deepEqual(training.children.map(x => x.value), ["", ...rows.map(x => x.id)]);
  assert.deepEqual(games.children.map(x => x.text), training.children.map(x => x.text));
  assert.notEqual(games.children[1], training.children[1]);
  return { values: [training.value, games.value], visited };
}

test("the selected placeholder does not scan the list of records", () => {
  assert.deepEqual(fixture("",""), {values:["",""],visited:0});
  assert.deepEqual(fixture("","demo-4"), {values:["","demo-4"],visited:5});
  assert.deepEqual(fixture("demo-4",""), {values:["demo-4",""],visited:5});
});

test("explicit selections retain their respective identities", () => {
  assert.deepEqual(fixture("demo-7","demo-3"), {values:["demo-7","demo-3"],visited:12});
  assert.deepEqual(fixture("demo-7","demo-7"), {values:["demo-7","demo-7"],visited:8});
  assert.deepEqual(fixture("missing","demo-3"), {values:["","demo-3"],visited:516});
});
