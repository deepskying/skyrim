import { useState } from 'react';
import type { WorkshopAction } from './bridge';
import type { Settings } from './types';
import { recyclingKeyLabel } from './recycling-hotkey';

export const quickDefaults = { food: 59, water: 60, hold: true, alcohol: true, overflow: true };
const keys = [0,59,60,61,62,63,64,65,66,67,68,87,88,26,27];
const label = (key: number) => key === 0 ? '关闭' : key === 26 ? '[' : key === 27 ? ']' : recyclingKeyLabel(key);

export function QuickNeeds({ settings, send }: { settings: Settings; send: WorkshopAction }) {
  const [draft, set] = useState(settings.quickNeeds ?? quickDefaults);
  const { keyCode, shift, ctrl, alt } = settings.hotkey;
  const conflict = draft.food && draft.food === draft.water ? '进食和饮水需要不同的按键。' :
    keyCode && !shift && !ctrl && !alt && [draft.food,draft.water].includes(keyCode) ? '该按键已用于打开工坊。' : '';
  return <details className="settings-common exchange-options">
    <summary>生存快捷操作　·　进食 {label(draft.food)}　饮水 {label(draft.water)}</summary>
    <p>轻按消耗一件，按住一秒后连续补充，松开停止。优先选用不溢出且最接近缺口的物品，恢复量相同时优先消耗低价物品。</p>
    <p>跳过生肉、生鱼、收藏和任务物品。饮水优先选非酒精饮品，没有合适的选择时才使用酒类。若其他模组占用功能键，可改用方括号键或关闭单项快捷键。</p>
    <div>{(['food','water'] as const).map((id,i)=><label key={id}>{i ? '快捷饮水' : '快捷进食'}
      <select value={draft[id]} onChange={e=>set({...draft,[id]:Number(e.target.value)})}>
        {keys.map(k=><option key={k} value={k}>{label(k)}</option>)}
      </select></label>)}</div>
    <div>{(['hold','alcohol','overflow'] as const).map((id,i)=><label key={id}>
      <input type="checkbox" checked={draft[id]} onChange={e=>set({...draft,[id]:e.target.checked})}/>
      {['长按连续补充','饮水时允许酒类','允许恢复量溢出'][i]}
    </label>)}</div>
    <footer className="setting-actions">{conflict && <span role="alert">{conflict}</span>}
      <button type="button" onClick={()=>set(quickDefaults)}>恢复默认</button>
      <button type="button" className="save" disabled={!!conflict} onClick={()=>send('saveQuickNeeds',{settings:draft})}>保存生存快捷键</button>
    </footer>
  </details>;
}
