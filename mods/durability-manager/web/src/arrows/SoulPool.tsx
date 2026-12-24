import { useState } from 'react';
import type { WorkshopAction } from '../bridge';
import type { ArrowState } from './types';
import { SoulGemIcon } from './SoulGemIcon';
import { UpgradePlan, UpgradePreview } from '../UpgradePlan';

// The pool banks every soul the player or a follower captures, and the panel is the only
// way back out: points plus gold buy filled gems the vanilla enchanting table accepts.
// Requirements stay inline so the upgrade card does not grow a row per material.
export function SoulPoolPage({ state, action, active }: { state: ArrowState; action: WorkshopAction; active: boolean }) {
  const pool = state.soulPool;
  const gems = pool?.gems ?? [];
  const [counts, setCounts] = useState<Record<number, number>>({});
  const wanted = (gem: { level: number; can: number }) => Math.max(0, Math.min(counts[gem.level] ?? 0, Math.max(0, gem.can)));
  const totalGems = gems.reduce((sum, gem) => sum + wanted(gem), 0);
  const totalPoints = gems.reduce((sum, gem) => sum + wanted(gem) * gem.points, 0);
  const totalGold = gems.reduce((sum, gem) => sum + wanted(gem) * gem.gold, 0);
  if (!pool) return <section className="arrows-page" hidden={!active}><p className="arrow-status">灵魂池数据尚未同步，请重新读档。</p></section>;
  const ratio = pool.capacity > 0 ? Math.max(0, Math.min(1, pool.points / pool.capacity)) : 0;
  const plans = pool.options ?? [];
  return <section className="arrows-page soul-page" hidden={!active}>
    <section className="soul-meter-card" aria-label="灵魂池概况">
      <div className="pool-stats">
        <div><span>灵魂池等级</span><b>Lv. {pool.tier}</b></div>
        <div><span>当前灵魂</span><b>{pool.points}</b></div>
        <div><span>容量上限</span><b>{pool.capacity}</b></div>
        <div><span>累计吸收</span><b>{pool.absorbed}</b></div>
      </div>
      <div className="soul-meter" role="progressbar" aria-label="灵魂池容量" aria-valuemin={0} aria-valuemax={pool.capacity} aria-valuenow={pool.points}>
        <span>灵魂储量</span>
        <div className="soul-meter-segments" aria-hidden="true">{Array.from({ length: 20 }, (_, index) => <i key={index}><span style={{ width: `${Math.max(0, Math.min(1, ratio * 20 - index)) * 100}%` }} /></i>)}</div>
        <b>{pool.points} / {pool.capacity}</b>
      </div>
      {!pool.enabled && <p className="arrow-muted">灵魂池已在 MagicArrows.ini 的 [SoulPool] 中关闭。</p>}
    </section>
    <div className="soul-columns">
      <section className="upgrade-panel">
        <header className="upgrade-heading">
          <h2>灵魂池扩容</h2>
          <UpgradePreview current={pool.capacity} gain={pool.upgradeGain} soul />
          <span className="upgrade-wallet">持有 <b>{pool.gold}</b> 金币</span>
          <button disabled={!pool.enabled || !pool.available || !pool.canRefresh || pool.refreshGold == null || pool.gold < pool.refreshGold}
            onClick={() => action('soulRefresh')} title="重新随机扩容增幅、甲乙两套材料及数量；成功后扣费">
            刷新方案 · {pool.refreshGold ?? '—'} 金币
          </button>
        </header>
        <div className="soul-plans" role="list">
          {plans.map(plan => <UpgradePlan key={plan.id} kind="扩容" label={`方案${['甲', '乙', '丙', '丁'][plan.id] ?? plan.id + 1}`}
            materials={plan.materials} gold={pool.gold} cost={pool.upgradeGold} gain={pool.upgradeGain}
            onApply={() => action('soulUpgrade', { option: plan.id })} />)}
        </div>
        <details className="upgrade-rules">
          <summary>扩容规则</summary>
          <p>你和随从吸收的灵魂会存入灵魂池。池满后，吸魂会按原版规则填充背包里的空灵魂石。</p>
          <p>每次随机增加 1～100 点容量。每 10 点为一档。第一档需要一种材料，之后每档多一种，最多十种。每种材料随机需要 1～10 个。甲乙方案的增幅、材料数量和金币相同，材料种类不同。</p>
          <p>方案保存在角色存档中，读档不会改变方案。支付扩容费用的 20% 重抽增幅及两套材料和数量，现有容量与灵魂点数不变。扩容成功后自动生成下一级方案。</p>
        </details>
      </section>
      <section className="arrow-card">
        <header><div><small>WITHDRAW</small><h2>兑换灵魂石</h2></div><span className="soul-tier">点数 + 金币</span></header>
        <p className="arrow-muted">输入数量可同时兑换多种灵魂石。点击「全部提取」会立即用现有灵魂和金币尽量兑换该种灵魂石，剩余点数保留。</p>
        <div className="soul-gem-cards" role="group" aria-label="兑换候选">
          {pool.gems.map(gem => {
            const value = wanted(gem);
            return <article key={gem.level} className={`soul-gem-card${value > 0 ? ' selected' : ''}${gem.can < 1 ? ' locked' : ''}`}>
              <SoulGemIcon />
              <b>{gem.name}</b>
              <small>{gem.points} 点 + {gem.gold} 金币</small>
              <em>{gem.can > 0 ? `可兑 ${gem.can}` : '点数或金币不足'}</em>
              <input type="number" min={0} max={Math.max(0, gem.can)} value={value} disabled={gem.can < 1}
                aria-label={`${gem.name} 兑换数量`}
                onChange={event => {
                  const next = Math.max(0, Math.min(Number(event.target.value.replace(/[^0-9]/g, '')) || 0, Math.max(0, gem.can)));
                  setCounts(current => ({ ...current, [gem.level]: next }));
                }} />
              <button className="soul-gem-withdraw-all" disabled={!pool.enabled || !pool.available || gem.can < 1}
                title={`按当前点数与金币尽量兑换${gem.name}，实际数量以提取时为准`}
                onClick={() => { action('soulConvert', { level: gem.level, all: true }); setCounts({}); }}>
                全部提取（{Math.max(0, gem.can)}）
              </button>
            </article>;
          })}
        </div>
        <div className="soul-gem-summary"><span>共 {totalGems} 颗 · 消耗 {totalPoints} 点灵魂</span><b>{totalGold} 金币</b></div>
        <button className="arrow-primary soul-gem-action" disabled={totalGems < 1}
          onClick={() => { action('soulConvert', { items: gems.map(gem => ({ level: gem.level, count: wanted(gem) })).filter(item => item.count > 0) }); setCounts({}); }}>
          {totalGems < 1 ? '请填写兑换数量' : `兑换 ${totalGems} 颗 · 消耗 ${totalGold} 金币`}
        </button>
      </section>
      <section className="arrow-card">
        <header><div><small>DEPOSIT</small><h2>存入灵魂石</h2></div><span className="soul-tier">{pool.points} / {pool.capacity}</span></header>
        {pool.deposit.length === 0 ? <p className="arrow-muted">背包里没有可以存入的填好灵魂石。</p> :
          <div className="soul-gem-list">{pool.deposit.map(entry => <article key={entry.id}>
            <span><SoulGemIcon />{entry.name} ×{entry.count}</span>
            <small>每颗 {entry.points} 点 · 本次可存 {Math.min(entry.count, entry.room)}</small>
            <div><button disabled={entry.room < 1} onClick={() => action('soulDeposit', { id: entry.id, count: Math.min(entry.count, entry.room) })}>存入 {Math.min(entry.count, entry.room)}</button></div>
          </article>)}</div>}
      </section>
    </div>
  </section>;
}
