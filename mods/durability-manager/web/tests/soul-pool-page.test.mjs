import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { test } from 'node:test';
import { createElement } from 'react';
import { renderToStaticMarkup } from 'react-dom/server';
import ts from 'typescript';

function load(name, reactOverride) {
  const source = readFileSync(new URL(`../src/${name}`, import.meta.url), 'utf8');
  const compiled = ts.transpileModule(source, { compilerOptions: { target: ts.ScriptTarget.ES2022, jsx: ts.JsxEmit.ReactJSX, module: ts.ModuleKind.CommonJS } }).outputText;
  const exports = {};
  const require = createRequire(import.meta.url);
  new Function('require', 'exports', compiled)(id => id === 'react' && reactOverride ? reactOverride : id === '../UpgradePlan' ? load('UpgradePlan.tsx') : id === './SoulGemIcon' ? load('arrows/SoulGemIcon.tsx') : id === './divine-demo' ? load('arrows/divine-demo.ts') : require(id), exports);
  return exports;
}
const { arrowDemo } = load('arrows/demo.ts');
const { SoulPoolPage } = load('arrows/SoulPool.tsx');
const markup = renderToStaticMarkup(createElement(SoulPoolPage, { state: arrowDemo, action: () => {}, active: true }));

test('refresh shows the native fee and disables unavailable or unaffordable requests', () => {
  const button = changes => {
    const state = { ...arrowDemo, soulPool: { ...arrowDemo.soulPool, ...changes } };
    const html = renderToStaticMarkup(createElement(SoulPoolPage, { state, action: () => {}, active: true }));
    return html.match(/<button[^>]*>刷新方案 · [\s\S]*?<\/button>/)?.[0];
  };
  assert.match(button({}), /刷新方案 · 200 金币/);
  assert.doesNotMatch(button({ gold: 200 }), /disabled/);
  for (const changes of [{ gold: 199 }, { enabled: false }, { available: false }, { canRefresh: false }, { refreshGold: undefined }, { canRefresh: undefined }]) {
    assert.match(button(changes), /disabled/);
  }
  assert.match(markup, /20% 重抽增幅及两套材料和数量/);
});

test('the withdrawal card retains candidate inputs and the batch action', () => {
  assert.match(markup, /role="group"/);
  assert.match(markup, /soul-gem-card/);
  assert.match(markup, /soul-gem-svg/);
  assert.ok((markup.match(/<path/g) ?? []).length >= 12, 'every card draws both diamonds');
  assert.match(markup, /fill="none"/);
  assert.ok((markup.match(/type="number"/g) ?? []).length >= 6, 'every candidate gets its own input');
  assert.equal(markup.includes('type="range"'), false, 'the slider is gone');
  assert.match(markup, /请填写兑换数量/);
  assert.match(markup, /12 \/ 20/);
});

test('each gem offers all-withdrawal and unavailable pools disable it', () => {
  const buttons = state => {
    const html = renderToStaticMarkup(createElement(SoulPoolPage, { state, action: () => {}, active: true }));
    return html.match(/<button class="soul-gem-withdraw-all"[\s\S]*?<\/button>/g) ?? [];
  };
  const available = buttons(arrowDemo);
  assert.equal(available.length, arrowDemo.soulPool.gems.length);
  arrowDemo.soulPool.gems.forEach((gem, index) => {
    assert.ok(available[index].includes(`全部提取（${gem.can}）`));
    assert.doesNotMatch(available[index], /disabled/);
  });
  for (const changes of [{ enabled: false }, { available: false }, { gems: arrowDemo.soulPool.gems.map(gem => ({ ...gem, can: 0 })) }]) {
    const disabled = buttons({ ...arrowDemo, soulPool: { ...arrowDemo.soulPool, ...changes } });
    assert.equal(disabled.length, 6);
    disabled.forEach(button => assert.match(button, /disabled/));
  }
});

test('all-withdrawal immediately requests only the clicked gem and lets native code choose the count', () => {
  const actions = [], cleared = [];
  const { SoulPoolPage: InteractivePage } = load('arrows/SoulPool.tsx', {
    useState: () => [{ 1: 2, 2: 1 }, value => cleared.push(value)],
  });
  const tree = InteractivePage({ state: arrowDemo, action: (...args) => actions.push(args), active: true });
  const buttons = [];
  const visit = node => {
    if (!node || typeof node !== 'object') return;
    if (Array.isArray(node)) return node.forEach(visit);
    if (node.type === 'button' && node.props.className === 'soul-gem-withdraw-all') buttons.push(node);
    visit(node.props?.children);
  };
  visit(tree);
  buttons.forEach((button, index) => {
    button.props.onClick();
    assert.deepEqual(actions[index], ['soulConvert', { level: arrowDemo.soulPool.gems[index].level, all: true }]);
    assert.deepEqual(cleared[index], {});
  });
  assert.equal(actions.length, 6);
});

test('the deposit list still renders and the pool meter is bordered', () => {
  assert.match(markup, /存入灵魂石/);
  assert.match(markup, /soul-meter-segments/);
});

test('an unrolled pool explains itself instead of showing a dead button', () => {
  const blank = { ...arrowDemo, soulPool: { ...arrowDemo.soulPool, options: [{ id: 0, materials: [] }, { id: 1, materials: [] }] } };
  const blankMarkup = renderToStaticMarkup(createElement(SoulPoolPage, { state: blank, action: () => {}, active: true }));
  assert.match(blankMarkup, /本级别暂无可用材料/, 'an empty plan names the real problem');
  assert.equal(blankMarkup.includes('材料不足'), false, 'the generic hint does not cover an empty roll');
});

test('upgrade requirements are inline badges with a count, one set per plan', () => {
  assert.match(markup, /soul-plans/);
  assert.equal((markup.match(/class="soul-plan(?: ready)?"/g) ?? []).length, 2, 'the tier offers two plans');
  assert.match(markup, /方案甲/);
  assert.match(markup, /方案乙/);
  assert.match(markup, /soul-requirement/);
  assert.match(markup, /8\/4/);
  assert.match(markup, /1850\/1000/);
  assert.match(markup, /按方案乙扩容/, 'the affordable plan keeps its own confirm button');
  assert.match(markup, /材料不足[\s\S]*?class="arrow-primary soul-plan-action" disabled/, 'the short plan stays locked');
  assert.doesNotMatch(markup.replace(/<[^>]*>/g, ''), /Skyrim\.esm|Complete Alchemy &amp; Cooking Overhaul\.esp/);
  assert.match(markup, /title="[^"]*来源：Complete Alchemy &amp; Cooking Overhaul\.esp"/, '材料来源只在悬停提示中显示');
  assert.equal(markup.includes('缺 1'), false, 'the missing hint is gone');
});


test('upgrade preview uses the saved random gain for both plans', () => {
  for (const gain of [1, 10, 11, 20, 90, 91, 100]) {
    const state = { ...arrowDemo, soulPool: { ...arrowDemo.soulPool, capacity: 173, upgradeGain: gain } };
    const html = renderToStaticMarkup(createElement(SoulPoolPage, { state, action: () => {}, active: true }));
    assert.ok(html.includes(`<strong>+${gain}<small>点</small></strong>`));
    assert.ok(html.includes(`<b>${173 + gain}</b>`));
    assert.match(html, /本次容量增加/);
    assert.match(html, /扩容后上限/);
    assert.ok(html.indexOf('soul-upgrade-preview') < html.indexOf('soul-plans'));
    assert.match(html, /1～100/);
    assert.match(html, /读档不会改变方案/);
  }
});


test('ten material kinds per plan stay visible and the confirm action repeats the gain', () => {
  const pool = { ...arrowDemo.soulPool, upgradeGain: 100, options: [0, 1].map(id => ({ id,
    materials: Array.from({ length: 10 }, (_, n) => ({ id: id * 100 + n, name: `材料${n + 1}`, source: 'Skyrim.esm', count: n + 1, owned: 10 })) })) };
  const html = renderToStaticMarkup(createElement(SoulPoolPage, { state: { ...arrowDemo, soulPool: pool }, action: () => {}, active: true }));
  assert.equal((html.match(/class="plan-caption">10 种材料/g) ?? []).length, 2);
  assert.equal((html.match(/class="soul-requirement-label"/g) ?? []).length, 20);
  assert.match(html, /按方案甲扩容 · \+100 点/);
  assert.match(html, /按方案乙扩容 · \+100 点/);
});


test('panel soul segments retain exact fractions after expansion and handle empty capacity',()=>{
  const widths=(points,capacity)=>{
    const html=renderToStaticMarkup(createElement(SoulPoolPage,{state:{...arrowDemo,soulPool:{...arrowDemo.soulPool,points,capacity}},action:()=>{},active:true}));
    assert.match(html,/aria-label="灵魂池容量"/);
    return [...html.matchAll(/<span style="width:([^%]+)%"/g)].map(m=>Number(m[1]));
  };
  assert.deepEqual(widths(12,20),[...Array(12).fill(100),...Array(8).fill(0)]);
  assert.deepEqual(widths(125,200),[...Array(12).fill(100),50,...Array(7).fill(0)]);
  assert.deepEqual(widths(0,20),Array(20).fill(0));
  assert.deepEqual(widths(20,20),Array(20).fill(100));
  assert.deepEqual(widths(30,20),Array(20).fill(100));
  assert.deepEqual(widths(12,0),Array(20).fill(0));
});


test('pool summary, collapsed rules and shared upgrade states', () => {
  assert.match(markup, /class="pool-stats"/);
  assert.match(markup, /<details class="upgrade-rules"><summary>扩容规则/);
  assert.ok(markup.indexOf('soul-plans') < markup.indexOf('upgrade-rules'));
  const { UpgradePlan } = load('UpgradePlan.tsx');
  const render = overrides => renderToStaticMarkup(createElement(UpgradePlan, {
    label: '方案甲', kind: '强化', materials: [{id: 1, name: '小麦', count: 2, owned: 2}],
    gold: 500, cost: 500, gain: 28, onApply() {}, ...overrides,
  }));
  assert.match(render({}), /可强化/);
  assert.doesNotMatch(render({}), /disabled/);
  assert.match(render({ gold: 499 }), /金币不足[\s\S]*disabled/);
  assert.match(render({ blocked: '需靠近炼金台' }), /需靠近炼金台[\s\S]*disabled/);
});
