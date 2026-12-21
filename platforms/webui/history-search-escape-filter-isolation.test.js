"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");
const source = fs.readFileSync(require.resolve("./app.js"), "utf8");
const start = source.indexOf("  function bindHistorySearch(");
const end = source.indexOf("\n  function setApiDiagnosticDetail(", start);
assert.ok(start >= 0 && end > start);

function setup() {
  const events = [];
  const nodes = new Map();
  for (const id of ["patientSearch", "measurementSearch", "trainingHistorySearch",
                    "measurementSort", "trainingHistoryOrder"]) {
    const node = { value: id === "measurementSort" ? "oldest" :
      id === "trainingHistoryOrder" ? "title-asc" : "fixture " + id,
    disabled: false, listeners: {}, addEventListener(name, fn) { this.listeners[name] = fn; } };
    nodes.set(id, node);
  }
  const measurement = nodes.get("measurementSearch");
  const training = nodes.get("trainingHistorySearch");
  const document = { getElementById(id) { return nodes.get(id); }, activeElement: measurement };
  vm.runInNewContext(source.slice(start, end), {
    document, bindRefreshButton() {}, refreshTraining() {},
    renderPatientSearch() { events.push("patients"); },
    renderMeasurementHistory() { events.push("measurements"); },
    renderTrainingHistory() { events.push("training"); },
  });
  const escape = field => {
    const e = {key:"Escape", defaultPrevented:false, preventDefault(){this.defaultPrevented=true;}};
    field.listeners.keydown(e);
    return e.defaultPrevented;
  };
  return {nodes, events, document, measurement, training, escape};
}

test("Escape clears only the focused archive filter and leaves both sorts alone", () => {
  const h = setup();
  assert.equal(h.escape(h.measurement), true);
  assert.equal(h.measurement.value, "");
  assert.equal(h.training.value, "fixture trainingHistorySearch");
  assert.equal(h.nodes.get("patientSearch").value, "fixture patientSearch");
  assert.equal(h.document.activeElement, h.measurement);
  assert.deepEqual(h.events, ["measurements"]);
  assert.equal(h.escape(h.measurement), false, "an empty filter does not consume Escape");

  h.document.activeElement = h.training;
  assert.equal(h.escape(h.training), true);
  assert.equal(h.training.value, "");
  assert.equal(h.document.activeElement, h.training);
  assert.deepEqual(h.events, ["measurements", "training"]);
  assert.equal(h.nodes.get("measurementSort").value, "oldest");
  assert.equal(h.nodes.get("trainingHistoryOrder").value, "title-asc");
});
