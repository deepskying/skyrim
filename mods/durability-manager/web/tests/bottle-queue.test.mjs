import assert from 'node:assert/strict';
import { readFileSync, existsSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createRequire } from 'node:module';
import { test } from 'node:test';
import { createElement } from 'react';
import { renderToStaticMarkup } from 'react-dom/server';
import ts from 'typescript';
const require = createRequire(import.meta.url);
function load(path) {
  const compiled = ts.transpileModule(readFileSync(path, 'utf8'), {
    compilerOptions: { target: ts.ScriptTarget.ES2022, jsx: ts.JsxEmit.ReactJSX, module: ts.ModuleKind.CommonJS },
  }).outputText;
  const exports = {};
  new Function('require', 'exports', compiled)(id => {
    if (id.endsWith('.css')) return {};
    if (id === './useArrowBridge') return { nextArrowRequest: () => 1 };
    if (!id.startsWith('.')) return require(id);
    const base = resolve(dirname(path), id);
    return load(existsSync(`${base}.tsx`) ? `${base}.tsx` : `${base}.ts`);
  }, exports);
  return exports;
}
const root = fileURLToPath(new URL('../src/arrows/', import.meta.url));
const { MagicBottlesPage } = load(resolve(root, 'MagicBottles.tsx'));
const { CraftQueue } = load(resolve(root, 'CraftQueue.tsx'));
const { bottleDemo } = load(resolve(root, 'bottle-demo.ts'));
test('bottles show charge and per-bottle mana meters, plus a separate batch total', () => {
  const html = renderToStaticMarkup(createElement(MagicBottlesPage, {
    active: true, action: () => {}, state: { bottles: bottleDemo, resources: { magicka: 12 }, craftingAccess: { alchemy: true } },
  }));
  assert.equal((html.match(/role="meter"/g) ?? []).length, 2);
  assert.match(html, /充能制作后剩余/);
  assert.match(html, /单瓶法力制作后剩余/);
  assert.match(html, /本批总法力/);
  assert.match(html, /当前法力不足也可加入队列/);
  assert.doesNotMatch(html, /NaN|Infinity/);
});
test('shared queue shows repeated spell batches in order and cancellation only for bottles', () => {
  const row = { spell: 100, label: '4', total: 4, remaining: 4, progress: 1, manaPerArrow: 48 };
  const html = renderToStaticMarkup(createElement(CraftQueue, {
    orders: { reason: '等待法力恢复', entries: [
      { ...row, index: 0, orderID: 1, kind: 'arrow', name: '第一批箭' },
      { ...row, index: 1, orderID: 2, kind: 'bottle', name: '中间的瓶子' },
      { ...row, index: 2, orderID: 3, kind: 'arrow', name: '后来追加的箭' },
    ] }, onCancelBottle: () => {},
  }));
  assert.ok(html.indexOf('第一批箭') < html.indexOf('中间的瓶子'));
  assert.ok(html.indexOf('中间的瓶子') < html.indexOf('后来追加的箭'));
  assert.match(html, /等待法力恢复/);
  assert.equal((html.match(/>排队中</g) ?? []).length, 2);
  assert.equal((html.match(/>取消</g) ?? []).length, 1);
});

test('queue ceilings count every batch of the same type without counting the other type',()=>{
  const {planCraft}=load(resolve(root,'rules.ts'));
  const {bottlePlan}=load(resolve(root,'bottle-types.ts'));
  const entries=[{kind:'arrow',spell:901,remaining:5000},{kind:'bottle',spell:901,remaining:8000},{kind:'arrow',spell:901,remaining:4999}];
  const state={spells:[{id:901,craftable:true,adapter:{runtime:true,charge:1,gold:0}}],arrows:[{id:1,count:2,runtimeBase:true}],materials:[{id:2,count:2,units:1,kind:'ingredient'}],orders:{entries}};
  assert.match(planCraft(state,{spell:901,bases:[{id:1,count:2}],materials:[{id:2,count:2}]}).error,/排队数量/);
  assert.equal(planCraft(state,{spell:901,bases:[{id:1,count:1}],materials:[{id:2,count:1}]}).error,'');
  assert.equal(bottlePlan(bottleDemo,{911:1},1,{entries}).ready,true);
  assert.equal(bottlePlan(bottleDemo,{911:1},1,{entries:[{kind:'bottle',spell:901,remaining:10000}]}).ready,false);
});

test("native bottle craft and cancellation replies retain request correlation on success and rejection", () => {
  const native = readFileSync(new URL("../../../magic-arrows/native/src/main.cpp", import.meta.url), "utf8");
  const initialization = native.split("\n").find(line => line.includes("workshopReply={{"));
  for (const type of ["bottleCraft", "bottleCancel"]) assert.ok(initialization.includes(`type=="${type}"`));
  assert.ok(initialization.includes(`{"requestID",q.value("requestID",std::uint64_t{})}`));
  assert.ok(initialization.includes(`{"ok",false}`));
});
