import type { Bottles } from './bottle-types';
export const bottleDemo: Bottles = {
  available: true, epoch: 1, selectedSpell: 901, limit: 10000, reason: '',
  spells: [
    { id: 901, name: '水下呼吸', reason: '', mana: 48, charge: 28, effects: [{ name: '水下呼吸', magnitude: 0, duration: 60 }] },
    { id: 902, name: '火焰斗篷', reason: '', mana: 84, charge: 38, effects: [{ name: '火焰斗篷', magnitude: 8, duration: 60 }] },
    { id: 903, name: '石肤术', reason: '', mana: 60, charge: 32, effects: [{ name: '护甲强化', magnitude: 60, duration: 60 }] },
    { id: 905, name: '治疗术', reason: '', concentration: true, seconds: 60, mana: 720, charge: 1663, effects: [{ name: '恢复生命', magnitude: 10, duration: 60, perSecond: true }] },
    { id: 904, name: '召唤烈焰侍灵', reason: '含脚本、召唤、变身或其他不受支持效果', mana: 90, charge: 40, effects: [{ name: '召唤烈焰侍灵', magnitude: 0, duration: 60 }] },
    { id: 906, name: '采集', reason: '', collection: true, mana: 40, charge: 51, effects: [{ name: '采集', magnitude: 0, duration: 120 }] },
  ],
  materials: [{ id: 911, name: '魔法恢复药水', count: 12, units: 50 }, { id: 912, name: '抗魔药水', count: 9, units: 25 }, { id: 913, name: '治疗药水', count: 20, units: 10 }],
  products: [{ id: 921, name: '魔法瓶·水下呼吸', count: 6 }], orders: [],
};
