"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const end = source.indexOf('  const authGate = document.getElementById("authGate");');
assert.ok(end > 0, "isolate navigation before any service setup");

function compactNavigation() {
  const byId = new Map();
  let active, documentClick;
  function node(id, parent = null) {
    const attributes = new Map(), classes = new Set(), events = new Map();
    const element = {
      id, parent, dataset: {},
      classList: {
        contains: key => classes.has(key),
        toggle(key, force) { if (force) classes.add(key); else classes.delete(key); },
      },
      setAttribute: (key, value) => attributes.set(key, value),
      getAttribute: key => attributes.get(key),
      removeAttribute: key => attributes.delete(key),
      addEventListener: (kind, fn) => events.set(kind, fn),
      click: () => events.get("click")?.({button: 0}),
      focus() { active = element; },
      contains(child) {
        for (let current = child; current; current = current.parent) {
          if (current === element) return true;
        }
        return false;
      },
    };
    byId.set(id, element);
    return element;
  }

  const sidebar = node("sidebar"), toggle = node("mobileMenu"), breadcrumb = node("breadcrumb");
  const dashboard = node("page-dashboard"), link = node("nav-dashboard", sidebar);
  link.dataset.page = "dashboard";
  const linkGlyph = node("linkGlyph", link), toggleGlyph = node("toggleGlyph", toggle);
  const outsideGlyph = node("outsideGlyph", breadcrumb);
  const document = {
    get activeElement() { return active; },
    documentElement: node("root"),
    getElementById: id => byId.get(id) || node(id),
    querySelectorAll: selector => selector === "[data-page]" ? [link] : selector === ".page" ? [dashboard] : [],
    addEventListener(kind, fn) { if (kind === "click") documentClick = fn; },
  };
  const layout = {matches: true, addEventListener() {}};
  const window = {
    location: {hash: ""},
    localStorage: {getItem: () => null},
    addEventListener() {},
    matchMedia: () => layout,
  };
  vm.runInNewContext(source.slice(0, end) + "\n})();", {document, window});
  assert.equal(typeof documentClick, "function");
  return {toggle, link, breadcrumb, widenWithoutNotification() { layout.matches = false; }, linkGlyph, toggleGlyph, outsideGlyph, sidebar, active: () => active,
    bubbleClick: target => documentClick({target, defaultPrevented: false})};
}

for (const target of ["linkGlyph", "toggleGlyph"]) {
  test(`a click bubbling from a ${target} is inside compact navigation`, () => {
    const view = compactNavigation();
    view.toggle.focus();
    view.toggle.click();
    assert.equal(view.active(), view.link);

    // Test the document listener independently of the button or link action.
    view.bubbleClick(view[target]);
    assert.equal(view.toggle.getAttribute("aria-expanded"), "true");
    assert.equal(view.sidebar.classList.contains("open"), true);
    assert.equal(view.active(), view.link);

    view.bubbleClick(view.outsideGlyph);
    assert.equal(view.toggle.getAttribute("aria-expanded"), "false");
    assert.equal(view.sidebar.classList.contains("open"), false);
    assert.equal(view.active(), view.toggle);
  });
}

for (const focused of ["toggle", "link"]) {
  test(`a queued compact toggle click after widening retains visible ${focused} focus`, () => {
    const view = compactNavigation();
    view.toggle.focus();
    view.toggle.click();
    assert.equal(view.active(), view.link);
    assert.equal(view.sidebar.classList.contains("open"), true);
    view[focused].focus();
    view.widenWithoutNotification();

    view.toggle.click();
    assert.equal(view.toggle.getAttribute("aria-expanded"), "false");
    assert.equal(view.sidebar.classList.contains("open"), false);
    assert.equal(view.active(), focused === "toggle" ? view.breadcrumb : view.link);

    view.toggle.click();
    assert.equal(view.sidebar.classList.contains("open"), false);
    assert.equal(view.active(), focused === "toggle" ? view.breadcrumb : view.link);
  });
}
