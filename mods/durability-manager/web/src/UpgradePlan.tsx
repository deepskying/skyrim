type Ingredient = { id: number; name: string; owned: number; count: number; source?: string };

export function UpgradePreview({ current, gain, soul = false }: { current: number; gain: number; soul?: boolean }) {
  return <div className="soul-upgrade-preview" role="status" aria-label={soul ? '本次扩容收益' : '本次强化收益'}>
    <span>{current}</span>
    {gain > 0 ? <>
      <i aria-hidden="true">→</i>
      <span aria-label={soul ? '扩容后上限' : '强化后上限'}><b>{current + gain}</b></span>
      <span className="gain-chip" title={soul ? '本次容量增加' : '本次增幅'}>
        <strong>+{gain}<small>点</small></strong>
      </span>
    </> : <span className="gain-chip">待抽取</span>}
  </div>;
}

type PlanProps = {
  label: string; materials: Ingredient[]; gold: number; cost: number; gain: number;
  kind: '扩容' | '强化'; blocked?: string; onApply: () => void;
};

export function UpgradePlan({ label, materials, gold, cost, gain, kind, blocked, onApply }: PlanProps) {
  const missingMaterials = materials.some(material => material.owned < material.count);
  const reason = blocked || (!materials.length ? '本级别暂无可用材料'
    : missingMaterials && gold < cost ? '材料和金币不足'
    : missingMaterials ? '材料不足' : gold < cost ? '金币不足' : '');
  const ready = !reason;
  const summary = kind === '扩容' ? `按${label}扩容 · +${gain} 点` : `使用${label}强化`;
  return <article role="listitem" className={`soul-plan${ready ? ' ready' : ''}`}>
    <header>
      <b>{label}</b>
      <span className="plan-state">{ready ? '可' + kind : reason}</span>
    </header>
    <div className="plan-caption">{materials.length} 种材料 <span>持有 / 需要</span></div>
    <div className="soul-requirements" role="list">
      <span role="listitem" className={`soul-requirement gold${gold >= cost ? ' met' : ''}`} title={`金币：${gold} / ${cost}`}>
        金币 <b>{gold}/{cost}</b>
      </span>
      {materials.map(material => (
        <span key={material.id} role="listitem" className={`soul-requirement${material.owned >= material.count ? ' met' : ''}`}
          title={`${material.name}：已有 ${material.owned}，需要 ${material.count}${material.source ? '\n来源：' + material.source : ''}`}>
          <span className="soul-requirement-label">{material.name}<b>{material.owned}/{material.count}</b></span>
        </span>
      ))}
    </div>
    <button type="button" className="arrow-primary soul-plan-action" disabled={!ready} onClick={onApply}>
      {summary}
    </button>
  </article>;
}
