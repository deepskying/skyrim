import {test} from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
const source=readFileSync(new URL('../../native/src/activities.inc',import.meta.url),'utf8');
test('retired loot, sale and gift-lock paths cannot transfer companion inventory',()=>{
 assert.doesNotMatch(source,/void Sell\(|void Loot\(|bool HasSale\(|bool HasLoot\(|void LockPlayerGift\(/);
 assert.doesNotMatch(source,/StartActivity\(actor,merchant|StartActivity\(chosen,target/);
 assert.match(source,/kind!="carry"&&kind!="outfit"/);
 assert.match(source,/result\["loot"\]=false; result\["sell"\]=false/);
});
test('locked equipment remains in outfit selection and manual unlock is retained',()=>{
 assert.match(source,/candidates.push_back\(\{i,.*row.favorite,row.equipped\}\)/);
 assert.match(source,/else if\(!value&&old!=list.end\(\)\) list.erase\(old\)/);
});
