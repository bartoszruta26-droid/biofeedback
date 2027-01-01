"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const harness = fs.readFileSync(path.join(__dirname, "app-history.test.js"), "utf8");
const start = harness.indexOf("function element()");
const end = harness.indexOf("\nconst failure = ", start);
assert.ok(start >= 0 && end > start);
const page = vm.runInNewContext(harness.slice(start, end) + "\npage", {
  fs, path, vm, __dirname
});

for (const missing of [true, false]) {
  test("an unavailable modal explains the outcome and leaves its keyboard action reusable: " +
      (missing ? "no modal API" : "failed opening"), { timeout: 2000 }, async () => {
    let writes = 0;
    const view = page({
      getPatients: async () => ({items:[{id:"fixture",version:1,
        firstName:"Próba",lastName:"Testowa"}]}),
      updatePatient: async () => { writes++; }
    });
    await view.refreshPatients();
    const edit = view.select("patientRecords").children[0].children[1].children[0];
    const dialog = view.select("patientEditDialog");
    const usable = dialog.showModal;
    dialog.showModal = missing ? undefined : () => { throw Error("offline fixture"); };
    await edit.invoke("click");
    assert.equal(dialog.open, false);
    assert.equal(edit.getAttribute("aria-disabled"), undefined);
    assert.equal(view.select("editPatientFirstName").value, "");
    assert.match(view.text("patientMessage"),
      missing ? /Edytor kart nie jest dostępny/ : /Nie można otworzyć edytora karty/);
    assert.equal(writes, 0);

    dialog.showModal = usable;
    const retry = edit.invoke("click");
    try {
      assert.equal(dialog.open, true);
      assert.equal(edit.getAttribute("aria-disabled"), "true");
      view.select("cancelPatientEdit").invoke("click");
    } finally {
      if (dialog.open) dialog.close();
      await retry;
    }
    assert.equal(edit.getAttribute("aria-disabled"), undefined);
    assert.equal(writes, 0);
  });
}
