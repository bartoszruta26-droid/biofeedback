"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const start = source.indexOf("  function renderSimpleCollection(");
const end = source.indexOf("\n  }", start);
assert.ok(start >= 0 && end > start);

function node(tag) {
  const attrs = new Map();
  return {
    tag, attrs, children: [],
    setAttribute(key, value) { attrs.set(key, value); },
    removeAttribute(key) { attrs.delete(key); },
    replaceChildren(...items) { this.children = items; },
    append(...items) { this.children.push(...items); },
  };
}
test("an empty history is not announced as a named list; restored records are list items", () => {
  const container = node("div");
  const heading = node("h2");
  heading.textContent = "Historia fikcyjna";
  const dom = { fixture: container, fixtureTitle: heading };
  const render = vm.runInNewContext(source.slice(start, end + 4) + "\nrenderSimpleCollection;", {
    document: { getElementById: key => dom[key], createElement: node },
  });
  const title = row => row.title;
  const detail = row => row.detail;

  render("fixture", [{title: "Pierwszy", detail: "Test"}], title, detail);
  assert.equal(container.attrs.get("role"), "list");
  assert.equal(container.attrs.get("aria-labelledby"), "fixtureTitle");
  assert.equal(container.children[0].attrs.get("role"), "listitem");

  render("fixture", [], title, detail, "Brak pasujących wpisów.");
  assert.equal(container.attrs.has("role"), false);
  assert.equal(container.attrs.has("aria-labelledby"), false);
  assert.equal(container.children.length, 1);
  assert.equal(container.children[0].tag, "p");
  assert.equal(container.children[0].textContent, "Brak pasujących wpisów.");

  render("fixture", [{title: "Drugi"}, {title: "Trzeci"}], title, detail);
  assert.equal(container.attrs.get("role"), "list");
  assert.equal(container.attrs.get("aria-labelledby"), "fixtureTitle");
  assert.deepEqual(container.children.map(x => x.attrs.get("role")), ["listitem", "listitem"]);
  assert.deepEqual(container.children.map(x => x.children[0].children[0].textContent), ["Drugi", "Trzeci"]);
});
