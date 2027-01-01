const assert = require("node:assert/strict");
const fs = require("node:fs");
const make = source => {
  const start = source.indexOf("  function renderSimpleCollection(");
  const end = source.indexOf("\n  }", start);
  assert.ok(start >= 0 && end > start);
  return new Function("document", source.slice(start, end + 4) + "\nreturn renderSimpleCollection;");
};
function probe(build) {
  let writes = 0;
  const makeNode = tag => ({
    tag, children: [], attributes: {}, textContent: "",
    replaceChildren() { this.children = []; },
    append(...nodes) { this.children.push(...nodes); },
    getAttribute(key) { return this.attributes[key] ?? null; },
    setAttribute(key, value) { this.attributes[key] = value; if (this === list) writes++; },
    removeAttribute(key) { delete this.attributes[key]; if (this === list) writes++; },
  });
  const list = makeNode("root"), heading = makeNode("h2");
  const document = {
    getElementById(id) { return id === "measure" ? list : id === "measureTitle" ? heading : null; },
    createElement: makeNode,
    createDocumentFragment() { return makeNode("fragment"); },
  };
  const render = build(document);
  return { list, writes: () => writes, show: items => render("measure", items, row=>row.title, row=>row.detail) };
}
const test = require("node:test");
test("history lists skip an identical role but restore both after an empty result", () => {
  const h = probe(make(fs.readFileSync(require.resolve("./app.js"), "utf8")));
  const fixture = title => [{title, detail: "Fikcyjny opis"}];
  h.show(fixture("Pierwsza próba"));
  assert.equal(h.writes(), 2);
  h.show(fixture("Następna próba"));
  assert.equal(h.writes(), 3);
  const rows = h.list.children.flatMap(n => n.tag === "fragment" ? n.children : [n]);
  assert.equal(rows[0].children[0].children[0].textContent, "Następna próba");
  h.show([]);
  assert.equal(h.list.getAttribute("role"), null);
  assert.equal(h.list.getAttribute("aria-labelledby"), null);
  h.show(fixture("Po wyczyszczeniu"));
  assert.equal(h.writes(), 7);
  assert.equal(h.list.getAttribute("role"), "list");
  assert.equal(h.list.getAttribute("aria-labelledby"), "measureTitle");
});
