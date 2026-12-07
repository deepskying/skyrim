export type HudMessage = {
  id: number; kind: 'weapon' | 'warning'; title: string; detail: string;
  durationMilliseconds: number; current?: number; maximum?: number;
};

const finite = (value: unknown): value is number => typeof value === 'number' && Number.isFinite(value);

export function normalizeHudPosition(value: unknown) {
  const row = value && typeof value === 'object' ? value as Record<string, unknown> : {};
  const percent = (v: unknown, fallback: number) => finite(v) ? Math.max(0, Math.min(100, v)) : fallback;
  return { hudRightPercent: percent(row.hudRightPercent, 100), hudBottomPercent: percent(row.hudBottomPercent, 2) };
}

export function hudOffsets(position: ReturnType<typeof normalizeHudPosition>, width: number, height: number, itemWidth: number, itemHeight: number) {
  return {
    right: Math.max(0, Math.min(width * position.hudRightPercent / 100, width - itemWidth)),
    bottom: Math.max(0, Math.min(height * position.hudBottomPercent / 100, height - itemHeight)),
  };
}

export type EquippedHudItem = {
  id: string; kind: 'weapon' | 'warning'; title: string; detail: string;
  current: number; maximum: number;
  ownerId?: number; ownerName?: string; weapon?: boolean;
};

export const hudMaxItemOptions = [4, 6, 8, 10, 12] as const;
export function normalizeHudMaxItems(value: unknown): number {
  return typeof value === 'number' && hudMaxItemOptions.some(option => option === value) ? value : 8;
}

export const hudItemKey = (item: EquippedHudItem) => `${item.ownerId ?? 0x14}:${item.id}`;
export const hudOwnerColor = (ownerId = 0x14) => ownerId === 0x14 ? '#b5d2cb' : `hsl(${Math.round(ownerId * 137.508 % 360)}, 38%, 68%)`;
export const hudOwnerBackground = (ownerId = 0x14) => ownerId === 0x14 ? 'rgba(181, 210, 203, .18)' : `hsla(${Math.round(ownerId * 137.508 % 360)}, 38%, 68%, .18)`;

export function visibleEquippedHudItems(items: EquippedHudItem[], capacity: number) {
  const rank = (item: EquippedHudItem) => {
    const player = (item.ownerId ?? 0x14) === 0x14;
    const weapon = item.weapon ?? (item.detail === '右手' || item.detail === '左手');
    return player && weapon ? 0 : !player && item.kind === 'warning' ? 1 : player ? 2 : 3;
  };
  const chosen = new Set([...items].sort((a, b) => rank(a) - rank(b)).slice(0, capacity).map(hudItemKey));
  // Selection prioritizes urgent rows; display keeps each owner's original equipment order.
  return items.filter(item => chosen.has(hudItemKey(item))).sort((a, b) => {
    const ownerA = a.ownerId ?? 0x14, ownerB = b.ownerId ?? 0x14;
    return ownerA === ownerB ? 0 : ownerA === 0x14 ? -1 : ownerB === 0x14 ? 1 : ownerA - ownerB;
  });
}

// Full snapshots replace the previous list, including [] after unequip or menus.
export function normalizeEquippedHud(value: unknown): EquippedHudItem[] | undefined {
  if (!Array.isArray(value)) return undefined;
  const seen = new Set<string>();
  const items: EquippedHudItem[] = [];
  for (const raw of value) {
    if (!raw || typeof raw !== 'object' || typeof raw.id !== 'string' || !raw.id ||
        (raw.kind !== 'weapon' && raw.kind !== 'warning') || typeof raw.title !== 'string' ||
        !finite(raw.current) || !finite(raw.maximum) || raw.maximum <= 0) continue;
    if (raw.ownerId !== undefined && (!Number.isInteger(raw.ownerId) || raw.ownerId <= 0 || raw.ownerId > 0xffffffff)) continue;
    const key = hudItemKey(raw);
    if (seen.has(key)) continue;
    seen.add(key);
    items.push({ id: raw.id, kind: raw.kind, title: raw.title,
      detail: typeof raw.detail === 'string' ? raw.detail : '',
      current: Math.max(0, Math.min(raw.maximum, raw.current)), maximum: raw.maximum,
      ...(raw.ownerId !== undefined ? { ownerId: raw.ownerId, ownerName: typeof raw.ownerName === 'string' && raw.ownerName.trim() ? raw.ownerName.trim() : raw.ownerId === 0x14 ? '玩家' : '随从' } : {}),
      ...(typeof raw.weapon === 'boolean' ? { weapon: raw.weapon } : {}) });
  }
  return items;
}

export function normalizeHudMessage(value: unknown): HudMessage | undefined {
  if (typeof value !== 'object' || value === null || Array.isArray(value)) return undefined;
  const raw = value as Record<string, unknown>;
  if (!finite(raw.id) || !Number.isInteger(raw.id) || raw.id < 0 || raw.id > 0xffffffff ||
      (raw.kind !== 'weapon' && raw.kind !== 'warning')) return undefined;
  const message: HudMessage = {
    id: raw.id, kind: raw.kind,
    title: typeof raw.title === 'string' ? raw.title : '装备耐久',
    detail: typeof raw.detail === 'string' ? raw.detail : '',
    durationMilliseconds: finite(raw.durationMilliseconds)
      ? Math.round(Math.max(500, Math.min(10000, raw.durationMilliseconds))) : 3000,
  };
  // Invalid/missing durability is a text-only notification, never a 0/0 bar.
  if (finite(raw.maximum) && raw.maximum > 0 && finite(raw.current)) {
    message.maximum = raw.maximum;
    message.current = Math.max(0, Math.min(raw.maximum, raw.current));
  }
  return message;
}

export function createHudReceiver(
  display: (message: HudMessage | undefined) => void,
  hidden: (id: number) => void,
  timers: { set: (callback: () => void, delay: number) => number; clear: (id: number) => void },
) {
  let timer: number | undefined;
  let generation = 0;
  let disposed = false;
  return {
    receive(value: unknown) {
      if (disposed) return;
      const message = normalizeHudMessage(value);
      if (!message) return; // Do not cancel a valid HUD/timer for malformed input.
      const currentGeneration = ++generation;
      if (timer !== undefined) timers.clear(timer);
      display(message);
      timer = timers.set(() => {
        if (disposed || currentGeneration !== generation) return;
        timer = undefined;
        display(undefined);
        hidden(message.id);
      }, message.durationMilliseconds);
    },
    clear() {
      ++generation;
      if (timer !== undefined) timers.clear(timer);
      timer = undefined;
      display(undefined);
    },
    dispose() {
      disposed = true;
      ++generation;
      if (timer !== undefined) timers.clear(timer);
      timer = undefined;
    },
  };
}
