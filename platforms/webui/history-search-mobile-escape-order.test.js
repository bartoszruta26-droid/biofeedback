const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const test = require("node:test");

const app = fs.readFileSync(require.resolve("./app.js"), "utf8");
const searchStart = app.indexOf("  function bindHistorySearch(");
const searchEnd = app.indexOf('\n  bindHistorySearch("patientSearch"', searchStart);
const menuStart = app.indexOf('  document.addEventListener("keydown",');
const menuEnd = app.indexOf("\n  });", menuStart) + "\n  });".length;
assert.ok(searchStart >= 0 && searchEnd > searchStart && menuStart >= 0 && menuEnd > menuStart);

test("Escape clears the focused history search before closing pointer-open navigation", () => {
  let onFieldKey, onDocumentKey, renders = 0, menuOpen = true, focusMoves = 0;
  const field = {
    disabled: false, value: "fikcyjna fraza",
    addEventListener(type, cb) { if (type === "keydown") onFieldKey = cb; }
  };
  const context = {
    document: {
      activeElement: field, body: {},
      getElementById: id => id === "measurementSearch" ? field : null,
      addEventListener(type, cb) { assert.equal(type, "keydown"); onDocumentKey = cb; }
    },
    sidebar: { classList: {contains: key => key === "open" && menuOpen}, contains: () => false },
    compactLayout: {matches: true},
    mobileMenu: {focus: () => { focusMoves++; }},
    setMobileMenuOpen: value => { menuOpen = value; },
    render: () => { renders++; }
  };
  vm.runInNewContext(app.slice(searchStart, searchEnd) +
    '\nbindHistorySearch("measurementSearch", render);\n' + app.slice(menuStart, menuEnd), context);

  const escape = (modifiers = {}) => {
    const event = {key: "Escape", defaultPrevented: false, isComposing: false,
      preventDefault() { this.defaultPrevented = true; }, ...modifiers};
    onFieldKey(event);
    onDocumentKey(event); // same event bubbles to the menu listener
    return event.defaultPrevented;
  };

  for (const modifier of ["altKey", "ctrlKey", "metaKey", "shiftKey"]) {
    assert.equal(escape({[modifier]: true}), false, modifier + " must not cancel Escape");
    assert.equal(field.value, "fikcyjna fraza");
    assert.equal(renders, 0);
    assert.equal(menuOpen, true);
  }
  assert.equal(escape(), true);
  assert.equal(field.value, "");
  assert.equal(renders, 1);
  assert.equal(menuOpen, true);
  assert.equal(escape(), true);
  assert.equal(menuOpen, false);
  assert.equal(renders, 1);
  assert.equal(focusMoves, 0);
});
