// Manual browser fixture using the real HUD receiver; excluded from the game build.
import { useEffect } from 'react';
import { createRoot } from 'react-dom/client';
import { App } from '../src/App';
import type { HudMessage } from '../src/hud';
import '../src/styles.css';
import '../src/workshop.css';
import '../src/arrows/arrows.css';

const examples: Omit<HudMessage, 'id' | 'durationMilliseconds'>[] = [
  { kind: 'weapon', title: '精灵长剑', detail: '右手武器 · 当前耐久', current: 782, maximum: 1000 },
  { kind: 'warning', title: '精灵长剑 · 耐久不足', detail: '请及时修复装备', current: 128, maximum: 1000 },
  { kind: 'warning', title: '武器损坏', detail: '精灵长剑已损坏并分解，回收材料已放入背包。' },
  { kind: 'weapon', title: '附有强效火焰与寒霜双重附魔的传奇龙骨双手巨剑', detail: '双手武器 · 当前耐久', current: 12345, maximum: 20000 },
];
let id = 0;
const equipped = [
  { id: '1:1', kind: 'weapon', title: '精灵长剑', detail: '右手', current: 782, maximum: 1000 },
  { id: '1:2', kind: 'warning', title: '精灵长剑', detail: '左手', current: 128, maximum: 1000 },
  { id: '2:1', kind: 'warning', title: '钢制护甲', detail: '低耐久', current: 25, maximum: 100 },
  { id: '3:1', kind: 'warning', title: '皮靴', detail: '低耐久', current: 16, maximum: 100 },
];
function showEquipped(items = equipped) {
  window.DurabilityManager?.setPanelVisible(false);
  window.DurabilityManager?.clearHud();
  window.DurabilityManager?.updateEquippedHud(items);
}
function show(index: number) {
  window.DurabilityManager?.setPanelVisible(false);
  window.DurabilityManager?.showHud({ ...examples[index], id: ++id, durationMilliseconds: 10000 });
}
const orders = [
  { spell: 1, name: '奥术箭·火球术', family: 'fire', total: 12, remaining: 12, label: '12' },
  { spell: 2, name: '奥术箭·冰锥术', family: 'ice', total: 4500, remaining: 1500, label: '1.5K' },
  { spell: 3, name: '奥术箭·闪电术', family: 'shock', total: 6, remaining: 6, label: '6' },
];
const longOrders = Array.from({ length: 9 }, (_, index) => {
  const remaining = 10000 - index * 1250;
  const family = ['fire', 'ice', 'shock', 'poison', 'blood', 'holy', 'wind', 'water', 'earth'][index];
  return { spell: 100 + index, name: `奥术箭·示例法术${index + 1}`, family, total: 10000, remaining, label: `${remaining / 1000}K` };
});
function showOrders(paused = false, entries = orders) {
  window.DurabilityManager?.setPanelVisible(false);
  window.DurabilityManager?.updateCraftOrders({ paused, reason: paused ? '战斗中暂停' : '', entries });
}
function showMotion(recovered: boolean) {
  const bridge = window.DurabilityManager;
  if (!bridge) return;
  bridge.setPanelVisible(false);
  bridge.updatePlayerHud({ level: 21, experience: recovered ? 510 : 80, experienceNext: 600,
    fire: 0, frost: 50, shock: 0, magic: 25, poison: 0, disease: 0, armor: 1875, speed: 100,
    gold: 44735, weight: 251, carryWeight: 800, gameMinutes: 953,
    afflictions: recovered ? [] : [{ id: 1, kind: 'disease', name: '骨折热' }, { id: 3, kind: 'effect', name: '食物中毒' }],
  });
  bridge.updateSurvival((recovered ? [88, 74, 92] : [22, 18, 20]).map((current, id) => ({ id, current, maximum: 100, tier: 0 })));
  bridge.updateSoulPool({ enabled: true, points: recovered ? 17 : 3, capacity: 20, tier: 1 });
  bridge.updateCraftOrders({ paused: false, entries: orders.map(entry => ({ ...entry, remaining: recovered ? entry.total : Math.max(1, Math.floor(entry.total / 4)), label: recovered ? String(entry.total) : String(Math.max(1, Math.floor(entry.total / 4))) })) });
  bridge.updateEquippedHud(equipped.map((item, index) => ({ ...item,
    ownerId: index < 2 ? 20 : 4097, ownerName: index < 2 ? '玩家' : '莉迪亚',
    current: item.maximum * (recovered ? .85 : .2),
  })));
}
function Preview() {
  useEffect(() => { showEquipped(); }, []);
  return <>
    <style>{`body { min-width: 0; min-height: 100vh; background: repeating-linear-gradient(120deg, transparent 0 90px, #ffffff04 90px 91px), linear-gradient(135deg, #575a53, #323934 55%, #626359); }
      .hud-preview-controls { position: fixed; top: 30px; left: 30px; color: #e5e5e0; font: 14px "Segoe UI", "Microsoft YaHei", sans-serif; }
      .hud-preview-controls p { color: #bdbfb8; }
      .hud-preview-controls button { padding: 8px 12px; margin: 0 8px 8px 0; border: 1px solid #ffffff40; border-radius: 2px; background: #0006; }
    `}</style>
    <div className="hud-preview-controls"><h2>装备耐久提示</h2><p>样式预览 · 常显装备列表 · 临时通知显示 10 秒</p>
      <button onClick={() => showEquipped()}>常显装备</button>
      <button onClick={() => showEquipped([...equipped, ...equipped.map(item => ({ ...item, id: `${item.id}:extra` }))])}>多件装备</button>
      <button onClick={() => showEquipped(equipped.slice(0, 2))}>修复护甲与靴子</button>
      <button onClick={() => showEquipped([])}>卸下全部装备</button>
      <button onClick={() => window.DurabilityManager?.clearHud()}>模拟读档清空</button>
      <button onClick={() => showMotion(false)}>状态降低</button>
      <button onClick={() => showMotion(true)}>状态恢复</button>
      <button onClick={() => showOrders()}>制作队列</button>
      <button onClick={() => showOrders(true)}>队列暂停</button>
      <button onClick={() => showOrders(false, longOrders)}>长队列</button>
      {['普通耐久', '低耐久警告', '损坏提示', '长名称'].map((label, index) => <button key={label} onClick={() => show(index)}>{label}</button>)}
    </div>
    <App />
  </>;
}
createRoot(document.getElementById('root')!).render(<Preview />);
