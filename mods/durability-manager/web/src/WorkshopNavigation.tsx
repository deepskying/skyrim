// The 装备强化 rail entry was removed in 2.0.1: 装备养护 already owns repair and enhancement, and
// the detail panel now offers both as cards, so the separate page only duplicated the entry point.
export type Tab = 'workshop' | 'arrows' | 'bottles' | 'soul' | 'divine' | 'survival' | 'settings';
const entries: { id: Tab; icon: string; name: string }[] = [
  { id: 'workshop', icon: '◈', name: '装备养护' },
  { id: 'arrows', icon: '➶', name: '魔法箭' }, { id: 'bottles', icon: '⚗', name: '魔法瓶' }, { id: 'soul', icon: '❖', name: '灵魂池' }, { id: 'divine', icon: '✧', name: '神之血' }, { id: 'survival', icon: '✦', name: '体质强化' }, { id: 'settings', icon: '⚙', name: '工坊设置' },
];
export function WorkshopNavigation({ tab, forge, arrows, onChange }: { tab: Tab; forge: boolean; arrows: boolean; onChange: (tab: Tab) => void }) {
  return <aside className="workshop-rail"><div className="workshop-brand"><span>⚒</span><b>{arrows ? '冒险工坊' : '装备工坊'}</b><small>{arrows ? 'ADVENTURE WORKSHOP' : 'EQUIPMENT WORKSHOP'}</small></div><nav aria-label="工坊导航">{entries.filter(entry => (entry.id !== 'bottles' && entry.id !== 'arrows' && entry.id !== 'soul' && entry.id !== 'divine' && entry.id !== 'survival') || arrows).map(entry => <button key={entry.id} className={tab === entry.id ? 'active' : ''} onClick={() => onChange(entry.id)}><span>{entry.icon}</span>{entry.name}</button>)}</nav><div className="workshop-rail-foot"><i />{forge ? '锻造设施可用' : '随身装备管理'}<small>装备 · 强化 · 回收 · 魔法箭 · 魔法瓶 · 灵魂池 · 神之血{arrows ? ' · 体质强化' : ''}</small></div></aside>;
}
