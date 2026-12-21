"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");
const code = fs.readFileSync(require.resolve("./app.js"), "utf8");
const start = code.indexOf("  function bindHistorySearch(");
const end = code.indexOf("\n  function setApiDiagnosticDetail(", start);
assert.ok(start >= 0 && end > start);

for (const kind of ["measurements", "training"]) {
  test("Escape leaves the " + kind + " query intact during a pending refresh", () => {
    const field = { value: "Fikcyjna fraza", disabled: true, handlers: {},
      addEventListener(name, fn) { this.handlers[name] = fn; } };
    const notifications = [];
    const id = kind === "measurements" ? "measurementSearch" : "trainingHistorySearch";
    const document = { getElementById(name) { if (name === id) return field; },
      activeElement: { id: "refresh-button" } };
    vm.runInNewContext(code.slice(start, end), {
      document, bindRefreshButton() {}, refreshTraining() {}, renderPatientSearch() {},
      renderMeasurementHistory() { notifications.push("measurements"); },
      renderTrainingHistory() { notifications.push("training"); },
    });
    function escape() {
      const event = { key: "Escape", defaultPrevented: false,
        preventDefault() { this.defaultPrevented = true; } };
      field.handlers.keydown(event);
      return event.defaultPrevented;
    }
    assert.equal(escape(), false);
    assert.equal(field.value, "Fikcyjna fraza");
    assert.deepEqual(notifications, []);
    assert.equal(document.activeElement.id, "refresh-button");
    field.disabled = false;
    document.activeElement = field;
    assert.equal(escape(), true);
    assert.equal(field.value, "");
    assert.deepEqual(notifications, [kind]);
    assert.equal(document.activeElement, field);
  });
}
