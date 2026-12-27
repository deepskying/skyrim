# Arcane Armory release requirements

- Since 0.53.1, use the fixed per-item base damage, Speed and armor rating in `source/catalog.json` and `source/shields_catalog.json` when rebuilding existing equipment for the -std- profile. The numeric values below describe the previous releases.

- Preserve Chinese names and user-approved geometric designs. Concepts first when requested; implement only after approval.
- Keep existing reduced emission. Bows use base damage 90 and Speed 1.5; greatswords use base damage 99 and Speed 1.2.
- Approved four-color materials: R5 绯玉霜华 (red), G7 青碧层晶 (green), B7 海蓝层晶 (blue), P3 幻紫欧泊 with the 0.51.9 anti-whitening correction (purple). Use the current greatsword3 material blocks/textures as references when applying to the next user-requested weapon group. Purple body emission is 1.3, edge 3.6 with color (0.58, 0.14, 1.0); do not restore the older pale P3. Roll out one selected weapon category at a time for in-game review.
- Maces use base damage 90 and Speed 1.0, as confirmed for the first mace set.
- Two-handed battleaxes use base damage 99 and Speed 1.2, confirmed for the first battleaxe set.
- Two-handed scythes use base damage 99 and Speed 1.2, confirmed for the first scythe set; use the existing TwoHandAxe animation type and WeaponBack attachment.
- Two-handed warhammers use base damage 99 and Speed 1.2, explicitly confirmed for the first set. Use vanilla IronWarhammer equipment keywords and WeaponBack attachment.
- One-handed war axes use base damage 80 and Speed 1.2, explicitly confirmed for the first set. Use vanilla IronWarAxe keywords and WeaponAxe attachment.
- Long daggers use base damage 75 and Speed 1.6, explicitly confirmed for the first dagger set. Preserve the extended blade proportions and vanilla dagger equipment type / WeaponDagger attachment.
- Preserve plugin name `ArcaneArsenal.esp`, ESL flag, Skyrim SE 1.5.97 compatibility, and all existing FormIDs. Never reuse retired IDs; 0x90C–0x918 includes the retired crystal test chest.
- For every newly added weapon, update the user's existing SPID file as part of delivery:
  `C:/Users/linos/Desktop/games/+skyrim/MO2/mods/功能模组-物品分发-SPID+CID配置-🟪🟨/-item_DISTR.ini`.
  The filename is `-item_DISTR.ini`, not a subdirectory `-item/_DISTR.ini`.
- Use the existing rule format `Item = <EditorID>|NONE|NONE|NONE|NONE|1|0.01`. Keep the literal chance value `0.01`; do not reinterpret it as `1` or alter other weapons' filters/probabilities. Do not switch Item to DeathItem without a user request.
- Back up the external SPID file before modifying it, avoid duplicate rules, verify EditorIDs against the built plugin, and preserve unrelated contents and encoding/newlines. Use the project SPID sync helper when available.
- Package and update the existing MO2 installation with visible version metadata and backups. Do not kill the running game. Build/verify/package first if installation must wait for it to close.
- Scope changes to this mod; unrelated workspace mods may be under active development. Commit or push only when requested.

- Crossbows use damage 95 and Speed 1.4, confirmed for the first set. Preserve the native Dawnguard crossbow skeleton, embedded controllers, BGED and bolt ammunition. The ESP masters are Skyrim.esm, Update.esm, Dawnguard.esm; self index is 3 (plugin-local identities unchanged).

- All staves were removed at user request in 0.51.1. Keep local range 0xB00–0xB7F retired; do not rebuild/install staff_plugin, staff assets, scripts or ArcaneStaves.dll unless explicitly reauthorized.

- First shield set: 绯玉日蚀、青碧折叶、海蓝潮门、幻紫星棱. User confirmed base armor 90 and SPID distribution in the existing `-item_DISTR.ini`. Preserve native SHIELD attachment, light-armor shield equipment, both-sex/race support, and local IDs 0xBA0–0xBAC. Shields use a separate `shields_catalog.json` and ARMO/ARMA records; do not count them as WEAP. Reuse the current 0.52.2 reduced weapon emission (body red/green/blue/purple: 0.45/0.55/0.55/0.50; edge: 1.20/1.35/1.45/1.20).
