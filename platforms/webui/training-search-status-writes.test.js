"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

function loadRender(source, withStatus = true) {
  function extract(start, end) {
    const from = source.indexOf("  function " + start + "(");
    const to = source.indexOf(end, from);
    assert.ok(from >= 0 && to > from);
    return source.slice(from, to);
  }
  const state = { query: "", order: "server" };
  const writes = [], lists = new Map(), rows = new Map();
  let statusText = "";
  const status = {
    get textContent() { return statusText; },
    set textContent(value) { statusText = value; writes.push(value); }
  };
  const document = { getElementById(id) {
    if (id === "trainingHistorySearch") return { value: state.query };
    if (id === "trainingHistoryOrder") return { value: state.order };
    if (id === "trainingSearchMessage") return withStatus ? status : null;
    return null;
  } };
  const render = vm.runInNewContext([
    extract("resourceSearchKey", "  function historyStatus"),
    extract("setMessage", "  function setRefreshPending"),
    extract("renderTrainingHistory", "  async function refreshTraining"),
    "renderTrainingHistory"
  ].join("\n"), {
    document, trainingHistoryRows: rows,
    orderTrainingSnapshot(_id, visible, order) {
      return order === "title-asc"
        ? [...visible].sort((a, b) => a.title.localeCompare(b.title))
        : visible;
    },
    renderSimpleCollection(id, records, titleFor, detailFor, emptyText) {
      lists.set(id, [Array.from(records, record => [titleFor(record), detailFor(record)]), emptyText]);
    }
  });
  const put = (id, entries) => rows.set(id, {
    emptyText: "Brak prób.",
    rows: entries.map(([title, detail, searchText]) => ({ title, detail, searchText }))
  });
  return { state, render, put, writes, lists, get status() { return statusText; } };
}

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");

test("training search writes only changed live text while order and panel content still update", () => {
  const view = loadRender(source);
  view.put("gameResults", [["Zebra", "3", "proba"], ["Alfa", "2", "proba"], ["Inny", "1", "inny"]]);
  view.state.query = "Próba";
  view.render();
  assert.equal(view.status, "Widoczne: 2/3 pobranych rekordów.");
  assert.deepEqual(view.lists.get("gameResults")[0], [["Zebra", "3"], ["Alfa", "2"]]);
  view.state.order = "title-asc";
  view.render();
  assert.deepEqual(view.lists.get("gameResults")[0], [["Alfa", "2"], ["Zebra", "3"]]);
  view.state.query = "  PROBA ";
  view.render();
  view.put("trainingResults", []);
  view.render("trainingResults");
  assert.deepEqual(view.lists.get("trainingResults")[0], []);
  assert.equal(view.writes.length, 1);

  view.put("trainingResults", [["Nowy", "5", "proba"]]);
  view.render("trainingResults");
  view.state.query = "brak";
  view.render();
  view.state.query = "";
  view.render();
  view.render();
  assert.deepEqual(view.writes, [
    "Widoczne: 2/3 pobranych rekordów.",
    "Widoczne: 3/4 pobranych rekordów.",
    "Widoczne: 0/4 pobranych rekordów.",
    ""
  ]);
  assert.equal(view.lists.get("gameResults")[0].length, 3);
});

test("training lists still render when the optional status element is absent", () => {
  const view = loadRender(source, false);
  view.put("gameResults", [["Alfa", "2", "proba"]]);
  view.state.query = "Próba";
  view.render();
  assert.deepEqual(view.lists.get("gameResults")[0], [["Alfa", "2"]]);
  assert.deepEqual(view.writes, []);
});

module.exports = loadRender;
