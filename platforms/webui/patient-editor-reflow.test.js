/* SPDX-License-Identifier: MIT */
const assert=require("node:assert/strict");
const fs=require("node:fs");
const path=require("node:path");
const test=require("node:test");
const css=fs.readFileSync(path.join(__dirname,"styles.css"),"utf8");
const html=fs.readFileSync(path.join(__dirname,"index.html"),"utf8");

function assertReflow(styles){
 const dialog=styles.match(/\.patient-editor\s*\{([^}]+)\}/)?.[1]??"";
 const actions=styles.match(/(?:^|})\s*\.editor-actions\s*\{([^}]+)\}/)?.[1]??"";
 const buttons=styles.match(/\.editor-actions button\s*\{([^}]+)\}/)?.[1]??"";
 assert.match(dialog,/width:\s*min\(560px,\s*calc\(100%\s*-\s*32px\)\)/);
 assert.match(dialog,/max-height:\s*calc\(100%\s*-\s*32px\)/);
 assert.match(dialog,/(?:^|;)\s*overflow:\s*auto\b/);
 assert.match(actions,/display:\s*flex\b/);
 assert.match(actions,/flex-wrap:\s*wrap\b/);
 assert.match(buttons,/min-height:\s*44px\b/);
}

test("edit dialog has a bounded scroll area and wrapping actions",()=>{
 const dialog=html.match(/<dialog\b[^>]*id="patientEditDialog"[^>]*>([\s\S]*?)<\/dialog>/);
 assert.ok(dialog);
 const actions=dialog[1].match(/<div class="editor-actions">([\s\S]*?)<\/div>/)?.[1]??"";
 assert.match(actions,/id="cancelPatientEdit"/);
 assert.match(actions,/id="savePatientEdit"/);
 assertReflow(css);
});

test("clipping or refusing to wrap fails the layout contract",()=>{
 assert.throws(()=>assertReflow(css.replace(/(\.patient-editor\s*\{[^}]*?)overflow:auto/,"$1overflow:hidden")),/overflow/);
 assert.throws(()=>assertReflow(css.replace(/(\.editor-actions\s*\{[^}]*?)flex-wrap:wrap/,"$1flex-wrap:nowrap")),/flex-wrap/);
});
