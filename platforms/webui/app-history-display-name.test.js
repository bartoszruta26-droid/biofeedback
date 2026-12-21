"use strict";

const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const test=require("node:test");
const vm=require("node:vm");

const source=fs.readFileSync(path.join(__dirname,"app.js"),"utf8");
const start=source.indexOf("  function patientDisplayName(");
const end=source.indexOf("\n  function renderSimpleCollection",start);
assert.ok(start>=0&&end>start,"isolate the display-name formatter");
const displayName=vm.runInNewContext(source.slice(start,end)+"\npatientDisplayName;");

test("card names preserve original spacing within fields and use the same empty fallback",()=>{
  const values=[null,undefined,0,false,{},[],""," \t","\u00a0","\u3000"," Anna "," Żółć ","Łęk",
    "A\u0301","Jan  Maria","Jan\nX","〇","𐐷"];
  for(const firstName of values)for(const lastName of values){
    const fixture={firstName,lastName};
    const expected=[firstName,lastName].filter(value=>typeof value==="string")
      .map(value=>value.trim()).filter(Boolean).join(" ")||"Pacjent";
    assert.equal(displayName(fixture),expected);
  }
  assert.equal(displayName({}),"Pacjent");
});
