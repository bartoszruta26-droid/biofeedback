"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");

test("widening from a shortcut without a sidebar counterpart focuses the breadcrumb", () => {
  const source = fs.readFileSync(require.resolve("./app.js"), "utf8");
  const start = source.indexOf("  const handleCompactLayoutChange =");
  const end = source.indexOf("  if (typeof compactLayout?.addEventListener", start);
  assert.ok(start >= 0 && end > start);
  const fallback = { dataset: { open: "training" } };
  const control = { dataset: { open: "measurements" } };
  const calls = [];
  let open = true;
  const document = { activeElement: fallback };
  const context = {
    document, compactLayout: { matches: false }, mobileMenu: {},
    sidebar: { classList: { contains: key => key === "open" && open } },
    setMobileMenuOpen: value => { open = value; },
    quickModules: { contains: node => node === fallback || node === control },
    navItems: [{ dataset: { page: "measurements" }, focus: () => calls.push("sidebar") }],
    breadcrumb: { focus: () => calls.push("breadcrumb") }
  };
  const resize = vm.runInNewContext(source.slice(start, end) + "\nhandleCompactLayoutChange", context);
  resize();
  assert.equal(open, false);
  assert.deepEqual(calls, ["breadcrumb"]);
  document.activeElement = control;
  resize();
  assert.deepEqual(calls, ["breadcrumb", "sidebar"]);
});
