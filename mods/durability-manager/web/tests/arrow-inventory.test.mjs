import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { test } from 'node:test';
import { createElement } from 'react';
import { renderToStaticMarkup } from 'react-dom/server';
import ts from 'typescript';

const require = createRequire(import.meta.url);
const source = readFileSync(new URL('../src/arrows/ArrowInventory.tsx', import.meta.url), 'utf8');
const compiled = ts.transpileModule(source, { compilerOptions: { target: ts.ScriptTarget.ES2022, jsx: ts.JsxEmit.ReactJSX, module: ts.ModuleKind.CommonJS } }).outputText;
const module = {};
new Function('require', 'exports', compiled)(require, module);
const { ArrowInventory } = module;
const arrows = [
  { id: 21, name: '火焰箭', count: 10, family: 'fire', damage: 20, equipped: true },
  { id: 10, name: '钢箭', count: 30, family: 'normal', damage: 10 },
];
const state = { arrows, ammoQueue: { available: true, enabled: true, ids: [21, 10], limit: 64 } };

function nodes(tree) {
  return [tree, ...[tree?.props?.children].flat(Infinity).filter(child => child && typeof child === 'object').flatMap(nodes)];
}
function tree(snapshot, action) {
  // Only event wiring is inspected here; browser tests exercise real React state and hit targets.
  const exports = {};
  new Function('require', 'exports', compiled)(name => name === 'react' ? { useState: initial => [initial, () => {}] } : require(name), exports);
  return exports.ArrowInventory({ state: snapshot, action });
}

test('queue cards offer immediate equip and a single remove control without reorder arrows', () => {
  const markup = renderToStaticMarkup(createElement(ArrowInventory, { state, action() {} }));
  assert.match(markup, /aria-label="立即使用钢箭"/);
  assert.equal((markup.match(/class="arrow-queue-actions"/g) ?? []).length, 2);
  assert.doesNotMatch(markup, /aria-label="前移|aria-label="后移|draggable/);
  const actions = [];
  const cards = nodes(tree(state, (type, data) => actions.push({ type, data })));
  cards.find(node => node.props?.['aria-label'] === '立即使用钢箭').props.onClick();
  assert.deepEqual(actions, [{ type: 'equip', data: { id: 10 } }]);
});

test('removing a queue card never triggers equip or consumes inventory', () => {
  const actions = [];
  const cards = nodes(tree(state, (type, data) => actions.push({ type, data })));
  cards.find(node => node.props?.['aria-label'] === '将钢箭移出使用队列').props.onClick();
  assert.deepEqual(actions, [{ type: 'queueEdit', data: { ids: [21], enabled: true } }]);
  assert.deepEqual(state.ammoQueue.ids, [21, 10]);
  assert.equal(arrows[1].count, 30);
});

test('out-of-stock, unusable, missing and unavailable queue cards cannot be equipped', () => {
  for (const snapshot of [
    { ...state, arrows: arrows.map(arrow => ({ ...arrow, count: 0 })) },
    { ...state, arrows: arrows.map(arrow => ({ ...arrow, usable: false })) },
    { ...state, arrows: [] },
    { ...state, ammoQueue: { ...state.ammoQueue, available: false } },
  ]) {
    const buttons = nodes(tree(snapshot, () => {})).filter(node => node.props?.className === 'arrow-queue-equip');
    assert.equal(buttons.length, 2);
    assert.ok(buttons.every(node => node.props.disabled));
  }
});
