import { useEffect, useState } from 'react';
import { craftOrderHudLimit, type CraftOrderSnapshot } from './craft-hud';

// A full ring means the batch is untouched; it empties clockwise as items are crafted.
export function CraftOrderHud({ orders }: { orders?: CraftOrderSnapshot }) {
  const [viewportHeight, setViewportHeight] = useState(() => window.innerHeight);
  useEffect(() => {
    const resize = () => setViewportHeight(window.innerHeight);
    window.addEventListener('resize', resize);
    return () => window.removeEventListener('resize', resize);
  }, []);
  if (!orders?.entries.length) return null;
  const visible = orders.entries.slice(0, craftOrderHudLimit(viewportHeight));
  const hidden = orders.entries.length - visible.length;
  return <section className={`craft-order-hud${orders.paused ? ' paused' : ''}`} aria-label="制作队列">
    <header><span>制作队列</span><small>{orders.entries.length} 批任务{orders.reason ? ` · ${orders.reason}` : orders.paused ? ' · 已暂停' : ''}</small></header>
    <div className="craft-order-rings">
      {visible.map(entry => <article className={entry.family} key={entry.orderID ?? entry.spell} aria-label={`${entry.name}，剩余 ${entry.remaining} / ${entry.total}`}>
        <svg viewBox="0 0 100 100" className="order-circle" aria-hidden="true">
          <circle className="order-fill" cx="50" cy="50" r="40" />
          <circle className="order-track" cx="50" cy="50" r="46" />
          <circle className="order-progress" cx="50" cy="50" r="46" transform="rotate(-90 50 50)" pathLength="100" strokeDasharray={`${Math.round(entry.progress * 1000) / 10} 100`} />
          <text x="50" y="53" dominantBaseline="middle" textAnchor="middle">{entry.label}</text>
        </svg>
        <span className="order-name" title={entry.name}>{entry.kind === 'bottle' ? '瓶 · ' : '箭 · '}{entry.name}</span>
      </article>)}
      {hidden > 0 && <span className="craft-order-more" aria-label={`另有 ${hidden} 批任务排队`}>+{hidden}</span>}
    </div>
  </section>;
}
