import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import ts from 'typescript';

const source = readFileSync(new URL('../src/affliction-motion.ts', import.meta.url), 'utf8');
const compiled = ts.transpileModule(source, { compilerOptions: { target: ts.ScriptTarget.ES2022, module: ts.ModuleKind.ES2022 } }).outputText;
const { mergeAfflictions, settleAfflictions } = await import(`data:text/javascript;base64,${Buffer.from(compiled).toString('base64')}`);
const disease = { id: 1, name: '骨折热', kind: 'disease' };
const food = { id: 3, name: '食物中毒', kind: 'effect' };

test('initial and reset snapshots show actual statuses without entrance or exit animations', () => {
  const initial = mergeAfflictions([], [disease, food], false);
  assert.ok(initial.every(item => item.phase === 'steady'));
  assert.deepEqual(mergeAfflictions(initial, [], false), []);
});

test('removed effects fade before removal and returning effects cancel their exit', () => {
  const initial = mergeAfflictions([], [disease], false);
  const added = mergeAfflictions(initial, [disease, food], true);
  assert.equal(added.find(item => item.id === food.id).phase, 'entering');
  const leaving = mergeAfflictions(added, [disease], true);
  assert.equal(leaving.find(item => item.id === food.id).phase, 'leaving');
  assert.deepEqual(settleAfflictions(leaving).map(item => item.id), [disease.id]);
  const returned = mergeAfflictions(leaving, [disease, food], true);
  assert.equal(returned.filter(item => item.id === food.id).length, 1);
  assert.equal(returned.find(item => item.id === food.id).phase, 'steady');
  assert.equal(settleAfflictions(returned).length, 2);
});

test('curing one disease never displays two diseases during the transition', () => {
  const initial = mergeAfflictions([], [disease, food], false);
  const next = { id: 2, name: '关节痛', kind: 'disease' };
  const changed = mergeAfflictions(initial, [next, food], true);
  assert.deepEqual(changed.filter(item => item.kind === 'disease').map(item => item.id), [next.id]);
});
