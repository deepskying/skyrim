import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { test } from 'node:test';
import { createElement } from 'react';
import { renderToStaticMarkup } from 'react-dom/server';
import ts from 'typescript';

const source = readFileSync(new URL('../src/EquippedHud.tsx', import.meta.url), 'utf8');
const compiled = ts.transpileModule(source, { compilerOptions: { jsx: ts.JsxEmit.ReactJSX, module: ts.ModuleKind.CommonJS } }).outputText;
const exports = {};
const require = createRequire(import.meta.url);
const hudSource = readFileSync(new URL('../src/hud.ts', import.meta.url), 'utf8');
const hud = {};
new Function('exports', ts.transpileModule(hudSource, { compilerOptions: { target: ts.ScriptTarget.ES2022, module: ts.ModuleKind.CommonJS } }).outputText)(hud);
new Function('require', 'exports', compiled)((name) => name === './format' ? { formatDurability: value => value.toFixed(1) } : name === './hud' ? hud : require(name), exports);

test('large equipped snapshot stays bounded and reports hidden count', () => {
  const previousWindow = globalThis.window;
  globalThis.window = { innerHeight: 720 };
  try {
    const items = Array.from({ length: 30 }, (_, index) => ({ id: `${index}`, kind: 'weapon', title: `剑${index}`, detail: '右手', current: 50, maximum: 100 }));
    const normal = renderToStaticMarkup(createElement(exports.EquippedHud, { items }));
    const notified = renderToStaticMarkup(createElement(exports.EquippedHud, { items, hasNotification: true }));
    const normalCount = (normal.match(/class="durability-hud equipped-hud-item/g) ?? []).length;
    const notifiedCount = (notified.match(/class="durability-hud equipped-hud-item/g) ?? []).length;
    assert.ok(normalCount > 0 && normalCount < 30);
    assert.ok(notifiedCount < normalCount);
    assert.match(normal, new RegExp(`另有 ${30 - normalCount} 件装备`));
    assert.match(notified, new RegExp(`另有 ${30 - notifiedCount} 件装备`));
  } finally {
    globalThis.window = previousWindow;
  }
});

test('configured limits and measured space constrain the combined list', () => {
  for (const maximum of [4, 6, 8, 10, 12]) {
    assert.equal(exports.equippedHudCapacity(2160, false, maximum, 400, 46), maximum);
  }
  assert.equal(exports.equippedHudCapacity(2160, false), 8);
  assert.equal(exports.equippedHudCapacity(720, false, 12, 500, 46), 3);
  assert.equal(exports.equippedHudCapacity(400, true, 12, 500, 46), 0);
});

test('priority selects player weapons and follower warnings without reordering owners on wear', () => {
  const row = (id, ownerId, kind = 'weapon', weapon = true) => ({ id, ownerId, ownerName: ownerId === 20 ? '玩家' : '莉迪亚', kind, weapon, title: id, detail: '右手', current: 50, maximum: 100 });
  const items = [row('player-right', 20), row('player-left', 20), row('player-armor', 20, 'warning', false),
    row('follower-right', 100), row('follower-shield', 100, 'warning', false), row('follower-armor', 100, 'warning', false)];
  assert.deepEqual(hud.visibleEquippedHudItems(items, 4).map(row => row.id), ['player-right', 'player-left', 'follower-shield', 'follower-armor']);
  const worn = items.map(row => ({ ...row, current: row.current - 10 }));
  assert.deepEqual(hud.visibleEquippedHudItems(worn, 4).map(row => row.id), hud.visibleEquippedHudItems(items, 4).map(row => row.id));
  assert.notEqual(hud.hudOwnerColor(20), hud.hudOwnerColor(100));
  assert.notEqual(hud.hudOwnerColor(100), hud.hudOwnerColor(101));
  assert.equal(hud.hudOwnerColor(100), hud.hudOwnerColor(100));
});

test('owner badges remain distinct for same-name followers and duplicate item IDs', () => {
  const items = hud.normalizeEquippedHud([
    { id: 'sword', ownerId: 100, ownerName: '护卫', kind: 'weapon', title: '钢剑', detail: '右手', current: 50, maximum: 100 },
    { id: 'sword', ownerId: 101, ownerName: '护卫', kind: 'warning', title: '钢剑', detail: '右手', current: 20, maximum: 100 },
  ]);
  assert.equal(items.length, 2);
  const previousWindow = globalThis.window;
  globalThis.window = { innerHeight: 1080 };
  try {
    const markup = renderToStaticMarkup(createElement(exports.EquippedHud, { items }));
    assert.equal((markup.match(/class="hud-owner-badge"/g) ?? []).length, 2);
    assert.match(markup, /aria-label="低耐久"/);
    assert.equal((markup.match(/--owner-color:/g) ?? []).length, 2);
  } finally { globalThis.window = previousWindow; }
});

test('HUD row settings expose five choices and submit the selected limit', () => {
  const source = readFileSync(new URL('../src/EquipmentSettings.tsx', import.meta.url), 'utf8');
  const module = {};
  new Function('require', 'exports', ts.transpileModule(source, { compilerOptions: { jsx: ts.JsxEmit.ReactJSX, module: ts.ModuleKind.CommonJS } }).outputText)(name => name === './hud' ? hud : require(name), module);
  let draft = { lowDurabilityThreshold: 30, weaponDisplaySeconds: 3, enableLowDurabilityWarning: true };
  let sent;
  const nodes = tree => [tree, ...(Array.isArray(tree?.props?.children) ? tree.props.children.flat(Infinity) : [tree?.props?.children]).filter(Boolean).flatMap(child => typeof child === 'object' ? nodes(child) : [])];
  const render = () => module.EquipmentSettings({ draft, setDraft: value => { draft = value; }, send: (type, payload) => { sent = { type, payload }; } });
  const select = nodes(render()).find(node => node.type === 'select');
  assert.equal(select.props.value, 8);
  assert.deepEqual(select.props.children.map(option => option.props.value), [4, 6, 8, 10, 12]);
  select.props.onChange({ target: { value: '12' } });
  nodes(render()).find(node => node.type === 'button' && node.props.children === '保存配置').props.onClick();
  assert.equal(sent.type, 'saveSettings');
  assert.equal(sent.payload.hudMaxItems, 12);
  assert.equal(hud.normalizeHudMaxItems(7), 8);
  assert.equal(hud.normalizeHudMaxItems('12'), 8);
});
