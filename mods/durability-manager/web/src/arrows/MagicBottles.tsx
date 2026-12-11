import { ResourceMeter } from './ResourceMeter';
import { CraftQueue } from './CraftQueue';
import { useEffect, useRef, useState } from 'react';
import type { WorkshopAction } from '../bridge';
import type { ArrowState } from './types';
import { nextArrowRequest } from './useArrowBridge';
import { bottlePlan, fillBottleCharge, visibleBottleSpells } from './bottle-types';
import './bottles.css';

export function MagicBottlesPage({ state, action, active }: { state: ArrowState; action: WorkshopAction; active: boolean }) {
  const bottles = state.bottles;
  const [search, setSearch] = useState('');
  const [showUnsupported, setShowUnsupported] = useState(false);
  const [selected, setSelected] = useState<Record<number, number>>({});
  const [targets, setTargets] = useState<Record<number, number>>({});
  const [selectingSpell, setSelectingSpell] = useState<number>();
  const [pending, setPending] = useState<number>();
  const busy = useRef(false);
  useEffect(() => {
    setSelected({}); setTargets({}); setSelectingSpell(undefined); setPending(undefined); busy.current = false;
    if (active) action('page', { page: 'bottles' });
  }, [active, action]);
  useEffect(() => { setSelected({}); }, [bottles?.selectedSpell, bottles?.epoch]);
  useEffect(() => {
    if (selectingSpell === bottles?.selectedSpell) setSelectingSpell(undefined);
  }, [bottles?.selectedSpell, selectingSpell]);
  useEffect(() => {
    if (pending && state.workshopReply?.requestID === pending) {
      if (state.workshopReply.ok) setSelected({});
      setPending(undefined); busy.current = false;
    }
  }, [state.workshopReply, pending]);
  const plan = bottlePlan(bottles, selected, bottles ? targets[bottles.selectedSpell] : undefined, state.orders);
  const filled = !selectingSpell && bottles?.available && plan.spell && !plan.spell.reason && plan.valid && plan.charge < plan.needed
    ? fillBottleCharge(bottles.materials, selected, plan.needed - plan.charge) : selected;
  const canCraft = !!bottles?.available && !!state.craftingAccess?.alchemy && plan.ready && !pending && !selectingSpell;
  function selectSpell(spell: number) {
    if (spell === (selectingSpell ?? bottles?.selectedSpell)) return;
    setSelectingSpell(spell);
    action('bottleSelect', { spell });
  }
  function setTarget(spell: number, value: string) {
    const quantity = Math.max(0, Math.min(bottles?.limit ?? 10000, Math.floor(Number(value) || 0)));
    setTargets(previous => ({ ...previous, [spell]: quantity }));
    selectSpell(spell);
  }
  function craft() {
    if (!canCraft || !bottles || !plan.spell || busy.current) return;
    busy.current = true; const requestID = nextArrowRequest(); setPending(requestID);
    action('bottleCraft', { requestID, epoch: bottles.epoch, spell: plan.spell.id, quantity: plan.craftQuantity,
      mana: plan.spell.mana, charge: plan.spell.charge,
      materials: Object.entries(selected).filter(([, count]) => count > 0).map(([id, count]) => ({ id: Number(id), count })) });
  }
  function cancel(index: number) {
    if (!bottles || busy.current) return;
    busy.current = true; const requestID = nextArrowRequest(); setPending(requestID);
    action('bottleCancel', { requestID, epoch: bottles.epoch, index });
  }
  const visible = visibleBottleSpells(bottles?.spells ?? [], search, showUnsupported);
  useEffect(() => {
    if (!active || showUnsupported || selectingSpell || !plan.spell?.reason) return;
    const first = bottles?.spells.find(s => !s.reason);
    if (first) action('bottleSelect', { spell: first.id });
  }, [active, showUnsupported, selectingSpell, plan.spell?.id, plan.spell?.reason, bottles?.spells, action]);
  if (!active) return null;
  return <section className="bottle-page" aria-label="魔法瓶工坊">
    {!bottles?.available && <p role="alert" className="bottle-notice">魔法瓶组件尚未就绪，请启用 MagicBottles.esp 后重新读档。</p>}
    <div className="bottle-workbench">
      <section className="bottle-panel"><h2>1 · 选择魔法瓶配方</h2>
        <input aria-label="搜索魔法瓶配方" placeholder="搜索配方或已学会的自身增益…" value={search} onChange={e => setSearch(e.target.value)} />
        <label className="bottle-filter"><input type="checkbox" checked={showUnsupported} onChange={e => setShowUnsupported(e.target.checked)} />显示不支持的法术</label>
        <div className="bottle-spells">{visible.map(s => {
          const isSelected = s.id === bottles?.selectedSpell;
          const quantity = isSelected ? plan.quantity : targets[s.id];
          return <div key={s.id} className={`bottle-spell${isSelected ? ' selected' : ''}`}>
            <button type="button" aria-pressed={isSelected} disabled={!!pending} onClick={() => selectSpell(s.id)}>
              <b>{s.name}</b>{s.concentration && <small>引导封存 · {s.seconds ?? 60} 秒</small>}<span className="bottle-badges"><span className="bottle-badge bottle-badge-mana">法力 {s.mana} / 瓶</span><span className="bottle-badge bottle-badge-charge">充能 {s.charge} / 瓶</span></span>{s.reason && <small>{s.reason}</small>}
            </button>
            <label className="bottle-target"><small>制作数量</small><input aria-label={`${s.name}制作数量`} type="number" min={0} max={bottles?.limit} step={1} placeholder="0" value={quantity || ''} disabled={!!pending || !bottles?.available || !!s.reason} onChange={e => setTarget(s.id, e.target.value)} /></label>
          </div>;
        })}{!visible.length && <p className="bottle-muted">{search.trim() ? "没有符合搜索条件的法术。" : showUnsupported ? "尚未学会可列出的自身法术。" : "暂无可封存的增益法术，可勾选上方选项查看不支持原因。"}</p>}</div>
        {plan.spell && <div className="bottle-effects"><h3>封存效果</h3>{plan.spell.effects.map((e, i) => <p key={i}>{e.name}{e.magnitude > 0 ? ` · ${e.magnitude}${e.perSecond ? " / 秒" : ""}` : ''} · {e.duration} 秒</p>)}{plan.spell.reason && <p role="alert">{plan.spell.reason}</p>}</div>}
      </section>
      <section className="bottle-panel">
        <div className="bottle-panel-heading"><h2>2 · 选择充能药水</h2><button className="bottle-fill" type="button" disabled={!!pending || filled === selected} onClick={() => setSelected(filled)}>一键补足</button></div>
        <p className="bottle-muted">数值型药水与毒药可充能，取最强单项数值功效按强度和持续时间计点。治病、隐形等功能型功效与脚本功效不计点，魔法瓶成品不参与充能。</p>
        <div className="bottle-materials">{bottles?.materials.map(m => <label key={m.id}><span><b>{m.name}</b><span className="bottle-badges"><span className="bottle-badge bottle-badge-count">持有 {m.count}</span><span className="bottle-badge bottle-badge-charge">充能 {m.units} / 份</span></span></span><input aria-label={`${m.name}数量`} type="number" min={0} max={Math.min(999, m.count)} step={1} disabled={!!pending} value={selected[m.id] ?? 0} onChange={e => setSelected(prev => ({ ...prev, [m.id]: Number(e.target.value) }))} /></label>)}{!bottles?.materials.length && <p className="bottle-muted">没有适用的充能药水，或当前法术无法封存。</p>}</div>
      </section>
      <section className="bottle-panel bottle-summary"><h2>3 · 封存为魔法瓶</h2><div className="bottle-symbol" aria-hidden="true"><svg viewBox="0 0 80 90"><path d="M30 8h20v7h-4v22l21 32c4 6 0 12-7 12H20c-7 0-11-6-7-12l21-32V15h-4Z" fill="none" stroke="currentColor" strokeWidth="3"/><path d="M25 53h30l11 18c2 4-1 7-6 7H20c-5 0-8-3-6-7Z" fill="currentColor" opacity=".35"/><circle cx="39" cy="62" r="3" fill="currentColor"/><circle cx="49" cy="70" r="2" fill="currentColor"/></svg></div><h3>{plan.spell ? `魔法瓶·${plan.spell.name}` : '请选择增益法术'}</h3>
        <p className="bottle-batch">本批制作 <b>{plan.craftQuantity}</b> 瓶 <span>目标 {plan.quantity} 瓶</span></p>
        {plan.quantity > plan.remaining && <p role="status">当前法术还可排队 {plan.remaining} 瓶。</p>}
        {plan.valid && plan.spell && !plan.spell.reason && plan.charge < plan.needed &&
          <p role="status">{plan.craftQuantity > 0 ? '当前充能不足以达到目标，可先制作本批。' : '所选药水的充能不足以制作一瓶。'}</p>}
        {!plan.materialsValid && <p role="alert">请检查所选药水的持有量与数量，最多可选 128 种，每种最多 999 份。</p>}
        {plan.spell?.concentration && <p className="bottle-muted">饮用后持续 {plan.spell.seconds ?? 60} 秒，无需维持施法。法力与充能已按该时长计算。</p>}
        {plan.spell?.collection && <p className="bottle-muted">饮用后自动采集附近物品。可在「魔法瓶采集」设置中调整采集类别和战斗时是否暂停。</p>}
        <ResourceMeter name="充能" kind="charge" current={plan.charge} cost={plan.ready ? plan.craftCharge : plan.needed} />
        <ResourceMeter name="单瓶法力" kind="mana" current={state.resources?.magicka} cost={plan.spell?.mana ?? 0} />
        <p className="bottle-muted">本批总法力：{plan.mana}。当前法力不足也可加入队列，轮到本任务时逐瓶扣除。</p>
        <p className="bottle-muted">开始时消耗所选药水，多余充能不返还。关闭工坊后逐瓶消耗法力，法力不足时等待恢复；同法术成品自动堆叠。</p>
        {!state.craftingAccess?.alchemy && <p className="bottle-notice">请靠近炼金台后制作。</p>}
        <button className="bottle-primary" type="button" disabled={!canCraft} onClick={craft}>{pending ? '正在处理…' : canCraft ? `制作 ${plan.craftQuantity} 瓶并加入队列` : '确认并加入制作队列'}</button>
        {state.workshopReply?.type?.startsWith('bottle') && !state.workshopReply.ok && <p role="alert">{state.workshopReply.error}</p>}
        {state.message && <p role="status" className="bottle-muted">{state.message}</p>}
      </section>
    </div>
    <div className="bottle-bottom"><CraftQueue orders={state.orders} pending={!!pending} onCancelBottle={cancel} />
      <section className="bottle-panel"><h2>成品库存</h2><p className="bottle-muted">在背包的药水栏目饮用，直接获得封存效果。</p>{bottles?.products.filter(p => p.count > 0).map(p => <p key={p.id}>{p.name} <b>× {p.count}</b></p>)}{!bottles?.products.some(p => p.count > 0) && <p className="bottle-muted">尚无魔法瓶。</p>}</section></div>
  </section>;
}
