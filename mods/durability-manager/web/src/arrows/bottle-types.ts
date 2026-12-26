export type BottleSpell = { id: number; name: string; reason: string; mana: number; charge: number; concentration?: boolean; seconds?: number; effects: { name: string; magnitude: number; duration: number; perSecond?: boolean }[] };
export type BottleCollection = {
  pauseInCombat?: boolean; insects: boolean; fish: boolean;
  available: boolean; corpses: boolean; ingredients: boolean; divineBlood: boolean; gold: boolean;
  soulGems: boolean; gems: boolean; arrows: boolean; bolts: boolean; potions: boolean; food: boolean;
  spellTomes: boolean; unknownSpellsOnly: boolean;
};
export type Bottles = {
  available: boolean; epoch: number; selectedSpell: number; limit: number; reason: string;
  spells: BottleSpell[];
  materials: { id: number; name: string; count: number; units: number }[];
  products: { id: number; name: string; count: number }[];
  orders: { index: number; name: string; total: number; remaining: number; mana: number }[];
};
const materialStackLimit = 999;
const materialTypeLimit = 128;

export function bottlePlan(bottles: Bottles | undefined, selected: Record<number, number>, target: number | undefined, orders?: { entries: { kind?: string; spell: number; remaining: number }[] }) {
  const spell = bottles?.spells.find(s => s.id === bottles.selectedSpell);
  const materials = bottles?.materials ?? [];
  const queued = orders?.entries.reduce((sum, e) => sum + (e.kind === 'bottle' && e.spell === spell?.id ? e.remaining : 0), 0) ?? 0;
  const remaining = Math.max(0, (bottles?.limit ?? 10000) - queued);
  const charge = materials.reduce((sum, m) => sum + m.units * (selected[m.id] ?? 0), 0);
  const maximum = spell && !spell.reason && spell.charge > 0 ? Math.max(0, Math.min(Math.floor(charge / spell.charge), remaining)) : 0;
  const quantity = target ?? maximum;
  const quantityValid = Number.isInteger(quantity) && quantity > 0 && quantity <= (bottles?.limit ?? 10000);
  const counts = Object.entries(selected);
  const materialsValid = counts.filter(([, count]) => count > 0).length <= materialTypeLimit
    && counts.every(([id, count]) => Number.isInteger(count) && count >= 0 && count <= materialStackLimit
      && (count === 0 || materials.some(m => m.id === Number(id) && count <= m.count)));
  const valid = quantityValid && materialsValid;
  const craftQuantity = valid ? Math.min(quantity, maximum) : 0;
  const needed = Math.min(quantity, remaining) * (spell?.charge ?? 0);
  return {
    spell, quantity, craftQuantity, materialsValid, remaining, valid, charge, maximum, needed,
    craftCharge: craftQuantity * (spell?.charge ?? 0),
    mana: craftQuantity * (spell?.mana ?? 0),
    ready: craftQuantity > 0,
  };
}

export function fillBottleCharge(materials: Bottles['materials'], selected: Record<number, number>, missing: number) {
  let next = selected;
  let types = Object.values(selected).filter(count => count > 0).length;
  for (const material of [...materials].sort((a, b) => b.units - a.units || a.id - b.id)) {
    if (missing <= 0) break;
    const count = selected[material.id] ?? 0;
    if (material.units <= 0 || (!count && types >= materialTypeLimit)) continue;
    const add = Math.min(Math.ceil(missing / material.units), Math.min(materialStackLimit, material.count) - count);
    if (add <= 0) continue;
    if (next === selected) next = { ...selected };
    next[material.id] = count + add;
    if (!count) types++;
    missing -= add * material.units;
  }
  return next;
}

export function visibleBottleSpells(spells: BottleSpell[], search: string, showUnsupported = false) {
  const query = search.trim();
  return spells.filter(spell => (showUnsupported || !spell.reason) && spell.name.includes(query));
}
