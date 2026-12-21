"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const start = source.indexOf("  function setApiDiagnosticDetail(");
const end = source.indexOf("  retryApiStatus?.addEventListener", start);
assert.ok(start >= 0 && end > start);

for (const outcome of ["ready", "failure"]) {
  test("diagnostics completion does not pull focus back after the user moves away: " + outcome, async () => {
    const classes = new Set(), attrs = new Map(), nodes = new Map();
    const document = {activeElement: null, getElementById(id) {
      if (!nodes.has(id)) nodes.set(id, {focus() {document.activeElement = this;}});
      return nodes.get(id);
    }};
    const retry = document.getElementById("retryApiStatus");
    retry.setAttribute = (name, value) => attrs.set(name, value);
    document.getElementById("apiLastCheckTime").setAttribute = () => {};
    const apiStatus = {classList: {
      add: value => classes.add(value),
      remove: value => classes.delete(value),
      toggle: (value, enabled) => enabled ? classes.add(value) : classes.delete(value),
    }};
    let complete, fail, calls = 0;
    const pending = new Promise((ok, no) => { complete = ok; fail = no; });
    const check = vm.runInNewContext(source.slice(start, end) + "\ncheckApi;", {
      document, apiStatus, loginMessageFromStartupCheck: false, api: {getStatus() {
        calls++;
        return pending;
      }},
    });

    retry.focus();
    const running = check();
    assert.equal(attrs.get("aria-disabled"), "true");
    assert.equal(document.activeElement, retry);
    const destination = document.getElementById("themeToggle");
    destination.focus();
    if (outcome === "ready") complete({status: "ready"});
    else fail(new Error("Fikcyjna awaria"));
    await running;

    assert.equal(calls, 1);
    assert.equal(document.activeElement, destination);
    assert.equal(attrs.get("aria-disabled"), "false");
    assert.equal(classes.has("status-pending"), false);
    assert.equal(apiStatus.textContent, outcome === "ready" ? "Gotowe" : "API nieosiągalne");
  });
}
