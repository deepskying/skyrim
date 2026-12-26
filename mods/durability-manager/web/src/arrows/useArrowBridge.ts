import { bottleDemo } from './bottle-demo';
import { useCallback, useEffect, useState } from 'react';
import { sendArrowAction, type WorkshopAction } from '../bridge';
import { arrowDemo } from './demo';
import { planCraft } from './rules';
import { allocateBases } from './quantity';
import type { ArrowState, Selection } from './types';
declare global { interface Window { MagicArrows?: { receiveState: (state: ArrowState) => void } } }
const empty: ArrowState = { loaded: false, arrows: [], spells: [], materials: [], recipes: [] };
// Browser-only fixture for reviewing the out-of-range crafting messages.
const bottleArrowDemo: ArrowState = { ...arrowDemo, bottles: bottleDemo,
  bottleCollection: { available: true, pauseInCombat: true, corpses: true, ingredients: true, insects: true, fish: true, potions: true, food: true, spellTomes: true, unknownSpellsOnly: false, divineBlood: true, gold: true, soulGems: true, gems: true, arrows: true, bolts: false },
  ...(import.meta.env.DEV && new URLSearchParams(window.location.search).get('bottles') === 'queue' ? {
    resources: { ...arrowDemo.resources!, magicka: 12 },
    orders: { available: true, paused: false, reason: '等待法力恢复', entries: [
      { spell: 101, orderID: 1, index: 0, kind: 'arrow' as const, name: '火焰箭·火球术', label: '12', total: 20, remaining: 12, progress: .6, family: 'fire', manaPerArrow: 80 },
      { spell: 901, orderID: 2, index: 1, kind: 'bottle' as const, name: '魔法瓶·水下呼吸', label: '4', total: 4, remaining: 4, progress: 1, family: 'water', manaPerArrow: 48 },
      { spell: 101, orderID: 3, index: 2, kind: 'arrow' as const, name: '火焰箭·火球术', label: '6', total: 6, remaining: 6, progress: 1, family: 'fire', manaPerArrow: 80 },
    ] },
  } : {}),
};
const previewState: ArrowState = import.meta.env.DEV && new URLSearchParams(window.location.search).get('stations') === 'none'
  ? { ...bottleArrowDemo, craftingAccess: { magic: false, normal: false, alchemy: false } } : bottleArrowDemo;
let requestSequence = 0;
export const nextArrowRequest = () => ++requestSequence;
export function useArrowBridge() {
  const [state, setState] = useState<ArrowState>(import.meta.env.DEV ? previewState : empty);
  useEffect(() => {
    window.MagicArrows = { receiveState: next => setState(previous => ({ ...next,
      // Native inventory snapshots contain only the active crafting catalogue.
      spells: next.page === 'craft' && next.mode === 'magic' ? next.spells : previous.spells,
      materials: next.page === 'craft' && next.mode === 'magic' ? next.materials : previous.materials,
      recipes: next.page === 'craft' && next.mode === 'normal' ? next.recipes : previous.recipes,
    })) };
    if (!import.meta.env.DEV) sendArrowAction('ready');
    return () => { delete window.MagicArrows; };
  }, []);
  const action: WorkshopAction = useCallback((type, data = {}) => {
    if (!import.meta.env.DEV) { sendArrowAction(type, data); return; }
    setState(prev => {
      const next = { ...prev, workshopReply: null, message: '浏览器预览 · 操作未写入游戏' };
      if (type === 'page') return { ...next, page: String(data.page) };
      if (type === 'workshopMode') return { ...next, mode: String(data.mode), quote: null, normalQuote: null };
      if (type === 'bottleSelect' && prev.bottles) return { ...next, bottles: { ...prev.bottles, selectedSpell: Number(data.spell) } };
      if (type === 'cancelCraft') return { ...next, quote: null, normalQuote: null };
      if (type === 'followerSettings') return { ...next, followers: { available: true, consumeMagicArrows: !!data.consumeMagicArrows } };
      if (type === 'bottleCollectionSetting' && prev.bottleCollection)
        return { ...next, bottleCollection: { ...prev.bottleCollection, [String(data.key)]: !!data.enabled } };
      if (type === 'queueEdit') return { ...next, ammoQueue: { ...prev.ammoQueue!, ids: data.ids as number[], enabled: !!data.enabled } };
      if (type === 'equip' || type === 'queueStart') {
        const id = type === 'equip' ? Number(data.id) : prev.ammoQueue?.ids[0];
        const arrow = prev.arrows.find(a => a.id === id);
        if (!arrow || arrow.usable === false || arrow.count <= 0) return next;
        let queue = prev.ammoQueue;
        if (type === 'equip' && !arrow.bolt) {
          if (!queue?.available) return { ...next, message: '队列保存组件不可用，无法将箭矢设为队首' };
          const ids = queue.ids.filter(x => prev.arrows.some(a => a.id === x && a.count > 0 && a.usable !== false));
          queue = { ...queue, ids: [arrow.id, ...ids.filter(x => x !== arrow.id)].slice(0, queue.limit), enabled: true, finished: false };
        } else if (type === 'queueStart' && queue) queue = { ...queue, enabled: true, finished: false };
        return { ...next, ammoQueue: queue, arrows: prev.arrows.map(a => ({ ...a, equipped: a.id === id })) };
      }
      const requestID = Number(data.requestID);
      if (type === 'quote') {
        const selection = { spell: data.spell, bases: data.bases, materials: data.materials } as Selection;
        const p = planCraft(prev, selection);
        return { ...next, workshopReply: { type, requestID, ok: !p.error, error: p.error }, quote: p.error ? null : {
          token: requestID, runtime: !!data.runtime, selection, total: p.total, gold: p.gold, magicka: p.mana, suppliedCharge: p.energy,
          bases: allocateBases(selection.bases, p.total), ingredients: selection.materials.map(m => ({ name: prev.materials.find(x => x.id === m.id)!.name, count: m.count })),
          outputs: [{ name: `${p.spell!.name} · 封存箭`, count: p.total }],
        } };
      }
      if (type === 'normalQuote') {
        const r = prev.recipes.find(r => r.id === data.recipe), n = Number(data.batches);
        const ok = !!r?.craftable && Number.isInteger(n) && n > 0 && n <= r.maxBatches;
        return { ...next, workshopReply: { type, requestID, ok, error: ok ? '' : '配方或数量不可用' }, normalQuote: ok ? { token: requestID, recipe: r!.id, batches: n, name: r!.name, total: n * r!.yield, ingredients: r!.ingredients.map(i => ({ name: i.name, count: i.need * n })) } : null };
      }
      if (type === 'craft' || type === 'normalCraft' || type === 'divineCraft' || type === 'bottleCraft' || type === 'bottleCancel') return { ...next, workshopReply: { type, requestID, ok: false, error: '浏览器预览不扣资源，请在游戏内确认制作' } };
      return next;
    });
  }, []);
  return { state, action };
}
