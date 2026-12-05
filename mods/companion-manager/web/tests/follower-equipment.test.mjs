import {test} from 'node:test';
import assert from 'node:assert/strict';
import {fixture,simulate} from './fixture.mjs';
import {readSnapshot} from '../src/bridge.ts';
import {defaultBehavior} from '../src/behavior.ts';

test('follower durability defaults on and preserves explicit choices across snapshot refreshes',()=>{
 const state=fixture();
 assert.equal(readSnapshot(state).snapshot.settings.followerDurability??true,true);
 for(const value of [true,false,true]) {
  assert.ok(simulate(state,{session:state.session,command:'settings',key:'followerDurability',value}).ok);
  const result=readSnapshot(state);
  assert.equal(result.snapshot.settings.followerDurability,value);
  assert.equal(readSnapshot(result.snapshot).snapshot.settings.followerDurability,value);
 }
 assert.equal(defaultBehavior.loot,false);assert.equal(defaultBehavior.sell,false);
});
test('outfit favorites identify the exact garment and do not change worn pieces or saved outfits',()=>{
 const state=fixture(),actor=state.followers[0];
 const item=actor.outfits.items[1],other=actor.outfits.items[0];
 const before=structuredClone(actor.outfits.presets),otherBefore=structuredClone(other);
 assert.ok(simulate(state,{session:state.session,command:'favorite',actorId:actor.id,itemKey:item.key,value:false}).ok);
 assert.equal(item.favorite,false);assert.deepEqual(other,otherBefore);assert.deepEqual(actor.outfits.presets,before);
});
