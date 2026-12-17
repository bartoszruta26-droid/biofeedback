"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client");

test("two neutral writes that reuse a draft transport distinct nested snapshots", async () => {
  const pending = [];
  const reads = [];
  const client = createApiClient({
    fetchImpl(url, init) {
      return new Promise(resolve => pending.push({
        url, method: init.method,
        finish(receipt) {
          // Simulate a transport that only consumes its prepared body after editing continues.
          const body = typeof init.body === "string" ? JSON.parse(init.body) : init.body;
          reads.push({ url, method: init.method, body: structuredClone(body) });
          resolve({ ok: true, status: 200, text: async () => JSON.stringify(receipt) });
        }
      }));
    }
  });
  const draft = { label: "Wersja A", parts: [{ text: "Żółta próbka" }], selected: false };
  const first = client.updateResource("training-results", "fixture-1", 7, draft);
  draft.label = "Wersja B";
  draft.parts[0].text = "Niebieska próbka";
  draft.parts.push({ text: "Drugi element" });
  const second = client.updateResource("training-results", "fixture-1", 8, draft);
  draft.label = "Niewysłana edycja";
  draft.parts[0].text = "Niewysłana zmiana";
  draft.selected = true;
  assert.equal(pending.length, 2);
  pending[1].finish({ revision: 9 });
  pending[0].finish({ revision: 8 });
  assert.deepEqual(await Promise.all([first, second]), [{ revision: 8 }, { revision: 9 }]);
  assert.deepEqual(reads, [
    { url: "/api/v1/training-results/fixture-1", method: "PUT", body: {
      expected_version: 8, record: {
        label:"Wersja B", parts:[{text:"Niebieska próbka"},{text:"Drugi element"}], selected:false
      }
    }},
    { url: "/api/v1/training-results/fixture-1", method: "PUT", body: {
      expected_version: 7, record: {
        label:"Wersja A", parts:[{text:"Żółta próbka"}], selected:false
      }
    }}
  ]);
  assert.equal(draft.label, "Niewysłana edycja");
  assert.equal(draft.parts[0].text, "Niewysłana zmiana");
  assert.equal(draft.selected, true);
});
