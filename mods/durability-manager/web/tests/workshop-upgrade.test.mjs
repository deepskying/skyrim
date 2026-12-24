import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';

const native = readFileSync(new URL('../../native/src/main.cpp', import.meta.url), 'utf8');
const begin = native.indexOf('void ApplyEnhancementCard(');
const apply = native.slice(begin, native.indexOf('void ', begin + 25));

test('equipped enhancement source contract: validate, unequip, re-resolve, then pay once', () => {
  // Engine integration guards, not a substitute for an in-game equip/unequip test.
  assert.doesNotMatch(native, /blockedReason = "请先卸下装备"|SendState\("请先卸下该装备再替换附魔/);
  assert.ok(apply.indexOf('player->GetItemCount(material)') < apply.indexOf('equipment.Prepare()'));
  assert.ok(apply.indexOf('equipment.Prepare()') < apply.indexOf('player->RemoveItem(material, count'));
  assert.equal((apply.match(/player->RemoveItem\(material, count/g) ?? []).length, 1);
  assert.match(apply, /instance = ResolveEquipmentInstance\(\*key, owner\);/);
  assert.match(apply, /const auto restored = equipment.Restore\(\);/);
  assert.ok(apply.indexOf('equipment.LeaveUnequipped()') < apply.indexOf('DowngradeProtectedEquipment'));
  assert.ok(apply.indexOf('equipment.LeaveUnequipped()') < apply.indexOf('owner->RemoveItem(instance->item'));
  assert.match(apply, /金币和材料已退还/);
});

test('restore source contract: exact instance, original hands, occupied-slot guard, no force', () => {
  const restore = native.slice(native.indexOf('class WorkshopEquipmentRestore'), begin);
  assert.match(restore, /ItemKey key_;/);
  assert.match(restore, /GetCount\(\) > 1/);
  assert.match(restore, /slotID_ = .*0x13F45.*left \? 0x13F43 : 0x13F42/);
  assert.match(restore, /owner_->GetEquippedObject\(false\)/);
  assert.match(restore, /owner_->GetEquippedObject\(true\)/);
  assert.match(restore, /otherArmor->GetSlotMask\(\)/);
  assert.match(restore, /UnequipObject\(.*false, false, false, true\)/);
  assert.match(restore, /EquipObject\(.*false, false, false, true\)/);
  assert.ok((restore.match(/ResolveEquipmentInstance\(key_, owner_\)/g) ?? []).length >= 4);
});

test('one gold fee feeds the same material ledger as recipe gold', () => {
  const costs = native.slice(native.indexOf('GetCardMaterials('), native.indexOf('EligibleCardTypes('));
  assert.equal((costs.match(/enhancement::GoldFee\(/g) ?? []).length, 1);
  assert.match(costs, /materials\[material\]/);
  assert.doesNotMatch(costs, /lateGold \* extra/);
});

test('workshop audio defaults to failure and plays success only at native outcomes', () => {
  assert.match(native, /if \(g_settings\.enableWorkshopSounds && !a_editorID\.empty\(\)\) RE::PlaySound\(a_editorID\.c_str\(\)\)/);
  assert.match(native, /std::string soundFailure = "UIMenuCancel"/);
  assert.match(native, /std::string soundRefreshCards = "UISmithingCreateGeneric"/);
  assert.match(native, /std::string soundEnhanceDismantle = "UILockpickingPickBreak"/);
  assert.match(apply, /feedback\.resultSound = g_settings\.soundEnhanceSuccess;/);
  assert.match(apply, /feedback\.resultSound = g_settings\.soundEnhanceDismantle;/);
  assert.match(native, /g_settings\.soundRepairWeapon : g_settings\.soundRepairArmor/);
  assert.match(native, /key == "ENABLEWORKSHOPSOUNDS"/);
  assert.match(native, /section == "\[WORKSHOPSOUNDS\]"/);
  const ini = readFileSync(new URL('../../packaging/DurabilityManager.ini', import.meta.url), 'utf8');
  const sounds = ini.slice(ini.indexOf('[WorkshopSounds]'));
  assert.match(sounds, /RefreshCards=UISmithingCreateGeneric/);
  assert.match(sounds, /EnhanceDismantle=UILockpickingPickBreak/);
  assert.match(sounds, /Click=UIMenuOK/);
  const app = readFileSync(new URL('../src/App.tsx', import.meta.url), 'utf8');
  const settings = readFileSync(new URL('../src/GeneralSettings.tsx', import.meta.url), 'utf8');
  assert.match(settings, /aria-label="工坊操作音效"/);
  assert.match(app, /enableWorkshopSounds: flag\(rawSettings.enableWorkshopSounds, true\)/);
});

test('all seven card types have distinct fills and tiers have increasing depth', () => {
  const css = readFileSync(new URL('../src/styles.css', import.meta.url), 'utf8');
  const colors = [];
  for (const type of ['performance', 'weight', 'speed', 'durability', 'wear', 'charge', 'enchantment']) {
    colors.push(css.match(new RegExp(`\\.enhancement-card\\.${type} \\{ --card-rgb: ([^;]+);`))?.[1]);
  }
  assert.ok(colors.every(Boolean));
  assert.equal(new Set(colors).size, 7);
  assert.match(css, /--card-depth: \.14/);
  assert.match(css, /--card-depth: \.44/);
});


test('magic arrow audio surrounds only committed crafting, after both native output routes', () => {
  const arrows = readFileSync(new URL('../../../magic-arrows/native/src/main.cpp', import.meta.url), 'utf8');
  const bridge = readFileSync(new URL('../../../workshop/native/src/workshop_bridge.h', import.meta.url), 'utf8');
  const start = arrows.indexOf('}else if(type=="craft"){');
  const craft = arrows.slice(start, arrows.indexOf('}else if(type=="equip")', start));
  assert.equal((arrows.match(/ArrowCraftFeedback feedback/g) ?? []).length, 1);
  assert.match(bridge, /bool success = false/);
  const guard = craft.indexOf('ArrowCraftFeedback feedback');
  const success = craft.indexOf('feedback.success = true');
  for (const route of ['runtime_binding::Commit(', 'crafting::Commit(']) {
    assert.ok(craft.indexOf(route) > guard);
    assert.ok(craft.indexOf(route) < success);
  }
  assert.match(native, /ArrowCraftFeedback::ArrowCraftFeedback\(\) \{ PlayWorkshopClick\(\); \}/);
  assert.match(native, /PlayWorkshopSound\(success \? g_settings\.soundArrowCraft : g_settings\.soundFailure\)/);
});

test('stale maintenance actions cannot charge the player or change another actor', () => {
  const dispatch = native.slice(native.indexOf('type == "selectEquipment"'), native.indexOf('type == "hudHidden"'));
  assert.match(dispatch, /actorID != g_maintenanceActor/);
  assert.match(dispatch, /equipmentEpoch.*g_stateEpoch/);
  assert.match(dispatch, /ApplyEnhancementCard\(owner,/);
  assert.match(apply, /WorkshopEquipmentRestore equipment\(\*key, owner\)/);
  assert.match(apply, /owner->RemoveItem\(instance->item/);
  assert.doesNotMatch(apply, /player->RemoveItem\(instance->item|owner->RemoveItem\(material/);
});
