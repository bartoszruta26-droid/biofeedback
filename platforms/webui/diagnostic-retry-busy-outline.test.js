"use strict";

const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const test=require("node:test");
const css=fs.readFileSync(path.join(__dirname,"styles.css"),"utf8");
const html=fs.readFileSync(path.join(__dirname,"index.html"),"utf8");
const app=fs.readFileSync(path.join(__dirname,"app.js"),"utf8");

test("the pending API retry button has a non-color border cue without becoming unfocusable",()=>{
 const pending=css.match(/#retryApiStatus\[aria-disabled="true"\]\s*\{([^{}]*)\}/);
 assert.ok(pending);
 assert.match(pending[1],/\bborder-style:\s*dashed\b/);
 assert.doesNotMatch(pending[1],/outline\s*:|pointer-events|visibility|display/);
 const button=html.match(/<button\b[^>]*\bid="retryApiStatus"[^>]*>/)?.[0];
 assert.ok(button);
 assert.doesNotMatch(button,/\sdisabled(?:\s|=|>)/);
 assert.match(app,/retryApiStatus\?\.setAttribute\("aria-disabled", "true"\)/);
 assert.match(app,/retryApiStatus\?\.setAttribute\("aria-disabled", "false"\)/);
});

test("focus indication on the retry stays separate from the pending border",()=>{
 assert.match(css,/#retryApiStatus:focus-visible\s*\{\s*outline:\s*2px solid currentColor;/);
 assert.match(css,/@media\s*\(forced-colors: active\)\s*\{\s*#retryApiStatus:focus-visible\s*\{\s*outline-color:\s*Highlight;/);
});
