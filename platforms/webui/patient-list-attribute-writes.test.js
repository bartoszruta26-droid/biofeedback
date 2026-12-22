"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

function fixture(appFile = "app.js") {
  const app = fs.readFileSync(path.join(__dirname, appFile), "utf8");
  function section(startText, endText) {
    const start = app.indexOf(startText), end = app.indexOf(endText, start);
    assert.ok(start >= 0 && end > start);
    return app.slice(start, end);
  }
  const attributes = new Map(), search = {value: ""};
  let writes = 0, message = "";
  const records = {
    children: [],
    getAttribute(name) { return attributes.get(name) ?? null; },
    setAttribute(name, value) { writes++; attributes.set(name, value); },
    removeAttribute(name) { writes++; attributes.delete(name); },
    replaceChildren(...children) { this.children = children; },
    append(...children) { this.children.push(...children); },
  };
  const doc = {
    getElementById(id) { return id === "patientRecords" ? records : id === "patientSearch" ? search : null; },
    createElement() { return {}; },
  };
  const render = vm.runInNewContext(
    section("  function resourceSearchKey(", "  function historyStatus(") +
    section("  function renderPatientSearch(", "  async function refreshPatients(") +
    section("  function setCollectionStatus(", "  let trainingRefreshId") +
    "renderPatientSearch", {
      document: doc,
      patientSearchQueryRendered: null,
      patientSearchRows: [
        { searchText: "alfa fikcja", card: {textContent: "Alfa"} },
        { searchText: "beta fikcja", card: {textContent: "Beta"} },
      ],
      setMessage(id, text) { message = text; },
    });
  return { searchFor(query) {
    search.value = query;
    render();
    return { writes, view: [records.getAttribute("role"), records.getAttribute("aria-labelledby"),
      records.children.map(card => card.textContent), message] };
  }};
}

test("a change from one nonempty result to another does not rewrite the list metadata", () => {
  const UI = fixture();
  for (const [query, expected] of [["alfa", "Alfa"], ["beta", "Beta"]]) {
    assert.deepEqual(UI.searchFor(query), {
      writes: 2,
      view: ["list", "patientRecordsTitle", [expected], "Widoczne: 1/2 pobranych kart."],
    });
  }
});
test("an empty result clears both attributes, then a later match restores both", () => {
  const UI = fixture();
  UI.searchFor("alfa");
  assert.deepEqual(UI.searchFor("nieznane"), {
    writes: 4,
    view: [null, null, ["Nie znaleziono pasujących kart pacjentów."], "Widoczne: 0/2 pobranych kart."],
  });
  assert.deepEqual(UI.searchFor("beta"), {
    writes: 6,
    view: ["list", "patientRecordsTitle", ["Beta"], "Widoczne: 1/2 pobranych kart."],
  });
});
