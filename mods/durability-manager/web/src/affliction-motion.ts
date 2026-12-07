import type { Affliction } from './player-hud';

export const afflictionFadeMilliseconds = 180;
export type VisibleAffliction = Affliction & { phase: 'steady' | 'entering' | 'leaving' };

export function mergeAfflictions(previous: VisibleAffliction[], incoming: Affliction[], animate: boolean): VisibleAffliction[] {
  if (!animate) return incoming.map(item => ({ ...item, phase: 'steady' }));
  const previousIds = new Set(previous.map(item => item.id));
  const incomingIds = new Set(incoming.map(item => item.id));
  const replacesDisease = incoming.some(item => item.kind === 'disease');
  return [
    ...incoming.map(item => ({ ...item, phase: previousIds.has(item.id) ? 'steady' as const : 'entering' as const })),
    // A cured disease must not overlap the next disease during the fade.
    ...previous.filter(item => !incomingIds.has(item.id) && !(item.kind === 'disease' && replacesDisease))
      .map(item => ({ ...item, phase: 'leaving' as const })),
  ];
}

export function settleAfflictions(items: VisibleAffliction[]): VisibleAffliction[] {
  return items.filter(item => item.phase !== 'leaving').map(item => ({ ...item, phase: 'steady' }));
}
