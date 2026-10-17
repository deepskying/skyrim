export type BottleSpell = { id: number; name: string; reason: string; mana: number; charge: number; concentration?: boolean; seconds?: number; effects: { name: string; magnitude: number; duration: number; perSecond?: boolean }[] };
export type Bottles = {
  available: boolean; epoch: number; selectedSpell: number; limit: number; reason: string;
  spells: BottleSpell[];
  materials: { id: number; name: string; count: number; units: number }[];
  products: { id: number; name: string; count: number }[];
  orders: { index: number; name: string; total: number; remaining: number; mana: number }[];
};
export function bottlePlan(bottles: Bottles | undefined, selected: Record<number, number>, quantity: number, orders?: { entries: { kind?: string; spell: number; remaining: number }[] }) {
  const spell = bottles?.spells.find(s => s.id === bottles.selectedSpell);
  const materials = bottles?.materials ?? [];
  const queued = orders?.entries.reduce((sum, e) => sum + (e.kind === 'bottle' && e.spell === spell?.id ? e.remaining : 0), 0) ?? 0;
  const valid = quantity + queued <= (bottles?.limit ?? 10000) && Number.isInteger(quantity) && quantity > 0 && quantity <= (bottles?.limit ?? 10000)
    && Object.entries(selected).every(([id, count]) => Number.isInteger(count) && count >= 0 && count <= 999
      && (count === 0 || materials.some(m => m.id === Number(id) && count <= m.count)));
  const charge = materials.reduce((sum, m) => sum + m.units * (selected[m.id] ?? 0), 0);
  const maximum = spell && !spell.reason && spell.charge > 0 ? Math.max(0, Math.min(Math.floor(charge / spell.charge), (bottles?.limit ?? 10000) - queued)) : 0;
  return { spell, valid, charge, maximum, needed: quantity * (spell?.charge ?? 0), mana: quantity * (spell?.mana ?? 0),
    ready: valid && !!spell && !spell.reason && charge >= quantity * spell.charge };
}

export function visibleBottleSpells(spells: BottleSpell[], search: string, showUnsupported = false) {
  const query = search.trim();
  return spells.filter(spell => (showUnsupported || !spell.reason) && spell.name.includes(query));
}
