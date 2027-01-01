"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function assertImplicitLabels(source, formId, ids) {
  const form = source.match(new RegExp('<form\\b[^>]*\\bid="' + formId + '"[^>]*>([\\s\\S]*?)<\\/form>', "i"))?.[1];
  assert.ok(form, "expected form: " + formId);
  for (const id of ids) {
    const field = new RegExp('<(?:input|select)\\b[^>]*\\bid="' + id + '"[^>]*>', "gi");
    assert.equal([...form.matchAll(field)].length, 1, id + ": unique field in its form");
    const labels = [...form.matchAll(/<label\b[^>]*>([\s\S]*?)<\/label>/gi)]
      .filter(([, label]) => [...label.matchAll(field)].length === 1);
    assert.equal(labels.length, 1, id + ": field has an enclosing label");
    const label = labels[0][1];
    assert.equal([...label.matchAll(/<(?:input|select|textarea|button)\b/gi)].length, 1,
      id + ": enclosing label is not shared by different controls");
    const visibleText = label.replace(/<select\b[^>]*>[\s\S]*?<\/select>/gi, "")
      .replace(/<[^>]*>/g, "").replace(/&nbsp;/gi, " ").trim();
    assert.ok(visibleText, id + ": label is nonempty without placeholder or option text");
  }
}

const training = ["trainingPatient", "trainingExercise", "trainingSeries",
  "trainingRepetitions", "trainingTargetForce"];
const game = ["gamePatient", "gameIdentifier", "gameExerciseName", "gameScore"];
test("training inputs and select have individual visible labels", () => {
  assertImplicitLabels(html, "trainingEntryForm", training);
});
test("game result inputs and select have individual visible labels", () => {
  assertImplicitLabels(html, "gameEntryForm", game);
});
test("placeholder text and a select option do not replace a label", () => {
  const inputOnly = html.replace(/(<label>)Identyfikator gry(<input\b)/, "$1$2");
  const optionOnly = html.replace(/(<label>)Pacjent(<select id="gamePatient")/, "$1$2");
  assert.notEqual(inputOnly, html);
  assert.notEqual(optionOnly, html);
  assert.throws(() => assertImplicitLabels(inputOnly, "gameEntryForm", game), /gameIdentifier: label is nonempty/);
  assert.throws(() => assertImplicitLabels(optionOnly, "gameEntryForm", game), /gamePatient: label is nonempty/);
});
