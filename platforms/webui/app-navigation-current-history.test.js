"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");

function fixture(hash) {
  const source = fs.readFileSync(require.resolve("./app.js"), "utf8");
  function slice(from, to) {
    const start = source.indexOf(from);
    const end = source.indexOf(to, start + from.length);
    assert.ok(start >= 0 && end > start);
    return source.slice(start, end);
  }
  let focused = null, calls = 0;
  function node(id) {
    const classes = new Set(), attrs = new Map();
    return {
      id, classList: {
        toggle(name, on) { if (on) classes.add(name); else classes.delete(name); },
        contains(name) { return classes.has(name); },
      },
      setAttribute: (key, value) => attrs.set(key, value),
      removeAttribute: key => attrs.delete(key),
      getAttribute: key => attrs.get(key),
      contains: element => element === focused && focused?.owner === id,
      focus() { focused = this; calls++; },
    };
  }
  const names = ["dashboard", "measurements", "settings"];
  const pages = names.map(name => node("page-" + name));
  const links = names.map(name => Object.assign(node("nav-" + name), {dataset:{page:name},owner:"sidebar"}));
  const sidebar = node("sidebar"), mobileMenu = node("mobileMenu"), breadcrumb = node("breadcrumb");
  const document = { get activeElement() { return focused; } };
  const window = { location: { hash } };
  const api = vm.runInNewContext([
    slice("  const pageNames =", "  function shouldHandleRouteClick"),
    slice("  function requestedPageName()", "  window.addEventListener(\"hashchange\""),
    "restorePage(); ({ openPage, reconcileHistoryPage })",
  ].join("\n"), {
    pages, navItems: links, sidebar, mobileMenu, breadcrumb, window, document,
    compactLayout: {matches:true},
    setMobileMenuOpen: open => { sidebar.classList.toggle("open", open); mobileMenu.setAttribute("aria-expanded", String(open)); },
    finishPatientEditor() {},
  });
  return {pages, links, sidebar, mobileMenu, breadcrumb, document, window, api, calls:()=>calls};
}

function assertCurrent(f, expected) {
  assert.deepEqual(f.links.filter(node => node.getAttribute("aria-current") !== undefined)
    .map(node => [node.dataset.page, node.getAttribute("aria-current")]), [[expected,"page"]]);
  assert.deepEqual(f.links.filter(node => node.classList.contains("active"))
    .map(node => node.dataset.page), [expected]);
  assert.deepEqual(f.pages.filter(node => node.classList.contains("active"))
    .map(node => node.id), ["page-" + expected]);
}

test("unrelated queued history cannot leave two links announcing the current page", () => {
  const f = fixture("#measurements");
  assertCurrent(f,"measurements");

  f.api.openPage("settings");
  assertCurrent(f,"settings");
  f.sidebar.classList.toggle("open", true);
  f.mobileMenu.setAttribute("aria-expanded","true");
  f.links[2].focus();
  const prior = f.calls();
  f.api.reconcileHistoryPage(); // notification for the already visible destination
  assertCurrent(f,"settings");
  assert.equal(f.sidebar.classList.contains("open"),true);
  assert.equal(f.calls(),prior);

  f.window.location.hash = "#measurements";
  f.api.reconcileHistoryPage(); // actual Back navigation
  assertCurrent(f,"measurements");
  assert.equal(f.mobileMenu.getAttribute("aria-expanded"),"false");
  assert.equal(f.document.activeElement,f.breadcrumb);
});
