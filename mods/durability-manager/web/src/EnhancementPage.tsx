import { useEffect, useRef, useState } from 'react';
import { cardIcons, cardLabels, confirmationKey, failureDescription } from './enhancement';
import { costLabel, missingCost } from './cost';
import { createRefreshTransition, type RefreshView } from './refresh';
import type { EnhancementCard, EquipmentItem, ForgeState, MaterialRequirement, RefreshResult } from './types';

let refreshSequence = 0;

export function MaterialList({ materials, badges = false }: { materials: MaterialRequirement[]; badges?: boolean }) {
  if (!materials.length) return null;
  return <span className={badges ? 'material-badges' : 'materials'}>
    {badges && <span className="material-caption">所需材料 <span>持有 / 需要</span></span>}
    {materials.map(({ name, owned, required, isGold }, index) => {
      const shortage = required - owned;
      const tone = shortage > 0 ? 'missing' : isGold ? 'gold' : '';
      return <span key={`${name}-${index}`} className={tone}
        title={`${name} · 持有 ${owned}，需要 ${required}${shortage > 0 ? `，还缺 ${shortage}` : ''}`}>
        {name}<b>{owned} / {required}</b>
      </span>;
    })}
  </span>;
}

function CardEffect({ card }: { card: EnhancementCard }) {
  const change = card.preview.find(row => row.label !== '强化等级');
  if (!change || card.type === 'enchantment') return <strong>{card.value}</strong>;
  return <strong title={card.value}>{change.label.split('（')[0]} <span>{change.before} → </span>{change.after}</strong>;
}

function Comparison({ card }: { card: EnhancementCard }) {
  return <table className="enhancement-comparison"><caption>成功后的变化</caption><thead><tr><th>属性</th><th>当前</th><th>强化后</th></tr></thead><tbody>{card.preview.map((row, index) => <tr key={index}><th scope="row">{row.label}</th><td>{row.before}</td><td>{row.after}</td></tr>)}</tbody></table>;
}

export function EnhancementPage({ item, forge, revision, refreshResult, children, cancelButton, onAction }: {
  item: EquipmentItem; forge: ForgeState; revision: number; refreshResult?: RefreshResult; children: React.ReactNode; cancelButton: React.RefObject<HTMLButtonElement>;
  onAction: (type: string, data: Record<string, unknown>) => void;
}) {
  const [review, setReview] = useState<{ id: string; key: string }>();
  const [busy, setBusy] = useState(false);
  const [refresh, setRefresh] = useState<RefreshView>({ phase: 'idle', message: '' });
  const [transition] = useState(() => createRefreshTransition(setRefresh, {
    now: () => Date.now(), set: (callback, delay) => window.setTimeout(callback, delay), clear: (id) => window.clearTimeout(id),
  }));
  const refreshing = refresh.phase !== 'idle';
  const locked = busy || refreshing;
  const identified = !/^\d+:0(?::\d+)?$/.test(item.id);
  const available = identified && !item.broken && (forge.enhancementAvailable ?? forge.active);
  const submitted = useRef(false);
  const cards = forge.cards.filter((card) => card.equipmentId === item.id);
  const offer = cards.find((card) => card.id === review?.id);
  const reviewed = offer && !offer.blockedReason && confirmationKey(item, offer) === review?.key ? offer : undefined;
  const displayedCards = refreshing ? refresh.cards ?? cards : cards;

  useEffect(() => () => transition.dispose(), [transition]);
  useEffect(() => { transition.receive(refreshResult, forge.cards.filter((card) => card.equipmentId === item.id)); }, [transition, refreshResult, forge.cards, item.id]);
  useEffect(() => { submitted.current = false; setBusy(false); }, [revision]);
  useEffect(() => { if (review) cancelButton.current?.focus(); }, [review]);
  useEffect(() => {
    if (review && !reviewed) setReview(undefined);
  }, [review, reviewed]);

  const dispatch = (type: string, data: Record<string, unknown>) => {
    if (!available || submitted.current || transition.isPending()) return;
    submitted.current = true;
    setBusy(true);
    setReview(undefined);
    onAction(type, data);
  };

  return <section className="care-panel">
    <div className="card-heading">
      <span>持有 <b>{forge.gold}</b> 金币 · 已刷新 {forge.refreshes} 次 <small>金币和材料由玩家支付</small></span>
      {!available && <span className="care-hint" role="status">{!identified ? '请先装备一次以建立独立实例' : item.broken ? '装备已损坏，请先修复' : '强化和刷新需要靠近附魔台或锻造设备'}</span>}
      <button disabled={!available || locked || !cards.length || Boolean(reviewed) || forge.gold < forge.refreshCost} onClick={() => {
      if (!available || busy || transition.isPending()) return;
      const requestId = `refresh-${Date.now()}-${++refreshSequence}`;
      if (transition.start(requestId, item.id, cards)) onAction('refreshEnhancements', { id: item.id, requestId });
    }} type="button">{refreshing ? '↻ 刷新中…' : `↻ 更换三张卡 · ${forge.refreshCost} 金币${forge.gold < forge.refreshCost ? '（金币不足）' : ''}`}</button></div>
    {refresh.message && <p className={`refresh-feedback ${refresh.failed ? 'failed' : ''}`} role="status" aria-live="polite">{refresh.message}</p>}
    {reviewed ? <section className="enhancement-review" aria-labelledby="review-title">
      <header><p>最后确认 · {reviewed.tier} / {cardLabels[reviewed.type]}</p><h3 id="review-title">{reviewed.title} · {item.name} +{item.enhancementLevel}</h3></header>
      <Comparison card={reviewed} />
      <p>{reviewed.description}</p>
      <h4>本次消耗 <small>持有 / 需要</small></h4><MaterialList materials={reviewed.materials} />
      <div className="enhancement-risk"><strong>成功率 {reviewed.successChance}% · 失败率 {100 - reviewed.successChance}%</strong><p>{failureDescription(item)}</p><p>成功或失败都会消耗上列金币和材料。{reviewed.type === 'enchantment' && '成功后原附魔被整体覆盖，不能通过本面板恢复；成功后自动恢复原装备槽位；恢复失败时请手动装备。'}</p></div>
      <footer><button ref={cancelButton} onClick={() => setReview(undefined)} type="button">取消，返回卡片</button><button className="confirm-enhancement" disabled={!available || locked || Boolean(missingCost(reviewed.materials))} onClick={() => {
        if (available && reviewed && !locked && !missingCost(reviewed.materials)) dispatch('applyEnhancement', { equipmentId: item.id, cardId: reviewed.id, quest: item.quest });
      }} type="button">尝试强化 · {costLabel(reviewed.materials)}</button></footer>
    </section> : <fieldset className={`care-grid refresh-${refresh.phase}`} disabled={locked} aria-busy={locked} aria-label="装备养护方案">
      {children}
      {displayedCards.map((card) => {
        const blocked = item.broken ? '请先修复' : missingCost(card.materials) || card.blockedReason;
        return <button type="button" className={`care-card enhancement-card ${card.type} tier-${card.tier}`}
          key={`${refresh.phase === 'revealing' ? refreshResult?.requestId : 'card'}-${card.id}`}
          disabled={!!blocked} title={blocked || costLabel(card.materials)}
          onClick={() => {
            if (transition.isPending()) return;
            onAction('playWorkshopClick', {});
            setReview({ id: card.id, key: confirmationKey(item, card) });
          }}>
          <span className="care-title"><span>{cardIcons[card.type]}</span>{card.title}<b>{card.tier} · {cardLabels[card.type]}</b></span>
          <CardEffect card={card} />
          <MaterialList materials={card.materials} badges />
          <span className="care-footer">
            <small>成功率 {card.successChance}% · 失败{item.quest || item.heirloom ? '降级' : '分解'}</small>
            <span className="care-action">{blocked || (available ? '查看强化 →' : '仅预览 →')}</span>
          </span>
        </button>;
      })}
    </fieldset>}
    {busy && <p className="card-loading" role="status">正在等待游戏处理，请勿重复操作……</p>}
    {!cards.length && <p className="card-loading">正在同步所选装备的强化卡片……</p>}
    {reviewed && <p className="enhancement-help">已装备物品会临时卸下，成功后尝试恢复原槽位。预览为成功后的本模组数值。攻击 / 防御不包含技能、药水与其他模组的最终结算；攻速上限为武器基础速度的 2 倍。每次耐久损耗以对应普通动作计。</p>}
  </section>;
}
