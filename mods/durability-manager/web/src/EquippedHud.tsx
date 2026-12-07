import { hudItemKey, hudOwnerColor, hudOwnerBackground, normalizeHudMaxItems, visibleEquippedHudItems, type EquippedHudItem } from './hud';
import { formatDurability } from './format';
import { useLayoutEffect, useRef, useState, type CSSProperties } from 'react';

// Reserve room for the level/readouts, an optional temporary notice, and a
// remaining-count footer. The frame itself is clamped to the game viewport.
export function equippedHudCapacity(viewportHeight: number, hasNotification: boolean, maximum = 8, otherHeight?: number, rowHeight = 46) {
  const usableHeight = Math.max(0, viewportHeight * .96 - (otherHeight ?? (hasNotification ? 380 : 260)) - 26);
  return Math.min(normalizeHudMaxItems(maximum), Math.floor(usableHeight / rowHeight));
}

export function EquippedHud({ items, hasNotification = false, maximum = 8 }: { items: EquippedHudItem[]; hasNotification?: boolean; maximum?: number }) {
  const ref = useRef<HTMLDivElement>(null);
  const [viewportHeight, setViewportHeight] = useState(() => window.innerHeight);
  const [layout, setLayout] = useState<{ otherHeight: number; rowHeight: number }>();
  useLayoutEffect(() => {
    const measure = () => {
      setViewportHeight(window.innerHeight);
      const list = ref.current;
      const frame = list?.closest('.durability-hud-stack');
      if (!list || !frame) return;
      const otherHeight = Math.max(0, frame.scrollHeight - list.getBoundingClientRect().height);
      const rowHeight = list.querySelector('article')?.getBoundingClientRect().height ?? 46;
      setLayout(previous => previous && Math.abs(previous.otherHeight - otherHeight) < 1 && Math.abs(previous.rowHeight - rowHeight) < 1
        ? previous : { otherHeight, rowHeight: Math.max(1, rowHeight) });
    };
    const observer = new ResizeObserver(measure);
    const frame = ref.current?.closest('.durability-hud-stack');
    if (frame) { observer.observe(frame); for (const child of frame.children) observer.observe(child); }
    window.addEventListener('resize', measure);
    measure();
    return () => { observer.disconnect(); window.removeEventListener('resize', measure); };
  }, [items, hasNotification, maximum]);
  if (!items.length) return null;
  const visible = visibleEquippedHudItems(items, equippedHudCapacity(viewportHeight, hasNotification, maximum, layout?.otherHeight, layout?.rowHeight));
  const hidden = items.length - visible.length;
  return <section ref={ref} className="equipped-hud-grid" aria-label="当前装备耐久">
    {visible.map((item) => <article className={`durability-hud equipped-hud-item ${item.kind}`} key={hudItemKey(item)} style={{ '--owner-color': hudOwnerColor(item.ownerId), '--owner-background': hudOwnerBackground(item.ownerId) } as CSSProperties}>
      <div className="hud-copy">
        <div className="equipped-hud-heading"><span className="hud-owner-badge" title={item.ownerName || '玩家'}>{item.ownerName || '玩家'}</span><span className="hud-equipment-slot">{item.detail}</span><b className="hud-title" title={item.title}>{item.title}</b>{item.kind === 'warning' && <i className="hud-low-marker" aria-label="低耐久">!</i>}<strong>{formatDurability(item.current)} <small>/ {formatDurability(item.maximum)}</small></strong></div>
        <div className="hud-track" role="progressbar" aria-label={`${item.title}耐久`} aria-valuemin={0} aria-valuemax={item.maximum} aria-valuenow={item.current}><i style={{ width: `${item.current / item.maximum * 100}%` }} /></div>
      </div>
    </article>)}
    {hidden > 0 && <span className="equipped-hud-remaining" aria-label={`另有 ${hidden} 件装备耐久未显示`}>另有 {hidden} 件装备</span>}
  </section>;
}
