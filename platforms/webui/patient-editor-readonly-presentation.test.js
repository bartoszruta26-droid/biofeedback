"use strict";

const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const test=require("node:test");
const css=fs.readFileSync(path.join(__dirname,"styles.css"),"utf8");

function declarations(pattern){
  const match=css.match(pattern);
  assert.ok(match,"expected an explicit rule for this editor state");
  return Object.fromEntries(match[1].split(";").filter(Boolean).map(part=>{
    const i=part.indexOf(":");
    return [part.slice(0,i).trim(),part.slice(i+1).trim()];
  }));
}

test("the pending editor distinguishes read-only text without relying on color",()=>{
  const edited=declarations(/\.resource-form input,\s*\.resource-form textarea\s*\{([^}]+)\}/);
  const pending=declarations(/\.patient-editor input:read-only,\s*\.patient-editor textarea:read-only\s*\{([^}]+)\}/);
  assert.match(edited.border,/\bsolid\b/);
  assert.equal(pending["border-style"],"dashed");
  assert.equal(pending.color,edited.color);
  assert.equal(pending.background,edited.background);
});
test("read-only notes and inputs do not disable selection or hide the keyboard outline",()=>{
  const pending=declarations(/\.patient-editor input:read-only,\s*\.patient-editor textarea:read-only\s*\{([^}]+)\}/);
  assert.notEqual(pending["user-select"],"none");
  assert.notEqual(pending["pointer-events"],"none");
  assert.notEqual(pending.outline,"none");
  assert.notEqual(pending.visibility,"hidden");
});
