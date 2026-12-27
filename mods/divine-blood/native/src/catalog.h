#pragma once
#include <array>
namespace divine_blood {
struct Recipe {const char* key;const char* name;const char* gain;unsigned form;};
inline constexpr std::array<Recipe,16> recipes{{
    Recipe{"health", "玛拉之血", "生命上限 +5", 0x800},
    Recipe{"magicka", "朱莉安诺斯之血", "魔力上限 +5", 0x802},
    Recipe{"stamina", "海尔辛之血", "体力上限 +5", 0x803},
    Recipe{"carry_weight", "泽尼萨尔之血", "负重上限 +10", 0xD74},
    Recipe{"health_rec", "斯丹达尔之血", "生命恢复 +0.01", 0xD75},
    Recipe{"magicka_rec", "玛格努斯之血", "魔力恢复 +0.01", 0xD77},
    Recipe{"stamina_rec", "塔洛斯之血", "体力恢复 +0.01", 0xD79},
    Recipe{"shout_rec", "阿卡托什之血", "龙吼冷却倍率 −0.0001", 0xD7B},
    Recipe{"magic_resist", "阿祖拉之血", "魔法抗性 +0.01", 0xD7D},
    Recipe{"fire_resist", "梅瑞狄亚之血", "火焰抗性 +0.01", 0xD80},
    Recipe{"frost_resist", "诺克图娜之血", "寒霜抗性 +0.01", 0xD82},
    Recipe{"electric_resist", "波耶希亚之血", "闪电抗性 +0.01", 0xD84},
    Recipe{"disease_resist", "魄伊特之血", "疾病抗性 +0.01", 0xD86},
    Recipe{"poison_resist", "纳米拉之血", "毒素抗性 +0.01", 0xD88},
    Recipe{"damage_resist", "大衮之血", "护甲值 +0.01", 0xD8A},
    Recipe{"speed_mult", "凯娜瑞斯之血", "移动速度 +0.01", 0xD8C},
}};
}
