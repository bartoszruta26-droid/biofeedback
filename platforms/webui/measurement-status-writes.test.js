"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

function measurementList() {
  const app = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
  const start = app.indexOf("  function renderMeasurementHistory()");
  const end = app.indexOf("  async function refreshMeasurements()", start);
  assert.ok(start >= 0 && end > start);

  const search = { value: "" }, order = { value: "server" }, records = {};
  const elements = new Map([
    ["measurementSearch", search], ["measurementSort", order], ["measurementRecords", records],
  ]);
  let text = "", writes = 0, visible = [];
  const status = {
    get textContent() { return text; },
    set textContent(value) { writes++; text = value; },
  };
  elements.set("measurementMessage", status);
  const scope = {
    document: { getElementById: id => elements.get(id) },
    resourceSearchKey: value => value.toLowerCase().trim(),
    measurementOrderCache: new Map(),
    measurementHistoryRows: [
      { title: "Alfa", detail: "", startTime: 1, searchText: "alfa" },
      { title: "Beta", detail: "", startTime: 2, searchText: "beta" },
    ],
    lastMeasurementRender: null,
    renderSimpleCollection(id, rows, titleFor, detailFor, emptyText) {
      visible = rows.length ? Array.from(rows, titleFor) : [emptyText];
    },
    setMessage(id, message) {
      const element = elements.get(id);
      if (element) element.textContent = message || "";
    },
  };
  const render = vm.runInNewContext(app.slice(start, end) + "\nrenderMeasurementHistory", scope);
  return {
    select(query, sort) {
      search.value = query;
      order.value = sort;
      render();
      return { text, visible, writes };
    },
  };
}

test("measurement history changes order or visible rows without rewriting equal status text", () => {
  const view = measurementList();
  assert.deepEqual(view.select("", "server"), {
    text: "Pobrano sesji: 2", visible: ["Alfa", "Beta"], writes: 1,
  });
  assert.deepEqual(view.select("", "newest"), {
    text: "Pobrano sesji: 2", visible: ["Beta", "Alfa"], writes: 1,
  });
  assert.deepEqual(view.select("alfa", "newest"), {
    text: "Pobrano sesji: 2. Widoczne: 1/2.", visible: ["Alfa"], writes: 2,
  });
  assert.deepEqual(view.select("beta", "oldest"), {
    text: "Pobrano sesji: 2. Widoczne: 1/2.", visible: ["Beta"], writes: 2,
  });
  assert.deepEqual(view.select("brak", "oldest"), {
    text: "Pobrano sesji: 2. Widoczne: 0/2.",
    visible: ["Nie znaleziono pasujących sesji pomiarowych."], writes: 3,
  });
});
