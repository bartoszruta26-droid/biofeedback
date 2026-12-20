const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const app = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const start = app.indexOf('  document.getElementById("skipToPage").addEventListener("click"');
const end = app.indexOf("\n  });", start);
assert.ok(start >= 0 && end > start);
const binding = app.slice(start, end + "\n  });".length);

test("the skip button leaves navigation open when the active heading is unavailable", () => {
  let click, focus = "skip", open = true;
  const calls = [];
  const hiddenHeading = { focus() { assert.fail("must not focus the inactive panel"); } };
  const heading = { focus() { calls.push("focus"); focus = "visible-heading"; } };
  let visibleHeading = null;
  const page = (active, find) => ({
    classList: { contains(name) { assert.equal(name, "active"); return active; } },
    querySelector(name) { assert.equal(name, "h1"); return find(); }
  });
  vm.runInNewContext(binding, {
    document: { getElementById(id) {
      assert.equal(id, "skipToPage");
      return { addEventListener(name, fn) { assert.equal(name, "click"); click = fn; } };
    } },
    pages: [page(false, () => hiddenHeading), page(true, () => visibleHeading)],
    setMobileMenuOpen(next) { calls.push("menu"); open = next; }
  });
  click({ defaultPrevented: false });
  assert.deepEqual(calls, []);
  assert.equal(open, true);
  assert.equal(focus, "skip");

  visibleHeading = heading;
  click({ defaultPrevented: false });
  assert.deepEqual(calls, ["menu", "focus"]);
  assert.equal(open, false);
  assert.equal(focus, "visible-heading");
});

test("a canceled skip activation leaves the current focus and mobile navigation unchanged", () => {
  let click;
  vm.runInNewContext(binding, {
    document: { getElementById() {
      return { addEventListener(_name, fn) { click = fn; } };
    } },
    pages: [{
      classList: { contains() { return true; } },
      querySelector() { return { focus() { assert.fail("canceled activation moved focus"); } }; }
    }],
    setMobileMenuOpen() { assert.fail("canceled activation closed the menu"); }
  });
  const activation = new Event("click", { cancelable: true });
  activation.preventDefault();
  assert.equal(activation.defaultPrevented, true);
  click(activation);
});
