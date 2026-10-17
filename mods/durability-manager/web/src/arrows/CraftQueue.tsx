import type { ArrowState } from './types';
import './craft-queue.css';

export function CraftQueue({ orders, pending, onCancelBottle }: {
  orders: ArrowState['orders']; pending?: boolean; onCancelBottle?: (index: number) => void;
}) {
  return <section className="shared-craft-queue" aria-label="统一制作队列">
    <h2>制作队列 · 魔法箭与魔法瓶</h2>
    <p>按加入顺序逐件制作；队首法力不足时等待恢复，后续任务不会提前执行。</p>
    <ol>{orders?.entries.map((entry, index) => <li key={entry.orderID ?? index}>
      <span className="craft-kind">{entry.kind === 'bottle' ? '魔法瓶' : '魔法箭'}</span>
      <div><b>{entry.name}</b><small>剩余 {entry.remaining} / {entry.total} {entry.kind === 'bottle' ? '瓶' : '支'} · 每件 {entry.manaPerArrow ?? 0} 法力</small></div>
      <span className="craft-entry-status">{index === 0 ? (orders.reason || entry.status || '等待制作') : '排队中'}</span>
      {entry.kind === 'bottle' && onCancelBottle && <button type="button" disabled={pending} onClick={() => onCancelBottle(entry.index ?? index)}>取消</button>}
    </li>)}</ol>
    {!orders?.entries.length && <p>暂无制作任务。</p>}
    {onCancelBottle && <p>取消魔法瓶任务时，按未完成比例退还整份材料。</p>}
  </section>;
}
