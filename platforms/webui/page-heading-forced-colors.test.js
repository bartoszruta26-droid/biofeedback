'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const test = require('node:test');

const css = fs.readFileSync(path.join(__dirname, 'styles.css'), 'utf8');

test('forced colors use the system highlight on the heading reached by the skip control', () => {
  const ordinary = '.page .page-heading h1[tabindex="-1"]:focus-visible {';
  const override = /@media \(forced-colors: active\)\s*\{\s*\.page h1\[tabindex="-1"\]:focus,\s*\.page \.page-heading h1\[tabindex="-1"\]:focus-visible\s*\{\s*outline-color:\s*Highlight;/;
  const match = override.exec(css);
  assert.ok(match);
  assert.ok(css.indexOf(ordinary) >= 0);
  assert.ok(match.index > css.indexOf(ordinary), 'the system color must follow the ordinary outline');
});
