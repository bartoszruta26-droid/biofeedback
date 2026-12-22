/* SPDX-License-Identifier: MIT */
"use strict";

const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const test=require("node:test");
const load=name=>fs.readFileSync(path.join(__dirname,name),"utf8");

test("editor status can wrap unbroken text without widening the two-column dialog",()=>{
 const css=load("styles.css");
 const block=css.match(/\.patient-editor \.editor-history\s*\{([^}]+)\}/);
 assert.ok(block,"status-specific rule");
 assert.match(block[1],/min-inline-size:\s*0\s*;/);
 assert.match(block[1],/overflow-wrap:\s*anywhere\s*;/);
 assert.doesNotMatch(block[1],/overflow:\s*hidden|white-space:\s*nowrap/);
 assert.match(css,/\.patient-editor \.editor-history\s*,\s*\.editor-actions\s*\{\s*grid-column:\s*1\s*\/\s*-1/);
});

test("the wrapping hook still belongs to the existing editor status before its actions",()=>{
 const content=load("index.html").match(/<dialog\b[^>]*id="patientEditDialog"[^>]*>([\s\S]*?)<\/dialog>/)?.[1];
 assert.ok(content);
 const status=content.match(/<p\b[^>]*id="patientEditMessage"[^>]*>/)?.[0];
 assert.ok(status);
 assert.match(status,/class="[^"]*\beditor-history\b/);
 assert.match(status,/role="status"/);
 assert.ok(content.indexOf(status)<content.indexOf('class="editor-actions"'));
});
