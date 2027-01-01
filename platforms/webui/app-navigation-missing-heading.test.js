"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const begin = source.indexOf('  document.getElementById("skipToPage").addEventListener(');
const end = source.indexOf("\n\n  const root = document.documentElement;", begin);
assert.ok(begin >= 0 && end > begin);

test("skip keeps the open menu and focus when the current heading is not yet available", () => {
  let focused = "skip", menuOpen = true, heading = null, click;
  const usage = [];
  const page = {
    classList: { contains: value => value === "active" },
    querySelector(selector) { assert.equal(selector, "h1"); return heading; }
  };
  const inactive = {
    classList: { contains: () => false },
    querySelector() { assert.fail("skip must not consult an inactive page heading"); }
  };
  vm.runInNewContext(source.slice(begin, end), {
    document: { getElementById(id) {
      assert.equal(id, "skipToPage");
      return { addEventListener(type, handler) {
        assert.equal(type, "click"); click = handler;
      }};
    }},
    pages: [inactive, page],
    setMobileMenuOpen(open) { menuOpen = open; usage.push("menu:" + open); }
  });

  click({ defaultPrevented: false });
  assert.equal(focused, "skip");
  assert.equal(menuOpen, true);
  assert.deepEqual(usage, []);

  heading = { focus() { focused = "current heading"; usage.push("focus"); } };
  click({ defaultPrevented: false });
  assert.equal(focused, "current heading");
  assert.equal(menuOpen, false);
  assert.deepEqual(usage, ["menu:false", "focus"]);
});
