import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { test } from 'node:test';
import { createElement } from 'react';
import { renderToStaticMarkup } from 'react-dom/server';
import ts from 'typescript';
function load(name, reactOverride) {
  const source=readFileSync(new URL(`../src/${name}`,import.meta.url),'utf8');
  const compiled=ts.transpileModule(source,{compilerOptions:{target:ts.ScriptTarget.ES2022,jsx:ts.JsxEmit.ReactJSX,module:ts.ModuleKind.CommonJS}}).outputText;
  const exports={},require=createRequire(import.meta.url);
  new Function('require','exports',compiled)(id=>id==='react'&&reactOverride?reactOverride:id==='./useArrowBridge'?{nextArrowRequest:()=>1}:id==='./divine-demo'?load('arrows/divine-demo.ts'):require(id),exports);
  return exports;
}
const {DivineBloodPage,DivinePoolStar}=load('arrows/DivineBlood.tsx');
const {arrowDemo}=load('arrows/demo.ts');
const render=state=>renderToStaticMarkup(createElement(DivineBloodPage,{state,active:true,action:()=>{}}));
test('sixteen divine cards and both pools use the shared capacity',()=>{
  const html=render(arrowDemo);
  assert.equal((html.match(/aria-pressed=/g)??[]).length,16);
  assert.match(html,/生命上限 \+5/);assert.match(html,/负重上限 \+10/);
  assert.match(html,/阿卡托什之血/);assert.match(html,/灵魂池/);assert.match(html,/炼金池/);
  assert.equal((html.match(/aria-valuemax="20"/g)??[]).length,2);
  assert.match(html,/所有神血使用同一份可充能药水清单/);assert.match(html,/成功后炼金池清空/);
  assert.match(html,/微型治疗药水数量/);assert.doesNotMatch(html,/蓝山花数量|小麦数量/);
  assert.match(html,/微型魔力药水数量/);
  assert.ok(arrowDemo.divineBlood.materials.every(material =>
    arrowDemo.divineBlood.cards.every(card => material.points[card.key] === material.points.health)));
  assert.doesNotMatch(html,/炼制数量/);assert.match(html,/class="divine-craft-button" disabled=""/);
  assert.match(html,/灵魂石/);assert.match(html,/POTION OFFERINGS/);assert.match(html,/灵魂与炼金六芒星/);
  assert.match(html,/普通灵魂石（充满）数量/);
});
test('missing plugin and out-of-range stations explain why crafting is unavailable',()=>{
  const html=render({...arrowDemo,divineBlood:{...arrowDemo.divineBlood,available:false},craftingAccess:{magic:false,normal:false,alchemy:false}});
  assert.match(html,/神血插件或灵魂池尚未就绪/);assert.match(html,/请靠近炼金台/);
  assert.match(html,/class="divine-craft-button" disabled=""/);
});
test('triangle outlines independently advance along their perimeter',()=>{
  const renderStar=(souls,alchemy,capacity=20)=>renderToStaticMarkup(createElement(DivinePoolStar,{souls,alchemy,capacity}));
  const offsets=html=>[...html.matchAll(/stroke-dashoffset="([^"]+)"/g)].map(m=>Number(m[1]));
  assert.deepEqual(offsets(renderStar(0,0)),[100,100,100,100]);
  assert.deepEqual(offsets(renderStar(20,20)),[0,0,0,0]);
  const partial=renderStar(15,5);
  assert.deepEqual(offsets(partial),[25,25,75,75]);
  assert.match(partial,/aria-label="灵魂池"[^>]*aria-valuenow="15"/);
  assert.match(partial,/aria-label="炼金池"[^>]*aria-valuenow="5"/);
  assert.doesNotMatch(partial,/<rect|clipPath|divine-triangle-fill/);
  assert.deepEqual(offsets(renderStar(-5,30)),[100,100,0,0]);
  const unavailable=renderStar(12,8,0);
  assert.deepEqual(offsets(unavailable),[100,100,100,100]);
  assert.doesNotMatch(unavailable,/NaN|Infinity/);
});

test('divine cost display uses the native quote and explains skill discount without absorption inflation',()=>{
  const blood={...arrowDemo.divineBlood,cards:arrowDemo.divineBlood.cards.map(c=>({...c,absorbed:500,soulCost:1,alchemyCost:1}))};
  const html=render({...arrowDemo,divineBlood:blood});
  assert.match(html,/每份消耗 1 点灵魂与 1 点炼金/);
  assert.match(html,/服用数量不影响费用/);
  assert.doesNotMatch(html,/基础费用增加|每吸收同类/);
});

function craftButton(selected, state = arrowDemo, pending) {
  const actions = [], selections = [];
  let hook = 0;
  const { DivineBloodPage: Page } = load('arrows/DivineBlood.tsx', {
    useState: initial => {
      const index = hook++;
      return [index === 1 ? selected : index === 3 ? pending : initial,
        index === 1 ? value => selections.push(typeof value === 'function' ? value(selected) : value) : () => {}];
    },
    useEffect: () => {}, useRef: () => ({ current: false }), useId: () => 'test',
  });
  const tree = Page({ state, active: true, action: (...args) => actions.push(args) });
  let button, fill;
  const inputs = [];
  const visit = node => {
    if (!node || typeof node !== 'object') return;
    if (Array.isArray(node)) return node.forEach(visit);
    if (node.type === 'button' && node.props.className === 'divine-craft-button') button = node;
    if (node.type === 'button' && node.props.children === '一键补充药水') fill = node;
    if (node.type === 'input') inputs.push(node);
    visit(node.props?.children);
  };
  visit(tree);
  return { button, actions, fill, selections, inputs, tree };
}

test('craft submits the selected potions and their quoted points only once', () => {
  const { button, actions } = craftButton({ 1001: 2, 1002: 1 });
  assert.equal(button.props.disabled, false);
  button.props.onClick(); button.props.onClick();
  assert.deepEqual(actions, [['divineCraft', {
    requestID: 1, epoch: 1, key: 'health', alchemyCost: 7, soulCost: 7, output: 1,
    materials: [{ id: 1001, count: 2, pointsPerItem: 5 }, { id: 1002, count: 1, pointsPerItem: 3 }],
  }]]);
});

test('stale, fractional and unavailable potion selections cannot craft', () => {
  const stocked = { ...arrowDemo, soulPool: { ...arrowDemo.soulPool, capacity: 200, points: 200 } };
  for (const [selection, state] of [
    [{ 9999: 1 }, arrowDemo],
    [{ 1001: 1.5 }, arrowDemo], [{ 1001: -1 }, arrowDemo],
    [{ 1001: 19 }, stocked],
  ]) {
    const { button, actions } = craftButton(selection, state);
    assert.equal(button.props.disabled, true);
    button.props.onClick();
    assert.deepEqual(actions, []);
  }
});


test('one-click potion fill reaches capacity with whole bottles and only edits quantities', () => {
  for (const [selected, expected] of [[{}, { 1001: 4 }], [{ 1002: 1 }, { 1001: 4, 1002: 1 }]]) {
    const controls = craftButton(selected);
    assert.equal(controls.fill.props.disabled, false);
    controls.fill.props.onClick();
    assert.deepEqual(controls.selections, [expected]);
    assert.deepEqual(controls.actions, [], 'filling never sends a spending request');
    assert.deepEqual(selected, Object.hasOwn(selected, 1002) ? { 1002: 1 } : {}, 'manual selection is not mutated');
    const next = craftButton(expected);
    assert.equal(next.fill.props.disabled, true, 'repeating fill adds nothing');
    assert.equal(next.button.props.disabled, false);
  }
});

test('one-click fill uses available stock and accepts a bottle larger than capacity', () => {
  const cases = [
    { materials: arrowDemo.divineBlood.materials.slice(0, 2).map(m => ({ ...m, count: m.id === 1001 ? 1 : 2 })), expected: { 1001: 1, 1002: 2 }, total: 11 },
    { materials: arrowDemo.divineBlood.materials.map(m => m.id === 1001 ? { ...m, points: { health: 25 } } : m), expected: { 1001: 1 }, total: 25 },
  ];
  for (const { materials, expected, total: expectedTotal } of cases) {
    const state = { ...arrowDemo, divineBlood: { ...arrowDemo.divineBlood, materials } };
    const controls = craftButton({}, state);
    controls.fill.props.onClick();
    assert.deepEqual(controls.selections, [expected]);
    const total = materials.reduce((sum, m) => sum + (expected[m.id] ?? 0) * (m.points.health ?? 0), 0);
    assert.equal(total, expectedTotal);
    assert.equal(craftButton(expected, state).fill.props.disabled, true);
  }
});

test('one-click fill is disabled for pending, invalid, full and unavailable selections', () => {
  const unavailable = { ...arrowDemo, divineBlood: { ...arrowDemo.divineBlood, available: false } };
  const empty = { ...arrowDemo, divineBlood: { ...arrowDemo.divineBlood, materials: [] } };
  const noCapacity = { ...arrowDemo, soulPool: { ...arrowDemo.soulPool, capacity: 0 } };
  for (const [selected, state, pending] of [
    [{}, arrowDemo, 1], [{ 9999: 1 }, arrowDemo], [{ 1001: 19 }, arrowDemo],
    [{ 1001: 4 }, arrowDemo], [{}, unavailable], [{}, empty], [{}, noCapacity],
  ]) {
    assert.equal(craftButton(selected, state, pending).fill.props.disabled, true);
  }
});

test('one-click fill stays within the native limit of 128 potion types', () => {
  const state = { ...arrowDemo, soulPool: { ...arrowDemo.soulPool, capacity: 200 },
    divineBlood: { ...arrowDemo.divineBlood, materials: Array.from({ length: 130 }, (_, id) => ({
      id: id + 2000, name: `药水${id}`, count: 1, points: { health: 1 },
    })) } };
  const controls = craftButton({}, state);
  controls.fill.props.onClick();
  assert.equal(Object.keys(controls.selections[0]).length, 128);
  assert.equal(craftButton(controls.selections[0], state).fill.props.disabled, true);
});


test('oversized potion can be entered manually and crafts using capped points with visible waste', () => {
  const state = { ...arrowDemo,
    soulPool: { ...arrowDemo.soulPool, points: 20 },
    divineBlood: { ...arrowDemo.divineBlood,
      cards: arrowDemo.divineBlood.cards.map(c => ({ ...c, soulCost: 1, alchemyCost: 1 })),
      materials: [{ id: 1001, name: '强效治疗药水', count: 3, points: { health: 25 } }],
    } };
  const empty = craftButton({}, state);
  const input = empty.inputs.find(node => node.props['aria-label'] === '强效治疗药水数量');
  assert.equal(input.props.max, 1);
  input.props.onChange({ target: { value: '1' } });
  assert.deepEqual(empty.selections, [{ 1001: 1 }]);
  const selected = craftButton({ 1001: 1 }, state);
  assert.equal(selected.fill.props.disabled, true);
  assert.equal(selected.button.props.disabled, false);
  const html = renderToStaticMarkup(selected.tree);
  assert.match(html, /aria-label="炼金池"[^>]*aria-valuenow="20"/);
  assert.match(html, /超出容量 5 点，炼制成功时舍弃/);
  assert.match(html, /舍弃 5 点余量/);
  selected.button.props.onClick();
  assert.deepEqual(selected.actions[0][1].materials, [{ id: 1001, count: 1, pointsPerItem: 25 }]);
  assert.equal(selected.actions[0][1].output, 20, 'overflow cannot create output beyond pool capacity');
});

test('one-click tops up a partial pool with one overflowing bottle and then stops', () => {
  const controls = craftButton({ 1001: 3, 1002: 1 }); // 18 of 20 points.
  controls.fill.props.onClick();
  assert.deepEqual(controls.selections, [{ 1001: 4, 1002: 1 }]); // 23 offered, 20 credited.
  const next = craftButton(controls.selections[0]);
  assert.equal(next.fill.props.disabled, true);
  assert.equal(next.button.props.disabled, false);
});
