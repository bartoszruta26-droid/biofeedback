"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(require.resolve("./app.js"), "utf8");
const first = source.indexOf('  document.addEventListener("click",');
const last = source.indexOf('  document.addEventListener("keydown",', first);
assert.ok(first >= 0 && last > first, "isolate the compact menu click listener");

for (const initialFocus of ["sidebar", "outside"]) {
  test(`cancelled outside clicks preserve an open compact menu and ${initialFocus} focus`, () => {
    const link = {}, target = {}, otherControl = {};
    let active = initialFocus === "sidebar" ? link : otherControl;
    const original = active;
    let open = true, moved = 0, click;
    const toggle = {
      contains: () => false,
      focus() { active = toggle; moved++; },
    };
    const document = {
      get activeElement() { return active; },
      addEventListener(type, listener) {
        assert.equal(type, "click");
        click = listener;
      },
    };
    vm.runInNewContext(source.slice(first, last), {
      document, mobileMenu: toggle, compactLayout: { matches: true },
      sidebar: { classList: { contains: name => name === "open" && open },
                 contains: node => node === link },
      setMobileMenuOpen(value) { open = value; },
    });

    click({ target, defaultPrevented: true });
    assert.equal(open, true);
    assert.equal(active, original);
    assert.equal(moved, 0);

    // A real dismissal must still work without moving already-visible focus.
    click({ target, defaultPrevented: false });
    assert.equal(open, false);
    assert.equal(active, initialFocus === "sidebar" ? toggle : original);
    assert.equal(moved, initialFocus === "sidebar" ? 1 : 0);
  });
}
