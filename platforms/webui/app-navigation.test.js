"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

test("form controls use a system focus color when colors are forced", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /@media\s*\(forced-colors:\s*active\)\s*\{\s*button:focus-visible,\s*input:focus-visible,\s*select:focus-visible,\s*textarea:focus-visible\s*\{\s*outline-color:\s*Highlight;/);
});

function loadMenu(savedTheme, initialHash = "", getStatus, bridge, legacyMediaQuery = false, withMatchMedia = true, withSettings = false) {
  const elements = new Map(), keys = {};
  let focus = null, themeWrites = 0, created = 0;
  const focusCalls = [];
  function element(id) {
    if (elements.has(id)) return elements.get(id);
    const listeners = {}, classes = new Set(), attrs = new Map();
    const node = {
      id, dataset: {}, textContent: "",
      replaceChildren() {}, append() {}, add() {},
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
      async activate() { return listeners.click?.({ button: 0 }); },
      submit: () => listeners.submit?.({ preventDefault() {} }),
      click: (overrides = {}) => {
        const event = { button: 0, defaultPrevented: false,
          preventDefault() { this.defaultPrevented = true; }, ...overrides };
        listeners.click(event);
        return event;
      },
      focus: () => { focus = id; focusCalls.push(id); },
      querySelector: selector => selector === "h1" ? element(id + "-title") : null,
      contains: other => other === node || (id.startsWith("page-") && other?.id === id + "-title") || (id === "sidebar" && (other?.id === "nav-measurements" || (withSettings && other?.id === "nav-settings"))) ||
        ((id === "page-dashboard" || id === "quickModules") && other?.id === "module"),
    };
    elements.set(id, node);
    return node;
  }
  element("breadcrumb").textContent = "Pulpit";
  element("apiStatus").classList.add("status-pending");
  element("mobileMenu").setAttribute("aria-expanded", "false");
  const dashboard = element("page-dashboard"), measurements = element("page-measurements");
  dashboard.classList.add("active");
  const nav = element("nav-measurements");
  nav.dataset.page = "measurements";
  nav.tagName = "A";
  const navigation = [nav], pages = [dashboard, measurements];
  if (withSettings) {
    const settings = element("nav-settings");
    settings.dataset.page = "settings";
    settings.tagName = "A";
    navigation.push(settings);
    pages.push(element("page-settings"));
  }
  const brand = element("brand"), module = element("module");
  brand.tagName = "A";
  brand.dataset.open = "dashboard";
  module.tagName = "A";
  module.dataset.open = "measurements";
  const document = {
    get activeElement() { return focus === null ? null : element(focus); },
    documentElement: element("document"),
    querySelectorAll: selector => selector === "[data-page]" ? navigation : selector === ".page" ? pages : selector === "[data-open]" ? [brand, module] : [],
    getElementById: element,
    createElement: () => element("created-" + (++created)),
    addEventListener: (name, fn) => { keys[name] = fn; }
  };
  const events = {}, queries = {}, mediaLists = {};
  const viewportSubscriptions = { modern: 0, legacy: 0 };
  const window = {
    location: { hash: initialHash },
    ...(bridge ? { BiofeedbackApi: bridge } : getStatus
      ? { BiofeedbackApi: { createApiClient: () => ({ getStatus }) } } : {}),
    localStorage: {
      getItem() { return savedTheme; },
      setItem(key, value) { themeWrites++; savedTheme = value; },
    },
    addEventListener(name, fn) { events[name] = fn; },
    matchMedia(query) {
      const list = { matches: true, addListener(fn) {
        viewportSubscriptions.legacy++;
        queries[query] = fn;
      } };
      if (!legacyMediaQuery) list.addEventListener = (name, fn) => {
        if (name !== "change") return;
        viewportSubscriptions.modern++;
        queries[query] = fn;
      };
      mediaLists[query] = list;
      return list;
    },
  };
  if (!withMatchMedia) delete window.matchMedia;
  vm.runInNewContext(fs.readFileSync(path.join(__dirname, "app.js"), "utf8"), { document, window, Option: function(text, value) { this.text = text; this.value = value; } });
  return { focusCalls, viewportSubscriptions, theme: element('themeToggle'), themeStatus: element('themeStatus'),
    apiLastCheckTime: element("apiLastCheckTime"),
    loginMessage: element("loginMessage"), loginForm: element("loginForm"), loginButton: element("loginButton"),
    authGate: element("authGate"), appShell: element("appShell"), logout: element("logoutButton"),
    apiDiagnosticDetail: element("apiDiagnosticDetail"),
    reopenApi: element("retryApiStatus"), apiStatus: element("apiStatus"), apiSummary: element("apiSummary"), apiSummaryDetail: element("apiSummaryDetail"),
    title: () => document.title, themeState: () => document.documentElement.dataset.theme, savedTheme: () => savedTheme,
    skip: element('skipToPage'), nav, brand, module, dashboard, measurements, menu: element("mobileMenu"), sidebar: element("sidebar"),
    key: (key, defaultPrevented = false, isComposing = false) => {
      const event = { key, defaultPrevented, isComposing, preventDefault() { this.defaultPrevented = true; } };
      keys.keydown(event);
      return event;
    },
    clickOutside: (node, defaultPrevented = false) => keys.click?.({ target: node, defaultPrevented }),
    focusIn: node => { node.focus(); keys.focusin?.({ target: node }); }, active: () => focus, breadcrumb: element("breadcrumb"), window,
    receivePreference: (key, newValue, storageArea = window.localStorage) => {
      if ((key === "biofeedback-theme" || key === null) && storageArea === window.localStorage) {
        savedTheme = newValue;
      }
      events.storage?.({ key, newValue, storageArea });
    },
    deliverQueuedPreference: (key, newValue) =>
      events.storage?.({ key, newValue, storageArea: window.localStorage }),
    themeWrites: () => themeWrites,
    changeStoredTheme: value => { savedTheme = value; },
    useUnavailableStorage: () => { window.localStorage.getItem = () => { throw Error('unavailable'); }; },
    showPage: persisted => events.pageshow?.({ persisted }),
    viewport: (matches, notify = true) => {
      const key = "(max-width: 700px)";
      mediaLists[key].matches = matches;
      if (notify) queries[key]?.({ matches });
    },
    deliverQueuedViewport: matches => queries["(max-width: 700px)"]?.({ matches }),
    restore: hash => { window.location.hash = hash; events.hashchange(); } };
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

test("keyboard-style activation reaches the module from both navigation surfaces", () => {
  for (const key of ["nav", "module"]) {
    const view = loadMenu(null, "#dashboard");
    if (key === "nav") view.menu.click();
    view[key].focus();
    const event = view[key].click({ button: 0, detail: 0 });
    assert.equal(event.defaultPrevented, true, key);
    assert.equal(view.measurements.classList.contains("active"), true, key);
    assert.equal(view.nav.getAttribute("aria-current"), "page", key);
    assert.equal(view.menu.getAttribute("aria-expanded"), "false", key);
    assert.equal(view.active(), "breadcrumb", key);
  }
});

test("sidebar destinations expose genuine permalinks", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const sidebar = html.match(/<nav\b[^>]*id="sidebar"[^>]*>[\s\S]*?<\/nav>/)?.[0] ?? "";
  const routes = [...sidebar.matchAll(/<a\b[^>]*href="#([^"]+)"[^>]*data-page="([^"]+)"[^>]*>/g)];
  assert.deepEqual(routes.map(([, href, page]) => [href, page]), [
    "dashboard", "measurements", "patients", "training", "devices", "diagnostics", "settings"
  ].map(page => [page, page]));
});

test("modified sidebar link activation keeps the current page and native behavior", () => {
  const view = loadMenu();
  view.menu.click();
  for (const event of [{ ctrlKey: true }, { metaKey: true }, { shiftKey: true },
    { altKey: true }, { button: 1 }, { defaultPrevented: true }]) {
    const result = view.nav.click(event);
    assert.equal(result.defaultPrevented, Boolean(event.defaultPrevented));
    assert.equal(view.sidebar.classList.contains("open"), true);
    assert.equal(view.dashboard.classList.contains("active"), true);
    assert.equal(view.window.location.hash, "");
  }
  assert.equal(view.nav.click().defaultPrevented, true);
  assert.equal(view.window.location.hash, "measurements");
  assert.equal(view.breadcrumb.textContent, "Pomiary");
});

test("collapsed navigation identifies the controlled sidebar", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const button = html.match(/<button[^>]*id="mobileMenu"[^>]*>/)?.[0];
  assert.match(button, /aria-controls="sidebar"/);
  assert.match(button, /aria-expanded="false"/);
  assert.match(html, /id="breadcrumb"[^>]*tabindex="-1"/);
});

test("keyboard navigation still works where matchMedia is not provided", () => {
  const view = loadMenu(undefined, "#measurements", undefined, undefined, false, false);
  assert.equal(view.breadcrumb.textContent, "Pomiary");
  assert.deepEqual(view.viewportSubscriptions, { modern: 0, legacy: 0 });

  view.menu.focus();
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.active(), "nav-measurements");
  view.showPage(true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");

  assert.equal(view.key("Escape").defaultPrevented, true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "mobileMenu");
  assert.equal(view.window.location.hash, "#measurements");
});

test("Back to the initial URL restores the dashboard and active navigation", () => {
  const view = loadMenu();
  assert.equal(view.breadcrumb.textContent, "Pulpit");
  view.nav.click();
  assert.equal(view.nav.getAttribute("aria-current"), "page");
  assert.equal(view.measurements.classList.contains("active"), true);
  view.restore("");
  assert.equal(view.breadcrumb.textContent, "Pulpit");
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.measurements.classList.contains("active"), false);
  assert.equal(view.nav.getAttribute("aria-current"), undefined);
  view.restore("#measurements");
  assert.equal(view.breadcrumb.textContent, "Pomiary");
  assert.equal(view.nav.getAttribute("aria-current"), "page");
});

test("browser Back closes an open mobile menu after switching pages", () => {
  const view = loadMenu();
  view.nav.click();
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  view.restore("");
  assert.equal(view.breadcrumb.textContent, "Pulpit");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.sidebar.classList.contains("open"), false);
  assert.equal(view.active(), "breadcrumb");
});

test("browser history does not redirect focus when the menu is closed", () => {
  const view = loadMenu();
  view.restore("#measurements");
  assert.equal(view.breadcrumb.textContent, "Pomiary");
  assert.equal(view.active(), null);
});

test("widening the viewport clears mobile overlay state without redirecting focus", () => {
  const view = loadMenu();
  view.menu.click();
  view.viewport(false);
  assert.equal(view.sidebar.classList.contains("open"), false);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), null);
  view.viewport(true);
  assert.equal(view.sidebar.classList.contains("open"), false);
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
});

test("older media query listeners still close a compact overlay and restore focus on resize", () => {
  const view = loadMenu(undefined, "#measurements", undefined, undefined, true);
  assert.deepEqual(view.viewportSubscriptions, { modern: 0, legacy: 1 });
  view.menu.click();
  view.menu.focus();
  view.viewport(false);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
  view.nav.focus();
  view.viewport(true);
  assert.equal(view.active(), "mobileMenu");
});

test("modern media query listeners are preferred without double subscription", () => {
  const view = loadMenu();
  assert.deepEqual(view.viewportSubscriptions, { modern: 1, legacy: 0 });
});

test("scrolling an open compact sidebar is contained to the menu", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /@media\(max-width:700px\)\s*\{\s*\.sidebar\.open\s*\{\s*overscroll-behavior-y:\s*contain\s*\}/,
    "The open compact menu must not continue a completed scroll on the page behind it");
});

test("mobile navigation JavaScript observes the same breakpoint as CSS", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /@media\(max-width:700px\)\{[^\n]*\.sidebar\.open\{left:0(?:;[^}]*)?\}/);
});

test("moving to compact layout relocates focus from the now hidden sidebar", () => {
  const view = loadMenu();
  view.viewport(false);
  view.nav.focus();
  view.viewport(true);
  assert.equal(view.active(), "mobileMenu");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});

test("moving to compact layout does not move focus outside the sidebar", () => {
  const view = loadMenu();
  view.viewport(false);
  view.breadcrumb.focus();
  view.viewport(true);
  assert.equal(view.active(), "breadcrumb");
  assert.equal(view.sidebar.classList.contains("open"), false);
});

test("closed compact sidebar is hidden to keyboard navigation until opened", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const compact = css.split(/@media\(max-width:700px\)\s*\{/)[1];
  assert.ok(compact, "expected the compact layout");
  const closed = compact.match(/\.sidebar\s*\{([^}]+)\}/)?.[1];
  const open = compact.match(/\.sidebar\.open\s*\{([^}]+)\}/)?.[1];
  assert.match(closed ?? "", /(?:^|;)\s*visibility\s*:\s*hidden\s*(?:;|$)/);
  assert.match(open ?? "", /(?:^|;)\s*visibility\s*:\s*visible\s*(?:;|$)/);
  assert.doesNotMatch(closed, /transition\s*:[^;]*\b(?:visibility|all)\b/);
  const desktop = css.split(/@media\(max-width:700px\)/)[0];
  const normal = desktop.match(/\.sidebar\s*\{([^}]+)\}/)?.[1];
  assert.doesNotMatch(normal ?? "", /visibility\s*:\s*hidden/);
});

test("widening relocates focus from the hidden mobile toggle, whether open or closed", () => {
  for (const opened of [false, true]) {
    const view = loadMenu();
    if (opened) view.menu.click();
    view.menu.focus();
    view.viewport(false);
    assert.equal(view.active(), "breadcrumb");
    assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  }
});

test("widening preserves focus on a sidebar item that stays visible", () => {
  const view = loadMenu();
  view.menu.click();
  view.nav.focus();
  view.viewport(false);
  assert.equal(view.active(), "nav-measurements");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});


test("unknown and inherited hash names restore a usable dashboard", () => {
  const view = loadMenu();
  for (const hash of ["#missing", "#constructor", "#__proto__", "#toString"]) {
    view.nav.click();
    view.restore(hash);
    assert.equal(view.breadcrumb.textContent, "Pulpit");
    assert.equal(view.dashboard.classList.contains("active"), true);
    assert.equal(view.measurements.classList.contains("active"), false);
    assert.equal(view.nav.getAttribute("aria-current"), undefined);
  }
});

test("an outdated module link keeps its fragment while the dashboard remains usable", () => {
  const stale = "#old-module";
  const view = loadMenu(null, stale);
  for (const stage of ["startup", "history"]) {
    if (stage === "history") {
      view.nav.click();
      assert.equal(view.measurements.classList.contains("active"), true);
      view.restore(stale);
    }
    assert.equal(view.window.location.hash, stale, stage);
    assert.equal(view.title(), "Pulpit | Biofeedback", stage);
    assert.equal(view.breadcrumb.textContent, "Pulpit", stage);
    assert.equal(view.dashboard.classList.contains("active"), true, stage);
  }
  view.nav.click();
  assert.equal(view.measurements.classList.contains("active"), true);
  assert.equal(view.window.location.hash.replace(/^#/, ""), "measurements");
});

test("an unknown history route closes the mobile overlay and restores focus", () => {
  const view = loadMenu();
  view.nav.click();
  view.menu.click();
  view.restore("#missing");
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
});


test("dashboard brand closes the menu even when the dashboard is already active", () => {
  const view = loadMenu();
  view.menu.click();
  view.brand.click();
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
});

test("dashboard module transfers focus away from the hidden source page", () => {
  const view = loadMenu();
  view.module.focus();
  view.module.click();
  assert.equal(view.measurements.classList.contains("active"), true);
  assert.equal(view.active(), "breadcrumb");
});

test("dashboard brand exposes an explicit route with a functional link fallback", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  assert.match(html, /<a class="brand" href="#dashboard" data-open="dashboard"/);
});

test("browser history moves focus out of a page it hides when the menu is closed", () => {
  const view = loadMenu();
  view.module.focus();
  view.restore("#measurements");
  assert.equal(view.measurements.classList.contains("active"), true);
  assert.equal(view.active(), "breadcrumb");
});

test("restoring the same page or navigating from persistent sidebar preserves focus", () => {
  const view = loadMenu();
  view.module.focus();
  view.restore("#dashboard");
  assert.equal(view.active(), "module");
  view.viewport(false);
  view.nav.focus();
  view.restore("#measurements");
  assert.equal(view.active(), "nav-measurements");
});

test("the sidebar dashboard link can wrap its title without compressing the emblem", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const mark = css.match(/\.sidebar \.brand > \.brand-mark\s*\{([^}]+)\}/);
  const title = css.match(/\.sidebar \.brand > span:not\(\.brand-mark\)\s*\{([^}]+)\}/);
  assert.ok(mark, "dashboard link emblem needs a stable width");
  assert.match(mark[1], /flex-shrink:\s*0\s*;/);
  assert.ok(title);
  assert.match(title[1], /min-width:\s*0\s*;/);
  assert.match(title[1], /overflow-wrap:\s*anywhere\s*;/);
});

test("modified brand link clicks leave native browser navigation and focus alone", () => {
  for (const modifiers of [{ ctrlKey: true }, { metaKey: true }, { shiftKey: true },
      { altKey: true }, { button: 1 }]) {
    const view = loadMenu();
    view.nav.click();
    view.brand.focus();
    const event = view.brand.click(modifiers);
    assert.equal(event.defaultPrevented, false);
    assert.equal(view.measurements.classList.contains("active"), true);
    assert.equal(view.active(), "brand");
  }
});

test("modified sidebar and dashboard links do not hijack browser actions or move focus", () => {
  for (const key of ["nav", "module"]) {
    for (const modifiers of [{ ctrlKey: true }, { metaKey: true }, { button: 1 }]) {
      const view = loadMenu(null, "#dashboard");
      if (key === "nav") view.menu.click();
      const link = view[key];
      link.focus();
      const before = view.active();
      const expanded = view.menu.getAttribute("aria-expanded");
      const event = link.click(modifiers);
      assert.equal(event.defaultPrevented, false, key);
      assert.equal(view.active(), before, key);
      assert.equal(view.menu.getAttribute("aria-expanded"), expanded, key);
      assert.equal(view.window.location.hash, "#dashboard", key);
      assert.equal(view.dashboard.classList.contains("active"), true, key);
    }
  }
});

test("cancelled route clicks preserve the current page and keyboard focus", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  view.nav.click({ defaultPrevented: true });
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.measurements.classList.contains("active"), false);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.active(), "nav-measurements");

  view.key("Escape");
  view.module.focus();
  view.module.click({ defaultPrevented: true });
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.measurements.classList.contains("active"), false);
  assert.equal(view.active(), "module");
});

test("plain primary and keyboard-compatible brand clicks still open the dashboard", () => {
  const view = loadMenu();
  view.nav.click();
  const event = view.brand.click({ button: 0, detail: 0 });
  assert.equal(event.defaultPrevented, true);
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.active(), "breadcrumb");
});

test("opening the compact menu from its focused button enters navigation", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.active(), "nav-measurements");
  view.key("Escape");
  assert.equal(view.active(), "mobileMenu");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});


test("keyboard opening prioritizes the active sidebar link over the first link", () => {
  const view = loadMenu(undefined, "#settings", undefined, undefined, false, true, true);
  view.menu.focus();
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.active(), "nav-settings");

  assert.equal(view.key("Escape").defaultPrevented, true);
  assert.equal(view.active(), "mobileMenu");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");

  view.restore("#measurements");
  view.menu.click();
  assert.equal(view.active(), "nav-measurements");
});

test("leaving the open compact menu by focus closes it without changing destination", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  view.focusIn(view.nav);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  view.focusIn(view.menu);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  view.focusIn(view.module);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.sidebar.classList.contains("open"), false);
  assert.equal(view.active(), "module");
});

test("compact sidebar avoids sliding when reduced motion is requested", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const reduced = css.match(/@media\s*\(max-width:\s*700px\)\s+and\s+\(prefers-reduced-motion:\s*reduce\)\s*\{\s*\.sidebar\s*\{([^}]+)\}/);
  assert.match(reduced?.[1] ?? "", /(?:^|;)\s*transition\s*:\s*none\s*(?:;|$)/);
});


test("theme preference panel is named without adding a second control", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const theme = html.match(/<section class="panel settings-row" aria-labelledby="themeSettingsTitle">([\s\S]*?)<\/section>/);
  assert.ok(theme, "theme preference has a named panel");
  assert.match(theme[1], /<b id="themeSettingsTitle">Motyw interfejsu<\/b>/);
  assert.match(theme[1], /id="themeStatus"[^>]*aria-describedby="themeSettingsHelp"/);
  assert.equal((html.match(/\bid="themeSettingsTitle"/g) || []).length, 1);
  assert.equal((html.match(/\bid="themeToggle"/g) || []).length, 1);
});

test("one theme control and the settings status reflect the restored light preference", () => {
  const view = loadMenu("light");
  assert.equal(view.themeState(), "light");
  assert.equal(view.theme.getAttribute("aria-pressed"), "true");
  assert.equal(view.themeStatus.textContent, "Jasny");
  view.theme.click();
  assert.equal(view.savedTheme(), "dark");
  assert.equal(view.theme.getAttribute("aria-pressed"), "false");
  assert.equal(view.themeStatus.textContent, "Ciemny");
  view.theme.click();
  assert.equal(view.savedTheme(), "light");
  assert.equal(view.theme.getAttribute("aria-pressed"), "true");
  assert.equal(view.themeStatus.textContent, "Jasny");
});

test("an unavailable theme write does not undo the visible choice or move focus", () => {
  const view = loadMenu("dark");
  let rejectedWrites = 0;
  view.window.localStorage.setItem = () => {
    rejectedWrites++;
    throw new Error("storage write unavailable");
  };

  view.theme.focus();
  assert.doesNotThrow(() => view.theme.click());
  assert.equal(rejectedWrites, 1);
  assert.equal(view.themeState(), "light");
  assert.equal(view.theme.getAttribute("aria-pressed"), "true");
  assert.equal(view.themeStatus.textContent, "Jasny");
  assert.equal(view.savedTheme(), "dark", "the rejected write must not be reported as saved");
  assert.equal(view.active(), view.theme.id);
});

test("a theme change in another tab updates the control and status without saving it again", () => {
  const view = loadMenu("dark");
  view.receivePreference("biofeedback-theme", "light");
  assert.equal(view.themeState(), "light");
  assert.equal(view.theme.getAttribute("aria-pressed"), "true");
  assert.equal(view.themeStatus.textContent, "Jasny");
  assert.equal(view.savedTheme(), "light");
  assert.equal(view.themeWrites(), 0);
  view.receivePreference("unrelated", "dark");
  view.receivePreference("biofeedback-theme", "dark", {});
  assert.equal(view.themeState(), "light");
  view.receivePreference("biofeedback-theme", "dark");
  assert.equal(view.themeState(), "dark");
  assert.equal(view.themeStatus.textContent, "Ciemny");
});

test("an invalid stored theme falls back consistently in existing and newly opened tabs", () => {
  const view = loadMenu("light");
  view.receivePreference("biofeedback-theme", "invalid");
  const fresh = loadMenu("invalid");
  assert.equal(view.themeState(), fresh.themeState());
  assert.equal(view.theme.getAttribute("aria-pressed"), "false");
  assert.equal(view.themeStatus.textContent, "Ciemny");
  assert.equal(view.savedTheme(), "invalid");
  assert.equal(view.themeWrites(), 0);
});

test("queued theme notifications cannot overwrite a more recent local choice", () => {
  for (const [key, queuedValue] of [["biofeedback-theme", "dark"], ["biofeedback-theme", "invalid"], [null, null]]) {
    const view = loadMenu("dark");
    view.theme.click();
    assert.equal(view.savedTheme(), "light");
    view.deliverQueuedPreference(key, queuedValue);
    assert.equal(view.themeState(), "light");
    assert.equal(view.theme.getAttribute("aria-pressed"), "true");
    assert.equal(view.themeStatus.textContent, "Jasny");
    assert.equal(view.themeWrites(), 1);
  }
});

test("compact menu does not consume Escape already handled by a child control", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  view.key("Escape", true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.active(), "nav-measurements");
  assert.equal(view.key("Escape").defaultPrevented, true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "mobileMenu");
  assert.equal(view.key("Escape").defaultPrevented, false);
});

test("compact menu leaves Escape available to an active input composition", () => {
  const view = loadMenu();
  view.menu.click();
  const composing = view.key("Escape", false, true);
  assert.equal(composing.defaultPrevented, false);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.key("Escape").defaultPrevented, true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});

test("closing the menu with its toggle restores focus if pointer activation leaves focus inside", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  assert.equal(view.active(), "nav-measurements");
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "mobileMenu");
});

test("closing the menu with its toggle does not steal focus from outside", () => {
  const view = loadMenu();
  view.menu.click();
  view.breadcrumb.focus();
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
});

test("sidebar labels can wrap without reducing the reserved glyph width", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const item = css.match(/\.sidebar \.nav-item\s*\{([^}]+)\}/);
  const icon = css.match(/\.sidebar \.nav-item > span\[aria-hidden="true"\]\s*\{([^}]+)\}/);
  assert.ok(item, "sidebar label needs a wrapping rule");
  assert.match(item[1], /overflow-wrap:\s*anywhere\s*;/);
  assert.ok(icon);
  assert.match(icon[1], /flex-shrink:\s*0\s*;/);
});

test("sidebar navigation names exclude decorative glyphs", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const sidebar = html.match(/<nav[^>]*id="sidebar"[^>]*>([\s\S]*?)<\/nav>/)?.[1];
  assert.ok(sidebar);
  const items = [...sidebar.matchAll(/<a[^>]*data-page="([^"]+)"[^>]*>([\s\S]*?)<\/a>/g)];
  const labels = ["Pulpit", "Pomiary", "Pacjenci", "Trening", "Urządzenia", "Diagnostyka", "Ustawienia"];
  assert.equal(items.length, labels.length);
  for (const [index, [, page, contents]] of items.entries()) {
    assert.match(contents, /^<span aria-hidden="true">[^<]+<\/span>/, page);
    assert.equal(contents.replace(/^<span[^>]*>[^<]+<\/span>/, ""), labels[index]);
  }
});

test("sidebar and mobile toggle retain an explicit keyboard focus indicator", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/\.sidebar \.brand:focus-visible,\s*\.sidebar \.nav-item:focus-visible,\s*\.mobile-menu:focus-visible\s*\{([^}]+)\}/);
  assert.match(rule?.[1] ?? "", /outline:\s*2px solid currentColor\s*;/);
  assert.match(rule?.[1] ?? "", /outline-offset:\s*2px\s*;/);
});


test("navigation focus uses a system outline color in forced-colors mode", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/@media\s*\(forced-colors:\s*active\)\s*\{\s*([^{}]+)\{[^}]*outline-color:\s*Highlight\s*;/);
  assert.ok(rule, "forced-colors navigation needs a system focus outline");
  for (const selector of [".sidebar .brand", ".sidebar .nav-item", ".mobile-menu", "#breadcrumb"]) {
    assert.ok(rule[1].includes(selector + ":focus-visible"), selector);
  }
});


test("skip navigation and its heading use the system focus color in forced-colors mode", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = /@media\s*\(forced-colors:\s*active\)\s*\{\s*\.skip-to-page:focus,\s*\.page h1\[tabindex="-1"\]:focus,\s*\.page \.page-heading h1\[tabindex="-1"\]:focus-visible\s*\{[^}]*outline-color:\s*Highlight\s*;/.exec(css);
  assert.ok(rule, "skip control and destination heading should use the system focus color");
  assert.doesNotMatch(rule[0], /forced-color-adjust\s*:\s*none/);
});

test("page breadcrumb has a visible keyboard focus after navigation", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(html, /<strong id="breadcrumb" tabindex="-1">/);
  const rule = css.match(/#breadcrumb:focus-visible\s*\{([^}]+)\}/);
  assert.match(rule?.[1] ?? "", /outline:\s*2px solid currentColor\s*;/);
  assert.match(rule?.[1] ?? "", /outline-offset:\s*2px\s*;/);
});

test("browser title follows the selected page and Back/Forward", () => {
  const view = loadMenu(undefined, "#measurements");
  assert.equal(view.title(), "Pomiary | Biofeedback");
  view.brand.click();
  assert.equal(view.title(), "Pulpit | Biofeedback");
  view.restore("#measurements");
  assert.equal(view.title(), "Pomiary | Biofeedback");
  view.restore("#unknown");
  assert.equal(view.title(), "Pulpit | Biofeedback");
});

test("an already cancelled skip click leaves navigation and focus unchanged", () => {
  const view = loadMenu(undefined, "#measurements");
  view.menu.focus();
  view.menu.click();
  assert.equal(view.active(), "nav-measurements");
  view.skip.click({ defaultPrevented: true });
  assert.equal(view.active(), "nav-measurements");
  assert.equal(view.window.location.hash, "#measurements");
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");

  view.skip.click();
  assert.equal(view.active(), "page-measurements-title");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});

test("skip control focuses the current heading without switching pages", () => {
  const view = loadMenu(undefined, "#measurements");
  view.menu.click();
  view.skip.click();
  assert.equal(view.active(), "page-measurements-title");
  assert.equal(view.window.location.hash, "#measurements");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  view.restore("");
  view.skip.click();
  assert.equal(view.active(), "page-dashboard-title");
  assert.equal(view.window.location.hash, "");
});

test("skip control precedes the sidebar and page headings accept focus", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const shell = html.slice(html.indexOf('id="appShell"'));
  const button = shell.match(/<button[^>]+id="skipToPage"[^>]+>/)?.[0];
  assert.ok(button);
  assert.match(button, /type="button"/);
  assert.ok(shell.indexOf(button) < shell.indexOf('id="sidebar"'));
  const headings = [...shell.matchAll(/<h1(?:\s[^>]*)?>/g)];
  assert.equal(headings.length, 7);
  assert.ok(headings.every(([tag]) => tag.includes('tabindex="-1"')));
});

test("skip activation preserves navigation when the current heading is unavailable", () => {
  const view = loadMenu(undefined, "#measurements");
  view.menu.click();
  const before = view.active();
  const lookup = view.measurements.querySelector;
  view.measurements.querySelector = () => null;
  view.skip.click();
  assert.equal(view.active(), before);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.window.location.hash, "#measurements");

  view.measurements.querySelector = lookup;
  view.skip.click();
  assert.equal(view.active(), "page-measurements-title");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});

test("focused skip button stays visible above compact navigation", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const skip = css.match(/\.skip-to-page\s*\{([^{}]+)\}/);
  const compactSidebar = [...css.matchAll(/\.sidebar\s*\{([^{}]+)\}/g)]
    .find(([, declarations]) => /position\s*:\s*fixed\b/.test(declarations));
  assert.ok(skip && compactSidebar, "both controls need explicit stacking rules");
  assert.match(skip[1], /position\s*:\s*fixed\b/);
  const zIndex = declarations => Number(declarations.match(/z-index\s*:\s*(\d+)/)?.[1]);
  assert.ok(zIndex(skip[1]) > zIndex(compactSidebar[1]), "focused skip button should sit above the compact sidebar");
  assert.doesNotMatch(skip[1], /clip-path\s*:|visibility\s*:\s*hidden|display\s*:\s*none/);
  assert.match(css, /\.skip-to-page:not\(:focus\)\s*\{[^{}]*clip-path\s*:\s*inset\(50%\)/);
});

test("removing the persisted theme in another tab restores the default in the control and status", () => {
  for (const key of ["biofeedback-theme", null]) {
    const view = loadMenu("light");
    view.receivePreference(key, null, {});
    assert.equal(view.themeState(), "light");
    view.receivePreference("unrelated", null);
    assert.equal(view.themeState(), "light");
    view.receivePreference(key, null);
    assert.equal(view.themeState(), undefined);
    assert.equal(view.theme.getAttribute("aria-pressed"), "false");
    assert.equal(view.themeStatus.textContent, "Ciemny");
    assert.equal(view.savedTheme(), null);
    assert.equal(view.themeWrites(), 0);
  }
});


test("the single theme switch has an explicit theme-aware keyboard focus indicator", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/#themeToggle:focus-visible\s*\{([^}]+)\}/);
  assert.ok(rule, "the visible theme control needs a focus rule");
  assert.match(rule[1], /outline:\s*2px solid var\(--text\)/);
  assert.match(rule[1], /outline-offset:\s*2px/);
  assert.match(css, /@media\s*\(forced-colors:\s*active\)\s*\{\s*#themeToggle:focus-visible\s*\{\s*outline-color:\s*Highlight\s*;/,
    "system high-contrast mode needs an explicit theme-toggle focus color");
});

test("clicking outside compact navigation restores focus only if it would otherwise be hidden", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  assert.equal(view.active(), "nav-measurements");
  view.clickOutside(view.sidebar);
  view.clickOutside(view.menu);
  view.clickOutside(view.breadcrumb, true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  view.clickOutside(view.breadcrumb);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "mobileMenu");

  view.breadcrumb.focus();
  view.menu.click();
  view.clickOutside(view.breadcrumb);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
});

test("restoring a cached page reads the current theme preference without writing it", () => {
  const view = loadMenu("dark");
  view.changeStoredTheme("light");
  view.showPage(false);
  assert.equal(view.themeState(), "dark");
  view.showPage(true);
  assert.equal(view.themeState(), "light");
  assert.equal(view.theme.getAttribute("aria-pressed"), "true");
  assert.equal(view.themeStatus.textContent, "Jasny");
  view.changeStoredTheme(null);
  view.showPage(true);
  assert.equal(view.themeState(), undefined);
  assert.equal(view.theme.getAttribute("aria-pressed"), "false");
  assert.equal(view.themeStatus.textContent, "Ciemny");
  assert.equal(view.savedTheme(), null);
  assert.equal(view.themeWrites(), 0);
});

test("restoring a cached page reconciles a silent viewport change", () => {
  const ui = loadMenu();
  ui.menu.click();
  ui.menu.focus();
  ui.viewport(false, false);
  ui.showPage(false);
  assert.equal(ui.menu.getAttribute("aria-expanded"), "true");
  ui.showPage(true);
  assert.equal(ui.menu.getAttribute("aria-expanded"), "false");
  assert.equal(ui.active(), "breadcrumb");
  ui.nav.focus();
  ui.viewport(true, false);
  ui.showPage(true);
  assert.equal(ui.active(), "mobileMenu");
});

test("restoring a cached page preserves the current theme if storage is unavailable", () => {
  const view = loadMenu("light");
  view.useUnavailableStorage();
  view.showPage(true);
  assert.equal(view.themeState(), "light");
  assert.equal(view.theme.getAttribute("aria-pressed"), "true");
  assert.equal(view.themeStatus.textContent, "Jasny");
  assert.equal(view.themeWrites(), 0);
});

test("Escape closes a pointer-opened menu without stealing focus from a page control", () => {
  const view = loadMenu();
  view.module.focus();
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.active(), "module");
  view.key("Escape");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "module");
});

test("Escape returns focus to the toggle from compact navigation", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  assert.equal(view.active(), "nav-measurements");
  view.key("Escape");
  assert.equal(view.active(), "mobileMenu");
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
});

test("browser Back closes pointer-opened navigation without stealing persistent toolbar focus", () => {
  const view = loadMenu(undefined, "#measurements");
  view.theme.focus();
  view.menu.click();
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  view.restore("");
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "themeToggle");
});

test("opening a different page moves focus if the previous page contained it", () => {
  const view = loadMenu();
  view.module.focus();
  view.nav.click();
  assert.equal(view.dashboard.classList.contains("active"), false);
  assert.equal(view.active(), "breadcrumb");
});

test("desktop navigation retains focus already on the visible navigation button", () => {
  const view = loadMenu();
  view.nav.focus();
  view.nav.click();
  assert.equal(view.measurements.classList.contains("active"), true);
  assert.equal(view.active(), "nav-measurements");
});


test("inactive module content stays hidden instead of only visually transparent", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8")
    .replace(/\/\*[\s\S]*?\*\//g, "");
  const rules = selector => [...css.matchAll(/(?:^|(?<=[{}]))\s*([^{}]+)\{([^{}]*)\}/g)]
    .filter(match => match[1].trim() === selector).map(match => match[2]);
  const display = selector => rules(selector).flatMap(body =>
    [...body.matchAll(/(?:^|;)\s*display\s*:\s*([^;]+?)\s*(?=;|$)/g)].map(match => match[1]));
  assert.deepEqual(display(".page"), ["none"]);
  assert.deepEqual(display(".page.active"), ["block"]);
});

test("sidebar reserves space around links scrolled into view by keyboard focus", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /\.sidebar\s*\{[^}]*scroll-padding-block:\s*\.5rem[;}]/,
    "scroll padding keeps the focused link from meeting the viewport edge");
});

test("every page section is labelled by its own unique focusable title", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const pages = Array.from(html.matchAll(/<section\b[^>]*\bid="page-([^"]+)"[^>]*>[\s\S]*?<\/section>/g));
  assert.equal(pages.length, 7);
  for (const [section, page] of pages) {
    const label = section.match(/^<section\b[^>]*\baria-labelledby="([^"]+)"/)?.[1];
    const heading = section.match(/<h1\b([^>]*)>[^<]+<\/h1>/)?.[1];
    assert.ok(label, page + " has no section label");
    assert.ok(heading?.includes('id="' + label + '"'), page + " label is not its own heading");
    assert.match(heading, /tabindex="-1"/);
    assert.equal(html.split(' id="' + label + '"').length, 2, page + " heading ID must be unique");
  }
});

test("refresh controls keep their visible label and identify what they refresh", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const labels = {
  "refreshMeasurements": "Odśwież pomiary",
  "refreshPatients": "Odśwież karty pacjentów",
  "refreshTraining": "Odśwież dane treningu"
};
  for (const [id, label] of Object.entries(labels)) {
    const buttons = Array.from(html.matchAll(new RegExp('<button\\b[^>]*\\bid="' + id + '"[^>]*>Odśwież<\\/button>', 'g')));
    assert.equal(buttons.length, 1, id);
    assert.ok(buttons[0][0].includes('aria-label="' + label + '"'), id);
    assert.ok(label.startsWith("Odśwież "));
  }
  assert.equal(new Set(Object.values(labels)).size, 3);
});

test("dashboard shortcuts hide decorative symbols without hiding their text", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const controls = [...html.matchAll(/<a class="module-link" href="#([^"]+)" data-open="\1">([\s\S]*?)<\/a>/g)];
  const labels = { measurements: "Pomiary", patients: "Pacjenci", training: "Trening", devices: "Urządzenia" };
  assert.deepEqual(controls.map(([, page]) => page), Object.keys(labels));
  for (const [, page, inner] of controls) {
    assert.match(inner, /<span class="module-icon [^"]+" aria-hidden="true">[^<]+<\/span>/);
    assert.match(inner, /<em aria-hidden="true">→<\/em>/);
    assert.ok(inner.includes("<b>" + labels[page] + "</b>"));
    assert.match(inner, /<small>[^<]+<\/small>/);
  }
});

test("settings shows the current theme without a duplicate toggle", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  assert.equal((html.match(/<button\b[^>]*\bid="themeToggle"[^>]*>/g) || []).length, 1);
  assert.doesNotMatch(html, /id="themeToggleSettings"/);
  assert.match(html, /<strong id="themeStatus"[^>]*>Ciemny<\/strong>/);
  assert.match(html, /id="themeSettingsHelp"[^>]*>[^<]*górnym pasku/);
});

test("the theme setting keeps its explanation and status within the panel", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/#page-settings\s+\.settings-row\s*>\s*\*\s*\{([^}]+)\}/);
  assert.ok(rule, "theme settings need an explicit reflow rule");
  assert.match(rule[1], /min-inline-size:\s*0\s*;/);
  assert.match(rule[1], /max-inline-size:\s*100%\s*;/);
  assert.match(rule[1], /overflow-wrap:\s*anywhere\s*;/);
});

test("shared appearance tokens have readable foregrounds in both themes", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rules = [css.match(/:root\{([^}]+)\}/)?.[1],
    css.match(/:root\[data-theme="light"\]\{([^}]+)\}/)?.[1]];
  const tokens = rule => Object.fromEntries([...rule.matchAll(/--([\w-]+):\s*(#[0-9a-f]{3,6})(?=;|$)/gi)]
    .map(match => [match[1], match[2]]));
  const luminance = hex => {
    assert.ok(hex, "missing color token");
    let digits = hex.slice(1);
    if (digits.length === 3) digits = [...digits].map(ch => ch + ch).join("");
    const [r, g, b] = digits.match(/../g).map(ch => parseInt(ch, 16) / 255)
      .map(value => value <= .04045 ? value / 12.92 : ((value + .055) / 1.055) ** 2.4);
    return .2126 * r + .7152 * g + .0722 * b;
  };
  const dark = tokens(rules[0]);
  for (const palette of [dark, { ...dark, ...tokens(rules[1]) }]) {
    for (const [fg, bg] of [["text", "surface"], ["muted", "surface2"],
      ["accent", "surface2"],
      ["accent-text", "accent"], ["danger", "surface"], ["green", "surface"],
      ["cyan", "surface"], ["violet", "surface"], ["amber", "surface"]]) {
      const pair = [luminance(palette[fg]), luminance(palette[bg])].sort((a,b) => b-a);
      assert.ok((pair[0] + .05) / (pair[1] + .05) >= 4.5, fg + " on " + bg);
    }
  }
  for (const name of ["panel", "border", "page-bg"]) {
    assert.doesNotMatch(css, new RegExp("var\\(--" + name + "(?:,|\\))"));
  }
  assert.match(css, /button\[aria-disabled="true"\]/);
  assert.match(css, /input\[type="search"\]/);
  assert.match(css, /button:focus-visible/);
});

test("dashboard metric cards hide only decorative glyphs", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const tops = [...html.matchAll(/<div class="metric-top">([\s\S]*?)<\/div>/g)];
  const names = ["Połączenie z czujnikiem", "Aktywna sesja", "Ostatnia próbka", "Usługi aplikacyjne"];
  assert.equal(tops.length, names.length);
  for (const [i, [, markup]] of tops.entries()) {
    assert.ok(markup.includes("<span>" + names[i] + "</span>"));
    assert.match(markup, /<span class="metric-icon [^"]+" aria-hidden="true">[^<]+<\/span>/);
  }
  assert.match(html, /<strong class="metric-value" id="apiSummary">[^<]+<\/strong>/);
});

test("every page destination is inside the single named sidebar navigation", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const allLandmarks = [...html.matchAll(/<nav\b([^>]*)>([\s\S]*?)<\/nav>/g)];
  const sidebars = allLandmarks.filter(([, attrs]) =>
    attrs.includes('id="sidebar"') && attrs.includes('aria-label="Nawigacja główna"'));
  assert.equal(sidebars.length, 1);
  const links = [...sidebars[0][2].matchAll(/\bdata-page="([^"]+)"/g)].map(([, id]) => id);
  assert.deepEqual(links, ["dashboard", "measurements", "patients", "training", "devices", "diagnostics", "settings"]);
  assert.doesNotMatch(sidebars[0][2], /<nav\b/);
  assert.match(html, /aria-controls="sidebar"/);
});

test("the API diagnostic row exposes its label and changing status together", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const diagnostics = html.split('<section class="page" id="page-diagnostics"', 2)[1]
    .split('</section>', 1)[0];
  const apiRow = diagnostics.match(/<div\b([^>]*)>([^<]*<span\b[^>]*><\/span><b>API aplikacyjne<\/b><span\b[^>]*\bid="apiStatus"[^>]*>[^<]+<\/span>)<\/div>/);
  assert.ok(apiRow, "API diagnostic label and status must share one row");
  assert.match(apiRow[1], /\brole="status"/);
  assert.match(apiRow[1], /\baria-atomic="true"/);
  assert.match(apiRow[2], /<span class="status-dot muted-dot" aria-hidden="true"><\/span>/);
  assert.equal((diagnostics.match(/\brole="status"/g) || []).length, 1);
});

test("forced-colors keeps the active sidebar entry distinct from keyboard focus", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const contrast = css.match(/@media\s*\(forced-colors:\s*active\)\s*\{\s*\.sidebar\s+\.nav-item\.active\s*\{([^}]+)\}\s*\}/);
  assert.ok(contrast, "The active marker needs a forced-colors fallback");
  assert.match(contrast[1], /border-inline-start:\s*3px solid currentColor/);
  assert.doesNotMatch(contrast[1], /outline\s*:/);
  assert.match(css, /\.sidebar\s+\.nav-item:focus-visible,\s*\.mobile-menu:focus-visible\s*\{[^}]*outline:\s*2px solid currentColor/);
});

test("the sidebar can scroll when its navigation exceeds the viewport height", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const sidebar = css.match(/\.sidebar\{([^}]+)\}/)?.[1];
  assert.ok(sidebar);
  assert.match(sidebar, /height:\s*100vh\s*;\s*height:\s*100dvh\s*;/);
  assert.match(sidebar, /(?:^|;)\s*overflow-y:\s*auto(?:;|$)/);
});

test("breadcrumb separator is decorative but the active page stays focusable", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const crumb = html.match(/<div class="breadcrumbs">([^\n]*?)<\/div>/);
  assert.ok(crumb);
  assert.match(crumb[1], /<b aria-hidden="true">\/<\/b>/);
  assert.match(crumb[1], /<strong id="breadcrumb" tabindex="-1">Pulpit<\/strong>/);
});

test("missing WebUI client leaves both dashboard and diagnostics with a settled status", () => {
  const view = loadMenu();
  assert.equal(view.apiStatus.textContent, "Klient API niedostępny");
  assert.equal(view.apiSummary.textContent, "API niedostępne");
  assert.equal(view.apiSummaryDetail.textContent, "Nie można załadować klienta API.");
  assert.equal(view.apiStatus.classList.contains("status-pending"), false);
  assert.equal(view.apiStatus.classList.contains("status-unavailable"), true);
});

test("API diagnostics stop showing pending styling only when the check settles", async () => {
  for (const fail of [false, true]) {
    let finish, reject;
    const response = new Promise((resolve, rejectResponse) => { finish = resolve; reject = rejectResponse; });
    const view = loadMenu(undefined, "", () => response);
    assert.equal(view.apiStatus.classList.contains("status-pending"), true);
    if (fail) reject(Object.assign(new Error("synthetic API status failure"), { status: 503 }));
    else finish({ status: "OK" });
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(view.apiStatus.classList.contains("status-pending"), false);
    assert.equal(view.apiStatus.classList.contains("status-unavailable"), fail);
    assert.equal(view.apiStatus.classList.contains("status-ok"), !fail);
    assert.equal(view.apiStatus.textContent, fail ? "Błąd HTTP 503" : "Gotowe");
    assert.equal(view.apiSummary.textContent, fail ? "Błąd HTTP 503" : "API dostępne");
  }
});

test("diagnostic status text can reflow without compressing its indicator", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /\.diagnostics\s+\.status-dot\s*\{[^}]*\bflex:\s*0 0 7px\b/);
  assert.match(css, /\.diagnostics\s+\.status-unavailable\s*\{[^}]*\bmin-width:\s*0;[^}]*\boverflow-wrap:\s*anywhere\b/);
});

test("device empty state and diagnostic dots are decorative and keep their text", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const devices = html.split('<section class="page" id="page-devices"', 2)[1]
    .split("</section>", 1)[0];
  const diagnostics = html.split('<section class="page" id="page-diagnostics"', 2)[1]
    .split("</section>", 1)[0];
  assert.match(devices, /<span aria-hidden="true">⌘<\/span><h2>Stan urządzenia nieznany<\/h2>/);
  const dots = [...diagnostics.matchAll(/<span class="status-dot[^"]*"[^>]*>/g)];
  assert.equal(dots.length, 4);
  assert.ok(dots.every(([tag]) => tag.includes('aria-hidden="true"')));
  for (const label of ["Warstwa prezentacji", "API aplikacyjne", "Strumień pomiarowy", "Urządzenie"]) {
    assert.ok(diagnostics.includes("<b>" + label + "</b>"));
  }
});

test("focused skip link can wrap without running outside the viewport", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/\.skip-to-page:focus\s*\{([^}]+)\}/);
  assert.ok(rule, "the focused skip link needs a wrapping rule");
  assert.match(rule[1], /max-inline-size:\s*calc\(100% - 1\.5rem\)/);
  assert.match(rule[1], /overflow-wrap:\s*anywhere\b/);
});

test("dashboard availability announces label and result without needing diagnostics", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const dashboard = html.split('id="page-dashboard"', 2)[1].split('id="page-measurements"', 1)[0];
  const cards = [...dashboard.matchAll(/<article\b([^>]*)>([\s\S]*?)<\/article>/g)];
  const apiCard = cards.find(([, , body]) => body.includes('id="apiSummary"'));
  assert.ok(apiCard);
  assert.match(apiCard[1], /aria-live="polite"/);
  assert.match(apiCard[1], /aria-atomic="true"/);
  assert.match(apiCard[2], /Usługi aplikacyjne/);
  assert.match(apiCard[2], /id="apiSummaryDetail"/);
  assert.equal(cards.filter(([, attrs]) => /aria-live/.test(attrs)).length, 1);
});

test("dashboard chart placeholder hides decorative axis, glyph and duplicate badge", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const chart = html.split('<section class="panel chart-panel" aria-labelledby="measurementChartTitle">', 2)[1].split("</section>", 1)[0];
  assert.match(chart, /<div class="chart-axis" aria-hidden="true">/);
  assert.match(chart, /<div class="chart-placeholder"><span aria-hidden="true">⌁<\/span>/);
  assert.match(chart, /<span class="live-tag" aria-hidden="true">BRAK DANYCH<\/span>/);
  assert.match(chart, /<strong>Brak strumienia na żywo<\/strong>/);
  assert.match(chart, /<small>Nie wyświetlamy danych symulowanych jako rzeczywistych\.<\/small>/);
});


test("dashboard empty chart can grow when its explanation wraps", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const frame = css.match(/\.chart-panel \.empty-chart\s*\{([^}]+)\}/);
  const placeholder = css.match(/\.chart-panel \.chart-placeholder\s*\{([^}]+)\}/);
  assert.ok(frame && placeholder, "dashboard needs a reflowing empty-chart layout");
  assert.match(frame[1], /(?:^|;)\s*height:\s*auto\s*;/);
  assert.match(frame[1], /(?:^|;)\s*min-height:\s*265px\s*;/);
  assert.match(placeholder[1], /(?:^|;)\s*max-width:\s*100%\s*;/);
  assert.match(placeholder[1], /(?:^|;)\s*overflow-wrap:\s*anywhere\s*;/);
});

test("dashboard shortcuts form a distinct navigation landmark with a visible name", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const nav = html.match(/<nav class="panel activity-panel" aria-labelledby="quickModulesTitle" id="quickModules">([\s\S]*?)<\/nav>/);
  assert.ok(nav, "quick module navigation needs a distinct label");
  assert.match(nav[1], /<h2 id="quickModulesTitle">Moduły systemu<\/h2>/);
  assert.equal((html.match(/id="quickModulesTitle"/g) || []).length, 1);
  assert.deepEqual([...nav[1].matchAll(/\bdata-open="([^"]+)"/g)].map(([, id]) => id),
                   ["measurements", "patients", "training", "devices"]);
});


test("the measurement archive has one named section with the visible archive heading", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const regions = [...html.matchAll(/<section\b[^>]*\baria-labelledby="measurementRecordsTitle"[^>]*>([\s\S]*?)<\/section>/g)];
  assert.equal(regions.length, 1);
  assert.match(regions[0][1], /<h2 id="measurementRecordsTitle">[^<]+<\/h2>/);
  assert.match(regions[0][1], /<div id="measurementRecords"(?=\s|>)/);
  assert.equal([...html.matchAll(/\bid="measurementRecordsTitle"/g)].length, 1);
});

test("dashboard chart offers a named shortcut to archived measurements", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const region = html.match(/<section class="panel chart-panel" aria-labelledby="measurementChartTitle">([\s\S]*?)<\/section>/);
  assert.ok(region, "Measurement destination needs to be beside the unavailable chart");
  assert.match(region[1], /<a class="chart-history-link" href="#measurements" data-open="measurements">Zapisane sesje pomiarowe<\/a>/);
  assert.match(css, /\.chart-history-link\s*\{[^}]*text-decoration:\s*underline/);
  assert.match(css, /\.chart-history-link:focus-visible\s*\{[^}]*outline:\s*2px solid currentColor/);
});


test("measurement search names the keyboard shortcut for clearing its local filter", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const input = html.match(/<input\b[^>]*\bid="measurementSearch"[^>]*>/)?.[0];
  assert.ok(input);
  assert.match(input, /\baria-describedby="measurementSearchHint measurementSearchClearHint"/);
  assert.match(html, /<p\b[^>]*\bid="measurementSearchClearHint"[^>]*>W polu wyszukiwania Esc czyści filtr bez ponownego pobierania danych\.<\/p>/);
});

test("dashboard measurement panel is a named region without changing its empty state", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const region = html.match(/<section class="panel chart-panel" aria-labelledby="measurementChartTitle">([\s\S]*?)<\/section>/);
  assert.ok(region, "chart region needs its own visible name");
  assert.match(region[1], /<h2 id="measurementChartTitle">Przebieg pomiaru<\/h2>/);
  assert.equal((html.match(/id="measurementChartTitle"/g) || []).length, 1);
  assert.match(region[1], /Brak strumienia na żywo/);
  assert.match(region[1], /Nie wyświetlamy danych symulowanych jako rzeczywistych/);
});

test("dashboard sample card names absence rather than showing a force unit without a value", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const dashboard = html.split('id="page-dashboard"', 2)[1].split('id="page-measurements"', 1)[0];
  const cards = [...dashboard.matchAll(/<article\b[^>]*>([\s\S]*?)<\/article>/g)];
  const sample = cards.find(([, body]) => body.includes('Ostatnia próbka'));
  assert.ok(sample, "the placeholder must remain a distinct card");
  assert.match(sample[1], /<strong class="metric-value">Brak próbki<\/strong>/);
  assert.match(sample[1], /<small>WebUI nie odbiera próbek na żywo<\/small>/);
  assert.doesNotMatch(sample[1], /class="metric-value">[^<]*\bN</);
});

test("keyboard focus on dashboard shortcuts has an explicit theme-aware outline", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/\.activity-panel\s+\.module-link:focus-visible\s*\{([^}]+)\}/);
  assert.ok(rule, "dashboard shortcut needs an explicit visible focus rule");
  assert.match(rule[1], /outline:\s*2px solid currentColor;/);
  assert.match(rule[1], /outline-offset:\s*2px;/);
});


test("dashboard links use a system focus outline in forced-colors mode", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rules = [...css.matchAll(/@media\s*\(forced-colors:\s*active\)\s*\{\s*([^{}]+)\{([^{}]*)\}/g)];
  const rule = rules.find(([, selectors]) => selectors.includes(".chart-history-link:focus-visible") &&
    selectors.includes(".activity-panel .module-link:focus-visible"));
  assert.ok(rule, "both dashboard link types need the forced-color focus treatment");
  assert.match(rule[2], /outline-color:\s*Highlight;/);
  assert.doesNotMatch(rule[2], /forced-color-adjust:\s*none/);
});

test("activating a focused dashboard shortcut moves focus to the destination only once", () => {
  const ui = loadMenu();
  ui.module.focus();
  const before = ui.focusCalls.length;
  const event = ui.module.click();
  assert.equal(event.defaultPrevented, true);
  assert.equal(ui.window.location.hash, "measurements");
  assert.equal(ui.measurements.classList.contains("active"), true);
  assert.deepEqual(ui.focusCalls.slice(before), ["breadcrumb"]);
});

test("API status distinguishes endpoint reachability from confirmed readiness", async () => {
  for (const payload of [{ status: "starting" }, { status: " " }, { status: {} }, {}, null]) {
    const view = loadMenu(undefined, "", async () => payload);
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(view.apiStatus.classList.contains("status-pending"), false);
    assert.equal(view.apiStatus.classList.contains("status-ok"), false);
    assert.equal(view.apiStatus.textContent, "Gotowość niepotwierdzona");
    assert.equal(view.apiSummary.textContent, "Gotowość API niepotwierdzona");
    assert.equal(view.apiSummaryDetail.textContent, "Serwer odpowiada, ale nie zgłasza gotowości.");
  }
  const view = loadMenu(undefined, "", async () => ({ status: "ready" }));
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(view.apiStatus.classList.contains("status-ok"), true);
  assert.equal(view.apiSummary.textContent, "API dostępne");
  assert.equal(view.apiStatus.textContent, "Gotowe");
  assert.equal(view.apiSummaryDetail.textContent, "API zgłosiło gotowość.");
  assert.equal(view.apiDiagnosticDetail.textContent, view.apiSummaryDetail.textContent);
});

test("readiness normalizes exact status tokens without accepting almost-ready text", async () => {
  for (const [status, ready] of [
    ["  ReAdY  ", true], ["\tOK\n", true],
    ["not ready", false], ["ready soon", false], ["okay", false]
  ]) {
    const view = loadMenu(undefined, "#diagnostics", async () => ({ status }));
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(view.apiStatus.textContent, ready ? "Gotowe" : "Gotowość niepotwierdzona", status);
    assert.equal(view.apiSummary.textContent, ready ? "API dostępne" : "Gotowość API niepotwierdzona", status);
    assert.equal(view.apiStatus.classList.contains("status-ok"), ready, status);
    assert.equal(view.reopenApi.getAttribute("aria-disabled"), "false", status);
  }
});

test("failed API diagnostics settle even when the adapter supplies no error details", async () => {
  for (const rejection of [null, undefined, {}, new Error(), { status: 0 }, { status: "503" }]) {
    const view = loadMenu(undefined, "", async () => { throw rejection; });
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(view.apiStatus.classList.contains("status-pending"), false);
    assert.equal(view.apiStatus.classList.contains("status-ok"), false);
    assert.equal(view.apiStatus.classList.contains("status-unavailable"), true);
    assert.equal(view.apiStatus.textContent, "API nieosiągalne");
    assert.equal(view.apiSummary.textContent, "API nieosiągalne");
    assert.equal(view.apiSummaryDetail.textContent, "Nie potwierdzono połączenia z API.");
  }
});


test("API diagnostics allow one manual retry without reloading or moving focus", async () => {
  const turn = () => new Promise(resolve => setImmediate(resolve));
  let calls = 0, finish;
  const ui = loadMenu(undefined, "#diagnostics", async () => {
    calls++;
    if (calls === 1) throw { status: 503, message: "Fikcyjna awaria" };
    return new Promise(resolve => { finish = resolve; });
  });
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const button = html.match(/<button[^>]*id="retryApiStatus"[^>]*>/)?.[0];
  assert.match(button ?? "", /aria-controls="apiStatus apiDiagnosticDetail apiLastCheckTime"/);
  await turn();
  assert.equal(ui.apiStatus.textContent, "Błąd HTTP 503");
  ui.reopenApi.focus();
  ui.reopenApi.click();
  ui.reopenApi.click();
  assert.equal(calls, 2);
  assert.equal(ui.reopenApi.getAttribute("aria-disabled"), "true");
  assert.equal(ui.apiStatus.classList.contains("status-pending"), true);
  assert.equal(ui.apiStatus.classList.contains("status-unavailable"), false);
  assert.equal(ui.apiStatus.title, "");
  finish({ status: "ready" });
  await turn();
  assert.equal(ui.apiStatus.textContent, "Gotowe");
  assert.equal(ui.apiSummary.textContent, "API dostępne");
  assert.equal(ui.reopenApi.getAttribute("aria-disabled"), "false");
  assert.equal(ui.active(), "retryApiStatus");
});


test("diagnostics timestamp records completed checks, not pending or missing clients", async () => {
  const turn = () => new Promise(resolve => setImmediate(resolve));
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  assert.match(html, /<time id="apiLastCheckTime" hidden>/);
  let finish, fail;
  const results = [
    new Promise(resolve => { finish = resolve; }),
    new Promise((resolve, reject) => { fail = reject; }),
  ];
  const ui = loadMenu(undefined, "#diagnostics", () => results.shift());
  const clock = ui.apiLastCheckTime;
  assert.equal(clock.getAttribute("datetime"), undefined);
  finish({ status: "ready" });
  await turn();
  const first = clock.getAttribute("datetime");
  assert.match(first, /^\d{4}-\d{2}-\d{2}T/);
  assert.equal(clock.hidden, false);
  assert.match(clock.textContent, /\d{2}:\d{2}:\d{2}/);
  ui.reopenApi.click();
  assert.equal(clock.getAttribute("datetime"), first);
  fail(new Error("synthetic outage"));
  await turn();
  assert.ok(Date.parse(clock.getAttribute("datetime")) >= Date.parse(first));
  assert.equal(ui.apiStatus.textContent, "API nieosiągalne");
  const noClient = loadMenu();
  assert.equal(noClient.apiLastCheckTime.getAttribute("datetime"), undefined);
});

test("the API retry keeps a visible keyboard outline even while aria-disabled", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/#retryApiStatus:focus-visible\s*\{([^}]+)\}/);
  assert.ok(rule, "the focused retry control needs a theme-aware outline");
  assert.match(rule[1], /outline:\s*2px solid currentColor;/);
  assert.match(rule[1], /outline-offset:\s*2px;/);
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const retry = html.match(/<button[^>]*id="retryApiStatus"[^>]*>/)?.[0];
  assert.ok(retry);
  assert.doesNotMatch(retry, /\sdisabled(?:\s|=|>)/);
});


test("compact retry button can wrap without widening diagnostics and stays easy to target", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/@media\s*\(\s*max-width:\s*700px\s*\)\s*\{\s*#retryApiStatus\s*\{([^}]+)\}/);
  assert.ok(rule, "the retry button needs its own compact layout rule");
  assert.match(rule[1], /min-height:\s*44px(?=\s*[;}]|\s*$)/, "keep a 44px minimum target height");
  assert.match(rule[1], /min-width:\s*0(?=\s*[;}]|\s*$)/, "allow the button to shrink");
  assert.match(rule[1], /max-width:\s*100%(?=\s*[;}]|\s*$)/, "keep it within the panel");
  assert.match(rule[1], /overflow-wrap:\s*anywhere(?=\s*[;}]|\s*$)/, "allow its label to wrap");
});

test("failed API client initialization reports unavailable without breaking navigation", async () => {
  for (const bridge of [{}, { createApiClient() { throw new Error("fictional adapter failure"); } }]) {
    const view = loadMenu(undefined, "", undefined, bridge);
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(view.apiStatus.textContent, "Klient API niedostępny");
    assert.equal(view.apiStatus.classList.contains("status-pending"), false);
    assert.equal(view.apiSummary.textContent, "API niedostępne");
    assert.equal(view.reopenApi.getAttribute("aria-disabled"), "true");
    view.nav.click();
    assert.equal(view.measurements.classList.contains("active"), true);
  }
});


test("API diagnostics show a visible explanation through errors and recovery", async () => {
  const turn = () => new Promise(resolve => setImmediate(resolve));
  let finishRetry;
  const outcomes = [
    () => Promise.reject(Object.assign(new Error("synthetic transport detail"), { status: 503 })),
    () => new Promise(resolve => { finishRetry = resolve; }),
    () => Promise.resolve({ status: "warming" }),
    () => Promise.reject(new Error("synthetic transport detail")),
  ];
  const ui = loadMenu(undefined, "#diagnostics", () => outcomes.shift()());
  await turn();
  assert.match(ui.apiDiagnosticDetail.textContent, /Serwer odpowiedział.*błąd HTTP/);
  assert.doesNotMatch(ui.apiDiagnosticDetail.textContent, /synthetic transport detail/);
  assert.equal(ui.apiSummary.textContent, "Błąd HTTP 503");
  assert.equal(ui.apiSummaryDetail.textContent, ui.apiDiagnosticDetail.textContent);

  ui.reopenApi.click();
  assert.equal(ui.apiDiagnosticDetail.textContent, "Kontrola dostępności usługi.");
  finishRetry({ status: "ready" });
  await turn();
  assert.equal(ui.apiDiagnosticDetail.textContent, "API zgłosiło gotowość.");

  ui.reopenApi.click();
  await turn();
  assert.match(ui.apiDiagnosticDetail.textContent, /odpowiada, ale nie zgłasza gotowości/);

  ui.reopenApi.click();
  await turn();
  assert.match(ui.apiDiagnosticDetail.textContent, /Nie potwierdzono połączenia/);
  assert.equal(ui.apiSummary.textContent, "API nieosiągalne");
  assert.equal(ui.apiSummaryDetail.textContent, ui.apiDiagnosticDetail.textContent);
  assert.equal(loadMenu().apiDiagnosticDetail.textContent, "Nie można załadować klienta API.");

  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  assert.match(html, /<p class="muted" id="apiDiagnosticDetail">Kontrola dostępności usługi\.<\/p>/);
  assert.match(html, /id="retryApiStatus"[^>]*aria-describedby="apiDiagnosticDetail"/);
});


test("history cards wrap long headings and detail text without widening the row", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /\.resource-card\s*>\s*div:first-child\s*\{[^}]*min-width:\s*0(?=\s*[;}])/,
    "the flex content must be allowed to shrink");
  assert.match(css, /\.resource-card\s+h3\s*\{[^}]*overflow-wrap:\s*anywhere(?=\s*[;}])/,
    "a long archive heading must remain readable");
  assert.match(css, /\.resource-card\s+p\s*\{[^}]*overflow-wrap:\s*anywhere(?=\s*[;}])/,
    "a long archive detail must remain readable");
});

test("empty-state title and guidance can wrap inside the panel", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/\.empty-state h2\s*,\s*\.empty-state p\s*\{([^}]+)\}/);
  assert.ok(rule, "the empty-state text needs to stay inside the panel");
  assert.match(rule[1], /max-inline-size:\s*min\(100%,480px\)/);
  assert.match(rule[1], /overflow-wrap:\s*anywhere\b/);
});

test("patient and history refresh controls expose their targets before the results", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const fixtures = [
    ["patients", "refreshPatients", "patientMessage", ["patientRecords"]],
    ["measurements", "refreshMeasurements", "measurementMessage", ["measurementRecords"]],
    ["training", "refreshTraining", "trainingMessage",
      ["trainingSessions", "trainingResults", "gameSessions", "gameResults"]]
  ];
  for (const [page, refreshId, statusId, targets] of fixtures) {
    const section = html.split('<section class="page" id="page-' + page + '"')[1].split("</section>")[0];
    const button = section.match(new RegExp('<button\\b[^>]*\\bid="' + refreshId + '"[^>]*>'))?.[0];
    const status = section.match(new RegExp('<p\\b[^>]*\\bid="' + statusId + '"[^>]*>'))?.[0];
    assert.ok(button && status);
    assert.ok(status.includes('role="status"'));
    assert.equal(section.split('id="' + statusId + '"').length, 2);
    assert.deepEqual(button.match(/\baria-controls="([^"]+)"/)?.[1]?.split(/\s+/), targets);
    for (const target of targets) {
      assert.equal(section.split('id="' + target + '"').length, 2);
      assert.ok(section.indexOf(button) < section.indexOf(status), page);
      assert.ok(section.indexOf(status) < section.indexOf('id="' + target + '"'), target);
    }
  }
});

test("device empty state distinguishes reachable API from a connected sensor", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const devices = html.split('<section class="page" id="page-devices"', 2)[1]?.split("</section>", 1)[0] || "";
  assert.match(devices, /Dostępne API nie oznacza, że czujnik jest podłączony\./);
  assert.match(devices, /Sprawdź połączenie w aplikacji Desktop\./);
});

test("the device shortcut does not advertise hardware controls in WebUI", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const shortcut = html.match(/<a\b(?=[^>]*\bclass="module-link")(?=[^>]*\bdata-open="devices")[^>]*>[\s\S]*?<\/a>/)?.[0];
  assert.ok(shortcut, "dashboard needs a device link");
  assert.ok(shortcut.includes('href="#devices"'));
  assert.ok(shortcut.includes("<small>Obsługa sprzętu w Desktop</small>"));
  const section = html.split('id="page-devices"')[1].split("</section>")[0];
  assert.ok(section.includes("WebUI nie odczytuje stanu sprzętu ani nie steruje portami."));
});

test("the patient records panel is named by its own visible heading", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const section = html.split('id="page-patients"')[1].split("</section>")[0];
  const panel = section.split('<article class="panel" aria-labelledby="patientRecordsTitle">')[1];
  assert.ok(panel && panel.includes('<h2 id="patientRecordsTitle">Karty pacjentów</h2>'));
  assert.ok(panel.includes('id="patientRecords"'));
  assert.equal(section.split('id="patientRecordsTitle"').length, 2);
});

test("the focused destination heading uses a theme-aware visible outline", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rule = css.match(/\.page\s+\.page-heading\s+h1\[tabindex="-1"\]:focus-visible\s*\{([^}]+)\}/);
  assert.ok(rule, "the heading that receives keyboard focus needs a visible outline");
  assert.match(rule[1], /\boutline:\s*2px solid var\(--text\)\s*;/);
  assert.match(rule[1], /\boutline-offset:\s*2px\s*;/);
});

test("diagnostic detail and time stay in wrapping paragraphs of the diagnostics grid", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const panel = html.match(/<article\b[^>]*class="[^"]*\bdiagnostics\b[^"]*"[^>]*>([\s\S]*?)<\/article>/)?.[1];
  assert.ok(panel, "diagnostics panel must be present");
  assert.match(panel, /<p\b[^>]*id="apiDiagnosticDetail"[^>]*>/, "detail uses a wrapping paragraph");
  assert.match(panel, /<p\b[^>]*>\s*<time\b[^>]*id="apiLastCheckTime"[^>]*>[\s\S]*?<\/time>\s*<\/p>/,
    "the last-check element stays inside its paragraph");
  const rule = css.match(/\.diagnostics\s*>\s*p\s*\{([^}]+)\}/);
  assert.match(rule?.[1] ?? "", /min-width:\s*0(?=\s*[;}]|\s*$)/, "allow details to shrink in the grid");
  assert.match(rule?.[1] ?? "", /overflow-wrap:\s*anywhere(?=\s*[;}]|\s*$)/, "allow a long status token to wrap");
});

test("API diagnostics distinguish a rate-limited check and wait for a manual retry", async () => {
  const turn = () => new Promise(resolve => setImmediate(resolve));
  let calls = 0;
  const { createApiClient } = require("./api-client.js");
  const api = createApiClient({ fetchImpl: async () => {
    const throttled = ++calls === 1;
    return {
      ok: !throttled, status: throttled ? 429 : 200,
      text: async () => throttled ? '{"message":"synthetic private transport detail"}' : '{"status":"ready"}'
    };
  } });
  const ui = loadMenu(undefined, "#diagnostics", undefined, { createApiClient: () => api });
  await turn();
  const advice = "Serwer ogranicza liczbę prób. Odczekaj przed ponowieniem kontroli.";
  assert.equal(ui.apiStatus.textContent, "Błąd HTTP 429");
  assert.equal(ui.apiStatus.classList.contains("status-unavailable"), true);
  assert.equal(ui.apiDiagnosticDetail.textContent, advice);
  assert.equal(ui.apiSummaryDetail.textContent, advice);
  assert.equal(ui.reopenApi.getAttribute("aria-disabled"), "false");
  assert.equal(calls, 1);
  ui.reopenApi.click();
  await turn();
  assert.equal(calls, 2);
  assert.equal(ui.apiStatus.textContent, "Gotowe");
  assert.equal(ui.apiDiagnosticDetail.textContent, "API zgłosiło gotowość.");
});

test("diagnostics retry identifies all outputs after the trigger", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const section = html.split('id="page-diagnostics"')[1].split("</section>")[0];
  const button = section.match(/<button[^>]*id="retryApiStatus"[^>]*>/)?.[0];
  assert.ok(button);
  const controlled = ["apiStatus", "apiDiagnosticDetail", "apiLastCheckTime"];
  assert.deepEqual(button.match(/aria-controls="([^"]+)"/)?.[1]?.split(/\s+/), controlled);
  for (const id of controlled) {
    const target = 'id="' + id + '"';
    assert.equal(section.split(target).length, 2);
    assert.ok(section.indexOf(button) < section.indexOf(target), id);
  }
  assert.ok(button.includes('aria-describedby="apiDiagnosticDetail"'));
});

test("dashboard links preserve native modified click and keep focus", () => {
  for (const modifiers of [{ ctrlKey: true }, { metaKey: true },
                           { shiftKey: true }, { altKey: true }, { button: 1 }]) {
    const view = loadMenu();
    view.module.focus();
    const event = view.module.click(modifiers);
    assert.equal(event.defaultPrevented, false);
    assert.equal(view.dashboard.classList.contains("active"), true);
    assert.equal(view.active(), "module");
  }
});

test("native navigation links and scripted routes resolve to the same panel", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const panels = [...html.matchAll(/<section\b[^>]*\bid="page-([^"]+)"/g)].map(match => match[1]);
  assert.ok(panels.length > 1);
  assert.equal(new Set(panels).size, panels.length);
  const regular = [];
  for (const [tag] of html.matchAll(/<a\b[^>]*\bdata-(?:page|open)="[^"]+"[^>]*>/g)) {
    const [, kind, route] = tag.match(/\bdata-(page|open)="([^"]+)"/);
    assert.equal(tag.match(/\bhref="([^"]+)"/)?.[1], "#" + route);
    assert.ok(panels.includes(route), "Link must name an existing panel: " + route);
    if (kind === "page") regular.push(route);
  }
  assert.deepEqual(regular.sort(), panels.sort(), "One sidebar link per panel");
});

test("sidebar workspace links share a group named by the visible label", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const sidebar = html.split('id="sidebar"')[1].split("</nav>")[0];
  assert.equal(sidebar.split('id="workspaceNavigationLabel"').length, 2);
  assert.match(sidebar, /id="workspaceNavigationLabel">PRZESTRZEŃ ROBOCZA<\/div>/);
  const group = sidebar.match(/<div class="navigation" role="group" aria-labelledby="workspaceNavigationLabel">([\s\S]*?)<\/div>/);
  assert.ok(group, "workspace links need the visible group label");
  const pages = [...group[1].matchAll(/data-page="([^"]+)"/g)].map(match => match[1]);
  assert.deepEqual(pages, ["dashboard", "measurements", "patients", "training", "devices", "diagnostics"]);
  assert.match(sidebar.slice(group.index + group[0].length), /data-page="settings"/);
});

test("cached WebUI reconciles a changed fragment before the next hash notification", () => {
  const ui = loadMenu(undefined, "#dashboard");
  ui.module.focus();
  ui.window.location.hash = "#measurements";
  ui.showPage(false);
  assert.equal(ui.dashboard.classList.contains("active"), true);
  ui.showPage(true);
  assert.equal(ui.measurements.classList.contains("active"), true);
  assert.equal(ui.dashboard.classList.contains("active"), false);
  assert.equal(ui.nav.getAttribute("aria-current"), "page");
  assert.equal(ui.title(), "Pomiary | Biofeedback");
  assert.equal(ui.breadcrumb.textContent, "Pomiary");
  assert.equal(ui.active(), "breadcrumb");
  assert.deepEqual(ui.focusCalls, ["module", "breadcrumb"]);
  ui.restore("#measurements");
  assert.deepEqual(ui.focusCalls, ["module", "breadcrumb"]);
});

test("cached route change moves focus from a collapsed menu even without matchMedia", () => {
  const ui = loadMenu(undefined, "#measurements", undefined, undefined, false, false);
  ui.menu.focus();
  ui.menu.click();
  assert.equal(ui.active(), "nav-measurements");
  assert.equal(ui.menu.getAttribute("aria-expanded"), "true");
  ui.window.location.hash = "#dashboard";
  ui.showPage(true);
  assert.equal(ui.dashboard.classList.contains("active"), true);
  assert.equal(ui.nav.getAttribute("aria-current"), undefined);
  assert.equal(ui.breadcrumb.textContent, "Pulpit");
  assert.equal(ui.menu.getAttribute("aria-expanded"), "false");
  assert.equal(ui.active(), "breadcrumb");

  const settledFocus = [...ui.focusCalls];
  ui.restore("#dashboard");
  assert.deepEqual(ui.focusCalls, settledFocus);
});

test("cached WebUI keeps an open compact menu when the route has not changed", () => {
  const ui = loadMenu(undefined, "#measurements");
  ui.menu.focus();
  ui.menu.click();
  assert.equal(ui.sidebar.classList.contains("open"), true);
  ui.showPage(true);
  assert.equal(ui.sidebar.classList.contains("open"), true);
  assert.equal(ui.nav.getAttribute("aria-current"), "page");
  assert.equal(ui.active(), ui.nav.id);
});

test("queued hash notification does not close navigation reopened after cached restoration", () => {
  const ui = loadMenu(undefined, "#dashboard");
  ui.window.location.hash = "#measurements";
  ui.showPage(true);
  ui.menu.focus();
  ui.menu.click();
  const focusCalls = [...ui.focusCalls];
  ui.restore("#measurements");
  assert.equal(ui.sidebar.classList.contains("open"), true);
  assert.equal(ui.menu.getAttribute("aria-expanded"), "true");
  assert.equal(ui.active(), ui.nav.id);
  assert.deepEqual(ui.focusCalls, focusCalls);
});

test("fragment aliases for the dashboard do not close navigation on the same view", () => {
  const ui = loadMenu(undefined, "#dashboard");
  ui.menu.focus();
  ui.menu.click();
  const focused = ui.active();
  ui.restore("#unknown");
  assert.equal(ui.dashboard.classList.contains("active"), true);
  assert.equal(ui.sidebar.classList.contains("open"), true);
  assert.equal(ui.active(), focused);
});

test("queued desktop notification does not close an open compact menu", () => {
  for (const legacyMediaQuery of [false, true]) {
    const view = loadMenu(undefined, "#measurements", undefined, undefined, legacyMediaQuery);
    view.menu.focus();
    view.menu.click();
    view.deliverQueuedViewport(false);
    assert.equal(view.sidebar.classList.contains("open"), true);
    assert.equal(view.menu.getAttribute("aria-expanded"), "true");
    assert.equal(view.active(), view.nav.id);
  }
});

test("queued compact notification does not move focus into a hidden toggle", () => {
  const view = loadMenu(undefined, "#measurements");
  view.viewport(false, false);
  view.nav.focus();
  view.deliverQueuedViewport(true);
  assert.equal(view.active(), view.nav.id);
});

test("confirmed readiness clears only the startup availability warning", async () => {
  const turn = () => new Promise(resolve => setImmediate(resolve));
  let calls = 0;
  let loginAttempts = 0;
  const ui = loadMenu(undefined, "#diagnostics", undefined, {
    createApiClient: () => ({
      async getStatus() {
        calls++;
        if (calls === 1) throw new Error("offline fixture");
        if (calls === 2) return { status: "warming" };
        return { status: "ready" };
      },
      async login() { loginAttempts++; throw new Error("Fikcyjny błąd logowania."); },
    }),
  });
  await turn();
  assert.equal(ui.loginMessage.textContent, "Serwer API jest niedostępny.");
  ui.reopenApi.click();
  await turn();
  assert.equal(ui.loginMessage.textContent, "Serwer API jest niedostępny.");
  ui.reopenApi.click();
  await turn();
  assert.equal(ui.loginMessage.textContent, "");
  await ui.loginForm.submit();
  assert.equal(loginAttempts, 1);
  assert.equal(ui.loginMessage.textContent, "Fikcyjny błąd logowania.");
  ui.reopenApi.click();
  await turn();
  assert.equal(ui.loginMessage.textContent, "Fikcyjny błąd logowania.");
});

test("an unreadable successful API response is not a connection failure", async () => {
  const { createApiClient } = require("./api-client.js");
  for (const status of [200, 206]) {
    const outcomes = [
      { ok: true, status, text: async () => "synthetic non-JSON response" },
      { ok: true, status: 200, text: async () => '{"status":"ready"}' },
    ];
    const api = createApiClient({ fetchImpl: async () => outcomes.shift() });
    const ui = loadMenu(undefined, "#diagnostics", undefined, { createApiClient: () => api });
    await new Promise(resolve => setImmediate(resolve));
    const detail = "Serwer odpowiedział, ale nie odczytano stanu usługi.";
    assert.equal(ui.apiStatus.textContent, "Odpowiedź API nieczytelna");
    assert.equal(ui.apiDiagnosticDetail.textContent, detail);
    assert.equal(ui.apiSummaryDetail.textContent, detail);
    assert.equal(ui.loginMessage.textContent, detail);
    assert.equal(ui.apiStatus.classList.contains("status-unavailable"), true);
    ui.reopenApi.click();
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(ui.apiSummary.textContent, "API dostępne");
    assert.equal(ui.loginMessage.textContent, "");
  }
});

test("session transitions move keyboard focus to the newly visible surface", async () => {
  const empty = async () => ({ items: [] });
  const ui = loadMenu(undefined, "#measurements", undefined, {
    createApiClient: () => ({
      getStatus: async () => ({ status: "ready" }),
      login: async () => {},
      getCurrentUser: async () => ({ username: "synthetic", role: "fixture" }),
      logout: async () => { throw new Error("offline fixture"); },
      listResources: empty, getPatients: empty, getTrainingSessions: empty, getTrainingResults: empty,
      getGameSessions: empty, getGameResults: empty
    })
  });
  ui.appShell.hidden = true;
  ui.loginForm.focus();
  await ui.loginForm.submit();
  assert.equal(ui.authGate.hidden, true);
  assert.equal(ui.appShell.hidden, false);
  assert.equal(ui.active(), ui.breadcrumb.id);
  assert.equal(ui.breadcrumb.textContent, "Pomiary");

  ui.menu.focus();
  ui.menu.click();
  ui.logout.focus();
  await ui.logout.activate();
  assert.equal(ui.appShell.hidden, true);
  assert.equal(ui.authGate.hidden, false);
  assert.equal(ui.sidebar.classList.contains("open"), false);
  assert.equal(ui.menu.getAttribute("aria-expanded"), "false");
  assert.equal(ui.active(), "loginUsername");
});

test("repeated logout activation only closes the current session once", async () => {
  let calls = 0, release;
  let pending = new Promise(resolve => { release = resolve; });
  const ui = loadMenu(undefined, "#measurements", undefined, {
    createApiClient: () => ({
      getStatus: async () => ({ status: "ready" }),
      logout: () => { calls++; return pending; },
    })
  });
  ui.appShell.hidden = false;
  ui.logout.focus();
  const first = ui.logout.activate();
  const duplicate = ui.logout.activate();
  const callCount = calls;
  const marker = ui.logout.getAttribute("aria-disabled");
  const pendingFocus = ui.active();
  release();
  await Promise.all([first, duplicate]);
  assert.equal(callCount, 1);
  assert.equal(marker, "true");
  assert.equal(pendingFocus, "logoutButton");
  assert.equal(ui.authGate.hidden, false);
  assert.equal(ui.appShell.hidden, true);
  assert.deepEqual(ui.focusCalls, ["logoutButton", "loginUsername"]);
  assert.equal(ui.logout.getAttribute("aria-disabled"), undefined);

  await ui.logout.activate();
  assert.equal(calls, 1, "a queued event from the hidden shell cannot close again");
  ui.appShell.hidden = false;
  pending = Promise.resolve();
  await ui.logout.activate();
  assert.equal(calls, 2, "the next visible session can be closed normally");
});


test("repeated login submissions do not overlap and a failed attempt can be retried", async () => {
  const empty = async () => [];
  let calls = 0, rejectFirst;
  const pending = new Promise((_, reject) => { rejectFirst = reject; });
  const ui = loadMenu(undefined, "#measurements", undefined, {
    createApiClient: () => ({
      getStatus: async () => ({ status: "ready" }),
      login: () => ++calls === 1 ? pending : Promise.resolve(),
      getCurrentUser: async () => ({ username: "fixture", role: "fixture" }),
      listResources: empty, getPatients: empty, getTrainingSessions: empty, getTrainingResults: empty,
      getGameSessions: empty, getGameResults: empty
    })
  });
  ui.appShell.hidden = true;
  ui.authGate.hidden = false;
  const first = ui.loginForm.submit();
  const duplicate = ui.loginForm.submit();
  const pendingCalls = calls;
  rejectFirst(new Error("Fikcyjna nieudana próba."));
  await Promise.all([first, duplicate]);
  assert.equal(pendingCalls, 1);
  assert.equal(ui.authGate.hidden, false);
  assert.equal(ui.loginMessage.textContent, "Fikcyjna nieudana próba.");

  await ui.loginForm.submit();
  assert.equal(calls, 2);
  assert.equal(ui.authGate.hidden, true);
  assert.equal(ui.appShell.hidden, false);
  assert.equal(ui.active(), ui.breadcrumb.id);
  await ui.loginForm.submit();
  assert.equal(calls, 2, "a queued event from the hidden form cannot start another login");
});


test("pending login keeps the focused submit button and restores its availability on failure", async () => {
  let reject;
  const pending = new Promise((_, fail) => { reject = fail; });
  const ui = loadMenu(undefined, "#measurements", undefined, {
    createApiClient: () => ({
      getStatus: async () => ({ status: "ready" }),
      login: () => pending,
    })
  });
  ui.appShell.hidden = true;
  ui.authGate.hidden = false;
  ui.loginButton.focus();
  const attempt = ui.loginForm.submit();
  const marker = ui.loginButton.getAttribute("aria-disabled");
  const nativeDisabled = ui.loginButton.disabled;
  const pendingFocus = ui.active();
  reject(new Error("Fikcyjna nieudana próba."));
  await attempt;
  assert.equal(marker, "true");
  assert.notEqual(nativeDisabled, true, "native disabling can remove keyboard focus");
  assert.equal(pendingFocus, "loginButton");
  assert.equal(ui.loginButton.getAttribute("aria-disabled"), undefined);
  assert.equal(ui.active(), "loginButton");
  assert.equal(ui.loginMessage.textContent, "Fikcyjna nieudana próba.");
});

test("API readiness timeout is not labelled unreachable and manual retry still succeeds", async () => {
  let calls = 0;
  const ui = loadMenu(undefined, "#diagnostics", async () => {
    if (++calls === 1) throw { status: 0, code: "REQUEST_TIMEOUT", message: "private fixture detail" };
    return { status: "ready" };
  });
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(ui.apiStatus.textContent, "Przekroczono czas oczekiwania na API");
  assert.equal(ui.apiSummary.textContent, ui.apiStatus.textContent);
  assert.match(ui.apiDiagnosticDetail.textContent, /limicie czasu/);
  assert.doesNotMatch(ui.apiDiagnosticDetail.textContent, /private fixture detail/);
  assert.equal(ui.reopenApi.getAttribute("aria-disabled"), "false");
  assert.equal(ui.loginMessage.textContent, ui.apiDiagnosticDetail.textContent);
  await ui.reopenApi.activate();
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(ui.apiStatus.textContent, "Gotowe");
  assert.equal(ui.loginMessage.textContent, "");
  assert.equal(calls, 2);
});


test("compact menu dismissal after widening never focuses the hidden toggle", () => {
  for (const dismiss of ["Escape", "outside"]) {
    const view = loadMenu();
    view.menu.focus();
    view.menu.click();
    assert.equal(view.active(), "nav-measurements");
    view.viewport(false, false);
    if (dismiss === "Escape") assert.equal(view.key("Escape").defaultPrevented, false);
    else view.clickOutside(view.module);
    assert.equal(view.menu.getAttribute("aria-expanded"), "false");
    assert.equal(view.active(), "nav-measurements");
  }

  const queuedClick = loadMenu();
  queuedClick.menu.focus();
  queuedClick.viewport(false, false);
  queuedClick.menu.click();
  assert.equal(queuedClick.menu.getAttribute("aria-expanded"), "false");
  assert.equal(queuedClick.active(), "breadcrumb");
});


test("dismissal after widening rescues focus from the now hidden menu button", () => {
  for (const dismiss of ["Escape", "outside"]) {
    const view = loadMenu();
    view.menu.click();
    view.focusIn(view.menu);
    view.viewport(false, false);
    if (dismiss === "Escape") assert.equal(view.key("Escape").defaultPrevented, false);
    else view.clickOutside(view.module);
    assert.equal(view.menu.getAttribute("aria-expanded"), "false");
    assert.equal(view.active(), "breadcrumb", dismiss);
    view.deliverQueuedViewport(false);
    assert.deepEqual(view.focusCalls, ["mobileMenu", "breadcrumb"]);
  }
});

test("mobile viewport does not disable or limit zoom below 200 percent", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const viewport = html.match(/<meta\b(?=[^>]*\bname\s*=\s*["']viewport["'])(?=[^>]*\bcontent\s*=\s*(["'])([^>]*?)\1)[^>]*>/gi);
  assert.equal(viewport?.length, 1, "there must be one viewport declaration");
  const content = viewport[0].match(/\bcontent\s*=\s*(["'])([^>]*?)\1/i)[2];
  for (const directive of content.split(/[,;]/)) {
    const [name, value] = directive.trim().toLowerCase().split(/\s*=\s*/, 2);
    if (name === "user-scalable") {
      assert.ok(["yes", "1"].includes(value), "pinch zoom must remain enabled");
    }
    if (name === "maximum-scale") {
      assert.ok(Number.isFinite(Number(value)) && Number(value) >= 2, "zoom must reach 200 percent");
    }
  }
});

test("browser Back after widening preserves focus in the still visible sidebar", () => {
  const view = loadMenu(undefined, "#measurements");
  view.menu.focus();
  view.menu.click();
  assert.equal(view.active(), "nav-measurements");
  view.viewport(false, false);
  view.restore("");
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "nav-measurements");
  view.deliverQueuedViewport(false);
  assert.deepEqual(view.focusCalls, ["mobileMenu", "nav-measurements"]);
});

test("browser Back after widening moves focus away from the hidden mobile toggle", () => {
  for (const open of [false, true]) {
    const view = loadMenu(undefined, "#measurements");
    if (open) view.menu.click();
    view.menu.focus();
    view.viewport(false, false);
    view.restore("");
    assert.equal(view.menu.getAttribute("aria-expanded"), "false");
    assert.equal(view.active(), "breadcrumb");
    view.deliverQueuedViewport(false);
    assert.deepEqual(view.focusCalls, ["mobileMenu", "breadcrumb"]);
  }
});


test("sidebar activation after widening keeps focus in the visible sidebar", () => {
  const view = loadMenu();
  view.menu.focus();
  view.menu.click();
  assert.equal(view.active(), "nav-measurements");
  view.viewport(false, false);
  view.nav.click();
  assert.equal(view.measurements.classList.contains("active"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "nav-measurements");
  view.deliverQueuedViewport(false);
  assert.deepEqual(view.focusCalls, ["mobileMenu", "nav-measurements"]);
});


test("sidebar activation after widening moves focus away from the hidden compact toggle", () => {
  const view = loadMenu();
  view.menu.focus();
  view.viewport(false, false);
  view.nav.click();
  assert.equal(view.measurements.classList.contains("active"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
  view.deliverQueuedViewport(false);
  assert.deepEqual(view.focusCalls, ["mobileMenu", "breadcrumb"]);
});


test("browser Back after narrowing moves focus out of the newly hidden sidebar", () => {
  const view = loadMenu(undefined, "#measurements");
  view.viewport(false);
  view.nav.focus();
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  view.viewport(true, false);
  view.restore("");
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
  view.deliverQueuedViewport(true);
  assert.deepEqual(view.focusCalls, ["nav-measurements", "breadcrumb"]);
});

test("preview distinguishes unknown hardware and session state from disconnection", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const dashboard = html.split('id="page-dashboard"', 2)[1].split('id="page-measurements"', 1)[0];
  const devices = html.split('id="page-devices"', 2)[1].split('id="page-diagnostics"', 1)[0];
  const diagnostics = html.split('id="page-diagnostics"', 2)[1].split('id="page-settings"', 1)[0];
  assert.equal((dashboard.match(/<strong class="metric-value">Nieznany<\/strong>/g) || []).length, 2);
  assert.match(dashboard, /Stan czujnika nie jest odczytywany przez WebUI/);
  assert.match(dashboard, /Stan sesji na żywo nie jest dostępny/);
  assert.match(dashboard, /Bieżący wykres nie jest dostępny w WebUI/);
  assert.match(devices, /<h2>Stan urządzenia nieznany<\/h2>/);
  assert.match(diagnostics, /<b>Urządzenie<\/b><span class="status-pending">Nieznany<\/span>/);
  assert.match(diagnostics, /<b>Strumień pomiarowy<\/b><span class="status-pending">Brak integracji na żywo<\/span>/);
  assert.doesNotMatch(dashboard, />Rozłączono<|>Bezczynny</);
});

test("disabled destructive actions use neutral controls and retain keyboard focus", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const selectors = [...css.matchAll(/\.resource-actions button\.danger([^{]*)\{([^}]+)\}/g)];
  assert.equal(selectors.length, 1);
  assert.match(selectors[0][1], /:not\(:disabled\):not\(\[aria-disabled="true"\]\)/);
  assert.match(selectors[0][2], /color:var\(--danger\)/);
  const disabled = css.match(/button:disabled,button\[aria-disabled="true"\]\s*\{([^}]+)\}/);
  assert.ok(disabled);
  assert.match(disabled[1], /color:var\(--muted\)/);
  assert.match(disabled[1], /background:var\(--surface2\)/);
  assert.match(disabled[1], /cursor:not-allowed/);
  assert.doesNotMatch(disabled[1], /pointer-events|opacity/);
  const locked = css.match(/\.patient-editor (?:input|textarea):read-only,[^{]+\{([^}]+)\}/);
  assert.ok(locked);
  assert.match(locked[1], /cursor:wait/);
  assert.match(css, /button:focus-visible/);
});

test("the devices page heading tells visitors where hardware is managed", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const devices = html.split('id="page-devices"')[1].split("</section>")[0];
  assert.match(devices, /<h1 id="devicesTitle" tabindex="-1">Urządzenia<\/h1><p class="muted">Porty, czujniki i kalibrację obsługuje aplikacja Desktop\.<\/p>/);
});

test("widening relocates focus from the compact dashboard shortcuts", () => {
  const view = loadMenu();
  view.module.focus();
  view.viewport(false);
  assert.equal(view.active(), "nav-measurements");
  view.viewport(true);
  assert.equal(view.active(), "mobileMenu");
});

test("widening gives a hidden dashboard shortcut a heading fallback when its sidebar peer is absent", () => {
  const view = loadMenu(undefined, "#dashboard");
  // A dashboard can still expose a valid route when the sidebar is customized.
  view.nav.dataset.page = "settings";
  view.module.focus();
  const originalHash = view.window.location.hash;
  view.viewport(false);
  assert.equal(view.active(), "breadcrumb");
  assert.equal(view.window.location.hash, originalHash);
  assert.equal(view.dashboard.classList.contains("active"), true);
});

test("compact dashboard shortcuts reserve room for their icons and wrap long labels", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const label = css.match(/\.activity-panel \.module-link > span:nth-child\(2\)\s*\{([^}]+)\}/);
  const icon = css.match(/\.activity-panel \.module-link > \.module-icon\s*\{([^}]+)\}/);
  assert.ok(label, "shortcut labels need a reflow rule");
  assert.match(label[1], /min-width:\s*0\s*;/);
  assert.match(label[1], /overflow-wrap:\s*anywhere\s*;/);
  assert.ok(icon, "shortcut icons need to retain their width");
  assert.match(icon[1], /flex-shrink:\s*0\s*;/);
});

test("dashboard shortcuts appear only where the permanent sidebar is unavailable", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(html, /<nav[^>]*id="quickModules"[^>]*>/);
  assert.match(css, /\.content-grid\s*\{grid-template-columns:1fr\}/);
  assert.match(css, /\.activity-panel\s*\{display:none\}/);
  assert.match(css, /@media\(max-width:700px\)\s*\{\s*\.activity-panel\s*\{display:block\}\s*\}/);
});


test("compact header can grow beyond its usual height when labels wrap", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const compact = css.match(/@media\s*\(max-width:\s*700px\)\s*\{(?:[^{}]|\{[^{}]*\})*?\.topbar\s*\{([^}]+)\}/);
  assert.ok(compact, "find the compact header rule");
  assert.match(compact[1], /(?:^|;)\s*height:\s*auto\s*;/);
  assert.match(compact[1], /(?:^|;)\s*min-height:\s*64px\s*;/);
});

test("compact navigation does not exceed the viewport at high zoom", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /@media\(max-width:700px\)\s*\{\s*\.sidebar\s*\{\s*max-inline-size:\s*100%\s*\}/,
    "The fixed-width overlay must be capped by the available viewport");
});

test("compact topbar controls keep their touch area without flex shrink", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8")
    .replace(/\/\*[\s\S]*?\*\//g, "");
  const compactRules = [];
  for (const media of css.matchAll(/@media\s*\(\s*max-width:\s*700px\s*\)\s*\{/g)) {
    const start = media.index + media[0].length;
    let end = start, depth = 1;
    for (; end < css.length && depth > 0; end++) {
      if (css[end] === "{") depth++;
      if (css[end] === "}") depth--;
    }
    assert.equal(depth, 0, "compact media rule must close");
    const scoped = css.slice(start, end - 1);
    compactRules.push(...scoped.matchAll(/(?:^|})\s*\.icon-button\s*,\s*\.mobile-menu\s*\{([^}]+)\}/g));
  }
  assert.equal(compactRules.length, 1, "mobile menu and theme toggle share one compact size rule");
  const declarations = Object.fromEntries(compactRules[0][1].trim().split(";").filter(Boolean)
    .map(line => line.split(":").map(value => value.trim())));
  assert.equal(declarations.width, "44px");
  assert.equal(declarations.height, "44px");
  assert.equal(declarations["flex-shrink"], "0");
});

test("compact resource forms have readable full-width touch controls", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(css, /\.resource-form select\s*\{margin:0\}/);
  const mobile = css.split("/* Compact form ergonomics */")[1] || "";
  assert.match(mobile, /@media\(max-width:700px\)/);
  assert.match(mobile, /\.resource-form input,\.resource-form select,\.resource-form textarea,\s*\.page input\[type="search"\],\.page select\s*\{[^}]*font-size:16px;[^}]*min-height:44px/);
  assert.match(mobile, /\.resource-form > button\s*\{[^}]*width:100%;[^}]*min-height:44px/);
  assert.match(mobile, /\.resource-actions button\s*\{[^}]*flex:1 1 auto/);
  assert.match(mobile, /\.logout-button\s*\{[^}]*min-height:44px/);
  assert.match(mobile, /\.resource-form textarea:disabled\s*\{[^}]*cursor:not-allowed/);
});


test("a dashboard shortcut with an unknown destination leaves route and focus unchanged", () => {
  const view = loadMenu();
  view.module.focus();
  const originalFocusCalls = [...view.focusCalls];
  const originalHash = view.window.location.hash;
  view.module.dataset.open = "missing-view";
  assert.equal(view.module.click().defaultPrevented, false);
  assert.equal(view.window.location.hash, originalHash);
  assert.equal(view.dashboard.classList.contains("active"), true);
  assert.equal(view.measurements.classList.contains("active"), false);
  assert.equal(view.active(), "module");
  assert.deepEqual(view.focusCalls, originalFocusCalls);
});

test("training history filters have a unique visible group label", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const section = html.slice(html.indexOf('id="page-training"'), html.indexOf('id="page-devices"'));
  const group = section.match(/<div class="panel" role="group" aria-labelledby="trainingHistoryFiltersTitle">([\s\S]*?)<\/div>/);
  assert.ok(group, "history filter controls need a named group");
  assert.match(group[1], /^<h2 id="trainingHistoryFiltersTitle">Filtry historii treningów i gier<\/h2>/);
  assert.equal((html.match(/\bid="trainingHistoryFiltersTitle"/g) || []).length, 1);
  for (const id of ["trainingHistorySearch", "trainingHistoryOrder"]) {
    assert.ok(group[1].includes('for="' + id + '"'));
    assert.ok(group[1].includes('id="' + id + '"'));
  }
  assert.match(group[1], /id="trainingSearchMessage"[^>]+role="status"/);
});

test("diagnostics panel is named by its visible heading without losing retry and status", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const section = html.match(/<section\b[^>]*\bid="page-diagnostics"[^>]*>([\s\S]*?)<\/section>/);
  assert.ok(section);
  const panel = section[1].match(/<article\b[^>]*\baria-labelledby="diagnosticsStatusTitle"[^>]*>([\s\S]*?)<\/article>/);
  assert.ok(panel, "Diagnostics status panel must have an accessible name");
  assert.match(panel[1], /^\s*<h2 id="diagnosticsStatusTitle">Stan usług i integracji<\/h2>/);
  assert.equal((html.match(/\bid="diagnosticsStatusTitle"/g) || []).length, 1);
  assert.match(panel[1], /id="retryApiStatus"[^>]*aria-controls="apiStatus apiDiagnosticDetail apiLastCheckTime"/);
  assert.match(panel[1], /<div role="status" aria-atomic="true">[^]*?id="apiStatus"/);
});

test("a canceled menu toggle preserves compact navigation state and focus", () => {
  const view = loadMenu();
  view.menu.focus();
  const closedFocus = [...view.focusCalls];
  view.menu.click({ defaultPrevented: true });
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.sidebar.classList.contains("open"), false);
  assert.deepEqual(view.focusCalls, closedFocus);

  view.menu.click();
  const openFocus = [...view.focusCalls];
  view.menu.click({ defaultPrevented: true });
  assert.equal(view.menu.getAttribute("aria-expanded"), "true");
  assert.equal(view.sidebar.classList.contains("open"), true);
  assert.deepEqual(view.focusCalls, openFocus);
});



test("training history ordering describes the exception for highest scores", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const order = html.match(/<select\b[^>]*\bid="trainingHistoryOrder"[^>]*>/)?.[0];
  assert.ok(order);
  assert.match(order, /\baria-describedby="trainingHistoryOrderHelp"/);
  assert.match(html, /<p\b[^>]*\bid="trainingHistoryOrderHelp"[^>]*>Sortowanie wyników nie zmienia kolejności sesji treningowych\.<\/p>/);
});

test("WebUI accessibility references identify exactly one element", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const counts = new Map();
  const attributes = /\s(id|aria-controls|aria-describedby|aria-labelledby)\s*=\s*(["'])(.*?)\2/g;
  const references = [];
  for (const [tag] of html.matchAll(/<[a-z][\w-]*\b[^<>]*>/gi)) {
    for (const [, attribute, , value] of tag.matchAll(attributes)) {
      if (attribute === "id") counts.set(value, (counts.get(value) ?? 0) + 1);
      else references.push([attribute, value]);
    }
  }
  assert.ok(references.length > 0, "the page contains accessibility relationships");
  for (const [attribute, value] of references) {
    for (const id of value.trim().split(/\s+/)) {
      assert.equal(counts.get(id), 1, attribute + " must resolve to one #" + id);
    }
  }
});

test("a repeat API check does not retain prior readiness when the service is starting", async () => {
  const turn = () => new Promise(resolve => setImmediate(resolve));
  let finish;
  let calls = 0;
  const ui = loadMenu(undefined, "#diagnostics", () => {
    calls += 1;
    return calls === 1
      ? Promise.resolve({ status: "ready" })
      : new Promise(resolve => { finish = resolve; });
  });
  await turn();
  assert.equal(ui.apiStatus.classList.contains("status-ok"), true);
  ui.reopenApi.click();
  assert.equal(ui.apiStatus.classList.contains("status-pending"), true);
  assert.equal(ui.apiStatus.classList.contains("status-ok"), false, "pending retry must clear old readiness");
  finish({ status: "starting" });
  await turn();
  assert.equal(ui.apiStatus.classList.contains("status-pending"), false);
  assert.equal(ui.apiStatus.classList.contains("status-ok"), false);
  assert.equal(ui.apiSummaryDetail.textContent, "Serwer odpowiada, ale nie zgłasza gotowości.");
  assert.equal(ui.reopenApi.getAttribute("aria-disabled"), "false");
  assert.equal(calls, 2);
});

test("readiness accepts exact status tokens even with whitespace and mixed case", async () => {
  for (const [status, ready] of [[" ReAdY ", true], [" oK ", true], ["not ready", false], ["ready later", false]]) {
    const view = loadMenu(undefined, "#diagnostics", async () => ({ status }));
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(view.apiStatus.classList.contains("status-ok"), ready, status);
    assert.equal(view.apiStatus.classList.contains("status-pending"), false, status);
  }
});

test("compact menu opener has a spoken label and remains outside the collapsible sidebar", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const toggle = html.match(/<button\b[^>]*\bid="mobileMenu"[^>]*>/)?.[0];
  const sidebar = html.match(/<nav\b[^>]*\bid="sidebar"[^>]*>[\s\S]*?<\/nav>/)?.[0];
  assert.ok(toggle && sidebar);
  assert.ok(!sidebar.includes(toggle), "closing navigation must not hide its opener");
  assert.match(toggle, /\baria-label="Menu nawigacji"/);
  assert.doesNotMatch(toggle, /\s(?:hidden|inert|disabled|tabindex)(?=[\s=>])/);
});

test("Back and Forward move focus from the heading reached by Skip to content", () => {
  const view = loadMenu(undefined, "#measurements");
  view.skip.click();
  assert.equal(view.active(), "page-measurements-title");
  const calls = view.focusCalls.length;
  view.restore("#dashboard");
  assert.equal(view.active(), "breadcrumb");
  assert.equal(view.breadcrumb.textContent, "Pulpit");
  assert.equal(view.nav.getAttribute("aria-current"), undefined);
  view.skip.click();
  assert.equal(view.active(), "page-dashboard-title");
  view.restore("#measurements");
  assert.equal(view.active(), "breadcrumb");
  assert.equal(view.breadcrumb.textContent, "Pomiary");
  assert.equal(view.nav.getAttribute("aria-current"), "page");
  assert.deepEqual(view.focusCalls.slice(calls), ["breadcrumb", "page-dashboard-title", "breadcrumb"]);
});


test("compact action buttons can wrap labels without exceeding the row", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const compact = css.split("/* Compact form ergonomics */")[1]?.split("/*")[0] ?? "";
  const rules = compact.match(/\.resource-actions button\s*\{([^}]*)\}/)?.[1] ?? "";
  assert.match(rules, /min-inline-size:\s*0/);
  assert.match(rules, /max-inline-size:\s*100%/);
  assert.match(rules, /overflow-wrap:\s*anywhere/);
  assert.match(css, /\.resource-actions button\s*\{\s*min-height:\s*44px/);
});

test("the patient search names its Escape shortcut without making the hint a live announcement", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const input = html.match(/<input\b[^>]*\bid="patientSearch"[^>]*>/)?.[0];
  const hint = html.match(/(<p\b[^>]*\bid="patientSearchKeyboardHelp"[^>]*>)([^<]+)<\/p>/);
  assert.match(input ?? "", /\baria-describedby="patientSearchKeyboardHelp"/);
  assert.match(input ?? "", /\baria-controls="patientRecords"/);
  assert.match(hint?.[2] ?? "", /Esc czyści filtr bez ponownego pobierania danych/);
  assert.doesNotMatch(hint?.[1] ?? "", /\b(?:aria-live|role)=/);
});

test("toolbar heights are minima so wrapped navigation text can grow", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const rules = [...css.matchAll(/(?:^|[{}])\.topbar\s*\{([^}]+)\}/gm)].map(match => match[1]);
  assert.ok(rules.some(rule => /(?:^|;)\s*min-height:\s*76px(?:;|$)/.test(rule)));
  const compact = rules.find(rule => /margin-bottom:\s*24px/.test(rule));
  assert.match(compact ?? "", /(?:^|;)\s*min-height:\s*64px(?:;|$)/);
  for (const rule of rules) {
    assert.doesNotMatch(rule, /(?:^|;)\s*max-height:/);
    for (const [, value] of rule.matchAll(/(?:^|;)\s*height:\s*([^;]+)/g)) assert.equal(value.trim(), "auto");
  }
});


test("the API retry button uses a system focus color in forced-colors mode", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  assert.match(html, /<button\b[^>]*\bid="retryApiStatus"[^>]*>/);
  assert.match(css, /#retryApiStatus:focus-visible\s*\{\s*outline:\s*2px solid currentColor;/);
  assert.match(css, /@media\s*\(forced-colors:\s*active\)\s*\{\s*#retryApiStatus:focus-visible\s*\{\s*outline-color:\s*Highlight;/);
});


test("compact dashboard shortcuts reserve the icon and allow long labels to wrap", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const shortcuts = html.match(/<nav\b[^>]*id="quickModules"[^>]*>([\s\S]*?)<\/nav>/)?.[1];
  assert.ok(shortcuts);
  const items = [...shortcuts.matchAll(/<a class="module-link"[^>]*>([\s\S]*?)<\/a>/g)];
  assert.ok(items.length > 0);
  for (const [, item] of items) {
    assert.match(item, /^\s*<span class="module-icon[^"]*"[^>]*>[^<]+<\/span>\s*<span><b>/,
      "shortcut label follows its decorative icon");
  }
  const layout = css.match(/\.activity-panel \.module-link > span:nth-child\(2\)\s*\{([^}]+)\}/);
  assert.match(layout?.[1] ?? "", /min-width:\s*0;/);
  assert.match(layout?.[1] ?? "", /overflow-wrap:\s*anywhere;/);
  assert.match(css, /\.activity-panel \.module-icon\s*\{\s*flex-shrink:\s*0;/);
});

test("login form keeps visible input labels and a single error announcement target", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const gate = html.match(/<section\b[^>]*\bid="authGate"[^>]*>[\s\S]*?<\/section>/i)?.[0];
  assert.ok(gate, "login region is present");
  assert.match(gate, /<section\b[^>]*\baria-labelledby="authTitle"/i);
  assert.match(gate, /<h1\b[^>]*\bid="authTitle"[^>]*>\s*Zaloguj się\s*<\/h1>/i);
  const form = gate.match(/<form\b[^>]*\bid="loginForm"[^>]*>[\s\S]*?<\/form>/i)?.[0];
  assert.ok(form, "error and fields belong to the same form");
  for (const [id, label] of [["loginUsername", "Użytkownik"], ["loginPassword", "Hasło"]]) {
    const labels = [...form.matchAll(new RegExp('<label\\b[^>]*\\bfor="' + id + '"[^>]*>([^<]+)<\\/label>', "gi"))];
    const fields = [...html.matchAll(new RegExp('<input\\b[^>]*\\bid="' + id + '"', "gi"))];
    assert.deepEqual(labels.map(match => match[1].trim()), [label]);
    assert.equal(fields.length, 1, id + " must remain a unique input");
  }
  assert.equal([...html.matchAll(/\bid="loginMessage"/g)].length, 1);
  assert.match(form, /<p\b(?=[^>]*\bid="loginMessage")(?=[^>]*\brole="alert")[^>]*>/i);
});

test("compact dashboard shortcuts preserve the same route for native and scripted activation", () => {
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  const quick = html.match(/<nav\b[^>]*\bid="quickModules"[^>]*>([\s\S]*?)<\/nav>/);
  assert.ok(quick, "dashboard navigation region must exist");
  const links = [...quick[1].matchAll(/<a\b[^>]*>/g)].map(([tag]) => tag);
  assert.equal(links.length, 4);
  for (const tag of links) {
    const route = tag.match(/\bdata-open="([^"]+)"/)?.[1];
    const href = tag.match(/\bhref="([^"]+)"/)?.[1];
    assert.ok(route, "a shortcut must have a script route");
    assert.equal(href, "#" + route, "keyboard, modified click and copy link share a destination");
    assert.ok(html.includes('id="page-' + route + '"'), "the target panel must exist");
  }
});

test("custom dashboard controls use the system focus color without changing the normal outline", () => {
  const css = fs.readFileSync(path.join(__dirname, "styles.css"), "utf8");
  const selectors = [
    "#themeToggle:focus-visible",
    ".chart-history-link:focus-visible",
    ".activity-panel .module-link:focus-visible"
  ];
  const zones = [...css.matchAll(/@media\s*\(forced-colors:\s*active\)\s*\{((?:[^{}]|\{[^{}]*\})*)\}/g)];
  const grouped = zones.map(zone => zone[1]).find(zone => selectors.every(selector => zone.includes(selector)));
  assert.ok(grouped, "the theme and both dashboard links need system focus colors");
  assert.match(grouped, /outline-color:\s*Highlight\s*;/);
  for (const selector of selectors) {
    const normal = css.slice(css.indexOf(selector + " {") + selector.length).split("}")[0];
    assert.match(normal, /outline:\s*2px solid (?:var\(--text\)|currentColor)\s*;/);
    assert.match(normal, /outline-offset:\s*2px\s*;/);
  }
});

test("a failed cross-tab preference read preserves visible contrast and keyboard focus until recovery", () => {
  const view = loadMenu("light", "#settings");
  view.theme.focus();
  const focusCalls = [...view.focusCalls];
  const getItem = view.window.localStorage.getItem;
  view.useUnavailableStorage();

  // The event arrives, but the currently saved value cannot be read yet.
  view.receivePreference("biofeedback-theme", "dark");
  assert.equal(view.savedTheme(), "dark");
  assert.equal(view.themeState(), "light");
  assert.equal(view.theme.getAttribute("aria-pressed"), "true");
  assert.equal(view.themeStatus.textContent, "Jasny");
  assert.equal(view.active(), view.theme.id);
  assert.deepEqual([...view.focusCalls], focusCalls);

  view.window.localStorage.getItem = getItem;
  // A queued notification carries the old value. Read current storage.
  view.deliverQueuedPreference("biofeedback-theme", "light");
  assert.equal(view.themeState(), "dark");
  assert.equal(view.theme.getAttribute("aria-pressed"), "false");
  assert.equal(view.themeStatus.textContent, "Ciemny");
  assert.equal(view.active(), view.theme.id);
  assert.deepEqual([...view.focusCalls], focusCalls);
  assert.equal(view.themeWrites(), 0);
});

test("reopening the active route preserves its label without DOM writes", () => {
  const view = loadMenu();
  let value = view.breadcrumb.textContent, writes = 0;
  Object.defineProperty(view.breadcrumb, "textContent", {get: () => value, set: text => { value = text; writes++; }});
  view.menu.click(); view.brand.click();
  assert.equal(view.breadcrumb.textContent, "Pulpit");
  assert.equal(view.title(), "Pulpit | Biofeedback");
  assert.equal(writes, 0);
  assert.equal(view.menu.getAttribute("aria-expanded"), "false");
  assert.equal(view.active(), "breadcrumb");
  view.nav.click();
  assert.equal(view.breadcrumb.textContent, "Pomiary");
  assert.equal(view.title(), "Pomiary | Biofeedback");
  assert.equal(view.nav.getAttribute("aria-current"), "page");
  assert.equal(writes, 1);
  view.nav.click(); assert.equal(writes, 1);
  view.restore(""); assert.equal(view.breadcrumb.textContent, "Pulpit");
  assert.equal(view.title(), "Pulpit | Biofeedback"); assert.equal(writes, 2);
});

test("repeated routes avoid redundant aria-current calls and still restore stale values", () => {
  const view=loadMenu(undefined,"#measurements",undefined,undefined,false,true,true);
  const n=view.nav;
  const set=n.setAttribute,remove=n.removeAttribute;
  let calls=0;
  n.setAttribute=(key,value)=>{if(key==="aria-current")calls++;return set(key,value);};
  n.removeAttribute=key=>{if(key==="aria-current")calls++;return remove(key);};
  view.nav.click();view.restore("#measurements");assert.equal(calls,0);
  set("aria-current","step");view.nav.click();assert.equal(calls,1);assert.equal(n.getAttribute("aria-current"),"page");
  view.restore("");assert.equal(calls,2);assert.equal(n.getAttribute("aria-current"),undefined);
  view.restore("");assert.equal(calls,2);
  view.nav.click();assert.equal(calls,3);assert.equal(n.getAttribute("aria-current"),"page");
});
