import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import ts from 'typescript';
function load(name) {
  const source=readFileSync(new URL(`../src/arrows/${name}.ts`,import.meta.url),'utf8');
  const compiled=ts.transpileModule(source,{compilerOptions:{target:ts.ScriptTarget.ES2022,module:ts.ModuleKind.CommonJS}}).outputText;
  const exports={};new Function('exports',compiled)(exports);return exports;
}
const {bottlePlan,fillBottleCharge}=load('bottle-types'),{bottleDemo}=load('bottle-demo');
test('short charge crafts as many whole bottles as possible up to the target',()=>{
  const partial=bottlePlan(bottleDemo,{911:1},2);
  assert.equal(partial.ready,true);
  assert.equal(partial.quantity,2);
  assert.equal(partial.craftQuantity,1);
  assert.equal(partial.craftCharge,28);
  assert.equal(partial.mana,48);
  const empty=bottlePlan(bottleDemo,{912:1},2);
  assert.equal(empty.ready,false);
  assert.equal(empty.craftQuantity,0);
  const plan=bottlePlan(bottleDemo,{911:2},2);
  assert.equal(plan.craftQuantity,2);
  assert.equal(plan.ready,true);assert.equal(plan.needed,56);assert.equal(plan.mana,96);
});
test('bottle selection rejects fractions, missing materials and excessive quantities',()=>{
  for(const [selected,quantity] of [[{911:1.5},1],[{911:13},1],[{999:1},1],[{911:2},1.5],[{911:1000},1],[{911:2},10001]])
    assert.equal(bottlePlan(bottleDemo,selected,quantity).ready,false);
});
test('unsupported summons cannot become bottles even with enough materials',()=>{
  const plan=bottlePlan({...bottleDemo,selectedSpell:904},{911:12},1);
  assert.equal(plan.ready,false);assert.match(plan.spell.reason,/召唤/);
});

test('unsupported bottle spells are hidden by default and can be inspected explicitly',()=>{
  const {visibleBottleSpells}=load('bottle-types');
  assert.equal(visibleBottleSpells(bottleDemo.spells,'').length,5);
  assert.equal(visibleBottleSpells(bottleDemo.spells,'',true).length,6);
  assert.equal(visibleBottleSpells(bottleDemo.spells,'召唤').length,0);
  assert.equal(visibleBottleSpells(bottleDemo.spells,' 召唤 ',true).length,1);
});

test('collection is a searchable recipe that uses the regular bottle queue', () => {
  const {visibleBottleSpells}=load('bottle-types');
  const [recipe] = visibleBottleSpells(bottleDemo.spells, '采集');
  assert.equal(recipe.collection, true);
  assert.equal(recipe.effects[0].duration, 120);
  const plan = bottlePlan({...bottleDemo, selectedSpell: recipe.id}, {911: 3}, 2,
    {entries: [{kind: 'bottle', spell: recipe.id, remaining: 1}]});
  assert.equal(plan.craftQuantity, 2);
  assert.equal(plan.remaining, bottleDemo.limit - 1);
});

test('a minute of concentration reserves a full bottle cost without needing current mana',()=>{
  const state={...bottleDemo,selectedSpell:905};
  assert.equal(bottlePlan(state,{911:12,912:9,913:20},1).ready,false);
  const plan=bottlePlan(state,{911:12,912:9,913:20},1);
  assert.equal(plan.spell.seconds,60);assert.equal(plan.mana,0);assert.equal(plan.needed,1663);
  const funded=bottlePlan({...state,materials:[{id:911,name:'测试材料',count:30,units:100}]},{911:17},1);
  assert.equal(funded.ready,true);assert.equal(funded.mana,720);
});

test("automatic bottle quantity rounds down and respects shared queue capacity",()=>{
  assert.equal(bottlePlan(bottleDemo,{},0).maximum,0);
  assert.equal(bottlePlan(bottleDemo,{911:2},1).maximum,3);
  const capped=bottlePlan({...bottleDemo,limit:5},{911:12},5,{entries:[{kind:"bottle",spell:901,remaining:4}]});
  assert.equal(capped.maximum,1);
  assert.equal(capped.craftQuantity,1);
  assert.equal(bottlePlan({...bottleDemo,selectedSpell:904},{911:12},1).maximum,0);
});

test('one-click fill preserves chosen materials and the requested bottle quantity', () => {
  const selected = { 912: 1 };
  const before = bottlePlan(bottleDemo, selected, 5);
  const filled = fillBottleCharge(bottleDemo.materials, selected, before.needed - before.charge);
  assert.deepEqual(selected, { 912: 1 });
  assert.deepEqual(filled, { 911: 3, 912: 1 });
  const after = bottlePlan(bottleDemo, filled, 5);
  assert.equal(after.ready, true);
  assert.equal(after.quantity, 5);
  assert.equal(bottlePlan(bottleDemo, filled, undefined).quantity, 6);
});

test('partial fill respects inventory and submission caps while leaving the target intact', () => {
  const materials = Array.from({ length: 129 }, (_, i) => ({ id: i + 1, name: `Material ${i + 1}`, count: i === 0 ? 1200 : 1, units: 1 }));
  const state = { ...bottleDemo, materials };
  const filled = fillBottleCharge(materials, {}, 28 * 50);
  const plan = bottlePlan(state, filled, 50);
  assert.equal(filled[1], 999);
  assert.equal(Object.keys(filled).length, 128);
  assert.equal(plan.charge, 1126);
  assert.equal(plan.quantity, 50);
  assert.equal(plan.ready, true);
  assert.equal(plan.craftQuantity, 40);
  assert.equal(fillBottleCharge(materials, filled, plan.needed - plan.charge), filled);
  assert.equal(bottlePlan(state, { ...filled, 129: 1 }, 1).valid, false);
});
