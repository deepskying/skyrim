import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

const app = readFileSync(new URL('../src/App.tsx', import.meta.url), 'utf8');
const nav = readFileSync(new URL('../src/WorkshopNavigation.tsx', import.meta.url), 'utf8');
const css = readFileSync(new URL('../src/workshop.css', import.meta.url), 'utf8');

test('the enhancement rail entry is gone', () => {
  assert.match(nav, /export type Tab = 'workshop' \| 'arrows' \| 'bottles' \| 'soul' \| 'survival' \| 'settings'/);
  // No rail entry declares it any more - the comment above the type still explains why.
  assert.doesNotMatch(nav, /name: '装备强化'/);
  assert.doesNotMatch(nav, /id: 'enhancement'/);
  assert.doesNotMatch(app, /tab === 'enhancement'/);
  assert.doesNotMatch(app, /EquipmentEnhancementGrid/);
});

test('repair and the three offers share the detail grid for every owner', () => {
  const cards = readFileSync(new URL('../src/EnhancementPage.tsx', import.meta.url), 'utf8');
  assert.match(app, /<EnhancementPage item=\{selected\}/);
  assert.match(app, /<button type="button" className="care-card repair" disabled=\{!!repairBlocked\}/);
  assert.match(cards, /<button type="button" className=\{`care-card enhancement-card/);
  assert.match(cards, /<fieldset[^>]*disabled=\{locked\}/);
  assert.match(cards, /care-grid[\s\S]*\{children\}[\s\S]*displayedCards.map/);
  assert.doesNotMatch(app, /进入强化|setEnhancingId|!followerSelected/);
  assert.match(app, /send\('selectEquipment', \{ id: selected.id, actorId, equipmentEpoch \}/);
  assert.match(app, /send\(type, \{ ...data, actorId, equipmentEpoch \}/);
  assert.match(css, /\.care-grid \{ display: grid; grid-template-columns: repeat\(2,minmax\(0,1fr\)\)/);
  assert.match(css, /\.care-grid \.care-card \.care-title b .*border-radius: 4px/);
});
