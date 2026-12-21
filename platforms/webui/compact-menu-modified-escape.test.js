"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(require.resolve("./app.js"), "utf8");
const first = source.indexOf('  document.addEventListener("keydown",');
const last = source.indexOf('\n\n  const authGate', first);
assert.ok(first >= 0 && last > first, "isolate the compact menu keyboard listener");

for (const modifier of ["altKey", "ctrlKey", "metaKey", "shiftKey"]) {
  test("Escape with " + modifier + " does not dismiss compact navigation", () => {
    const link = {};
    let active = link;
    let open = true, moved = 0, keydown;
    const toggle = { focus() { active = toggle; moved++; } };
    vm.runInNewContext(source.slice(first, last), {
      document: {
        get activeElement() { return active; },
        addEventListener(type, handler) {
          assert.equal(type, "keydown");
          keydown = handler;
        },
      },
      compactLayout: { matches: true },
      mobileMenu: toggle,
      sidebar: {
        classList: { contains: name => name === "open" && open },
        contains: element => element === link,
      },
      setMobileMenuOpen(value) { open = value; },
    });

    function escape(options = {}) {
      const event = {
        key: "Escape", defaultPrevented: false,
        preventDefault() { this.defaultPrevented = true; },
        ...options,
      };
      keydown(event);
      return event;
    }

    assert.equal(escape({ [modifier]: true }).defaultPrevented, false);
    assert.equal(open, true);
    assert.equal(active, link);
    assert.equal(moved, 0);

    // Check an ordinary Escape in the same fixture after the modified one.
    assert.equal(escape().defaultPrevented, true);
    assert.equal(open, false);
    assert.equal(active, toggle);
    assert.equal(moved, 1);
  });
}
