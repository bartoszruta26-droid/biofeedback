"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");

const html = fs.readFileSync(path.join(__dirname, "index.html"), "utf8");

function pageMarkup(source) {
  const starts = [...source.matchAll(/<section\b[^>]* class="page(?: [^"]*)?"[^>]*\bid="(page-[a-z]+)"[^>]*>/g)];
  const mainEnd = source.indexOf("</main>");
  assert.ok(mainEnd > 0);
  return new Map(starts.map((entry, index) => {
    const end = starts[index + 1]?.index ?? mainEnd;
    return [entry[1], {tag: entry[0], body: source.slice(entry.index + entry[0].length, end)}];
  }));
}

function assertOwnHeading({tag, body}) {
  const label = tag.match(/\baria-labelledby="([^"]+)"/)?.[1];
  const headings = [...body.matchAll(/<h1\b([^>]*)>([\s\S]*?)<\/h1>/g)];
  assert.equal(headings.length, 1, "one primary heading per page");
  const [, attributes, title] = headings[0];
  const headingId = attributes.match(/\bid="([^"]+)"/)?.[1];
  assert.ok(headingId, "heading has an ID");
  assert.equal(label, headingId, "page label is its own primary heading");
  assert.ok(title.replace(/<[^>]*>/g, "").trim(), "heading has nonempty text");
}

for (const name of ["dashboard", "measurements", "patients", "training", "devices", "diagnostics", "settings"]) {
  test("page owns its accessible heading: " + name, () => {
    const section = pageMarkup(html).get("page-" + name);
    assert.ok(section, "page section exists");
    assertOwnHeading(section);
  });
}

test("wrong, missing-first-level and blank headings fail the page contract", () => {
  const {tag, body} = pageMarkup(html).get("page-training");
  assert.throws(() => assertOwnHeading({tag: tag.replace("trainingTitle", "patientRecordsTitle"), body}), /own primary heading/);
  assert.throws(() => assertOwnHeading({tag, body: body.replace(/<h1\b([^>]*)>(.*?)<\/h1>/, "<h2$1>$2</h2>")}), /one primary heading/);
  assert.throws(() => assertOwnHeading({tag, body: body.replace(/<h1\b([^>]*)>(.*?)<\/h1>/, "<h1$1> </h1>")}), /nonempty text/);
});
