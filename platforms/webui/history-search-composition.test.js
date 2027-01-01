"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");
const app = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const start = app.indexOf("  function bindHistorySearch(");
const end = app.indexOf('\n  bindHistorySearch("patientSearch"', start);
assert.ok(start >= 0 && end > start);

for (const id of ["patientSearch", "measurementSearch", "trainingHistorySearch"]) {
  test("Escape leaves active text composition to the keyboard: " + id, () => {
    const listeners = new Map();
    const field = {
      value:"Fikcyjna próba", disabled:false,
      addEventListener(name, fn){ listeners.set(name, fn); }
    };
    const document = {getElementById(key){ assert.equal(key,id); return field; }};
    let renders = 0, prevented = 0;
    const bind = vm.runInNewContext(app.slice(start, end) + "\nbindHistorySearch", {document});
    bind(id, () => renders++);
    const press = isComposing => listeners.get("keydown")({
      key:"Escape", defaultPrevented:false, isComposing, preventDefault(){ prevented++; }
    });

    press(true);
    assert.equal(field.value, "Fikcyjna próba");
    assert.deepEqual([renders,prevented], [0,0]);
    press(false);
    assert.equal(field.value, "");
    assert.deepEqual([renders,prevented], [1,1]);
    press(false);
    assert.deepEqual([renders,prevented], [1,1]);
  });
}
