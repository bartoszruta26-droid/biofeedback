const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");
const start = source.indexOf("  function setManualEntryPending(");
const end = source.indexOf('  bindRefreshButton("refreshPatients"', start);
assert.ok(start >= 0 && end > start);

function fixture() {
  const values = {
    gamePatient: "demo", gameIdentifier: "fictional-game", gameScore: "0", gameExerciseName: "",
    trainingPatient: "demo", trainingExercise: "Fikcyjne ćwiczenie", trainingSeries: "0",
    trainingRepetitions: "0", trainingTargetForce: "",
  };
  const nodes = new Map(), writes = [], messages = [];
  let refreshes = 0, resets = 0;
  function getElementById(id) {
    if (!nodes.has(id)) nodes.set(id, {
      value: values[id], disabled: false, attributes: new Map(),
      addEventListener(_type, onSubmit) { this.submit = onSubmit; },
      setAttribute(key, value) { this.attributes.set(key, value); },
      removeAttribute(key) { this.attributes.delete(key); },
      reset() { resets++; },
    });
    return nodes.get(id);
  }
  const api = Object.fromEntries(["createGameSession", "createGameResult",
    "createTrainingSession", "createTrainingResult"].map(name => [name, async payload => {
    writes.push([name, payload]);
    return {id: "fictional"};
  }]));
  vm.runInNewContext(source.slice(start, end), {
    document: {getElementById}, api, appShell: {hidden: false},
    logoutPending: false, manualEntryEpoch: 0,
    refreshTraining: async () => { refreshes++; return true; },
    setMessage: (id, value) => messages.push([id, value]),
  });
  return {get: getElementById, writes, messages, effects: () => [refreshes, resets]};
}

for (const mode of ["game", "training"]) {
  const formId = mode + "EntryForm";
  const buttonId = mode === "game" ? "saveGameEntry" : "saveTrainingEntry";
  const fields = mode === "game" ? ["gameScore"] : ["trainingSeries", "trainingRepetitions"];
  for (const field of fields) {
    for (const invalid of ["-1", "1.5", "9007199254740992"]) {
      test(field + " rejects " + invalid + " before any synthetic save", async () => {
        const view = fixture();
        const form = view.get(formId);
        view.get(field).value = invalid;
        await form.submit({preventDefault() {}});
        assert.deepEqual(view.writes, []);
        assert.deepEqual(view.effects(), [0, 0]);
        assert.match(view.messages.at(-1)[1], /Sprawdź pacjenta/);
        assert.equal(view.get(field).value, invalid);
        assert.equal(view.get(field).disabled, false);
        assert.equal(view.get(buttonId).disabled, false);
        assert.equal(form.attributes.has("aria-busy"), false);
      });
    }
  }

  test(mode + " accepts explicit zeros for both stages of the synthetic save", async () => {
    const view = fixture();
    await view.get(formId).submit({preventDefault() {}});
    assert.equal(view.writes.length, 2);
    assert.deepEqual(view.effects(), [1, 1]);
    if (mode === "game") {
      assert.deepEqual(view.writes.map(([, body]) => body.score), [0, 0]);
    } else {
      const session = view.writes[0][1].exercise_results[0], result = view.writes[1][1];
      assert.deepEqual([session.completed_series, session.completed_repetitions,
        result.completed_series, result.completed_repetitions], [0, 0, 0, 0]);
    }
  });
}
