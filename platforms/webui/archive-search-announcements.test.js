"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");
const html = fs.readFileSync(path.join(__dirname,"index.html"),"utf8");

function openingTag(id) {
  const matches = [...html.matchAll(new RegExp('<[^<>]+\\bid="' + id + '"[^<>]*>',"g"))];
  assert.equal(matches.length,1,id);
  return matches[0][0];
}

for (const [status, lists] of [
  ["measurementMessage", ["measurementRecords"]],
  ["patientSearchMessage", ["patientRecords"]],
  ["trainingSearchMessage", ["trainingSessions","trainingResults","gameSessions","gameResults"]]
]) {
  test(status + " announces search results without making result lists live", ()=>{
    const message = openingTag(status);
    assert.match(message, /\brole="status"/);
    assert.doesNotMatch(message, /\baria-live="(?:off|assertive)"|\baria-hidden="true"/);
    for (const id of lists) {
      const list = openingTag(id);
      assert.doesNotMatch(list, /\baria-live=|\brole="(?:log|alert|status)"/);
    }
  });
}
