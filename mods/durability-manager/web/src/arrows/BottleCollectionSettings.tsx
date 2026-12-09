import type { WorkshopAction } from '../bridge';
import type { BottleCollection } from './bottle-types';

const options = [
  ['pauseInCombat', '战斗时停止采集'],
  ['corpses', '敌人尸体采集'],
  ['ingredients', '炼金材料'],
  ['potions', '药水（含毒药）'],
  ['food', '食物'],
  ['divineBlood', '神血'],
  ['gold', '金币'],
  ['soulGems', '灵魂石'],
  ['gems', '宝石'],
  ['arrows', '箭矢'],
  ['bolts', '弩矢'],
] as const satisfies ReadonlyArray<readonly [Exclude<keyof BottleCollection, 'available'>, string]>;

export function BottleCollectionSettings({ collection, action, message }: { collection?: BottleCollection; action: WorkshopAction; message?: string }) {
  return <section className="arrow-card arrow-settings" aria-label="魔法瓶采集选项">
    <h2>采集选项</h2>
    <p>战斗时默认停止采集，药效继续计时。关闭此项后可在战斗中采集植物和无主散落物。敌人尸体仅在脱离战斗后搜刮。</p>
    {!collection?.available && <p role="status">请启用新版 MagicBottles.esp 后重新读档。</p>}
    <div>{options.map(([key, label]) => <label key={key} className="arrow-setting-toggle">
      <input type="checkbox" checked={collection?.[key] ?? (key !== 'bolts')} disabled={!collection?.available}
        onChange={event => action('bottleCollectionSetting', { key, enabled: event.target.checked })} />
      {label}
    </label>)}</div>
    <p className="arrow-muted" role="status">{message || '修改后自动保存。'}</p>
  </section>;
}
