"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

function loadSnapshot() {
  const calls = [];
  class CountingWeakMap extends WeakMap {
    has(key) { calls.push("has"); return super.has(key); }
    get(key) { calls.push("get"); return super.get(key); }
    set(key, value) { calls.push("set"); return super.set(key, value); }
  }
  const src = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
  const start = src.indexOf("  const trainingTitleCollator");
  const end = src.indexOf("  function renderTrainingHistory(", start);
  assert.ok(start >= 0 && end > start);
  const order = vm.runInNewContext(src.slice(start, end) + "\norderTrainingSnapshot;", {WeakMap: CountingWeakMap});
  return {order,calls};
}

test("a cached history order needs one lookup, including after a snapshot replacement", () => {
  const {order,calls} = loadSnapshot();
  const first = Object.freeze([{title:"Próba 12",result:10}, {title:"Próba 2",result:null}]);
  const second = Object.freeze([...first]);
  const titled = order("trainingResults", first, "title-asc", true);
  assert.deepEqual(Array.from(titled, x => x.title), ["Próba 2", "Próba 12"]);
  assert.deepEqual(calls.splice(0), ["get","set"]);
  assert.strictEqual(order("trainingResults", first, "title-asc", true), titled);
  assert.deepEqual(calls.splice(0), ["get"]);
  const ranked = order("trainingResults", first, "result-desc", true);
  assert.deepEqual(Array.from(ranked, x => x.result), [10,null]);
  assert.deepEqual(calls.splice(0), ["get","set"]);
  assert.notStrictEqual(order("trainingResults", second, "title-asc", true), titled);
  assert.deepEqual(calls.splice(0), ["get","set"]);
  assert.strictEqual(order("trainingResults", first, "result-desc", true), ranked);
  assert.deepEqual(calls.splice(0), ["get"]);
});

test("filtered results and inapplicable rank order do not write to the snapshot cache", () => {
  const {order,calls} = loadSnapshot();
  const rows = Object.freeze([{title:"Nisko",result:0}, {title:"Wysoko",result:5}]);
  assert.deepEqual(Array.from(order("trainingResults", rows, "result-desc", false), x => x.result), [5,0]);
  assert.strictEqual(order("trainingSessions", rows, "result-desc", true), rows);
  assert.strictEqual(order("trainingResults", rows, "server", true), rows);
  assert.deepEqual(calls, []);
});
