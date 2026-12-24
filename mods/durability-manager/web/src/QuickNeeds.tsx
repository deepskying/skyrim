import { useEffect, useState } from 'react';
import type { WorkshopAction } from './bridge';
import type { Settings } from './types';
import { recyclingKeyCode, recyclingKeyLabel } from './recycling-hotkey';
import './shortcut-settings.css';

export const quickDefaults = { food: 60, water: 59, hold: true, alcohol: true, overflow: true };
type Target = 'food' | 'water';
const label = (key: number) => key === 0 ? '关闭' : key === 26 ? '[' : key === 27 ? ']' : recyclingKeyLabel(key);
const switches = {hold:'长按连续补充', alcohol:'饮水允许酒类', overflow:'允许恢复量溢出'};

export function QuickNeeds({ active, settings, send }: { active: boolean; settings: Settings; send: WorkshopAction }) {
  const saved = settings.quickNeeds ?? quickDefaults;
  const [draft, set] = useState(saved);
  const [capture, record] = useState<Target | null>(null);
  const [invalid, warn] = useState(false);
  useEffect(() => set(saved), [saved.food, saved.water, saved.hold, saved.alcohol, saved.overflow]);
  const dirty = (Object.keys(saved) as (keyof typeof saved)[]).some(k => saved[k] !== draft[k]);
  const { keyCode, shift, ctrl, alt } = settings.hotkey;
  const occupied = [draft.food, draft.water].find(k => k && settings.needsConflicts?.includes(k));
  const conflict = draft.food && draft.food === draft.water ? '进食和饮水需要不同的按键。' :
    keyCode && !shift && !ctrl && !alt && [draft.food,draft.water].includes(keyCode) ? '该按键已用于打开工坊。' :
    occupied ? label(occupied) + ' 已绑定游戏操作，请换键。' : '';

  useEffect(() => {
    if (!active) { record(null); return; }
    if (!capture) return;
    warn(false);
    const cancel = () => record(null);
    const accept = (code: number) => {
      if (code === 1) return cancel();
      if (!(code >= 59 && code <= 68) && ![87,88,26,27,211].includes(code)) return warn(true);
      set(prev => ({...prev, [capture]: code === 211 ? 0 : code}));
      cancel();
    };
    const keyboard = (e: KeyboardEvent) => {
      e.preventDefault();
      e.stopImmediatePropagation();
      if (e.repeat) return;
      const key = e.code || e.key;
      if (key === 'Escape') return cancel();
      if (e.altKey || e.ctrlKey || e.shiftKey || e.metaKey) return warn(true);
      accept(key === 'BracketLeft' || key === '[' ? 26 : key === 'BracketRight' || key === ']' ? 27 : recyclingKeyCode(key) ?? -1);
    };
    const native = (e: Event) => accept((e as CustomEvent<number>).detail);
    window.addEventListener('keydown', keyboard, true);
    window.addEventListener('needs-key', native);
    window.addEventListener('blur', cancel);
    send('captureNeeds', {active:true});
    return () => {
      window.removeEventListener('keydown', keyboard, true);
      window.removeEventListener('needs-key', native);
      window.removeEventListener('blur', cancel);
      send('captureNeeds', {active:false});
    };
  }, [active, capture, send]);

  return <section className="shortcut-box">
    <div className="shortcut-title"><h3>生存快捷操作</h3>
      <span>{capture ? '正在录入' : dirty ? '未保存' : '点击卡片改键'}</span>
    </div>
    <div className="needs-pair">{(['water','food'] as const).map(id =>
      <button type="button" key={id} className={id} aria-pressed={capture === id} disabled={!active}
        onClick={() => record(capture === id ? null : id)}>
        <svg viewBox="0 0 24 24" aria-hidden="true" fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round">
          {id === 'food' ? <path d="M3 11h18c0 5-4 9-9 9s-9-4-9-9ZM8 21h8M7 8c2-2-2-3 0-5m5 5c2-2-2-3 0-6m5 6c2-2-2-3 0-5"/> :
            <path d="M12 2C10 6 5 10 5 15a7 7 0 0 0 14 0c0-5-5-9-7-13Zm-4 13q0 3 3 4"/>}
        </svg>
        <span>{id === 'food' ? '快捷进食' : '快捷饮水'}<small>{id === 'food' ? '跳过生肉和生鱼' : draft.alcohol ? '优先无酒精饮品' : '仅无酒精饮品'}</small></span>
        <kbd>{capture === id ? '请按键' : label(draft[id])}</kbd>
      </button>)}</div>
    <div className="shortcut-grid">{(Object.keys(switches) as (keyof typeof switches)[]).map(id =>
      <label key={id}><input type="checkbox" checked={draft[id]} onChange={e=>set({...draft,[id]:e.target.checked})}/>{switches[id]}</label>)}</div>
    <footer>
      {capture ? <span role="status">{invalid && '不支持此按键。'}请单按 F1–F12 或 [ ]，Del 关闭，Esc 取消。</span> :
        conflict ? <span role="alert">{conflict}</span> :
        <span>轻按补充一件。{draft.hold && '长按一秒连续补充。'}可使用收藏的饮食，跳过任务物品。</span>}
      <button type="button" onClick={()=>{record(null); set(quickDefaults)}}>恢复默认</button>
      <button type="button" disabled={!!conflict || !!capture} onClick={()=>send('saveQuickNeeds',{settings:draft})}>保存生存快捷键</button>
    </footer>
  </section>;
}
