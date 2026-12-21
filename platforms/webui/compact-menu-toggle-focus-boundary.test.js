"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const first = source.indexOf('  document.addEventListener("focusin",');
const last = source.indexOf('\n  document.addEventListener("click",', first);
assert.ok(first >= 0 && last > first, "Find the production focus listener");

for (const direction of ["Tab", "Shift+Tab"]) {
  test(direction + " through the toggle keeps the compact menu until focus exits", () => {
    const link = {id: "sidebar-link"}, toggle = {id: "menu-toggle"};
    const outside = {id: "visible-toolbar-action"};
    const document = {activeElement: direction === "Tab" ? link : outside};
    const changes = [];
    let open = true;
    let onFocus;
    document.addEventListener = (name, handler) => {
      assert.equal(name, "focusin");
      onFocus = handler;
    };
    vm.runInNewContext(source.slice(first, last), {
      document,
      sidebar: {
        classList: {contains(value) { return value === "open" && open; }},
        contains: item => item === link,
      },
      mobileMenu: {contains: item => item === toggle},
      setMobileMenuOpen(next) { changes.push(next); open = next; },
    });
    function arrival(target) {
      document.activeElement = target;
      onFocus({target});
      assert.equal(document.activeElement, target);
    }
    arrival(toggle);
    assert.equal(open, true, "toggle is part of the navigation boundary");
    if (direction === "Shift+Tab") {
      arrival(link);
      assert.equal(open, true, "moving back to a visible sidebar link keeps it open");
    }
    arrival(outside);
    assert.equal(open, false, "crossing the boundary closes the overlay");
    arrival(toggle);
    assert.equal(open, false, "focus alone must not reopen an already closed overlay");
    assert.deepEqual(changes, [false]);
  });
}
