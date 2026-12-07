import { useState } from 'react';
import type { WorkshopAction } from './bridge';
import './survival.css';

const meters = [
  { name: '饱食', icon: '◈', recovery: '进食补充饱食', affected: '体力' },
  { name: '水分', icon: '◆', recovery: '饮品和汤补充水分', affected: '生命' },
  { name: '精神', icon: '☾', recovery: '每睡一小时恢复 12 点', affected: '魔力' },
] as const;

export type SurvivalMeter = { id: number; current: number; maximum: number; tier: number; penaltyPercent?: number };
type Material = { id: number; name: string; count: number; owned: number };
type Offer = { revision: number; gain: number; cost: number; refresh: number; plans: Material[][] };
export type SurvivalState = {
  enabled: boolean; legacy: boolean; gold: number;
  meters: (SurvivalMeter & { offer?: Offer })[];
};

export const survivalPreview: SurvivalState = {
  enabled: true, legacy: false, gold: 830,
  meters: [72, 41, 86].map((current, id) => ({
    id, current, maximum: 100, tier: 0,
    offer: { revision: id + 1, gain: 28, cost: 500, refresh: 100,
      plans: [
        [{ id: 1, name: '蓝山花', count: 3, owned: 6 }, { id: 2, name: '小麦', count: 2, owned: 2 }, { id: 3, name: '盐堆', count: 5, owned: 9 }],
        [{ id: 4, name: '绿蝴蝶翅膀', count: 3, owned: 1 }, { id: 5, name: '蓟丛', count: 2, owned: 6 }, { id: 6, name: '薰衣草', count: 5, owned: 5 }],
      ],
    },
  })),
};

export function normalizeSurvivalHud(value: unknown): SurvivalMeter[] {
  if (!Array.isArray(value)) return [];
  return value.filter((row): row is SurvivalMeter => row && Number.isInteger(row.id) &&
    row.id >= 0 && row.id < meters.length && Number.isFinite(row.current) &&
    Number.isFinite(row.maximum) && row.maximum > 0 && row.current >= 0 && row.current <= row.maximum);
}

function Meter({ meter }: { meter: SurvivalMeter }) {
  const kind = meters[meter.id];
  if (!kind) return null;
  const penalty = meter.penaltyPercent ?? 0;
  const penalized = penalty === 10 || penalty === 20 || penalty === 30;
  return <div className={'needs-meter needs-meter-' + meter.id} data-low={penalized || meter.current / meter.maximum < .25}>
    <header><span><i aria-hidden="true">{kind.icon}</i>{kind.name}</span><b>{meter.current}/{meter.maximum}</b></header>
    <div className="needs-track" role="progressbar" aria-label={kind.name} aria-valuemin={0} aria-valuenow={meter.current} aria-valuemax={meter.maximum}>
      <i style={{ width: `${meter.maximum > 0 ? Math.max(0, Math.min(100, meter.current / meter.maximum * 100)) : 0}%` }} />
    </div>
    {penalized && <span className="needs-penalty">{kind.affected}上限 −{penalty}%</span>}
  </div>;
}

export function SurvivalHud({ readings }: { readings: SurvivalMeter[] }) {
  return readings.length > 0 && <section className="needs-hud" aria-label="生存状态">
    {readings.map(meter => <Meter key={meter.id} meter={meter} />)}
  </section>;
}

export function SurvivalPage({ state, action, alchemy, message, active }: {
  state?: SurvivalState | null; action: WorkshopAction; alchemy: boolean; message?: string; active: boolean;
}) {
  const [selected, select] = useState(0);
  if (!active) return null;
  if (!state?.enabled) return <section className="arrows-page">
    <p className="arrow-status">{state?.legacy ? '当前存档仍在使用 iNeed，冒险工坊的生存系统暂停。' : '生存状态尚未同步。'}</p>
  </section>;
  const reading = state.meters.find(meter => meter.id === selected);
  const offer = reading?.offer;
  const send = (type: string, plan?: number) => {
    if (offer) action(type, { meter: selected, revision: offer.revision, plan });
  };
  return <section className="arrows-page needs-page">
    <div className="needs-choices" role="group" aria-label="强化项目">
      {state.meters.map(meter => <button key={meter.id} type="button" aria-pressed={selected === meter.id} onClick={() => select(meter.id)}>
        <Meter meter={meter} /><small>{meters[meter.id]?.recovery}</small>
      </button>)}
    </div>
    <section className="arrow-card needs-upgrade">
      <header><div><h2>{meters[selected].name}上限</h2>{reading && <small>已强化 {reading.tier} 次 · {state.gold} 金币</small>}</div>
        {offer && <button type="button" disabled={!alchemy || state.gold < offer.refresh} onClick={() => send('survivalRefresh')}>
          刷新方案 · {offer.refresh} 金币
        </button>}
      </header>
      {offer && reading ? <>
        <div className="soul-upgrade-preview"><div className="soul-upgrade-gain"><span>本次增幅</span><strong>+{offer.gain}</strong></div>
          <div className="soul-upgrade-result"><span>强化后上限</span><div>{reading.maximum} <i aria-hidden="true">→</i> <b>{reading.maximum + offer.gain}</b></div></div>
        </div>
        <div className="soul-plans">
          {offer.plans.map((materials, index) => {
            const label = index === 0 ? '方案甲' : '方案乙';
            const affordable = materials.length > 0 && materials.every(material => material.owned >= material.count) && state.gold >= offer.cost;
            return <article key={label} className={'soul-plan' + (affordable ? ' ready' : '')}>
              <header><b>{label}</b><span>{offer.cost} 金币</span></header>
              <div className="soul-requirements">{materials.map(material =>
                <span key={material.id} className={'soul-requirement' + (material.owned >= material.count ? ' met' : '')}>
                  <span className="soul-requirement-label">{material.name}<b>{material.owned}/{material.count}</b></span>
                </span>)}</div>
              <button type="button" className="arrow-primary soul-plan-action" disabled={!alchemy || !affordable}
                onClick={() => send('survivalUpgrade', index)}>
                {!alchemy ? '需靠近炼金台' : !affordable ? '材料或金币不足' : '使用' + label + '强化'}
              </button>
            </article>;
          })}
        </div>
      </> : <p className="arrow-muted">暂无可用强化方案。</p>}
      {message && <p role="status" className="arrow-muted">{message}</p>}
    </section>
  </section>;
}
