"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

function loadMenu() {
  const elements = new Map(), keys = {};
  let focus = null;
  function element(id) {
    if (elements.has(id)) return elements.get(id);
    const listeners = {}, classes = new Set(), attrs = new Map();
    const node = {
      id, dataset: {}, textContent: "",
      classList: {
        add: value => classes.add(value),
        remove: value => classes.delete(value),
        contains: value => classes.has(value),
        toggle(value, force = !classes.has(value)) {
          if (force) classes.add(value);
          else classes.delete(value);
          return force;
        }
      },
      setAttribute: (name, value) => attrs.set(name, value),
      getAttribute: name => attrs.get(name),
      removeAttribute: name => attrs.delete(name),
      addEventListener: (name, fn) => { listeners[name] = fn; },
      click: () => listeners.click(),
      focus: () => { focus = id; }
    };
    elements.set(id, node);
    return node;
  }
  const nav = element("nav-measurements");
  nav.dataset.page = "measurements";
  const document = {
    documentElement: element("document"),
    querySelectorAll: selector => selector === "[data-page]" ? [nav] : [],
    getElementById: element,
    addEventListener: (name, fn) => { keys[name] = fn; }
  };
  const window = { location: { hash: "" }, addEventListener() {} };
  vm.runInNewContext(fs.readFileSync(path.join(__dirname, "app.js"), "utf8"), { document, window });
  return { nav, menu: element("mobileMenu"), sidebar: element("sidebar"),
    key: key => keys.keydown({ key }), active: () => focus, window };
}

test("menu button exposes state while opening and closing", () => {
  const view = loadMenu();
  view.menu.click();
  assert.equal(view.sidebar.classList.contains("open"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  view.menu.click();
  assert.equal(view.sidebar.classList.contains("open"), false);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});

test("Escape returns focus only when the mobile menu was open", () => {
  const view = loadMenu();
  view.key("Escape");
  assert.equal(view.active(), null);
  view.menu.click();
  view.key("Escape");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "mobileMenu");
});

test("navigation closes mobile menu and moves focus to the new breadcrumb", () => {
  const view = loadMenu();
  view.menu.click();
  view.nav.click();
  assert.equal(view.window.location.hash, "measurements");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
});

test("collapsed navigation identifies the controlled sidebar", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const button = html.match(/<button[^>]*id="mobileMenu"[^>]*>/)?.[0];
  assert.match(button, /aria-controls="sidebar"/);
  assert.match(button, /aria-expanded="false"/);
  assert.match(html, /id="breadcrumb"[^>]*tabindex="-1"/);
});
