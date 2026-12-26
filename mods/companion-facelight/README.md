# 冰霜与瑟拉娜的面部照明

将同目录的 IceSeranaFaceLight_DISTR.ini 放在 MO2 的 Facelight SE 模组根目录。依赖已启用的 SPID 和 Facelight.esp。两条独立规则按 NPC 基础记录筛选冰霜与原版瑟拉娜，其他 NPC 和玩家不受影响。

使用 FacelightTarget 脚本属性 FacelightTargetDummySpell 指定的常驻普通亮度能力 0x8255E，效果 0x8255D 使用光源 0x3FA58。无需手动施法。未改动 NPC、外观、最大光源数或原始法术。通过 po3_SpellPerkItemDistributor.log 检查分发，并在游戏里验证读档、跨区和夜间照明。
