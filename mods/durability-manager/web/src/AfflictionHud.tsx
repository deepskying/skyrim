import type { Affliction } from './player-hud';

export function AfflictionHud({ items }: { items?: Affliction[] }) {
  if (!items?.length) return null;
  return <section className="affliction-hud" aria-label="异常状态">
    <span className="affliction-label">异常状态</span>
    <div className="affliction-items">{items.map(item => <span className="affliction-item" key={item.id} title={item.name}>
      <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.5" aria-hidden="true">
        {item.kind === 'disease'
          ? <path d="M12 2v4m0 12v4M2 12h4m12 0h4M5 5l3 3m8 8 3 3M5 19l3-3m8-8 3-3M12 6a6 6 0 1 0 0 12 6 6 0 0 0 0-12Zm-2 4h.1m4 2h.1m-3 3h.1" />
          : <path d="m12 3 10 18H2L12 3Zm0 6v5m0 3v1" />}
      </svg>
      <span>{item.name}</span>
    </span>)}</div>
  </section>;
}
