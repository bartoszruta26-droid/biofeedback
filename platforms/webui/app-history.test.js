"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

function element() {
  const handlers = {};
  const attributes = new Map(), classes = new Set();
  return {
    children: [], textContent: "", dataset: {},
    classList: {
      toggle(name, force = !classes.has(name)) { if (force) classes.add(name); else classes.delete(name); },
      contains(name) { return classes.has(name); },
      remove(name) { classes.delete(name); },
      add(name) { classes.add(name); }
    },
    setAttribute(name, value) { attributes.set(name, value); },
    getAttribute(name) { return attributes.get(name); },
    removeAttribute(name) { attributes.delete(name); },
    addEventListener(name, fn) { handlers[name] = fn; },
    invoke(name, ...args) { return handlers[name](...args); },
    focus() {},
    open: false, value: "",
    showModal() { this.open = true; },
    close() { this.open = false; handlers.close?.(); },
    replaceChildren(...nodes) { this.children = nodes; },
    append(...nodes) { this.children.push(...nodes); }
  };
}

function page(api, { withSelectors = false, confirm = () => false, withRoutes = false } = {}) {
  const elements = new Map(), windowEvents = {};
  let searchComparisons = 0;
  const routes = withRoutes ? ["patients", "dashboard", "training"].map(name =>
    Object.assign(element(), {id:"page-" + name})) : [];
  const document = {
    documentElement: element(),
    getElementById(id) {
      if (id === "trainingPatient" || id === "gamePatient") {
        if (Array.isArray(withSelectors) ? !withSelectors.includes(id) : !withSelectors) return null;
        if (!elements.has(id)) {
          elements.set(id, {
            children: [], value: "",
            add(option) { this.children.push(option); },
            replaceChildren(...options) { this.children = options; this.value = options[0].value; }
          });
        }
        return elements.get(id);
      }
      if (!elements.has(id)) elements.set(id, element());
      return elements.get(id);
    },
    querySelectorAll(selector) { return selector === ".page" ? routes : []; },
    addEventListener() {},
    createElement() { return element(); }
  };
  const window = {
    location: { hash: withRoutes ? "#patients" : "" },
    addEventListener(name, fn) { windowEvents[name] = fn; }, confirm,
    searchIncludes(text, term) { searchComparisons++; return text.includes(term); },
    BiofeedbackApi: { createApiClient() { return { getStatus: async () => ({ status: "ok" }), ...api }; } }
  };
  // Test-only seam for automatic refreshes (e.g. after a mutation or login).
  // Manual clicks must not launch overlapping requests; internal refreshes
  // still need the generation guards that discard stale completions.
  const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8")
    .replaceAll("row.searchText.includes(term)", "window.searchIncludes(row.searchText, term)")
    .replace('if (order === "result-desc" && id !== "trainingSessions") {\n      const compareResults =',
      'if (order === "result-desc" && id !== "trainingSessions") {\n      window.numericOrderEvaluations = (window.numericOrderEvaluations || 0) + 1;\n      const compareResults =')
    .replace(/\}\)\(\);\s*$/, "window.internalRefresh = { refreshPatients, refreshMeasurements, refreshTraining }; })();");
  vm.runInNewContext(source, {
    document, window, Option: function(text, value) { this.text = text; this.value = String(value); }
  });
  const refresh = () => document.getElementById("refreshTraining").invoke("click");
  const text = (id) => {
    const walk = (n) => [n.textContent, ...n.children.flatMap(walk)].filter(Boolean);
    return walk(document.getElementById(id)).join(" ");
  };
  const refreshMeasurements = () => document.getElementById("refreshMeasurements").invoke("click");
  const attr = (id, name) => document.getElementById(id).getAttribute(name);
  const itemRole = (id, index) => document.getElementById(id).children[index]?.getAttribute('role');
  const refreshPatients = () => document.getElementById("refreshPatients").invoke("click");
  return { refresh, refreshMeasurements, refreshPatients, text, attr, itemRole,
    internalRefresh: window.internalRefresh,
    searchComparisons: () => searchComparisons,
    numericOrderEvaluations: () => window.numericOrderEvaluations || 0,
    logout: () => document.getElementById("logoutButton").invoke("click"),
    navigate: hash => { window.location.hash = hash; windowEvents.hashchange(); },
    select: id => document.getElementById(id) };
}


test("Polish title sorting reuses the collator comparator without changing stable ties", () => {
  const app = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
  const declaration = app.match(/  const \w+ = new Intl\.Collator[^\n]+/)?.[0];
  const orderSource = app.match(/  function orderTrainingRows\(id, rows, order\) \{[\s\S]*?\n  \}/)?.[0];
  assert.ok(declaration && orderSource);
  const getCompare = Object.getOwnPropertyDescriptor(Intl.Collator.prototype, "compare").get;
  let accesses = 0;
  const order = vm.runInNewContext(declaration + "\n" + orderSource + "\norderTrainingRows", {
    Intl: { Collator: function(...options) {
      const collator = new Intl.Collator(...options);
      Object.defineProperty(collator, "compare", { get() {
        accesses++;
        return getCompare.call(collator);
      } });
      return collator;
    } }
  });
  const a = {title:"Łódź 2"}, b = {title:"łódź 2"}, c = {title:"Łódź 10"}, d = {title:"Śnieg"};
  const rows = Object.freeze([d, a, c, b]);
  for (const id of ["trainingResults", "gameSessions"]) {
    assert.deepEqual(Array.from(order(id, rows, "title-asc")), [a, b, c, d]);
  }
  assert.equal(order("trainingResults", rows, "server"), rows);
  assert.deepEqual(Array.from(rows), [d, a, c, b]);
  assert.equal(accesses, 1, "read the bound comparator once, not once per comparison");
});

const failure = () => Promise.reject(new Error("synthetic transport error"));
const empty = async () => ({ items: [] });
const withId = (id) => async () => ({ items: [{ id }] });


test("ASCII search keys skip normalization without changing Polish search", () => {
  const app = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
  const source = app.match(/  function resourceSearchKey\(value\) \{[\s\S]*?\n  \}/)?.[0];
  assert.ok(source);
  const scope = vm.createContext({ calls: 0 });
  vm.runInContext(
    "const originalNormalize = String.prototype.normalize;" +
    "String.prototype.normalize = function(form) { calls++; return originalNormalize.call(this, form); };" +
    source, scope);
  assert.equal(vm.runInContext("resourceSearchKey('  FIXTURE-730\\t ')", scope), "fixture-730");
  assert.equal(scope.calls, 0);
  assert.equal(vm.runInContext("resourceSearchKey('  ŻÓŁĆ i e\\u0301  ')", scope), "zolc i e");
  assert.equal(scope.calls, 1);
});

test("one failed history list does not suppress the other three", async () => {
  const view = page({
    getTrainingSessions: withId("example-session"),
    getTrainingResults: failure,
    getGameSessions: withId("example-game"),
    getGameResults: empty
  });
  await view.refresh();
  assert.match(view.text("trainingSessions"), /example-session/);
  assert.match(view.text("gameSessions"), /example-game/);
  assert.equal(view.text("gameResults"), "Brak zapisanych wyników gier.");
  assert.match(view.text("trainingResults"), /Nie udało się odświeżyć tej listy/);
  assert.doesNotMatch(view.text("trainingResults"), /synthetic transport error/);
  assert.match(view.text("trainingMessage"), /część historii/);
});

test("each empty training history names its own resource and remains a status", async () => {
  const view = page({
    getTrainingSessions: empty, getTrainingResults: empty,
    getGameSessions: empty, getGameResults: empty
  });
  await view.refresh();
  for (const [id, message] of [
    ["trainingSessions", "Brak zapisanych sesji treningowych."],
    ["trainingResults", "Brak zapisanych wyników ćwiczeń."],
    ["gameSessions", "Brak zapisanych sesji gier."],
    ["gameResults", "Brak zapisanych wyników gier."]
  ]) {
    assert.equal(view.text(id), message);
    assert.equal(view.attr(id, "role"), undefined);
    assert.equal(view.attr(id, "aria-labelledby"), undefined);
    assert.equal(view.attr(id, "aria-busy"), "false");
  }
  assert.match(view.text("trainingMessage"), /Brak zapisanych treningów i gier/);
});

test("malformed collection replaces the old label with an unavailable status", async () => {
  let response = { items: [{ id: "previous-example" }] };
  const view = page({
    getTrainingSessions: async () => response, getTrainingResults: empty,
    getGameSessions: empty, getGameResults: empty
  });
  await view.refresh();
  assert.match(view.text("trainingSessions"), /previous-example/);
  response = {};
  await view.refresh();
  assert.doesNotMatch(view.text("trainingSessions"), /previous-example/);
  assert.match(view.text("trainingSessions"), /Nie udało się odświeżyć tej listy/);
});

test("malformed history rows leave later collections available", async () => {
  const view = page({
    getTrainingSessions: async () => ({ items: [null] }),
    getTrainingResults: withId("example-result"),
    getGameSessions: empty, getGameResults: empty
  });
  await view.refresh();
  assert.match(view.text("trainingSessions"), /Nie udało się odświeżyć tej listy/);
  assert.match(view.text("trainingResults"), /example-result/);
});

test("older overlapping refresh cannot replace newer history", async () => {
  let calls = 0, releaseOld;
  const old = new Promise((resolve) => { releaseOld = resolve; });
  const view = page({
    getTrainingSessions: () => (++calls === 1 ? old : withId("latest-example")()),
    getTrainingResults: empty, getGameSessions: empty, getGameResults: empty
  });
  const first = view.refresh();
  await view.internalRefresh.refreshTraining();
  releaseOld({ items: [{ id: "outdated-example" }] });
  await first;
  assert.match(view.text("trainingSessions"), /latest-example/);
  assert.doesNotMatch(view.text("trainingSessions"), /outdated-example/);
});

test("a late failed training read does not replace a successful refresh summary", async () => {
  let rejectOld, calls = 0;
  const old = new Promise((_, reject) => { rejectOld = reject; });
  const view = page({
    getTrainingSessions: () => (++calls === 1 ? old : withId("newest-training")()),
    getTrainingResults: empty, getGameSessions: empty, getGameResults: empty
  });
  const earlier = view.refresh();
  try {
    await view.internalRefresh.refreshTraining();
    const summary = view.text("trainingMessage");
    const visible = view.select("trainingSessions").children[0];
    assert.match(summary, /Pobrane listy: 4\/4/);
    assert.match(summary, /Niepobrane: 0/);
    rejectOld(new Error("synthetic outdated failure"));
    await earlier;
    assert.equal(view.text("trainingMessage"), summary);
    assert.strictEqual(view.select("trainingSessions").children[0], visible);
    assert.match(view.text("trainingSessions"), /newest-training/);
    assert.equal(view.attr("trainingSessions", "aria-busy"), "false");
  } finally {
    rejectOld(new Error("synthetic cleanup"));
    await earlier;
  }
});

test("all failures keep a failure summary and mark every list", async () => {
  const view = page({
    getTrainingSessions: failure, getTrainingResults: failure,
    getGameSessions: failure, getGameResults: failure
  });
  await view.refresh();
  assert.match(view.text("trainingMessage"), /Nie można pobrać historii/);
  for (const id of ["trainingSessions", "trainingResults", "gameSessions", "gameResults"]) {
    assert.match(view.text(id), /Nie udało się odświeżyć tej listy/);
  }
});


test("training history distinguishes missing force from a measured zero", async () => {
  for (const [value, expected] of [[undefined, "brak odczytu"], [null, "brak odczytu"],
      ["12", "brak odczytu"], [Infinity, "brak odczytu"], [0, "0 N"], [12.5, "12.5 N"]]) {
    const view = page({
      getTrainingSessions: empty,
      getTrainingResults: async () => ({ items: [{ id: "synthetic-result",
        maximum_peak_force_n: value }] }),
      getGameSessions: empty, getGameResults: empty
    });
    await view.refresh();
    const text = view.text("trainingResults");
    assert.ok(text.endsWith("Maks. siła: " + expected), text);
  }
});

test("a stale measurement failure cannot discard the current successful list", async () => {
  let rejectOld, calls = 0;
  const old = new Promise((_resolve, reject) => { rejectOld = reject; });
  const view = page({
    listResources: () => (++calls === 1 ? old : withId("current-synthetic-session")())
  });
  const first = view.refreshMeasurements();
  await view.internalRefresh.refreshMeasurements();
  assert.match(view.text("measurementRecords"), /current-synthetic-session/);
  rejectOld(new Error("synthetic transport failure"));
  await first;
  assert.equal(calls, 2);
  assert.match(view.text("measurementRecords"), /current-synthetic-session/);
  assert.match(view.text("measurementMessage"), /Pobrano sesji: 1/);
  assert.equal(view.select("measurementSearch").disabled, false);
  assert.equal(view.attr("measurementRecords", "aria-busy"), "false");
});

test("late measurement response cannot replace the latest measurement list", async () => {
  let calls = 0, releaseOld;
  const old = new Promise((resolve) => { releaseOld = resolve; });
  const view = page({
    listResources: () => (++calls === 1 ? old : withId("latest-measurement")())
  });
  const first = view.refreshMeasurements();
  await view.internalRefresh.refreshMeasurements();
  releaseOld({ items: [{ id: "outdated-measurement" }, { id: "older-record" }] });
  await first;
  assert.match(view.text("measurementRecords"), /latest-measurement/);
  assert.doesNotMatch(view.text("measurementRecords"), /outdated-measurement/);
  assert.match(view.text("measurementMessage"), /Pobrano sesji: 1/);
});

test("late measurement error cannot replace the latest measurement status", async () => {
  let calls = 0, rejectOld;
  const old = new Promise((_, reject) => { rejectOld = reject; });
  const view = page({ listResources: () => (++calls === 1 ? old : empty()) });
  const first = view.refreshMeasurements();
  await view.internalRefresh.refreshMeasurements();
  rejectOld(new Error("synthetic stale error"));
  await first;
  assert.equal(view.text("measurementRecords"), "Brak zapisanych sesji pomiarowych.");
  assert.equal(view.text("measurementMessage"), "Brak zapisanych sesji pomiarowych.");
  assert.doesNotMatch(view.text("measurementMessage"), /synthetic stale error/);
});

test("malformed measurement responses are not reported as an empty history", async () => {
  for (const response of [{}, null, { items: "invalid" }, { items: [{ id: "partial-example" }, null] }]) {
    let calls = 0;
    const view = page({ listResources: () => (++calls === 1 ? withId("prior-example")() : Promise.resolve(response)) });
    await view.refreshMeasurements();
    assert.match(view.text("measurementRecords"), /prior-example/);
    await view.refreshMeasurements();
    assert.match(view.text("measurementRecords"), /Nie udało się odświeżyć tej listy/);
    assert.doesNotMatch(view.text("measurementRecords"), /prior-example|partial-example|Brak zapisanych (?:rekordów|sesji pomiarowych)/);
    assert.match(view.text("measurementMessage"), /Nie można pobrać pomiarów/);
    assert.doesNotMatch(view.text("measurementMessage"), /Pobrano sesji/);
  }
});

test("measurement counts distinguish real zero from unavailable summary values", async () => {
  for (const [sample_count, series, expected] of [
    [0, [], /Próbki: 0 · Serie: 0$/],
    [3, [{}, {}], /Próbki: 3 · Serie: 2$/],
    [null, null, /Próbki: brak danych · Serie: brak danych$/],
    [-1, "wrong-shape", /Próbki: brak danych · Serie: brak danych$/],
    ["12", {}, /Próbki: brak danych · Serie: brak danych$/],
    [2.5, undefined, /Próbki: brak danych · Serie: brak danych$/]
  ]) {
    const view = page({
      listResources: async () => ({ items: [{ id: "synthetic-measurement", sample_count, series }] })
    });
    await view.refreshMeasurements();
    assert.match(view.text("measurementRecords"), expected);
    assert.match(view.text("measurementMessage"), /Pobrano sesji: 1/);
  }
});

test("measurement summaries keep the safe integer boundary without rounding larger counts", async () => {
  const counts = [Number.MAX_SAFE_INTEGER, Number.MAX_SAFE_INTEGER + 1, Number.MAX_SAFE_INTEGER + 2];
  for (const [index, sample_count] of counts.entries()) {
    const view = page({
      listResources: async () => ({ items: [{ id: "synthetic-safe-count", sample_count, series: [] }] })
    });
    await view.refreshMeasurements();
    assert.match(view.text("measurementRecords"),
      index === 0 ? /Próbki: 9007199254740991 · Serie: 0$/ : /Próbki: brak danych · Serie: 0$/);
    assert.equal(view.text("measurementMessage"), "Pobrano sesji: 1");
  }
});

test("measurement search filters returned summaries without extra requests and clears on logout", async () => {
  let calls = 0;
  let load = async () => ({ items: [
    { id: "synthetic-alpha", started_at: "2026-01-03", status: "completed", sample_count: 0 },
    { id: "synthetic-beta", started_at: "2026-01-04", status: "cancelled", sample_count: 7 }
  ] });
  const view = page({
    listResources: () => { calls += 1; return load(); },
    logout: async () => {}
  });
  const search = view.select("measurementSearch");
  const filter = value => { search.value = value; search.invoke("input"); };
  await view.refreshMeasurements();
  assert.equal(search.disabled, false);
  filter("  ALPHA  COMPLETED ");
  assert.match(view.text("measurementRecords"), /2026-01-03/);
  assert.doesNotMatch(view.text("measurementRecords"), /2026-01-04/);
  assert.match(view.text("measurementMessage"), /Widoczne: 1\/2/);
  filter("2026-01-04");
  assert.match(view.text("measurementRecords"), /2026-01-04/);
  filter("no-match");
  assert.match(view.text("measurementRecords"), /Nie znaleziono pasujących sesji/);
  assert.match(view.text("measurementMessage"), /Widoczne: 0\/2/);
  filter("");
  assert.match(view.text("measurementRecords"), /2026-01-03/);
  assert.equal(calls, 1);
  load = failure;
  await view.refreshMeasurements();
  assert.equal(search.disabled, true);
  filter("alpha");
  assert.match(view.text("measurementRecords"), /Nie udało się odświeżyć/);
  await view.logout();
  assert.equal(search.value, "");
  filter("alpha");
  assert.equal(view.text("measurementRecords"), "");
  assert.equal(search.disabled, true);
});

test("filtered measurement refresh distinguishes an empty archive from no matches", async () => {
  let records = [{ id: "fixture-alpha" }];
  let calls = 0;
  const view = page({ listResources: async () => { calls++; return { items: records }; } });
  await view.refreshMeasurements();
  const search = view.select("measurementSearch");
  search.value = "beta";
  search.invoke("input");
  assert.match(view.text("measurementRecords"), /Nie znaleziono pasujących sesji/);
  assert.match(view.text("measurementMessage"), /Widoczne: 0\/1/);
  assert.equal(calls, 1);

  records = [];
  await view.refreshMeasurements();
  assert.equal(view.text("measurementMessage"), "Brak zapisanych sesji pomiarowych.");
  assert.equal(view.text("measurementRecords"), "Brak zapisanych sesji pomiarowych.");
  assert.equal(search.value, "beta");

  records = [{ id: "fixture-beta" }];
  await view.refreshMeasurements();
  assert.match(view.text("measurementRecords"), /fixture-beta/);
  assert.match(view.text("measurementMessage"), /Widoczne: 1\/1/);
  assert.equal(calls, 3);
});

test("equivalent measurement searches keep rows until order or snapshot changes", async () => {
  let items = [
    { id: "Łódź fixture", status: "Match" },
    { id: "Another fixture", status: "Match" }
  ];
  const view = page({ listResources: async () => ({ items }) });
  await view.refreshMeasurements();
  const search = view.select("measurementSearch");
  const rows = view.select("measurementRecords");
  const filter = value => { search.value = value; search.invoke("input"); };
  filter("ŁÓDŹ fixture");
  const first = rows.children[0];
  const message = view.text("measurementMessage");
  assert.match(view.text("measurementRecords"), /Łódź fixture/);
  filter("  lodz   fixture  ");
  assert.equal(rows.children[0], first);
  assert.equal(view.text("measurementMessage"), message);

  const sort = view.select("measurementSort");
  sort.value = "newest";
  sort.invoke("change");
  assert.notEqual(rows.children[0], first);
  items = [{ id: "Łódź fixture new", status: "Match" }];
  await view.refreshMeasurements();
  assert.match(view.text("measurementRecords"), /Łódź fixture new/);
  filter("not-in-fixture");
  assert.match(view.text("measurementRecords"), /Nie znaleziono pasujących sesji/);
});

test("measurement history can be sorted locally and unknown dates stay last", async () => {
  let calls = 0;
  let load = async () => ({ items: [
    { id: "unknown", started_at: "unknown-date" },
    { id: "old", started_at: "2026-01-03T13:00:00+02:00" },
    { id: "new", started_at: "2026-01-03T12:00:00Z" },
    { id: "missing" }
  ] });
  const view = page({ listResources: () => { calls += 1; return load(); }, logout: async () => {} });
  const sort = view.select("measurementSort");
  const order = value => { sort.value = value; sort.invoke("change"); };
  const labels = () => view.select("measurementRecords").children.map(card => card.children[0].children[0].textContent);
  const old = "2026-01-03T13:00:00+02:00", recent = "2026-01-03T12:00:00Z";
  await view.refreshMeasurements();
  assert.equal(sort.disabled, false);
  assert.deepEqual(labels(), ["unknown-date", old, recent, "missing"]);
  order("newest");
  assert.deepEqual(labels(), [recent, old, "unknown-date", "missing"]);
  order("oldest");
  assert.deepEqual(labels(), [old, recent, "unknown-date", "missing"]);
  order("server");
  assert.deepEqual(labels(), ["unknown-date", old, recent, "missing"]);
  assert.equal(calls, 1);
  order("newest");
  load = failure;
  await view.refreshMeasurements();
  assert.equal(sort.disabled, true);
  order("oldest");
  assert.match(view.text("measurementRecords"), /Nie udało się odświeżyć/);
  await view.logout();
  assert.equal(sort.value, "server");
  assert.equal(sort.disabled, true);
});

test("measurement history retains server order for equal instants across offsets", async () => {
  let calls = 0;
  const offset = "2026-01-03T13:00:00+02:00", utc = "2026-01-03T11:00:00Z";
  const later = "2026-01-03T11:01:00Z", unknown = "2026-01-03T10:00:00";
  const view = page({ listResources: async () => {
    calls += 1;
    return { items: [
      { id: "synthetic-unknown-zone", started_at: unknown },
      { id: "synthetic-offset", started_at: offset },
      { id: "synthetic-later", started_at: later },
      { id: "synthetic-utc", started_at: utc }
    ] };
  } });
  await view.refreshMeasurements();
  const sort = view.select("measurementSort");
  const check = (order, expected) => {
    sort.value = order;
    sort.invoke("change");
    const rows = view.select("measurementRecords").children;
    assert.deepEqual(rows.map(card => card.children[0].children[0].textContent), expected);
  };
  check("newest", [later, offset, utc, unknown]);
  check("oldest", [offset, utc, later, unknown]);
  check("server", [unknown, offset, later, utc]);
  assert.equal(calls, 1);
});

test("failed measurement refresh marks old rows unavailable until recovery", async () => {
  let load = withId("previous-measurement");
  const view = page({ listResources: () => load() });
  await view.refreshMeasurements();
  assert.match(view.text("measurementRecords"), /previous-measurement/);
  load = failure;
  await view.refreshMeasurements();
  assert.match(view.text("measurementRecords"), /Nie udało się odświeżyć tej listy/);
  assert.doesNotMatch(view.text("measurementRecords"), /previous-measurement|Brak zapisanych (?:rekordów|sesji pomiarowych)/);
  assert.equal(view.text("measurementMessage"), "Nie można pobrać pomiarów.");
  load = empty;
  await view.refreshMeasurements();
  assert.equal(view.text("measurementRecords"), "Brak zapisanych sesji pomiarowych.");
  assert.equal(view.text("measurementMessage"), "Brak zapisanych sesji pomiarowych.");
});

test("measurement recovery reapplies the existing query and ordering to fresh rows", async () => {
  const old = "2026-01-02T12:00:00Z", recent = "2026-01-03T12:00:00Z";
  let load = withId("fixture-older-cache");
  let calls = 0;
  const view = page({ listResources: () => { calls += 1; return load(); } });
  const search = view.select("measurementSearch"), sort = view.select("measurementSort");
  await view.refreshMeasurements();
  search.value = "fixture";
  search.invoke("input");
  sort.value = "newest";
  sort.invoke("change");

  load = failure;
  await view.refreshMeasurements();
  assert.equal(search.disabled, true);
  assert.equal(sort.disabled, true);
  assert.equal(view.text("measurementMessage"), "Nie można pobrać pomiarów.");
  assert.doesNotMatch(view.text("measurementRecords"), /fixture-older-cache/);

  load = async () => ({ items: [
    { id: "fresh-first", started_at: old, status: "fixture" },
    { id: "hidden-newer", started_at: "2026-01-04T12:00:00Z", status: "other" },
    { id: "fresh-last", started_at: recent, status: "fixture" }
  ] });
  await view.refreshMeasurements();
  assert.equal(search.disabled, false);
  assert.equal(sort.disabled, false);
  assert.equal(search.value, "fixture");
  assert.equal(sort.value, "newest");
  const labels = view.select("measurementRecords").children.map(card => card.children[0].children[0].textContent);
  assert.deepEqual(labels, [recent, old]);
  assert.match(view.text("measurementMessage"), /Widoczne: 2\/3/);
  assert.equal(calls, 3);
});

test("training history search filters available summaries without hiding failures or restoring data after logout", async () => {
  let finishGames;
  let calls = 0;
  const delayedGames = new Promise(resolve => { finishGames = resolve; });
  const read = items => async () => { calls += 1; return { items }; };
  const view = page({
    getTrainingSessions: read([{ id: "synthetic-alpha", status: "completed" }, { id: "synthetic-beta" }]),
    getTrainingResults: read([{ id: "set-a", exercise_name: "Synthetic alpha" }]),
    getGameSessions: failure,
    getGameResults: () => { calls += 1; return delayedGames; },
    logout: async () => {}
  });
  const search = view.select("trainingHistorySearch");
  const filter = value => { search.value = value; search.invoke("input"); };
  const pending = view.refresh();
  try {
    await new Promise(resolve => setImmediate(resolve));
    assert.equal(search.disabled, false);
    filter("  ALPHA  ");
    assert.match(view.text("trainingSessions"), /synthetic-alpha/);
    assert.doesNotMatch(view.text("trainingSessions"), /synthetic-beta/);
    assert.match(view.text("trainingResults"), /Synthetic alpha/);
    assert.match(view.text("gameSessions"), /Nie udało się odświeżyć/);
    assert.match(view.text("gameResults"), /Pobieranie tej listy/);
    assert.match(view.text("trainingSearchMessage"), /Widoczne: 2\/3/);
    assert.equal(calls, 3);
  } finally {
    finishGames({ items: [{ game_id: "synthetic-alpha-game" }, { game_id: "synthetic-other" }] });
    await pending;
  }
  assert.match(view.text("gameResults"), /synthetic-alpha-game/);
  assert.doesNotMatch(view.text("gameResults"), /synthetic-other/);
  assert.match(view.text("trainingSearchMessage"), /Widoczne: 3\/5/);
  filter("no-match");
  assert.match(view.text("trainingSessions"), /Nie znaleziono pasujących rekordów/);
  assert.match(view.text("gameSessions"), /Nie udało się odświeżyć/);
  filter("");
  assert.match(view.text("trainingSessions"), /synthetic-beta/);
  assert.equal(view.text("trainingSearchMessage"), "");
  await view.logout();
  assert.equal(search.value, "");
  assert.equal(search.disabled, true);
  filter("alpha");
  assert.equal(view.text("trainingSessions"), "");
  assert.equal(view.text("trainingSearchMessage"), "");
});

test("available history lists render before a delayed list settles", async () => {
  let finishGames;
  const delayedGames = new Promise((resolve) => { finishGames = resolve; });
  const view = page({
    getTrainingSessions: withId("current-training-example"),
    getTrainingResults: empty,
    getGameSessions: failure,
    getGameResults: () => delayedGames
  });
  const pending = view.refresh();
  try {
    await new Promise((resolve) => setImmediate(resolve));
    assert.match(view.text("trainingSessions"), /current-training-example/);
    assert.equal(view.text("trainingResults"), "Brak zapisanych wyników ćwiczeń.");
    assert.match(view.text("gameSessions"), /Nie udało się odświeżyć tej listy/);
    assert.doesNotMatch(view.text("gameResults"), /Brak zapisanych|Nie udało/);
    assert.match(view.text("trainingMessage"), /Odświeżanie historii/);
  } finally {
    finishGames({ items: [{ id: "latest-game-example" }] });
    await pending;
  }
  assert.match(view.text("gameResults"), /latest-game-example/);
  assert.match(view.text("trainingMessage"), /Odświeżono część historii/);
});

test("completed repetitions distinguish a true zero from missing or invalid values", async () => {
  for (const [value, expected] of [[0, "0"], [3, "3"], [null, "brak danych"],
      [undefined, "brak danych"], ["", "brak danych"], ["3", "brak danych"],
      [false, "brak danych"], [-1, "brak danych"], [2.5, "brak danych"]]) {
    const view = page({
      getTrainingSessions: empty,
      getTrainingResults: async () => ({ items: [{ id: "synthetic-set",
        completed_repetitions: value }] }),
      getGameSessions: empty, getGameResults: empty
    });
    await view.refresh();
    assert.match(view.text("trainingResults"), new RegExp("Powtórzenia: " + expected + " ·"));
  }
});


test("game session and result scores display only finite numeric values", async () => {
  for (const [score, expected] of [[0, "0"], [3, "3"], [2.5, "2.5"], [null, "brak danych"],
      [undefined, "brak danych"], ["", "brak danych"], ["3", "brak danych"],
      [false, "brak danych"], [{}, "brak danych"], [Infinity, "brak danych"]]) {
    const row = async () => ({ items: [{ id: "synthetic-score", score }] });
    const view = page({
      getTrainingSessions: empty, getTrainingResults: empty,
      getGameSessions: row, getGameResults: row
    });
    await view.refresh();
    for (const id of ["gameSessions", "gameResults"]) {
      assert.ok(view.text(id).includes("Wynik: " + expected + " ·"), view.text(id));
    }
  }
});


test("each history list is labelled pending until its own refresh settles", async () => {
  let loadGames = withId("previous-game");
  const view = page({
    getTrainingSessions: withId("training-ready"), getTrainingResults: failure,
    getGameSessions: empty, getGameResults: () => loadGames()
  });
  await view.refresh();
  assert.match(view.text("gameResults"), /previous-game/);
  let finishGames;
  const delayed = new Promise((resolve) => { finishGames = resolve; });
  loadGames = () => delayed;
  const pending = view.refresh();
  try {
    assert.match(view.text("gameResults"), /Pobieranie tej listy/);
    assert.doesNotMatch(view.text("gameResults"), /previous-game/);
    await new Promise((resolve) => setImmediate(resolve));
    assert.match(view.text("trainingSessions"), /training-ready/);
    assert.match(view.text("trainingResults"), /Nie udało się odświeżyć/);
    assert.match(view.text("gameResults"), /Pobieranie tej listy/);
  } finally {
    finishGames({ items: [{ id: "latest-game" }] });
    await pending;
  }
  assert.match(view.text("gameResults"), /latest-game/);
  assert.doesNotMatch(view.text("gameResults"), /Pobieranie/);
});

test("measurement history replaces stale rows with a status until its own refresh settles", async () => {
  let load = withId("previous-measurement");
  const view = page({ listResources: () => load() });
  await view.refreshMeasurements();
  assert.match(view.text("measurementRecords"), /previous-measurement/);
  let finish;
  load = () => new Promise((resolve) => { finish = resolve; });
  const pending = view.refreshMeasurements();
  try {
    assert.match(view.text("measurementRecords"), /Pobieranie listy pomiarów/);
    assert.doesNotMatch(view.text("measurementRecords"), /previous-measurement/);
    assert.match(view.text("measurementMessage"), /Odświeżanie pomiarów/);
  } finally {
    finish({ items: [{ id: "latest-measurement" }] });
    await pending;
  }
  assert.match(view.text("measurementRecords"), /latest-measurement/);
  assert.match(view.text("measurementMessage"), /Pobrano sesji: 1/);
});

test("history summary reports settled lists while an independent request is pending", async () => {
  let finish;
  const delayed = new Promise((resolve) => { finish = resolve; });
  const view = page({
    getTrainingSessions: withId("example-training"), getTrainingResults: failure,
    getGameSessions: empty, getGameResults: () => delayed
  });
  const pending = view.refresh();
  try {
    await new Promise((resolve) => setImmediate(resolve));
    assert.match(view.text("trainingMessage"), /Sprawdzono listy: 3\/4/);
    assert.match(view.text("trainingMessage"), /Niepobrane: 1/);
    assert.match(view.text("gameResults"), /Pobieranie tej listy/);
    assert.match(view.text("trainingMessage"), /Sesje treningowe: 1/);
    assert.match(view.text("trainingMessage"), /Wyniki ćwiczeń: niedostępne/);
    assert.match(view.text("trainingMessage"), /Sesje gier: 0/);
    assert.match(view.text("trainingMessage"), /Wyniki gier: oczekiwanie/);
  } finally {
    finish({ items: [] });
    await pending;
  }
  assert.match(view.text("trainingMessage"), /Odświeżono część historii/);
  assert.match(view.text("trainingMessage"), /Wyniki gier: 0/);
  assert.doesNotMatch(view.text("trainingMessage"), /oczekiwanie/);
});

test("the completed history summary keeps final counts for successful and failed lists", async () => {
  for (const failed of [0, 1, 4]) {
    const loads = Array.from({ length: 4 }, (_, i) => i < failed ? failure : empty);
    const view = page({
      getTrainingSessions: loads[0], getTrainingResults: loads[1],
      getGameSessions: loads[2], getGameResults: loads[3]
    });
    await view.refresh();
    assert.ok(view.text("trainingMessage").includes("Pobrane listy: " + (4 - failed) + "/4."));
    assert.ok(view.text("trainingMessage").includes("Niepobrane: " + failed + "."));
    assert.doesNotMatch(view.text("trainingMessage"), /Odświeżanie historii/);
  }
});

test("history summary distinguishes returned record counts from unavailable lists", async () => {
  const view = page({
    getTrainingSessions: async () => ({ items: [{ id: "one" }, { id: "two" }] }),
    getTrainingResults: failure,
    getGameSessions: empty,
    getGameResults: withId("game-result")
  });
  await view.refresh();
  const status = view.text("trainingMessage");
  assert.match(status, /Sesje treningowe: 2/);
  assert.match(status, /Wyniki ćwiczeń: niedostępne/);
  assert.match(status, /Sesje gier: 0/);
  assert.match(status, /Wyniki gier: 1/);
  assert.match(status, /Niepobrane: 1/);
});

test("training session count distinguishes an empty exercise list from missing details", async () => {
  for (const [exercise_results, expected] of [[[], "0"], [[{}], "1"],
      [null, "brak danych"], [undefined, "brak danych"], [3, "brak danych"]]) {
    const view = page({
      getTrainingSessions: async () => ({ items: [{ id: "synthetic-summary", exercise_results }] }),
      getTrainingResults: empty, getGameSessions: empty, getGameResults: empty
    });
    await view.refresh();
    assert.ok(view.text("trainingSessions").endsWith("Ćwiczenia: " + expected),
      view.text("trainingSessions"));
  }
});

test("each history collection exposes only its own pending state", async () => {
  let finish;
  const late = new Promise((resolve) => { finish = resolve; });
  const view = page({
    getTrainingSessions: withId("example"), getTrainingResults: failure,
    getGameSessions: empty, getGameResults: () => late
  });
  const pending = view.refresh();
  try {
    assert.equal(view.attr("gameResults", "aria-busy"), "true");
    assert.equal(view.attr("trainingResults", "aria-busy"), "true");
    await new Promise((resolve) => setImmediate(resolve));
    for (const id of ["trainingSessions", "trainingResults", "gameSessions"]) {
      assert.equal(view.attr(id, "aria-busy"), "false");
    }
    assert.equal(view.attr("gameResults", "aria-busy"), "true");
    assert.equal(view.attr("trainingMessage", "aria-busy"), undefined);
  } finally {
    finish({ items: [] });
    await pending;
  }
  assert.equal(view.attr("gameResults", "aria-busy"), "false");
});

test("an older history refresh cannot unlock the button while the current refresh is still pending", async () => {
  let settleOlder, settleCurrent, calls = 0;
  const olderRows = new Promise((resolve) => { settleOlder = resolve; });
  const currentRows = new Promise((resolve) => { settleCurrent = resolve; });
  const view = page({
    getTrainingSessions: empty, getTrainingResults: empty, getGameSessions: empty,
    getGameResults: () => (++calls === 1 ? olderRows : currentRows)
  });
  const older = view.refresh();
  const current = view.internalRefresh.refreshTraining();
  try {
    assert.equal(view.attr("refreshTraining", "aria-disabled"), "true");
    settleOlder({ items: [{ id: "outdated-fixture" }] });
    await older;
    assert.equal(view.attr("refreshTraining", "aria-disabled"), "true");
    assert.equal(view.attr("gameResults", "aria-busy"), "true");
    assert.match(view.text("gameResults"), /Pobieranie tej listy/);
    await view.select("refreshTraining").invoke("click");
    assert.equal(calls, 2, "the current refresh blocks another manual read");
  } finally {
    settleOlder({ items: [] });
    settleCurrent({ items: [{ id: "current-fixture" }] });
    await Promise.all([older, current]);
  }
  assert.equal(view.attr("refreshTraining", "aria-disabled"), undefined);
  assert.match(view.text("gameResults"), /current-fixture/);
});

test("measurement date ordering validates each new day and preserves offsets within the same day", async () => {
  const view = page({ listResources: async () => ({ items: [
    { id: "fixture-valid", started_at: "2026-02-28T00:00:00Z" },
    { id: "fixture-invalid-first", started_at: "2026-02-29T04:00:00Z" },
    { id: "fixture-invalid-second", started_at: "2026-02-29T10:00:00Z" },
    { id: "fixture-offset", started_at: "2026-02-28T02:00:00+04:00" },
    { id: "fixture-date-only", started_at: "2026-02-28" },
    { id: "fixture-later", started_at: "2026-03-02T00:00:00Z" }
  ] }) });
  await view.refreshMeasurements();
  const sort = view.select("measurementSort");
  sort.value = "oldest";
  sort.invoke("change");
  const titles = view.select("measurementRecords").children.map(card => card.children[0].children[0].textContent);
  assert.deepEqual(titles, [
    "2026-02-28T02:00:00+04:00", "2026-02-28T00:00:00Z", "2026-02-28",
    "2026-03-02T00:00:00Z", "2026-02-29T04:00:00Z", "2026-02-29T10:00:00Z"
  ]);
});

test("impossible calendar days never sort as normalized measurement dates", async () => {
  const validLeap = "2024-02-29T12:00:00Z";
  const validMarch = "2024-03-01T10:00:00Z";
  const invalidLeap = "2026-02-29T10:00:00Z";
  const invalidDay = "2024-04-31T12:00:00Z";
  let calls = 0;
  const view = page({ listResources: async () => {
    calls += 1;
    return { items: [invalidLeap, validMarch, invalidDay, validLeap]
      .map((started_at, i) => ({ id: "fixture-" + i, started_at })) };
  } });
  await view.refreshMeasurements();
  const sort = view.select("measurementSort");
  const order = value => {
    sort.value = value;
    sort.invoke("change");
    return view.select("measurementRecords").children.map(card => card.children[0].children[0].textContent);
  };
  assert.deepEqual(order("newest"), [validMarch, validLeap, invalidLeap, invalidDay]);
  assert.deepEqual(order("oldest"), [validLeap, validMarch, invalidLeap, invalidDay]);
  assert.equal(calls, 1);
});

test("measurement history busy state follows the current request, not a stale one", async () => {
  let load, finishOld, finishCurrent;
  const old = new Promise((resolve) => { finishOld = resolve; });
  const current = new Promise((resolve) => { finishCurrent = resolve; });
  load = old;
  const view = page({ listResources: () => load });
  const older = view.refreshMeasurements();
  load = current;
  const newer = view.internalRefresh.refreshMeasurements();
  try {
    assert.equal(view.attr("measurementRecords", "aria-busy"), "true");
    finishOld({ items: [] });
    await older;
    assert.equal(view.attr("measurementRecords", "aria-busy"), "true");
    assert.equal(view.attr("measurementMessage", "aria-busy"), undefined);
  } finally {
    finishOld({ items: [] });
    finishCurrent({});
    await Promise.all([older, newer]);
  }
  assert.equal(view.attr("measurementRecords", "aria-busy"), "false");
  assert.match(view.text("measurementRecords"), /Nie udało się odświeżyć/);
});

test("history cards keep a descriptive heading when a record has no title", async () => {
  const view = page({
    getTrainingSessions: withId("example-session"),
    getTrainingResults: async () => ({ items: [{}, { exercise_name: "  " }] }),
    getGameSessions: empty, getGameResults: empty,
    listResources: async () => ({ items: [{ id: 64 }, {}] })
  });
  await view.refresh();
  await view.refreshMeasurements();
  assert.match(view.text("trainingSessions"), /example-session/);
  assert.equal((view.text("trainingResults").match(/Rekord bez tytułu/g) || []).length, 2);
  assert.match(view.text("measurementRecords"), /64/);
  assert.match(view.text("measurementRecords"), /Rekord bez tytułu/);
  assert.match(view.text("measurementMessage"), /Pobrano sesji: 2/);
});


test("history headings use the first usable label when a preferred field is blank", async () => {
  const view = page({
    getTrainingSessions: async () => ({ items: [{ started_at: " ", session_id: "example-session" }] }),
    getTrainingResults: async () => ({ items: [{ exercise_name: " ", id: 64 }] }),
    getGameSessions: async () => ({ items: [{ game_id: 0, id: "secondary-title" }] }),
    getGameResults: empty,
    listResources: async () => ({ items: [{ started_at: " ", session_id: "example-measurement" }] })
  });
  await view.refresh();
  await view.refreshMeasurements();
  assert.match(view.text("trainingSessions"), /example-session/);
  assert.match(view.text("trainingResults"), /64/);
  assert.doesNotMatch(view.text("gameSessions"), /secondary-title/);
  assert.match(view.text("measurementRecords"), /example-measurement/);
});

test("game result lists show zero as a linked session and distinguish missing identifiers", async () => {
  for (const [training_session_id, displayed] of [[0, "0"], ["S-14", "S-14"],
      [" ", "brak danych"], [null, "brak danych"], [false, "brak danych"]]) {
    const view = page({
      getTrainingSessions: empty, getTrainingResults: empty, getGameSessions: empty,
      getGameResults: async () => ({ items: [{ id: "synthetic-game", training_session_id }] })
    });
    await view.refresh();
    assert.ok(view.text("gameResults").endsWith("Sesja treningowa: " + displayed),
      JSON.stringify(view.text("gameResults")));
  }
});

test("history shows only textual status labels without hiding real zero counts", async () => {
  for (const [status, expected] of [["  completed  ", "completed"], [" ", "brak danych"],
      [null, "brak danych"], [{ value: "unknown" }, "brak danych"], [0, "brak danych"]]) {
    const view = page({
      getTrainingSessions: async () => ({ items: [{ id: "synthetic", status, exercise_results: [] }] }),
      getTrainingResults: empty,
      getGameSessions: async () => ({ items: [{ id: "synthetic", status, score: 0 }] }),
      getGameResults: empty,
      listResources: async () => ({ items: [{ id: "synthetic", status, sample_count: 0 }] })
    });
    await view.refresh();
    await view.refreshMeasurements();
    assert.ok(view.text("trainingSessions").includes("Status: " + expected + " · Ćwiczenia: 0"));
    assert.ok(view.text("gameSessions").endsWith("Wynik: 0 · Status: " + expected));
    assert.ok(view.text("measurementRecords").includes("Status: " + expected + " · Próbki: 0"));
  }
});

test("measurement history identifies a valid version and omits malformed labels", async () => {
  for (const [version, expected] of [[0, "Wersja: 0"], [4, "Wersja: 4"],
      [" rev-2 ", "Wersja: rev-2"], ["  ", null], [null, null], [true, null], [{}, null]]) {
    const view = page({
      listResources: async () => ({ items: [{ id: "synthetic", version, sample_count: 0 }] })
    });
    await view.refreshMeasurements();
    const text = view.text("measurementRecords");
    assert.ok(text.includes("Próbki: 0"));
    if (expected !== null) assert.ok(text.endsWith(expected), JSON.stringify(text));
    else assert.doesNotMatch(text, /Wersja:/);
  }
});

test("history labels trim outside whitespace without changing internal spacing or numeric zero", async () => {
  const view = page({
    getTrainingSessions: async () => ({ items: [{ session_id: "  TK  14  " }] }),
    getTrainingResults: empty,
    getGameSessions: async () => ({ items: [{ game_id: 0 }] }),
    getGameResults: async () => ({ items: [{ id: "  item-14  ", training_session_id: "  TK  14  " }] }),
    listResources: async () => ({ items: [{ session_id: "  PM  14  " }] })
  });
  await view.refresh();
  await view.refreshMeasurements();
  assert.ok(view.text("trainingSessions").startsWith("TK  14"));
  assert.ok(view.text("gameSessions").startsWith("0"));
  assert.ok(view.text("gameResults").startsWith("item-14"));
  assert.ok(view.text("gameResults").endsWith("Sesja treningowa: TK  14"));
  assert.ok(view.text("measurementRecords").startsWith("PM  14"));
});


test("measurement history appends bounded batches without changing row order or semantics", async () => {
  const items = Array.from({ length: 257 }, (_, i) => ({ id: "batch-fixture-" + i }));
  const view = page({ listResources: async () => ({ items }) });
  const list = view.select("measurementRecords");
  const calls = [];
  const append = list.append;
  list.append = function (...nodes) {
    calls.push(nodes.length);
    append.apply(this, nodes);
  };
  await view.refreshMeasurements();
  assert.deepEqual(calls, [128, 128, 1]);
  assert.deepEqual(list.children.map(card => card.children[0].children[0].textContent),
    items.map(row => row.id));
  assert.equal(view.attr("measurementRecords", "role"), "list");
  assert.equal(view.attr("measurementRecords", "aria-labelledby"), "measurementRecordsTitle");
  assert.ok(list.children.every(card => card.getAttribute("role") === "listitem"));
  const search = view.select("measurementSearch");
  search.value = "not-in-the-fixture";
  search.invoke("input");
  assert.equal(view.attr("measurementRecords", "role"), undefined);
  assert.equal(view.attr("measurementRecords", "aria-labelledby"), undefined);
  assert.match(view.text("measurementRecords"), /Nie znaleziono pasujących sesji/);
});

test("measurement and training records use list semantics only when records are available", async () => {
  let records = { items: [{ id: "fixture-0" }, { id: "fixture-1" }] };
  const load = async () => {
    if (records === null) throw new Error("synthetic transport error");
    return records;
  };
  const view = page({
    listResources: load, getTrainingSessions: load, getTrainingResults: failure,
    getGameSessions: empty, getGameResults: empty,
  });
  const panels = ["measurementRecords", "trainingSessions"];
  const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");
  for (const id of [...panels, "trainingResults", "gameSessions", "gameResults"]) {
    assert.equal((html.match(new RegExp('<h2 id="' + id + 'Title">', "g")) || []).length, 1);
  }
  const refresh = () => Promise.all([view.refreshMeasurements(), view.refresh()]);
  const running = refresh();
  for (const id of panels) assert.equal(view.attr(id, "role"), undefined);
  await running;
  for (const id of panels) {
    assert.equal(view.attr(id, "role"), "list");
    assert.equal(view.attr(id, "aria-labelledby"), id + "Title");
    assert.equal(view.itemRole(id, 0), "listitem");
    assert.equal(view.itemRole(id, 1), "listitem");
  }
  assert.equal(view.attr("trainingResults", "role"), undefined);
  assert.equal(view.attr("gameSessions", "role"), undefined);

  records = { items: [] };
  const next = refresh();
  for (const id of panels) {
    assert.equal(view.attr(id, "role"), undefined);
    assert.equal(view.itemRole(id, 0), undefined);
  }
  await next;
  for (const id of panels) {
    assert.equal(view.attr(id, "role"), undefined);
    assert.equal(view.text(id), id === "measurementRecords"
      ? "Brak zapisanych sesji pomiarowych." : "Brak zapisanych sesji treningowych.");
    assert.equal(view.attr(id, "aria-labelledby"), undefined);
  }
  records = null;
  await refresh();
  for (const id of panels) {
    assert.equal(view.attr(id, "role"), undefined);
    assert.match(view.text(id), /Nie udało się odświeżyć/);
    assert.equal(view.attr(id, "aria-labelledby"), undefined);
  }
});


test("patient search filters local cards, preserves selection and clears on logout", async () => {
  let reads = 0, load = async () => ({ items: [
    { id: "synthetic-1", firstName: "Łucja", lastName: "Żółć", version: 1 },
    { id: "synthetic-2", firstName: "Anna", lastName: "Test", version: 2 }
  ] });
  const view = page({ getPatients: () => { reads++; return load(); }, logout: async () => {} },
    { withSelectors: true });
  await view.refreshPatients();
  const field = view.select("patientSearch");
  const select = view.select("trainingPatient");
  select.value = "synthetic-2";
  const original = view.select("patientRecords").children[0];
  const filter = value => { field.value = value; field.invoke("input"); };
  assert.equal(field.disabled, false);
  filter("  LUCJA zolc ");
  assert.match(view.text("patientRecords"), /Łucja Żółć/);
  assert.doesNotMatch(view.text("patientRecords"), /Anna/);
  assert.match(view.text("patientSearchMessage"), /1\/2/);
  assert.equal(view.select("patientRecords").children[0], original);
  assert.equal(select.value, "synthetic-2");
  assert.equal(select.children.length, 3);
  filter("  ÓŁĆ ");
  assert.equal(view.select("patientRecords").children[0], original);
  assert.match(view.text("patientSearchMessage"), /1\/2/);
  filter("synthetic");
  assert.equal(view.select("patientRecords").children[0], original);
  assert.equal(view.select("patientRecords").children.length, 2);
  assert.match(view.text("patientSearchMessage"), /2\/2/);
  assert.equal(select.value, "synthetic-2");
  filter("synthetic-2");
  assert.match(view.text("patientRecords"), /Anna/);
  filter("no-match");
  assert.match(view.text("patientRecords"), /Nie znaleziono pasujących kart/);
  assert.equal(view.attr("patientRecords", "role"), undefined);
  let prevented = 0;
  field.invoke("keydown", { key: "Escape", isComposing: false, preventDefault() { prevented++; } });
  assert.equal(prevented, 1);
  assert.equal(field.value, "");
  assert.equal(view.select("patientRecords").children[0], original);
  assert.equal(reads, 1);
  load = failure;
  await view.refreshPatients();
  assert.equal(field.disabled, true);
  filter("lucja");
  assert.match(view.text("patientRecords"), /Nie udało się odświeżyć/);
  await view.logout();
  assert.equal(field.value, "");
  assert.equal(field.disabled, true);
  assert.equal(view.text("patientRecords"), "");
  assert.equal(view.text("patientSearchMessage"), "");
});

test("patient search reattaches large card lists in bounded batches without replacing nodes", async () => {
  const fixtures = Array.from({ length: 257 }, (_, index) => ({
    id: "batch-fixture-" + index,
    firstName: index % 2 === 0 ? "EvenFixture" : "OddFixture",
    version: 1
  }));
  let reads = 0;
  const view = page({ getPatients: async () => { reads++; return { items: fixtures }; } });
  await view.refreshPatients();
  const container = view.select("patientRecords");
  const original = container.children.slice();
  assert.equal(original.length, 257);
  const append = container.append.bind(container);
  const batchSizes = [];
  container.append = (...nodes) => { batchSizes.push(nodes.length); append(...nodes); };
  const search = view.select("patientSearch");
  const checkFilter = (value, expected, batches) => {
    batchSizes.length = 0;
    search.value = value;
    search.invoke("input");
    assert.deepEqual(batchSizes, batches);
    assert.equal(container.children.length, expected.length);
    expected.forEach((card, index) => assert.equal(container.children[index], card));
    assert.equal(view.attr("patientRecords", "role"), "list");
  };
  checkFilter("EvenFixture", original.filter((_, i) => i % 2 === 0), [128, 1]);
  assert.match(view.text("patientSearchMessage"), /129\/257/);
  checkFilter("OddFixture", original.filter((_, i) => i % 2 !== 0), [128]);
  assert.match(view.text("patientSearchMessage"), /128\/257/);
  checkFilter("", original, [128, 128, 1]);
  assert.equal(view.text("patientSearchMessage"), "");
  assert.equal(reads, 1);
});

test("an unreadable patient collection is not an empty or partially loaded list", async () => {
  for (const response of [{}, null, { items: "invalid" }, { items: [{ id: "sample" }, null] }]) {
    const view = page({ getPatients: async () => response });
    await view.refreshPatients();
    assert.match(view.text("patientRecords"), /Nie udało się odświeżyć tej listy/);
    assert.doesNotMatch(view.text("patientRecords"), /Brak kart pacjentów|sample/);
    assert.match(view.text("patientMessage"), /Nie można odczytać listy kart pacjentów/);
  }
});

test("a late history panel does not replace already displayed rows", async () => {
  let finishResults;
  const lateResults = new Promise(resolve => { finishResults = resolve; });
  const view = page({
    getTrainingSessions: withId("first-visible"),
    getTrainingResults: () => lateResults,
    getGameSessions: empty,
    getGameResults: empty
  });
  const refresh = view.refresh();
  try {
    await new Promise(resolve => setImmediate(resolve));
    const rendered = view.select("trainingSessions").children[0];
    assert.match(view.text("trainingSessions"), /first-visible/);
    assert.equal(view.attr("trainingResults", "aria-busy"), "true");

    finishResults({ items: [{ id: "later-result" }] });
    await refresh;
    assert.match(view.text("trainingResults"), /later-result/);
    assert.strictEqual(view.select("trainingSessions").children[0], rendered,
      "a late response for another panel must not replace existing row nodes");
  } finally {
    finishResults({ items: [] });
    await refresh;
  }
});

test("an explicitly empty patient collection still shows a successful zero count", async () => {
  const view = page({ getPatients: empty });
  await view.refreshPatients();
  assert.match(view.text("patientRecords"), /Brak kart pacjentów/);
  assert.match(view.text("patientMessage"), /Pobrano kart: 0/);
});

test("a failed patient refresh does not present previous cards as current", async () => {
  let calls = 0;
  const view = page({
    getPatients: async () => {
      if (++calls === 1) return { items: [{ id: "synthetic-card", version: 1 }] };
      if (calls === 2) throw new Error("synthetic transport detail");
      return { items: [] };
    },
  });
  await view.refreshPatients();
  assert.match(view.text("patientRecords"), /synthetic-card/);
  await view.refreshPatients();
  assert.match(view.text("patientRecords"), /Nie udało się odświeżyć tej listy/);
  assert.doesNotMatch(view.text("patientRecords"), /synthetic-card|Brak kart pacjentów/);
  assert.equal(view.text("patientMessage"), "Nie można pobrać kart pacjentów.");
  await view.refreshPatients();
  assert.match(view.text("patientRecords"), /Brak kart pacjentów/);
  assert.equal(view.text("patientMessage"), "Pobrano kart: 0");
});

test("late patient-list success cannot undo more recent empty result", async () => {
  let calls = 0, releaseOld;
  const old = new Promise((resolve) => { releaseOld = resolve; });
  const view = page({getPatients: () => (++calls === 1 ? old : empty())});
  const first = view.refreshPatients();
  await view.internalRefresh.refreshPatients();
  releaseOld({items: [{id: "stale-synthetic-card", firstName: "Stale fixture", version: 1}]});
  await first;
  assert.match(view.text("patientRecords"), /Brak kart pacjentów/);
  assert.doesNotMatch(view.text("patientRecords"), /stale-synthetic-card/);
  assert.match(view.text("patientMessage"), /Pobrano kart: 0/);
});

test("late patient-list failure cannot hide a recently loaded card", async () => {
  let calls = 0, rejectOld;
  const old = new Promise((_, reject) => { rejectOld = reject; });
  const view = page({getPatients: () => (++calls === 1 ? old : withId("current-synthetic-card")())});
  const first = view.refreshPatients();
  await view.internalRefresh.refreshPatients();
  rejectOld(new Error("synthetic stale error"));
  await first;
  assert.match(view.text("patientRecords"), /current-synthetic-card/);
  assert.match(view.text("patientMessage"), /Pobrano kart: 1/);
});

test("patient-card region stays busy until the current request settles", async () => {
  let calls = 0, releaseOld, rejectCurrent;
  const old = new Promise((resolve) => { releaseOld = resolve; });
  const current = new Promise((_, reject) => { rejectCurrent = reject; });
  const view = page({getPatients: () => (++calls === 1 ? old : calls === 2 ? current : empty())});
  const first = view.refreshPatients();
  assert.equal(view.attr("patientRecords", "aria-busy"), "true");
  const second = view.internalRefresh.refreshPatients();
  releaseOld({items: []});
  await first;
  assert.equal(view.attr("patientRecords", "aria-busy"), "true");
  rejectCurrent(new Error("synthetic transport error"));
  await second;
  assert.equal(view.attr("patientRecords", "aria-busy"), "false");
  assert.match(view.text("patientRecords"), /Nie udało się odświeżyć/);
  const retry = view.refreshPatients();
  assert.equal(view.attr("patientRecords", "aria-busy"), "true");
  await retry;
  assert.equal(view.attr("patientRecords", "aria-busy"), "false");
  assert.match(view.text("patientRecords"), /Brak kart pacjentów/);
});

test("patient cards and both selectors use the same validated request", async () => {
  let calls = 0;
  let items = [{id: 42, firstName: "Synthetic fixture"}];
  const view = page({getPatients: async () => { calls++; return {items}; }}, {withSelectors: true});
  await view.refreshPatients();
  assert.equal(calls, 1);
  assert.match(view.text("patientRecords"), /Synthetic fixture/);
  const names = ["trainingPatient", "gamePatient"];
  for (const id of names) {
    const select = view.select(id);
    assert.deepEqual(select.children.map(option => option.value), ["", "42"]);
    select.value = "42";
  }

  await view.refreshPatients();
  assert.equal(calls, 2);
  assert.deepEqual(names.map(id => view.select(id).value), ["42", "42"]);

  items = [];
  await view.refreshPatients();
  assert.equal(calls, 3);
  assert.match(view.text("patientRecords"), /Brak kart pacjentów/);
  for (const id of names) {
    assert.deepEqual(view.select(id).children.map(option => option.value), [""]);
    assert.equal(view.select(id).value, "");
  }
});


test("refreshing shared selector labels preserves separate selections and option nodes", async () => {
  let items = [
    {id: 42, firstName: "  Synthetic  ", lastName: " Alpha "},
    {id: "fixture-b", firstName: "Fikcyjna", lastName: "Beta"}
  ];
  const view = page({getPatients: async () => ({items})}, {withSelectors: true});
  await view.refreshPatients();
  const training = view.select("trainingPatient");
  const game = view.select("gamePatient");
  assert.notEqual(training.children[1], game.children[1], "options belong to one selector each");
  assert.deepEqual(training.children.map(item => item.text),
    ["Wybierz pacjenta", "Synthetic Alpha · 42", "Fikcyjna Beta · fixture-b"]);
  assert.deepEqual(game.children.map(item => item.text), training.children.map(item => item.text));
  training.value = "42";
  game.value = "fixture-b";
  items = [items[1], items[0]];
  await view.refreshPatients();
  assert.deepEqual(training.children.map(item => item.value), ["", "fixture-b", "42"]);
  assert.deepEqual(game.children.map(item => item.value), ["", "fixture-b", "42"]);
  assert.equal(training.value, "42");
  assert.equal(game.value, "fixture-b");
  items = [items[0]];
  await view.refreshPatients();
  assert.equal(training.value, "");
  assert.equal(game.value, "fixture-b");
});

test("shared patient labels support either selector on its own and no selectors", async () => {
  for (const available of [[], ["trainingPatient"], ["gamePatient"]]) {
    let items = [{id: 42, firstName: "  Synthetic  ", lastName: " Alpha "},
                 {id: "other", firstName: "Fixture"}];
    const view = page({getPatients: async () => ({items})}, {withSelectors: available});
    await view.refreshPatients();
    assert.match(view.text("patientRecords"), /Synthetic Alpha/);
    for (const id of ["trainingPatient", "gamePatient"]) {
      const selector = view.select(id);
      if (!available.includes(id)) {
        assert.equal(selector, null);
        continue;
      }
      assert.deepEqual(selector.children.map(option => option.value), ["", "42", "other"]);
      assert.equal(selector.children[1].text, "Synthetic Alpha · 42");
      selector.value = "42";
    }
    items = [items[1], items[0]];
    await view.refreshPatients();
    for (const id of available) {
      const selector = view.select(id);
      assert.equal(selector.value, "42");
      assert.deepEqual(selector.children.map(option => option.value), ["", "other", "42"]);
    }
    items = [items[0]];
    await view.refreshPatients();
    for (const id of available) {
      assert.equal(view.select(id).value, "");
      assert.deepEqual(view.select(id).children.map(option => option.value), ["", "other"]);
    }
  }
});

test("ambiguous patient identifiers clear cards and selectors until a valid refresh", async () => {
  let response = {items: [{id: 42, firstName: "Synthetic previous fixture"}]};
  const view = page({getPatients: async () => response}, {withSelectors: true});
  const names = ["trainingPatient", "gamePatient"];
  await view.refreshPatients();
  for (const id of names) view.select(id).value = "42";

  for (const invalid of [[{id: 42}, {id: "42"}], [{id: " "}], [{}]]) {
    response = {items: invalid};
    await view.refreshPatients();
    assert.match(view.text("patientMessage"), /Nie można odczytać/);
    assert.doesNotMatch(view.text("patientRecords"), /Synthetic previous fixture|Brak kart pacjentów/);
    for (const id of names) {
      assert.deepEqual(view.select(id).children.map(option => option.value), [""]);
      assert.equal(view.select(id).value, "");
    }
  }
  response = {items: [{id: "new-fixture"}]};
  await view.refreshPatients();
  assert.match(view.text("patientMessage"), /Pobrano kart: 1/);
  for (const id of names) assert.deepEqual(view.select(id).children.map(option => option.value), ["", "new-fixture"]);
});

test("patient selectors do not retain earlier options after transport failure", async () => {
  let reads = 0;
  const view = page({getPatients: async () => {
    if (++reads === 1) return {items: [{id: "previous-fixture"}]};
    throw new Error("synthetic transport detail");
  }}, {withSelectors: true});
  await view.refreshPatients();
  view.select("gamePatient").value = "previous-fixture";
  await view.refreshPatients();
  assert.match(view.text("patientMessage"), /Nie można pobrać/);
  for (const id of ["trainingPatient", "gamePatient"]) {
    assert.deepEqual(view.select(id).children.map(option => option.value), [""]);
    assert.equal(view.select(id).value, "");
  }
});


test("logout clears patient selections and unsaved form drafts", async () => {
  const view = page({getPatients: withId("synthetic-fixture"), logout: async () => {}},
    {withSelectors: true});
  await view.refreshPatients();
  const selectors = ["trainingPatient", "gamePatient"];
  for (const id of selectors) view.select(id).value = "synthetic-fixture";
  const forms = ["patientForm", "trainingEntryForm", "gameEntryForm"];
  const fields = ["patientMedicalHistory", "trainingExercise", "gameExerciseName"];
  fields.forEach(id => { view.select(id).value = "synthetic draft"; });
  forms.forEach((id, i) => { view.select(id).reset = () => { view.select(fields[i]).value = ""; }; });
  await view.logout();
  for (const id of selectors) {
    assert.deepEqual(view.select(id).children.map(option => option.value), [""]);
    assert.equal(view.select(id).value, "");
  }
  for (const id of fields) assert.equal(view.select(id).value, "");
});

test("resetting the session clears history loading attributes independently of pending reads", async () => {
  let finish;
  const waiting = new Promise((resolve) => { finish = resolve; });
  const view = page({
    logout: async () => {},
    listResources: () => waiting,
    getTrainingSessions: () => waiting,
    getTrainingResults: () => waiting,
    getGameSessions: () => waiting,
    getGameResults: () => waiting
  });
  const inFlight = [view.refreshMeasurements(), view.refresh()];
  const panels = ["measurementRecords", "trainingSessions", "trainingResults",
                  "gameSessions", "gameResults"];
  for (const id of panels) assert.equal(view.attr(id, "aria-busy"), "true");
  try {
    await view.logout();
    for (const id of panels) {
      assert.equal(view.attr(id, "aria-busy"), undefined);
      assert.equal(view.attr(id, "aria-labelledby"), undefined);
    }
  } finally {
    finish({items: []});
    await Promise.all(inFlight);
  }
  for (const id of panels) assert.equal(view.attr(id, "aria-busy"), undefined);
});


test("resetting a settled history clears the list's label association", async () => {
  const view = page({listResources: withId("example-session"), logout: async () => {}});
  await view.refreshMeasurements();
  assert.equal(view.attr("measurementRecords", "aria-labelledby"), "measurementRecordsTitle");
  await view.logout();
  assert.equal(view.attr("measurementRecords", "role"), undefined);
  assert.equal(view.attr("measurementRecords", "aria-labelledby"), undefined);
});


test("patient cards retain real version zero and label malformed or absent versions", async () => {
  for (const [version, expected] of [[0, "0"], [4, "4"], [" rev-2 ", "rev-2"],
      [" ", "brak danych"], [null, "brak danych"], [undefined, "brak danych"],
      [true, "brak danych"], [{}, "brak danych"]]) {
    const view = page({ getPatients: async () => ({
      items: [{ id: "synthetic-card-id", firstName: "Synthetic fixture", version }]
    }) });
    await view.refreshPatients();
    assert.match(view.text("patientRecords"), /Synthetic fixture/);
    assert.ok(view.text("patientRecords").includes("Wersja " + expected + " · ID synthetic-card-id"));
    assert.doesNotMatch(view.text("patientRecords"), /undefined|null|\[object Object\]/);
  }
});

test("patient cards form a named list only while current records are available", async () => {
  let response = {items: [{id: "synthetic-1"}, {id: "synthetic-2"}]};
  const view = page({getPatients: async () => response});
  await view.refreshPatients();
  assert.equal(view.attr("patientRecords", "role"), "list");
  assert.equal(view.attr("patientRecords", "aria-labelledby"), "patientRecordsTitle");
  for (const index of [0, 1]) assert.equal(view.itemRole("patientRecords", index), "listitem");

  for (response of [{items: []}, {}]) {
    await view.refreshPatients();
    assert.equal(view.attr("patientRecords", "role"), undefined);
    assert.equal(view.attr("patientRecords", "aria-labelledby"), undefined);
    assert.equal(view.itemRole("patientRecords", 0), undefined);
  }
  response = {items: [{id: "synthetic-3"}]};
  await view.refreshPatients();
  assert.equal(view.attr("patientRecords", "role"), "list");
  assert.equal(view.itemRole("patientRecords", 0), "listitem");
});

test("patient cards and selector labels agree when names are absent or malformed", async () => {
  const view = page({getPatients: async () => ({items: [
    {id: "synthetic-1", firstName: {}, lastName: "  Przykładowa  "},
    {id: "synthetic-2", firstName: true, lastName: "   "},
    {id: "synthetic-3", firstName: "  Jan  ", lastName: " Testowy "},
    {id: "synthetic-4", firstName: "\u00a0Model  Alfa\u00a0", lastName: " \t "},
    {id: "synthetic-5", firstName: "  Łódź\tBeta  ", lastName: "  Test  "},
  ]})}, {withSelectors: true});
  await view.refreshPatients();
  const text = view.text("patientRecords");
  assert.match(text, /Przykładowa/);
  assert.match(text, /Pacjent Wersja/);
  assert.match(text, /Jan Testowy/);
  assert.match(text, /Model  Alfa/);
  assert.match(text, /Łódź\tBeta Test/);
  assert.doesNotMatch(text, /\[object Object\]|\btrue\b/);
  for (const id of ["trainingPatient", "gamePatient"]) {
    assert.deepEqual(view.select(id).children.map(option => option.text), [
      "Wybierz pacjenta", "Przykładowa · synthetic-1", "Pacjent · synthetic-2",
      "Jan Testowy · synthetic-3", "Model  Alfa · synthetic-4", "Łódź\tBeta Test · synthetic-5"
    ]);
  }
});

test("repeated patient card controls have action and record context in their accessible names", async () => {
  const view = page({getPatients: async () => ({items: [
    {id: 42, firstName: "Przykład", lastName: "Testowy"},
    {id: 43, firstName: "Przykład", lastName: "Testowy"},
    {id: "synthetic-blank", firstName: {}},
  ]})});
  await view.refreshPatients();
  const buttons = view.select("patientRecords").children.map(card => card.children[1].children);
  const names = buttons.map(pair => pair.map(button => button.getAttribute("aria-label")));
  assert.deepEqual(buttons.map(pair => pair.map(button => button.textContent)),
    [["Edytuj", "Usuń"], ["Edytuj", "Usuń"], ["Edytuj", "Usuń"]]);
  assert.deepEqual(names, [
    ["Edytuj kartę: Przykład Testowy · ID 42", "Usuń kartę: Przykład Testowy · ID 42"],
    ["Edytuj kartę: Przykład Testowy · ID 43", "Usuń kartę: Przykład Testowy · ID 43"],
    ["Edytuj kartę: Pacjent · ID synthetic-blank", "Usuń kartę: Pacjent · ID synthetic-blank"],
  ]);
});

test("cancelled patient removal names the selected card without deleting it", async () => {
  const prompts = [];
  let deleteCalls = 0;
  let reads = 0;
  const view = page({
    getPatients: async () => {
      reads += 1;
      return {items: [
        {id: 42, firstName: "Przykład", lastName: "Testowy"},
        {id: 43, firstName: "Przykład", lastName: "Testowy"}
      ]};
    },
    deletePatient: async () => { deleteCalls += 1; }
  }, {confirm: (message) => { prompts.push(message); return false; }});
  await view.refreshPatients();
  const button = view.select("patientRecords").children[1].children[1].children[1];
  await button.invoke("click");
  assert.deepEqual(prompts, ["Usunąć kartę pacjenta: Przykład Testowy · ID 43?"]);
  assert.equal(deleteCalls, 0);
  assert.equal(reads, 1);
  assert.equal(view.select("patientRecords").children.length, 2);
});

test("refreshing patient cards shows a pending state before rendering the new list", async () => {
  let calls = 0, release;
  const newer = new Promise((resolve) => { release = resolve; });
  const view = page({getPatients: () => (++calls === 1
    ? Promise.resolve({items: [{id: 42, firstName: "Stara karta testowa"}]})
    : newer)});
  await view.refreshPatients();
  assert.match(view.text("patientRecords"), /Stara karta testowa/);
  const pending = view.refreshPatients();
  assert.equal(view.attr("patientRecords", "aria-busy"), "true");
  assert.equal(view.attr("patientRecords", "role"), undefined);
  assert.match(view.text("patientRecords"), /Pobieranie listy kart/);
  assert.doesNotMatch(view.text("patientRecords"), /Stara karta testowa|Edytuj|Usuń/);
  assert.match(view.text("patientMessage"), /Odświeżanie/);
  release({items: [{id: 43, firstName: "Nowa karta testowa"}]});
  await pending;
  assert.equal(view.attr("patientRecords", "aria-busy"), "false");
  assert.equal(view.attr("patientRecords", "role"), "list");
  assert.match(view.text("patientRecords"), /Nowa karta testowa/);
  assert.match(view.text("patientMessage"), /Pobrano kart: 1/);
});

test("successful deletion does not hide a failed refresh or display earlier cards", async () => {
  let reads = 0, deletes = 0;
  const view = page({
    getPatients: async () => {
      reads += 1;
      if (reads === 2) throw new Error("synthetic transport error");
      return {items: reads === 1 ? [{id: 42, firstName: "Przykładowa karta"}] : []};
    },
    deletePatient: async (id) => { assert.equal(id, 42); deletes += 1; }
  }, {confirm: () => true});
  await view.refreshPatients();
  await view.select("patientRecords").children[0].children[1].children[1].invoke("click");
  assert.equal(deletes, 1);
  assert.match(view.text("patientMessage"), /Karta została usunięta[.] Nie można pobrać kart pacjentów/);
  assert.match(view.text("patientRecords"), /Nie udało się odświeżyć/);
  assert.doesNotMatch(view.text("patientRecords"), /Przykładowa karta/);
  await view.refreshPatients();
  assert.match(view.text("patientMessage"), /^Pobrano kart: 0$/);
});

test("manual patient refresh never inserts the click event into status messages", async () => {
  let release;
  const view = page({getPatients: () => new Promise(resolve => { release = resolve; })});
  const click = {type: "click", toString: () => "[object MouseEvent]"};
  const pending = view.select("refreshPatients").invoke("click", click);
  assert.equal(view.text("patientMessage"), "Odświeżanie kart pacjentów…");
  release({items: []});
  await pending;
  assert.equal(view.text("patientMessage"), "Pobrano kart: 0");
});

test("a pending card deletion blocks another action on the same displayed card", async () => {
  let reject, reads = 0, deletes = 0, confirmations = 0;
  const pendingDelete = new Promise((resolve, fail) => { reject = fail; });
  const view = page({
    getPatients: async () => ({items: ++reads === 1 ? [{id: 42, version: 1}] : []}),
    deletePatient: async (id, version) => {
      assert.equal(id, 42);
      assert.equal(version, 1);
      if (++deletes === 1) return pendingDelete;
    }
  }, {confirm: () => { confirmations += 1; return true; }});
  await view.refreshPatients();
  const [edit, remove] = view.select("patientRecords").children[0].children[1].children;
  const first = remove.invoke("click");
  try {
    await remove.invoke("click");
    assert.equal(deletes, 1);
    assert.equal(confirmations, 1);
    assert.equal(edit.getAttribute("aria-disabled"), "true");
    assert.equal(remove.getAttribute("aria-disabled"), "true");
    assert.notEqual(edit.disabled, true);
    assert.notEqual(remove.disabled, true, "native disabling can move keyboard focus");
    await edit.invoke("click");
  } finally {
    reject(new Error("synthetic transport error"));
    await first;
  }
  assert.equal(edit.getAttribute("aria-disabled"), undefined);
  assert.equal(remove.getAttribute("aria-disabled"), undefined);
  assert.equal(reads, 1);
  await remove.invoke("click");
  assert.equal(deletes, 2);
  assert.equal(reads, 2);
  assert.match(view.text("patientMessage"), /Karta została usunięta/);
});

test("refreshing a patient card keeps its pending action locked", async () => {
  let reject, deletions = 0, approvals = 0;
  const waiting = new Promise((_, fail) => { reject = fail; });
  const view = page({
    getPatients: async () => ({items: [{id: 42, version: 1}, {id: 43, version: 2}]}),
    deletePatient: async (id) => {
      assert.equal(id, 42);
      if (++deletions === 1) return waiting;
    },
  }, {confirm: () => { approvals++; return true; }});
  await view.refreshPatients();
  const original = view.select("patientRecords").children[0].children[1].children[1];
  const pending = original.invoke("click");
  let next;
  try {
    await view.refreshPatients();
    const [replaced, other] = view.select("patientRecords").children;
    next = replaced.children[1].children[1];
    assert.notEqual(next, original);
    assert.equal(next.getAttribute("aria-disabled"), "true");
    assert.equal(other.children[1].children[1].getAttribute("aria-disabled"), undefined);
    await next.invoke("click");
    assert.equal(approvals, 1);
    assert.equal(deletions, 1);
  } finally {
    reject(new Error("synthetic transport error"));
    await pending;
  }
  assert.equal(next.getAttribute("aria-disabled"), undefined);
  await original.invoke("click");
  assert.equal(deletions, 1, "an older, detached button must not start a new change");
  await next.invoke("click");
  assert.equal(deletions, 2);
});

test("manual game entry distinguishes an omitted score from explicit zero", async () => {
  for (const [input, expected] of [["", null], ["   ", null], ["0", 0], ["17", 17]]) {
    const saved = [];
    const view = page({
      createGameSession: async (data) => { saved.push(data.score); return { id: "demo" }; },
      createGameResult: async (data) => { saved.push(data.score); return { id: "demo-result" }; },
      getTrainingSessions: empty, getTrainingResults: empty,
      getGameSessions: empty, getGameResults: empty
    }, { withSelectors: true });
    view.select("gamePatient").value = "demo";
    view.select("gameIdentifier").value = "demo-game";
    view.select("gameExerciseName").value = "";
    view.select("gameScore").value = input;
    view.select("gameEntryForm").reset = () => {};
    await view.select("gameEntryForm").invoke("submit", { preventDefault() {} });
    assert.deepEqual(saved, expected === null ? [] : [expected, expected], JSON.stringify(input));
    assert.equal(view.select("saveGameEntry").disabled, false);
    assert.match(view.text("trainingMessage"), expected === null ? /Sprawdź.*wynik/ : /zostały zapisane/);
  }
});

test("manual training entry distinguishes omitted counts from explicit zeros", async () => {
  for (const [series, repetitions, expected] of [
    ["", "0", []], ["0", "", []], ["  ", "2", []], ["1", "  ", []],
    ["0", "0", [[0, 0], [0, 0]]], ["1", "2", [[1, 2], [1, 2]]],
    ["9007199254740993", "2", []], ["2", "9007199254740993", []]
  ]) {
    const saved = [];
    const counts = data => [data.completed_series, data.completed_repetitions];
    const view = page({
      createTrainingSession: async data => {
        saved.push(counts(data.exercise_results[0]));
        return { id: "demo-session" };
      },
      createTrainingResult: async data => { saved.push(counts(data)); return { id: "demo-result" }; },
      getTrainingSessions: empty, getTrainingResults: empty,
      getGameSessions: empty, getGameResults: empty
    }, { withSelectors: true });
    view.select("trainingPatient").value = "demo";
    view.select("trainingExercise").value = "demo-exercise";
    view.select("trainingSeries").value = series;
    view.select("trainingRepetitions").value = repetitions;
    view.select("trainingTargetForce").value = "";
    view.select("trainingEntryForm").reset = () => {};
    await view.select("trainingEntryForm").invoke("submit", { preventDefault() {} });
    assert.deepEqual(saved, expected, JSON.stringify([series, repetitions]));
    assert.equal(view.select("saveTrainingEntry").disabled, false);
    assert.match(view.text("trainingMessage"), expected.length ? /zostały zapisane/ : /Sprawdź.*wartości/);
  }
});

// A pending manual write must reject another submit event even if the event
// reaches the form independently of the disabled submit button.
test("pending manual entries cannot start duplicate writes", async () => {
  const cases = [
    { form: "patientForm", button: "savePatientButton", start: "createPatient",
      fields: { patientFirstName: "Synthetic", patientLastName: "Fixture",
        patientPesel: "fixture", patientMedicalHistory: "" } },
    { form: "trainingEntryForm", button: "saveTrainingEntry", start: "createTrainingSession",
      fields: { trainingPatient: "demo", trainingExercise: "exercise",
        trainingSeries: "1", trainingRepetitions: "2", trainingTargetForce: "" } },
    { form: "gameEntryForm", button: "saveGameEntry", start: "createGameSession",
      fields: { gamePatient: "demo", gameIdentifier: "game",
        gameExerciseName: "", gameScore: "0" } }
  ];
  for (const fixture of cases) {
    let calls = 0;
    let release;
    const pending = new Promise(resolve => { release = resolve; });
    const view = page({
      [fixture.start]: async () => { ++calls; return pending; },
      createTrainingResult: async () => ({id:"demo-result"}), createGameResult: async () => ({id:"demo-result"}),
      getPatients: empty, getTrainingSessions: empty, getTrainingResults: empty,
      getGameSessions: empty, getGameResults: empty
    }, { withSelectors: true });
    for (const [id, value] of Object.entries(fixture.fields)) view.select(id).value = value;
    const form = view.select(fixture.form);
    form.reset = () => {};
    const event = { preventDefault() {} };
    const first = form.invoke("submit", event);
    assert.equal(view.select(fixture.button).disabled, true, fixture.form);
    const duplicate = form.invoke("submit", event);
    const observedCalls = calls;
    release({ id: "synthetic-session" });
    await Promise.all([first, duplicate]);
    assert.equal(observedCalls, 1, fixture.form + ": duplicate submit started another write");
    assert.equal(view.select(fixture.button).disabled, false, fixture.form);
    await form.invoke("submit", event);
    assert.equal(calls, 2, fixture.form + ": subsequent intentional submit must work");
  }
});

test("logout retires pending manual entries and prevents their late UI updates", async () => {
  const cases = [
    {form: "patientForm", button: "savePatientButton", start: "createPatient",
      message: "patientMessage", fields: {patientFirstName: "Synthetic",
        patientLastName: "Fixture", patientPesel: "fixture", patientMedicalHistory: ""}},
    {form: "trainingEntryForm", button: "saveTrainingEntry", start: "createTrainingSession",
      message: "trainingMessage", fields: {trainingPatient: "demo", trainingExercise: "exercise",
        trainingSeries: "1", trainingRepetitions: "2", trainingTargetForce: ""}},
    {form: "gameEntryForm", button: "saveGameEntry", start: "createGameSession",
      message: "trainingMessage", fields: {gamePatient: "demo", gameIdentifier: "game",
        gameExerciseName: "", gameScore: "0"}}
  ];
  for (const fixture of cases) {
    for (const rejected of [false, true]) {
      let resolveWrite, rejectWrite, followups = 0, refreshes = 0, resets = 0;
      const waiting = new Promise((resolve, reject) => {
        resolveWrite = resolve; rejectWrite = reject;
      });
      const read = async () => { ++refreshes; return {items: []}; };
      const view = page({
        [fixture.start]: () => waiting,
        createTrainingResult: async () => { ++followups; },
        createGameResult: async () => { ++followups; },
        getPatients: read, getTrainingSessions: read, getTrainingResults: read,
        getGameSessions: read, getGameResults: read, logout: async () => {}
      }, {withSelectors: true});
      for (const [id, value] of Object.entries(fixture.fields)) view.select(id).value = value;
      const form = view.select(fixture.form);
      form.reset = () => { ++resets; };
      const pending = form.invoke("submit", {preventDefault() {}});
      await view.logout();
      const enabledAtLogout = !view.select(fixture.button).disabled;
      const resetCountAtLogout = resets;
      if (rejected) rejectWrite(new Error("synthetic delayed failure"));
      else resolveWrite({id: "synthetic-session"});
      await pending;
      assert.equal(followups, 0, fixture.form + ": late follow-up write");
      assert.equal(refreshes, 0, fixture.form + ": late refresh");
      assert.equal(resets, resetCountAtLogout, fixture.form + ": late reset");
      assert.equal(view.text(fixture.message), "", fixture.form + ": late notice");
      assert.equal(enabledAtLogout, true, fixture.form + ": pending control not retired");
    }
  }
});

test("nested history lists with placeholders do not report fabricated counts", async () => {
  for (const [nested, expected] of [[[], "0"], [[{}], "1"], [[{}, {}], "2"],
      [[null], "brak danych"], [[{}, null], "brak danych"],
      [[7], "brak danych"], [[["item"]], "brak danych"], [["item"], "brak danych"]]) {
    const view = page({
      listResources: async () => ({ items: [{ id: "synthetic-measurement", sample_count: 7, series: nested }] }),
      getTrainingSessions: async () => ({ items: [{ id: "synthetic-session", exercise_results: nested }] }),
      getTrainingResults: empty, getGameSessions: empty, getGameResults: empty
    });
    await Promise.all([view.refreshMeasurements(), view.refresh()]);
    assert.match(view.text("measurementRecords"), /synthetic-measurement/);
    assert.ok(view.text("measurementRecords").endsWith("Próbki: 7 · Serie: " + expected));
    assert.match(view.text("trainingSessions"), /synthetic-session/);
    assert.ok(view.text("trainingSessions").endsWith("Ćwiczenia: " + expected));
  }
});

test("Escape clears only the active history search without fetching again", async () => {
  let measurementReads = 0, trainingReads = 0;
  const items = { items: [{ id: "synthetic-alpha" }, { id: "synthetic-beta" }] };
  const view = page({
    listResources: async () => { measurementReads += 1; return items; },
    getTrainingSessions: async () => { trainingReads += 1; return items; },
    getTrainingResults: empty, getGameSessions: empty, getGameResults: empty,
    logout: async () => {}
  });
  await view.refreshMeasurements();
  await view.refresh();
  const measurement = view.select("measurementSearch");
  const training = view.select("trainingHistorySearch");
  for (const field of [measurement, training]) {
    field.value = "alpha";
    field.invoke("input");
  }
  let prevented = 0;
  const key = (field, name, composing = false) => field.invoke("keydown", {
    key: name, isComposing: composing, preventDefault() { prevented += 1; }
  });
  key(measurement, "Enter");
  key(measurement, "Escape", true);
  assert.equal(measurement.value, "alpha");
  assert.equal(prevented, 0);
  key(measurement, "Escape");
  assert.equal(measurement.value, "");
  assert.match(view.text("measurementRecords"), /synthetic-beta/);
  assert.equal(training.value, "alpha");
  assert.doesNotMatch(view.text("trainingSessions"), /synthetic-beta/);
  key(training, "Escape");
  assert.equal(training.value, "");
  assert.match(view.text("trainingSessions"), /synthetic-beta/);
  key(training, "Escape");
  assert.equal(prevented, 2);
  assert.equal(measurementReads, 1);
  assert.equal(trainingReads, 1);
  await view.logout();
  assert.equal(measurement.disabled, true);
  assert.equal(training.disabled, true);
  key(training, "Escape");
  assert.equal(prevented, 2);
});

test("an Escape already handled upstream preserves the current search and its results", async () => {
  let reads = 0;
  const view = page({
    listResources: async () => {
      reads += 1;
      return { items: [{ id: "synthetic-alpha" }, { id: "synthetic-beta" }] };
    }
  });
  await view.refreshMeasurements();
  const search = view.select("measurementSearch");
  search.value = "alpha";
  search.invoke("input");
  let cancelledAgain = false;
  search.invoke("keydown", {
    key: "Escape", defaultPrevented: true,
    preventDefault() { cancelledAgain = true; }
  });
  assert.equal(search.value, "alpha");
  assert.equal(cancelledAgain, false);
  assert.match(view.text("measurementRecords"), /synthetic-alpha/);
  assert.doesNotMatch(view.text("measurementRecords"), /synthetic-beta/);
  assert.equal(reads, 1);
});

test("history search matches Polish letters and canonical Unicode forms without changing labels", async () => {
  let measurementReads = 0, trainingReads = 0;
  const view = page({
    listResources: async () => { measurementReads += 1; return { items: [
      { id: "synthetic-ŁÓDŹ", status: "zakończony" }, { id: "synthetic-other" }
    ] }; },
    getTrainingSessions: empty,
    getTrainingResults: async () => { trainingReads += 1; return { items: [
      { id: "synthetic-elbow", exercise_name: "Łokieć – zgięcie" },
      { id: "synthetic-other", exercise_name: "Stopa" }
    ] }; },
    getGameSessions: empty, getGameResults: empty
  });
  await view.refreshMeasurements();
  await view.refresh();
  const measurement = view.select("measurementSearch");
  const training = view.select("trainingHistorySearch");
  measurement.value = "lodz zakonczony";
  measurement.invoke("input");
  assert.match(view.text("measurementRecords"), /synthetic-ŁÓDŹ/);
  assert.doesNotMatch(view.text("measurementRecords"), /synthetic-other/);
  for (const query of ["lokiec zgiecie", "ŁOKIEĆ", "łokiec\u0301"]) {
    training.value = query;
    training.invoke("input");
    assert.match(view.text("trainingResults"), /Łokieć – zgięcie/);
    assert.doesNotMatch(view.text("trainingResults"), /Stopa/);
  }
  training.value = "stopa";
  training.invoke("input");
  assert.match(view.text("trainingResults"), /Stopa/);
  assert.doesNotMatch(view.text("trainingResults"), /Łokieć/);
  assert.equal(measurementReads, 1);
  assert.equal(trainingReads, 1);
});

test("refresh controls suppress repeat clicks independently and unlock on completion", async () => {
  for (const [id, apiName, invoke] of [
    ["refreshPatients", "getPatients", "refreshPatients"],
    ["refreshMeasurements", "listResources", "refreshMeasurements"],
    ["refreshTraining", "getTrainingSessions", "refresh"]
  ]) {
    let calls = 0, release;
    const pending = new Promise(resolve => { release = resolve; });
    const view = page({getPatients: empty, listResources: empty,
      getTrainingSessions: empty, getTrainingResults: empty, getGameSessions: empty, getGameResults: empty,
      [apiName]: () => ++calls === 1 ? pending : empty()});
    const first = view[invoke]();
    try {
      assert.equal(view.attr(id, "aria-disabled"), "true");
      await view[invoke]();
      assert.equal(calls, 1);
      const other = id === "refreshPatients" ? "refreshMeasurements" : "refreshPatients";
      assert.equal(view.attr(other, "aria-disabled"), undefined);
      await view[other]();
      assert.equal(view.attr(id, "aria-disabled"), "true");
    } finally { release({items: []}); await first; }
    assert.equal(view.attr(id, "aria-disabled"), undefined);
    await view[invoke]();
    assert.equal(calls, 2);
  }
});

test("old internal completion cannot unlock a newer refresh control", async () => {
  let releaseOld, releaseNew, calls = 0;
  const old = new Promise(resolve => { releaseOld = resolve; });
  const next = new Promise(resolve => { releaseNew = resolve; });
  const view = page({listResources: () => ++calls === 1 ? old : next});
  const first = view.refreshMeasurements();
  const second = view.internalRefresh.refreshMeasurements();
  try {
    releaseOld({items: []}); await first;
    assert.equal(view.attr("refreshMeasurements", "aria-disabled"), "true");
    await view.refreshMeasurements();
    assert.equal(calls, 2);
  } finally { releaseOld({items: []}); releaseNew({items: []}); await Promise.all([first, second]); }
  assert.equal(view.attr("refreshMeasurements", "aria-disabled"), undefined);
});

test("logout retires pending refresh controls and late results", async () => {
  let release;
  const waiting = new Promise(resolve => { release = resolve; });
  const view = page({getPatients: () => waiting, logout: async () => {}});
  const first = view.refreshPatients();
  try {
    assert.equal(view.attr("refreshPatients", "aria-disabled"), "true");
    await view.logout();
    assert.equal(view.attr("refreshPatients", "aria-disabled"), undefined);
  } finally { release({items: [{id:"synthetic-retired"}]}); await first; }
  assert.equal(view.text("patientRecords"), "");
  assert.equal(view.attr("refreshPatients", "aria-disabled"), undefined);
});

test("single patient editor loads existing values, saves once and preserves identity", async () => {
  const patient = {id:"fixture-a", version:7, firstName:"Anna", lastName:"Test",
    pesel:"synthetic-id", medicalHistory:"Synthetic note", birthDate:"2000-01-01", gender:"K"};
  const writes = [];
  let reads = 0, release;
  const waiting = new Promise(resolve => { release = resolve; });
  const view = page({getPatients: async () => { reads++; return {items:[patient]}; },
    updatePatient: (...args) => { writes.push(args); return waiting; }});
  await view.refreshPatients();
  const edit = view.select("patientRecords").children[0].children[1].children[0];
  const dialog = view.select("patientEditDialog");
  const pending = edit.invoke("click");
  try {
    assert.equal(dialog.open, true);
    assert.equal(view.select("editPatientFirstName").value, "Anna");
    assert.equal(view.select("editPatientLastName").value, "Test");
    assert.equal(view.select("editPatientHistory").value, "Synthetic note");
    view.select("editPatientFirstName").value = "  Ewa  ";
    view.select("editPatientLastName").value = "  ";
    const submit = () => view.select("patientEditForm").invoke("submit", {preventDefault() {}});
    submit();
    assert.equal(dialog.open, true);
    assert.equal(writes.length, 0);
    view.select("editPatientLastName").value = "Nowak";
    view.select("editPatientHistory").value = "Updated synthetic note";
    submit(); submit();
    await Promise.resolve();
    assert.equal(dialog.open, true);
    assert.equal(view.select("editPatientHistory").value, "Updated synthetic note");
    assert.equal(view.attr("savePatientEdit", "aria-disabled"), "true");
    assert.equal(view.select("editPatientHistory").readOnly, true);
    assert.equal(edit.getAttribute("aria-disabled"), "true");
    assert.equal(writes.length, 1);
    assert.deepEqual(JSON.parse(JSON.stringify(writes[0])), ["fixture-a", 7,
      {firstName:"Ewa", lastName:"Nowak", medicalHistory:"Updated synthetic note",
        pesel:"synthetic-id", birthDate:"2000-01-01", gender:"K"}]);
  } finally { release({}); await Promise.resolve(); await Promise.resolve(); await Promise.resolve(); if (dialog.open) dialog.close(); await pending; }
  assert.equal(dialog.open, false);
  assert.equal(view.select("editPatientHistory").value, "");
  assert.equal(view.attr("savePatientEdit", "aria-disabled"), undefined);
  assert.equal(reads, 2);
  assert.match(view.text("patientMessage"), /Karta została zaktualizowana/);
});

test("cancel escape and logout clear the editor without saving", async () => {
  for (const action of ["cancel", "escape", "logout", "close"]) {
    let writes = 0;
    const view = page({getPatients: async () => ({items:[{id:"fixture-b", version:2,
      firstName:"Test", lastName:"Person", medicalHistory:"Private synthetic note"}]}),
      updatePatient: async () => { writes++; }, logout: async () => {}});
    await view.refreshPatients();
    const edit = view.select("patientRecords").children[0].children[1].children[0];
    const dialog = view.select("patientEditDialog");
    const pending = edit.invoke("click");
    try {
      assert.equal(dialog.open, true);
      view.select("editPatientHistory").value = "Unsaved synthetic note";
      if (action === "cancel") view.select("cancelPatientEdit").invoke("click");
      else if (action === "escape") dialog.invoke("cancel", {preventDefault() {}});
      else if (action === "close") dialog.close();
      else await view.logout();
      assert.equal(dialog.open, false);
      for (const id of ["editPatientFirstName","editPatientLastName","editPatientHistory"])
        assert.equal(view.select(id).value, "");
    } finally { if (dialog.open) dialog.close(); await pending; }
    assert.equal(writes, 0);
    assert.equal(edit.getAttribute("aria-disabled"), undefined);
  }
});

test("late patient editor save after logout cannot refresh or restore clinical data", async () => {
  let reads = 0, writes = 0, release;
  const waiting = new Promise(resolve => { release = resolve; });
  const view = page({getPatients: async () => { reads++; return {items:[{id:"fixture-c",
      version:3, firstName:"Test", lastName:"Patient"}]}; },
    updatePatient: () => { writes++; return waiting; }, logout: async () => {}});
  await view.refreshPatients();
  const edit = view.select("patientRecords").children[0].children[1].children[0];
  const dialog = view.select("patientEditDialog");
  const pending = edit.invoke("click");
  try {
    assert.equal(dialog.open, true);
    view.select("patientEditForm").invoke("submit", {preventDefault() {}});
    await Promise.resolve();
    assert.equal(writes, 1);
    await view.logout();
  } finally { if (dialog.open) dialog.close(); release({}); await pending; }
  assert.equal(reads, 1);
  assert.equal(view.text("patientRecords"), "");
  assert.equal(view.text("patientMessage"), "");
});

test("mark-only and whitespace queries are empty in all three resource searches", async () => {
  let reads = 0;
  const load = async () => { reads++; return {items:[
    {id:"fixture-a", firstName:"Łucja", exercise_name:"Łokieć"},
    {id:"fixture-b", firstName:"Anna", exercise_name:"Stopa"}
  ]}; };
  const view = page({getPatients:load, listResources:load, getTrainingSessions:empty,
    getTrainingResults:load, getGameSessions:empty, getGameResults:empty});
  await Promise.all([view.refreshPatients(), view.refreshMeasurements(), view.refresh()]);
  const cases = [
    ["patientSearch","patientRecords","patientSearchMessage","Łucja"],
    ["measurementSearch","measurementRecords","measurementMessage","fixture-a"],
    ["trainingHistorySearch","trainingResults","trainingSearchMessage","Łokieć"]
  ];
  for (const [fieldId,listId,messageId,first] of cases) {
    const field = view.select(fieldId);
    field.value = "fixture-b";
    field.invoke("input");
    assert.doesNotMatch(view.text(listId), new RegExp(first));
    for (const query of ["\u0301 \u0327", "\u0301\t\u0300", " \t "]) {
      field.value = query;
      field.invoke("input");
      assert.match(view.text(listId), new RegExp(first));
      assert.doesNotMatch(view.text(messageId), /Widoczne:/);
    }
  }
  assert.equal(reads, 3);
});

test("failed editor save retains draft and permits a deliberate retry", async () => {
  let writes = 0, reads = 0;
  const view = page({getPatients: async () => { reads++; return {items:[
    {id:"fixture-retry", version:4, firstName:"Anna", lastName:"Test", medicalHistory:"Original"}
  ]}; }, updatePatient: async (id, version, changes) => {
    assert.equal(id, "fixture-retry"); assert.equal(version, 4);
    assert.equal(changes.medicalHistory, "Edited note");
    if (++writes === 1) throw new Error("transport-error");
  }});
  await view.refreshPatients();
  const edit = view.select("patientRecords").children[0].children[1].children[0];
  const dialog = view.select("patientEditDialog");
  const pending = edit.invoke("click");
  try {
    view.select("editPatientHistory").value = "Edited note";
    const submit = () => view.select("patientEditForm").invoke("submit", {preventDefault() {}});
    await submit();
    assert.equal(dialog.open, true);
    assert.equal(view.select("editPatientHistory").value, "Edited note");
    assert.equal(view.select("editPatientHistory").readOnly, false);
    assert.equal(view.attr("savePatientEdit", "aria-disabled"), undefined);
    assert.match(view.text("patientEditMessage"), /Nie potwierdzono zapisu/);
    assert.doesNotMatch(view.text("patientEditMessage"), /transport-error/);
    assert.equal(reads, 1);
    assert.equal(writes, 1);
    await submit();
    assert.equal(dialog.open, false);
  } finally { if (dialog.open) dialog.close(); await pending; }
  assert.equal(writes, 2);
  assert.equal(reads, 2);
  assert.equal(view.select("editPatientHistory").value, "");
});

test("editor version conflict preserves draft but blocks stale retries", async () => {
  let writes = 0;
  const view = page({getPatients: async () => ({items:[
    {id:"fixture-conflict", version:1, firstName:"Anna", lastName:"Test"}
  ]}), updatePatient: async () => { writes++; throw Object.assign(new Error("conflict"), {status:409}); }});
  await view.refreshPatients();
  const edit = view.select("patientRecords").children[0].children[1].children[0];
  const dialog = view.select("patientEditDialog");
  const pending = edit.invoke("click");
  try {
    view.select("editPatientHistory").value = "Draft";
    const submit = () => view.select("patientEditForm").invoke("submit", {preventDefault() {}});
    await submit();
    assert.equal(dialog.open, true);
    assert.equal(view.select("editPatientHistory").value, "Draft");
    assert.equal(view.attr("savePatientEdit", "aria-disabled"), "true");
    assert.equal(view.attr("cancelPatientEdit", "aria-disabled"), undefined);
    assert.match(view.text("patientEditMessage"), /wersja karty/);
    await submit();
    assert.equal(writes, 1);
    view.select("cancelPatientEdit").invoke("click");
    assert.equal(dialog.open, false);
  } finally { if (dialog.open) dialog.close(); await pending; }
  assert.equal(view.select("editPatientHistory").value, "");
});

test("editor pending save prevents escape cancel and repeated submission", async () => {
  let writes = 0, release;
  const waiting = new Promise(resolve => { release = resolve; });
  const view = page({getPatients: async () => ({items:[
    {id:"fixture-pending", version:1, firstName:"Anna", lastName:"Test"}
  ]}), updatePatient: async () => { writes++; await waiting; }});
  await view.refreshPatients();
  const edit = view.select("patientRecords").children[0].children[1].children[0];
  const dialog = view.select("patientEditDialog");
  const pending = edit.invoke("click");
  let saving;
  try {
    saving = view.select("patientEditForm").invoke("submit", {preventDefault() {}});
    await Promise.resolve();
    assert.equal(dialog.open, true);
    assert.equal(view.attr("cancelPatientEdit", "aria-disabled"), "true");
    dialog.invoke("cancel", {preventDefault() {}});
    view.select("cancelPatientEdit").invoke("click");
    await view.select("patientEditForm").invoke("submit", {preventDefault() {}});
    assert.equal(dialog.open, true);
    assert.equal(writes, 1);
  } finally { release({}); await saving; if (dialog.open) dialog.close(); await pending; }
  assert.equal(dialog.open, false);
  assert.equal(view.attr("cancelPatientEdit", "aria-disabled"), undefined);
});

test("training history search includes displayed results but not hidden payload data", async () => {
  let calls = 0;
  const read = items => async () => { calls++; return {items}; };
  const view = page({getTrainingSessions:read([{id:"session-a", exercise_results:[]}]),
    getTrainingResults:read([
      {id:"result-a", exercise_name:"Zgięcie", completed_repetitions:8, maximum_peak_force_n:12.5, internal_note:"hidden-fixture"},
      {id:"result-b", exercise_name:"Wyprost", completed_repetitions:0, maximum_peak_force_n:0},
      {id:"result-c", exercise_name:"Próba"}
    ]), getGameSessions:read([{id:"game-a", score:45}]), getGameResults:read([])});
  await view.refresh();
  const search = view.select("trainingHistorySearch");
  const filter = value => { search.value = value; search.invoke("input"); };
  filter("zgiecie 12.5 n");
  assert.match(view.text("trainingResults"), /Zgięcie/);
  assert.doesNotMatch(view.text("trainingResults"), /Wyprost/);
  filter("powtorzenia: 0");
  assert.match(view.text("trainingResults"), /Wyprost/);
  assert.doesNotMatch(view.text("trainingResults"), /Próba/);
  filter("brak odczytu");
  assert.match(view.text("trainingResults"), /Próba/);
  assert.doesNotMatch(view.text("trainingResults"), /Wyprost/);
  filter("wynik: 45");
  assert.match(view.text("gameSessions"), /game-a/);
  filter("hidden-fixture");
  assert.match(view.text("trainingResults"), /Nie znaleziono pasujących rekordów/);
  filter("");
  assert.match(view.text("trainingResults"), /Zgięcie/);
  assert.match(view.text("trainingResults"), /Wyprost/);
  assert.equal(calls, 4);
});

test("preordered numeric results reuse the input while an inversion is sorted stably", () => {
  const app = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
  const source = app.match(/  function orderTrainingRows\(id, rows, order\) \{[\s\S]*?\n  \}/)?.[0];
  assert.ok(source);
  const order = vm.runInNewContext(source + "\norderTrainingRows");
  const a = { id: "equal-a", result: 8 };
  const b = { id: "equal-b", result: 8 };
  const z = { id: "zero", result: 0 };
  const na = { id: "missing", result: null };
  const preordered = Object.freeze([a, b, z, na]);
  assert.equal(order("trainingResults", preordered, "result-desc"), preordered);
  const mixed = Object.freeze([na, a, z, b]);
  assert.deepEqual(Array.from(order("gameResults", mixed, "result-desc")), [a, b, z, na]);
  assert.deepEqual(Array.from(mixed), [na, a, z, b]);
});

test("a late history panel uses the newest filter and preserves the earlier filtered rows", async () => {
  let finishGames;
  const waiting = new Promise((resolve) => { finishGames = resolve; });
  const view = page({
    getTrainingSessions: empty,
    getTrainingResults: async () => ({ items: [
      { exercise_name: "Synthetic alpha", maximum_peak_force_n: 8 },
      { exercise_name: "Synthetic beta", maximum_peak_force_n: 13 }
    ] }),
    getGameSessions: () => waiting,
    getGameResults: empty
  });
  const search = view.select("trainingHistorySearch");
  const order = view.select("trainingHistoryOrder");
  const filter = (value) => { search.value = value; search.invoke("input"); };
  const pending = view.refresh();
  try {
    await new Promise((resolve) => setImmediate(resolve));
    filter("alpha");
    assert.match(view.text("trainingResults"), /Synthetic alpha/);
    filter("beta");
    assert.match(view.text("trainingResults"), /Synthetic beta/);
    assert.doesNotMatch(view.text("trainingResults"), /Synthetic alpha/);
    order.value = "result-desc";
    order.invoke("change");
    const rendered = view.select("trainingResults").children[0];
    finishGames({ items: [{ game_id: "alpha-game" }, { game_id: "beta-game" }] });
    await pending;
    assert.strictEqual(view.select("trainingResults").children[0], rendered);
    assert.match(view.text("gameSessions"), /beta-game/);
    assert.doesNotMatch(view.text("gameSessions"), /alpha-game/);
    assert.match(view.text("trainingSearchMessage"), /Widoczne: 2\/4/);
    filter("");
    assert.match(view.text("trainingResults"), /Synthetic alpha/);
    assert.match(view.text("gameSessions"), /alpha-game/);
  } finally {
    finishGames({ items: [] });
    await pending;
  }
});

test("training history ordering is numeric with unknown values last, stable ties and reversible server order", async () => {
  let calls = 0;
  const read = items => async () => { calls++; return {items}; };
  const view = page({getTrainingSessions:read([{id:"session-z"},{id:"session-a"}]),
    getTrainingResults:read([
      {id:"unknown",exercise_name:"Brak pomiaru"},
      {id:"small",exercise_name:"Mały wynik",maximum_peak_force_n:2},
      {id:"zero",exercise_name:"Zero",maximum_peak_force_n:0},
      {id:"large",exercise_name:"Duży wynik",maximum_peak_force_n:12},
      {id:"tie",exercise_name:"Drugi duży",maximum_peak_force_n:12}
    ]),getGameSessions:read([{game_id:"zero-game",score:0},{game_id:"large-game",score:100},{game_id:"unknown-game"}]),
    getGameResults:read([{game_id:"unknown-result"},{game_id:"negative-result",score:-1},{game_id:"zero-result",score:0}]),
    logout:async()=>{}});
  await view.refresh();
  const sort = view.select("trainingHistoryOrder");
  assert.equal(sort.disabled,false);
  const order = value => {sort.value=value;sort.invoke("change");};
  const titles = id => view.select(id).children.map(card=>card.children[0].children[0].textContent);
  order("result-desc");
  assert.deepEqual(titles("trainingResults"),["Duży wynik","Drugi duży","Mały wynik","Zero","Brak pomiaru"]);
  assert.deepEqual(titles("gameSessions"),["large-game","zero-game","unknown-game"]);
  assert.deepEqual(titles("gameResults"),["zero-result","negative-result","unknown-result"]);
  assert.deepEqual(titles("trainingSessions"),["session-z","session-a"]);
  order("title-asc");
  assert.deepEqual(titles("trainingSessions"),["session-a","session-z"]);
  order("server");
  assert.deepEqual(titles("trainingResults"),["Brak pomiaru","Mały wynik","Zero","Duży wynik","Drugi duży"]);
  assert.equal(calls,4);
  await view.logout();
  assert.equal(sort.value,"server");
  assert.equal(sort.disabled,true);
  order("result-desc");
  assert.equal(view.text("trainingResults"),"");
});

test("training result ordering composes with search, partial failures and refresh", async () => {
  let reads=0;
  const results = [{exercise_name:"Próba 1",maximum_peak_force_n:2},
    {exercise_name:"Próba 2",maximum_peak_force_n:10},{exercise_name:"Inne",maximum_peak_force_n:99}];
  const view = page({getTrainingSessions:empty,getTrainingResults:async()=>{reads++;return {items:results};},
    getGameSessions:failure,getGameResults:empty});
  await view.refresh();
  const sort=view.select("trainingHistoryOrder");
  const search=view.select("trainingHistorySearch");
  sort.value="result-desc";sort.invoke("change");
  search.value="proba";search.invoke("input");
  assert.match(view.text("trainingResults"),/Próba 2.*Próba 1/);
  assert.doesNotMatch(view.text("trainingResults"),/Inne/);
  assert.match(view.text("gameSessions"),/Nie udało się odświeżyć/);
  await view.refresh();
  assert.equal(sort.value,"result-desc");
  assert.match(view.text("trainingResults"),/Próba 2.*Próba 1/);
  assert.equal(reads,2);
});

test("manual training and game fields stay locked while saving and unlock after failure", async () => {
  for (const fixture of [
    {form:"trainingEntryForm",start:"createTrainingSession",fields:{trainingPatient:"demo",trainingExercise:"Exercise",trainingSeries:"1",trainingRepetitions:"2",trainingTargetForce:""}},
    {form:"gameEntryForm",start:"createGameSession",fields:{gamePatient:"demo",gameIdentifier:"game",gameExerciseName:"",gameScore:"0"}}
  ]) {
    let rejectWrite;
    const pending = new Promise((resolve,reject)=>{rejectWrite=reject;});
    const view=page({[fixture.start]:()=>pending,logout:async()=>{}},{withSelectors:true});
    for(const [id,value] of Object.entries(fixture.fields)) view.select(id).value=value;
    const form=view.select(fixture.form); form.reset=()=>{};
    const saving=form.invoke("submit",{preventDefault(){}});
    try {
      assert.equal(view.attr(fixture.form,"aria-busy"),"true");
      for(const id of Object.keys(fixture.fields)) assert.equal(view.select(id).disabled,true,id);
    } finally {rejectWrite(new Error("synthetic failure"));await saving;}
    assert.equal(view.attr(fixture.form,"aria-busy"),undefined);
    for(const [id,value] of Object.entries(fixture.fields)){
      assert.equal(view.select(id).disabled,false,id);
      assert.equal(view.select(id).value,value,id);
    }
  }
});

test("logout releases manual entry fields without restoring pending state", async()=>{
  let finish;
  const waiting=new Promise(resolve=>{finish=resolve;});
  const view=page({createTrainingSession:()=>waiting,logout:async()=>{}},{withSelectors:true});
  for(const [id,value] of Object.entries({trainingPatient:"demo",trainingExercise:"Exercise",trainingSeries:"1",trainingRepetitions:"2",trainingTargetForce:""})) view.select(id).value=value;
  const form=view.select("trainingEntryForm");form.reset=()=>{};
  const pending=form.invoke("submit",{preventDefault(){}});
  try {
    assert.equal(view.select("trainingExercise").disabled,true);
    await view.logout();
    assert.equal(view.select("trainingExercise").disabled,false);
    assert.equal(view.attr("trainingEntryForm","aria-busy"),undefined);
  } finally {finish({id:"synthetic"});await pending;}
  assert.equal(view.select("trainingExercise").disabled,false);
});

test("partial manual saves distinguish confirmed sessions from unconfirmed results", async () => {
  for (const f of [
    {form:"trainingEntryForm",start:"createTrainingSession",result:"createTrainingResult",fields:{trainingPatient:"demo",trainingExercise:"Exercise",trainingSeries:"1",trainingRepetitions:"2",trainingTargetForce:""}},
    {form:"gameEntryForm",start:"createGameSession",result:"createGameResult",fields:{gamePatient:"demo",gameIdentifier:"game",gameExerciseName:"",gameScore:"0"}}
  ]) {
    for (const stage of ["session","result"]) {
      let sessions=0, results=0, reads=0, resets=0;
      const read=async()=>{reads++;return {items:[]};};
      const view=page({[f.start]:async()=>{sessions++;if(stage==="session")throw new Error("private-fixture");return {id:"fixture-session"};},
        [f.result]:async()=>{results++;throw new Error("private-fixture");},
        getTrainingSessions:read,getTrainingResults:read,getGameSessions:read,getGameResults:read},{withSelectors:true});
      for(const [id,value] of Object.entries(f.fields))view.select(id).value=value;
      const form=view.select(f.form);form.reset=()=>{resets++;};
      await form.invoke("submit",{preventDefault(){}});
      assert.equal(sessions,1);assert.equal(results,stage==="result"?1:0);
      assert.equal(reads,4);assert.equal(resets,0);
      assert.match(view.text("trainingMessage"),stage==="result"?/Sesja została zapisana.*Nie potwierdzono zapisu wyniku/:/Nie potwierdzono zapisu sesji/);
      assert.match(view.text("trainingMessage"),/Sprawdź historię przed ponowieniem/);
      assert.doesNotMatch(view.text("trainingMessage"),/private-fixture/);
      for(const [id,value] of Object.entries(f.fields))assert.equal(view.select(id).value,value,id);
    }
  }
});

test("a confirmed manual save reports a subsequent partial history refresh separately", async () => {
  for (const fixture of [
    {form: "trainingEntryForm", session: "createTrainingSession", result: "createTrainingResult",
      fields: {trainingPatient: "demo", trainingExercise: "Exercise", trainingSeries: "1",
        trainingRepetitions: "2", trainingTargetForce: ""}},
    {form: "gameEntryForm", session: "createGameSession", result: "createGameResult",
      fields: {gamePatient: "demo", gameIdentifier: "game", gameExerciseName: "", gameScore: "0"}}
  ]) {
    for (const partial of [false, true]) {
      const writes = [];
      let resets = 0;
      const view = page({
        [fixture.session]: async () => { writes.push("session"); return {id: "synthetic-session"}; },
        [fixture.result]: async () => { writes.push("result"); return {id: "synthetic-result"}; },
        getTrainingSessions: empty, getTrainingResults: empty, getGameSessions: empty,
        getGameResults: partial ? failure : empty,
      }, {withSelectors: true});
      for (const [field, value] of Object.entries(fixture.fields)) view.select(field).value = value;
      const form = view.select(fixture.form);
      form.reset = () => { resets++; };
      await form.invoke("submit", {preventDefault() {}});
      assert.deepEqual(writes, ["session", "result"]);
      assert.equal(resets, 1, "the submitted draft is not left ready to repeat");
      assert.match(view.text("trainingMessage"), /zostały zapisane na serwerze/);
      assert.equal(view.text("trainingMessage").includes("Nie udało się odświeżyć wszystkich list historii."), partial);
      if (partial) assert.match(view.text("gameResults"), /Nie udało się odświeżyć tej listy/);
    }
  }
});

test("browser history navigation retires the patient editor and clears drafts", async () => {
  let writes = 0;
  const view = page({getPatients: async () => ({items:[{id:"fixture-route",version:1,
    firstName:"Test",lastName:"Patient",medicalHistory:"Synthetic note"}]}),
    updatePatient:async()=>{writes++;}}, {withRoutes:true});
  await view.refreshPatients();
  const edit = view.select("patientRecords").children[0].children[1].children[0];
  const dialog = view.select("patientEditDialog");
  const pending = edit.invoke("click");
  try {
    assert.equal(dialog.open,true);
    view.select("editPatientHistory").value="Unsaved synthetic note";
    view.navigate("#patients");
    assert.equal(dialog.open,true);
    view.navigate("#training");
    assert.equal(dialog.open,false);
    for(const id of ["editPatientFirstName","editPatientLastName","editPatientHistory"])
      assert.equal(view.select(id).value,"");
    view.navigate("#patients");
    assert.equal(dialog.open,false);
  } finally {if(dialog.open)dialog.close();await pending;}
  assert.equal(writes,0);
  assert.equal(edit.getAttribute("aria-disabled"),undefined);
});

test("measurement sorting after a successful refresh never reuses prior sorted rows", async () => {
  const tie = "2026-02-02T10:00:00Z";
  const later = "2026-02-02T11:00:00Z";
  let items = [
    { id: "fixture-old", started_at: later, status: "Match" },
    { id: "fixture-other", started_at: tie, status: "Other" }
  ];
  const view = page({ listResources: async () => ({ items }) });
  const sort = view.select("measurementSort");
  const search = view.select("measurementSearch");
  const selectOrder = (order) => { sort.value = order; sort.invoke("change"); };
  const filter = (value) => { search.value = value; search.invoke("input"); };
  const lines = () => view.select("measurementRecords").children.map(card => [
    card.children[0].children[0].textContent,
    card.children[0].children[1].textContent
  ]);

  await view.refreshMeasurements();
  selectOrder("newest");
  filter("fixture-old");
  assert.equal(lines()[0][0], later);

  items = [
    { id: "fixture-new-a", started_at: tie, status: "Match first" },
    { id: "fixture-new-b", started_at: tie, status: "Match second" },
    { id: "fixture-new-c", status: "Match unknown" }
  ];
  filter("");
  await view.refreshMeasurements();
  filter("fixture-new");
  assert.deepEqual(lines().map(([title]) => title), [tie, tie, "fixture-new-c"]);
  assert.match(lines()[0][1], /Match first/);
  assert.match(lines()[1][1], /Match second/);
  selectOrder("server");
  assert.deepEqual(lines().map(([title]) => title), [tie, tie, "fixture-new-c"]);
});

test("a mixed training results response is unavailable without hiding the other histories", async () => {
  const view = page({
    getTrainingSessions: withId("visible-training-session"),
    getTrainingResults: async () => ({ items: [{ id: "partial-result" }, []] }),
    getGameSessions: empty,
    getGameResults: withId("visible-game-result")
  });
  await view.refresh();
  assert.match(view.text("trainingResults"), /Nie udało się odświeżyć tej listy/);
  assert.doesNotMatch(view.text("trainingResults"), /partial-result|Brak zapisanych wyników/);
  assert.match(view.text("trainingSessions"), /visible-training-session/);
  assert.match(view.text("gameResults"), /visible-game-result/);
  assert.match(view.text("gameSessions"), /Brak zapisanych sesji gier/);
  assert.match(view.text("trainingMessage"), /Odświeżono część historii/);
  assert.equal(view.attr("trainingResults", "aria-busy"), "false");
  assert.equal(view.select("trainingHistorySearch").disabled, false);
});


test("switching measurement order preserves timestamp ties and refresh discards both previous orders", async () => {
  const early = "2026-01-01T10:00:00Z", late = "2026-01-02T10:00:00Z";
  let items = [
    {id:"unknown-a"}, {id:"late",started_at:late,version:"late"},
    {id:"tie-a",started_at:early,version:"tie-a"},
    {id:"tie-b",started_at:early,version:"tie-b"}, {id:"unknown-b"}
  ];
  const view = page({listResources:async()=>({items})});
  const field = view.select("measurementSort");
  const labels = () => view.select("measurementRecords").children.map(card =>
    card.children[0].children.map(child=>child.textContent).join(" "));
  const order = value => { field.value = value; field.invoke("change"); };
  await view.refreshMeasurements();
  for (let i=0;i<2;i++) {
    order("newest");
    assert.match(labels().join("|"), /Wersja: late.*Wersja: tie-a.*Wersja: tie-b.*unknown-a.*unknown-b/);
    order("oldest");
    assert.match(labels().join("|"), /Wersja: tie-a.*Wersja: tie-b.*Wersja: late.*unknown-a.*unknown-b/);
  }
  items = [{id:"fresh"}];
  await view.refreshMeasurements();
  for (const mode of ["newest","oldest","server"]) {
    order(mode);
    assert.equal(labels().length,1);
    assert.match(labels()[0], /^fresh /);
  }
});

test("repeated normalized patient and training search terms do not repeat comparisons", async () => {
  let patientReads = 0, trainingReads = 0;
  const view = page({
    getPatients: async () => { patientReads++; return {items:[
      {id:"fixture-a",firstName:"Łucja",lastName:"Test"},
      {id:"fixture-b",firstName:"Anna",lastName:"Test"}
    ]}; },
    getTrainingSessions:empty, getGameSessions:empty, getGameResults:empty,
    getTrainingResults:async()=>{trainingReads++;return {items:[
      {id:"fixture-a",exercise_name:"Łokieć"},
      {id:"fixture-b",exercise_name:"Stopa"}
    ]};}
  });
  await view.refreshPatients();
  await view.refresh();
  for(const [field,list,word,repeated,expected,excluded] of [
    ["patientSearch","patientRecords","lucja","ŁUCJA lucja Łucja",/Łucja/,/Anna/],
    ["trainingHistorySearch","trainingResults","lokiec","ŁOKIEĆ lokiec łokiec",/Łokieć/,/Stopa/]
  ]) {
    const input=view.select(field);
    const before=view.searchComparisons();
    input.value=word;input.invoke("input");
    const single=view.searchComparisons()-before;
    assert.ok(single>0);
    const first=view.text(list);
    const next=view.searchComparisons();
    input.value=repeated;input.invoke("input");
    assert.equal(view.searchComparisons()-next,single);
    assert.equal(view.text(list),first);
    assert.match(first,expected);assert.doesNotMatch(first,excluded);
  }
  assert.equal(patientReads,1);assert.equal(trainingReads,1);
});

test("manual entries do not write a result without a confirmed session identifier", async () => {
  const entries = [
    { form: "trainingEntryForm", button: "saveTrainingEntry", session: "createTrainingSession",
      result: "createTrainingResult", data: {trainingPatient:"synthetic",trainingExercise:"demo",
        trainingSeries:"1",trainingRepetitions:"2",trainingTargetForce:""} },
    { form: "gameEntryForm", button: "saveGameEntry", session: "createGameSession",
      result: "createGameResult", data: {gamePatient:"synthetic",gameIdentifier:"demo",
        gameExerciseName:"",gameScore:"0"} }
  ];
  for (const c of entries) for (const reply of [null, {}, {id:" "}, {id:false}]) {
    let writes = 0, resets = 0, sessions = 0;
    const view = page({
      [c.session]: async () => { sessions++; return reply; },
      [c.result]: async () => { writes++; },
      getTrainingSessions: empty, getTrainingResults: empty,
      getGameSessions: empty, getGameResults: empty
    }, { withSelectors: true });
    for(const [id,value] of Object.entries(c.data))view.select(id).value=value;
    view.select(c.form).reset=()=>{resets++;};
    await view.select(c.form).invoke("submit",{preventDefault(){}});
    assert.equal(sessions,1);assert.equal(writes,0);assert.equal(resets,0);
    assert.equal(view.select(c.button).disabled,false);
    assert.match(view.text("trainingMessage"),/Nie potwierdzono zapisu sesji/);
  }
});

test("both measurement order caches are retired on failure and logout", async () => {
  let load = async () => ({items: [
    {id:"retired-a", started_at:"2026-01-03", version:"retired-a"},
    {id:"retired-b", started_at:"2026-01-04", version:"retired-b"}
  ]});
  let reads = 0;
  const view = page({listResources: () => { reads++; return load(); }, logout: async () => {}});
  const field = view.select("measurementSort");
  const order = value => { field.value = value; field.invoke("change"); };
  await view.refreshMeasurements();
  for (const mode of ["newest", "oldest"]) {
    order(mode);
    assert.match(view.text("measurementRecords"), /retired-a/);
    assert.match(view.text("measurementRecords"), /retired-b/);
  }
  load = failure;
  await view.refreshMeasurements();
  for (const mode of ["newest", "oldest"]) {
    order(mode);
    assert.match(view.text("measurementRecords"), /Nie udało się odświeżyć/);
    assert.doesNotMatch(view.text("measurementRecords"), /retired-/);
  }
  load = async () => ({items:[{id:"recovery-fixture"}]});
  await view.refreshMeasurements();
  for (const mode of ["newest", "oldest", "server"]) {
    order(mode);
    assert.match(view.text("measurementRecords"), /recovery-fixture/);
    assert.doesNotMatch(view.text("measurementRecords"), /retired-/);
  }
  await view.logout();
  assert.equal(field.value, "server");
  assert.equal(field.disabled, true);
  for (const mode of ["newest", "oldest"]) {
    order(mode);
    assert.equal(view.text("measurementRecords"), "");
  }
  assert.equal(reads, 3);
});


test("equivalent filters do not detach patient cards, but a refresh with the same filter replaces them", async () => {
  let records = [{ id: "fixture-old", firstName: "Próba", lastName: "Stara", version: 1 }];
  const view = page({ getPatients: async () => ({items:records}) }, { withSelectors: true });
  await view.refreshPatients();
  const field = view.select("patientSearch");
  const list = view.select("patientRecords");
  let replacements = 0;
  const replace = list.replaceChildren;
  list.replaceChildren = function (...nodes) { ++replacements; replace.apply(this, nodes); };
  const filter = value => { field.value = value; field.invoke("input"); };
  filter("próba");
  assert.equal(replacements, 1);
  const oldCard = list.children[0];
  const oldMessage = view.text("patientSearchMessage");
  filter("  PROBA  ");
  assert.equal(replacements, 1, "an equivalent filter must not detach the card");
  assert.equal(list.children[0], oldCard);
  assert.equal(view.text("patientSearchMessage"), oldMessage);
  records = [{ id: "fixture-new", firstName: "Próba", lastName: "Nowa", version: 1 }];
  await view.refreshPatients();
  assert.notEqual(list.children[0], oldCard);
  assert.match(view.text("patientRecords"), /Próba Nowa/);
  assert.doesNotMatch(view.text("patientRecords"), /Stara/);
  filter("missing");
  assert.match(view.text("patientRecords"), /Nie znaleziono pasujących/);
});

test("equivalent empty-match filters do not rebuild status but recovery uses current cards", async () => {
  let load = async () => ({items:[{id:"fixture-a", firstName:"Anna"}]});
  const view = page({getPatients: () => load(), logout: async () => {}});
  await view.refreshPatients();
  const field = view.select("patientSearch");
  const list = view.select("patientRecords");
  let replacements = 0;
  const replace = list.replaceChildren;
  list.replaceChildren = function (...nodes) { ++replacements; replace.apply(this, nodes); };
  const filter = value => { field.value = value; field.invoke("input"); };
  filter("Łukasz");
  const before = replacements;
  assert.match(view.text("patientRecords"), /Nie znaleziono pasujących/);
  filter("  LUKASZ ");
  assert.equal(replacements, before);
  load = failure;
  await view.refreshPatients();
  assert.match(view.text("patientRecords"), /Nie udało się odświeżyć/);
  load = async () => ({items:[{id:"fixture-b", firstName:"Łukasz"}]});
  await view.refreshPatients();
  assert.match(view.text("patientRecords"), /Łukasz/);
  assert.doesNotMatch(view.text("patientRecords"), /Anna/);
  await view.logout();
  assert.equal(field.value, "");
  assert.equal(view.text("patientRecords"), "");
});

test("numeric order reuses the full snapshot, but a new refresh invalidates it", async () => {
  let rows = [
    {exercise_name:"Próba 1",maximum_peak_force_n:2},
    {exercise_name:"Inne",maximum_peak_force_n:10},
    {exercise_name:"Próba 2",maximum_peak_force_n:4}
  ];
  const view = page({getTrainingSessions:empty, getTrainingResults:async()=>({items:rows}),
    getGameSessions:failure, getGameResults:failure});
  const sort = view.select("trainingHistoryOrder");
  const search = view.select("trainingHistorySearch");
  const order = value => {sort.value=value;sort.invoke("change");};
  await view.refresh();
  order("result-desc");
  assert.equal(view.numericOrderEvaluations(), 1);
  assert.match(view.text("trainingResults"), /Inne.*Próba 2.*Próba 1/);
  order("server");
  assert.match(view.text("trainingResults"), /Próba 1.*Inne.*Próba 2/);
  order("result-desc");
  assert.equal(view.numericOrderEvaluations(), 1);
  search.value = "proba";search.invoke("input");
  assert.match(view.text("trainingResults"), /Próba 2.*Próba 1/);
  assert.doesNotMatch(view.text("trainingResults"), /Inne/);
  assert.equal(view.numericOrderEvaluations(), 2);
  search.value = "";search.invoke("input");
  assert.equal(view.numericOrderEvaluations(), 2);
  rows = [{exercise_name:"Po odświeżeniu",maximum_peak_force_n:12}];
  await view.refresh();
  assert.equal(view.numericOrderEvaluations(), 3);
  assert.match(view.text("trainingResults"), /Po odświeżeniu/);
  assert.doesNotMatch(view.text("trainingResults"), /Próba|Inne/);
});

test("equivalent archive searches keep rendered cards, but a new sort or snapshot replaces them", async () => {
  let records = [
    {id: "fixture-Łódź-alpha", started_at: "2026-01-03"},
    {id: "fixture-Łódź-beta", started_at: "2026-01-04"},
  ];
  const view = page({listResources: async () => ({items: records})});
  const search = view.select("measurementSearch");
  const sort = view.select("measurementSort");
  const list = view.select("measurementRecords");
  const filter = value => { search.value = value; search.invoke("input"); };
  await view.refreshMeasurements();
  filter("Łódź");
  const cards = list.children.slice();
  const status = view.text("measurementMessage");
  const rendered = view.text("measurementRecords");

  filter("  LODZ  ");
  assert.equal(list.children[0], cards[0]);
  assert.equal(list.children[1], cards[1]);
  assert.equal(view.text("measurementRecords"), rendered);
  assert.equal(view.text("measurementMessage"), status);
  assert.equal(view.attr("measurementRecords", "role"), "list");

  sort.value = "newest";
  sort.invoke("change");
  assert.notEqual(list.children[0], cards[0]);
  assert.match(view.text("measurementRecords"), /2026-01-04.*2026-01-03/);

  records = [{id: "fixture-Łódź-new", started_at: "2026-01-05"}];
  await view.refreshMeasurements();
  assert.match(view.text("measurementRecords"), /2026-01-05/);
  assert.doesNotMatch(view.text("measurementRecords"), /2026-01-04|2026-01-03/);
  assert.match(view.text("measurementMessage"), /Widoczne: 1\/1/);
});

test("refresh formats the same name only once across a card and both selectors", async () => {
  let firstReads = 0, lastReads = 0;
  let names = ["  Łódź  ", "  Próba  "];
  const row = { id: "demo-1",
    get firstName() { firstReads++; return names[0]; },
    get lastName() { lastReads++; return names[1]; }
  };
  const view = page({getPatients: async () => ({items:[row]})}, {withSelectors:true});
  for (const [index, title] of ["Łódź Próba", "Pacjent"].entries()) {
    await view.refreshPatients();
    assert.match(view.text("patientRecords"), new RegExp(title + " Wersja"));
    for (const id of ["trainingPatient", "gamePatient"]) {
      assert.deepEqual(view.select(id).children.map(option => option.text),
        ["Wybierz pacjenta", title + " · demo-1"]);
    }
    assert.deepEqual([firstReads, lastReads], [index + 1, index + 1]);
    names = [undefined, "  "];
  }
});

test("manual results need a confirmed identifier before the draft is cleared", async () => {
  const cases = [
    {form:"trainingEntryForm", button:"saveTrainingEntry", start:"createTrainingSession", result:"createTrainingResult",
      field:"trainingExercise", fields:{trainingPatient:"fixture",trainingExercise:"Synthetic exercise",
        trainingSeries:"1",trainingRepetitions:"2",trainingTargetForce:""}},
    {form:"gameEntryForm", button:"saveGameEntry", start:"createGameSession", result:"createGameResult",
      field:"gameIdentifier", fields:{gamePatient:"fixture",gameIdentifier:"synthetic-game",gameExerciseName:"",gameScore:"4"}}
  ];
  for (const f of cases) for (const receipt of [null, {}, {id:"  "}, {id:42}, {id:"fixture-result"}]) {
    const confirmed = receipt?.id === "fixture-result";
    const calls = [];
    let resets = 0, reads = 0;
    const read = async () => { reads++; return {items:[]}; };
    const view = page({
      [f.start]: async () => { calls.push("session"); return {id:"fixture-session"}; },
      [f.result]: async () => { calls.push("result"); return receipt; },
      getTrainingSessions:read, getTrainingResults:read, getGameSessions:read, getGameResults:read
    }, {withSelectors:true});
    for (const [id,value] of Object.entries(f.fields)) view.select(id).value=value;
    const form = view.select(f.form);
    form.reset = () => { resets++; };
    await form.invoke("submit",{preventDefault(){}});
    assert.deepEqual(calls,["session","result"]);
    assert.equal(reads,4);
    assert.equal(view.select(f.button).disabled,false);
    assert.equal(resets,confirmed?1:0);
    if (confirmed) assert.match(view.text("trainingMessage"),/zostały zapisane na serwerze/);
    else {
      assert.equal(view.select(f.field).value,f.fields[f.field]);
      assert.match(view.text("trainingMessage"),/Sesja została zapisana.*Nie potwierdzono zapisu wyniku/);
      assert.match(view.text("trainingMessage"),/Sprawdź historię przed ponowieniem/);
      assert.doesNotMatch(view.text("trainingMessage"),/zostały zapisane na serwerze/);
    }
  }
});
