const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { test } = require("node:test");

const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function checkStatus(page, status, results, source = html) {
  const start = source.indexOf('id="page-' + page + '"');
  assert.notEqual(start, -1);
  const remaining = source.slice(start);
  const end = remaining.search(/<section\b[^>]*\bid="page-/);
  const fragment = end === -1 ? remaining : remaining.slice(0, end);
  const statusTag = fragment.match(new RegExp('<p\\b[^>]*\\bid="' + status + '"[^>]*>'));
  assert.ok(statusTag, "Place a permanent status paragraph in its own view");
  assert.match(statusTag[0], /\brole="status"/);
  assert.doesNotMatch(statusTag[0], /\baria-live="(?:off|assertive)"|\baria-hidden="true"|\shidden\b/);
  for (const id of results) {
    const list = fragment.match(new RegExp('<div\\b[^>]*\\bid="' + id + '"[^>]*>'));
    assert.ok(list, "Keep result list " + id + " separate");
    assert.ok(statusTag.index < list.index, "Put the status outside and before the result list");
    assert.doesNotMatch(list[0], /\baria-live=|\brole="(?:alert|status)"/);
  }
}

test("the measurement archive has its own non-urgent status, not a live result list", () =>
  checkStatus("measurements", "measurementMessage", ["measurementRecords"]));

test("training offers one status separate from its four result lists", () =>
  checkStatus("training", "trainingMessage", ["trainingSessions", "trainingResults", "gameSessions", "gameResults"]));

test("the contract detects silenced or urgent status and live result lists", () => {
  const status = 'id="measurementMessage" class="muted" role="status"';
  const list = 'id="measurementRecords" class="resource-list"';
  for (const broken of [
    html.replace(status, status + ' aria-live="off"'),
    html.replace(status, status.replace('role="status"', 'role="alert"')),
    html.replace(list, list + ' aria-live="polite"'),
  ]) {
    assert.notEqual(broken, html);
    assert.throws(() => checkStatus("measurements", "measurementMessage", ["measurementRecords"], broken));
  }
});
