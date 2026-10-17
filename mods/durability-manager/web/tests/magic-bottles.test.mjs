import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import ts from 'typescript';
function load(name) {
  const source=readFileSync(new URL(`../src/arrows/${name}.ts`,import.meta.url),'utf8');
  const compiled=ts.transpileModule(source,{compilerOptions:{target:ts.ScriptTarget.ES2022,module:ts.ModuleKind.CommonJS}}).outputText;
  const exports={};new Function('exports',compiled)(exports);return exports;
}
const {bottlePlan}=load('bottle-types'),{bottleDemo}=load('bottle-demo');
test('bottles require enough charge, while mana may recover in the queue',()=>{
  assert.equal(bottlePlan(bottleDemo,{911:1},2).ready,false);
  const plan=bottlePlan(bottleDemo,{911:2},2);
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
