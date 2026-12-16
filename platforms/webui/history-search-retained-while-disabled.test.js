const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");
const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
function between(start, end) {
  const a = source.indexOf(start);
  const b = source.indexOf(end, a + start.length);
  assert.ok(a >= 0 && b > a);
  return source.slice(a, b);
}
const discard = between("  function discardMeasurementHistory(", "  function measurementStartTime(");
const bind = between("  function bindHistorySearch(", '  bindHistorySearch("patientSearch"');

test("a retained search is not erased by Escape while history is unavailable", () => {
  const handlers = new Map();
  let rendered = 0, prevented = 0;
  const field = {
    value: "Fikcyjny filtr", disabled: false,
    addEventListener(key, listener) { handlers.set(key, listener); }
  };
  const sort = { value: "newest", disabled: false };
  const document = { getElementById(id) { return { measurementSearch: field, measurementSort: sort }[id]; } };
  const disable = vm.runInNewContext(`
    let measurementHistoryRows = [];
    const measurementOrderCache = new Map();
    ${discard}
    ${bind}
    bindHistorySearch("measurementSearch", countRender);
    discardMeasurementHistory
  `, { document, countRender: () => rendered++ });
  const escape = () => handlers.get("keydown")({ key: "Escape", preventDefault: () => prevented++ });
  disable();
  assert.equal(field.disabled, true);
  assert.equal(sort.disabled, true);
  assert.equal(sort.value, "newest");
  escape(); // exercise the handler directly, not browser dispatch to a disabled field
  assert.equal(field.value, "Fikcyjny filtr");
  assert.equal(prevented, 0);
  assert.equal(rendered, 0);

  field.disabled = false; // simulate a new successful load
  escape();
  assert.equal(field.value, "");
  assert.equal(prevented, 1);
  assert.equal(rendered, 1);
});
