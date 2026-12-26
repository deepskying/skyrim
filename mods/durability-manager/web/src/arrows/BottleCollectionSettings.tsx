import type { WorkshopAction } from '../bridge';
import type { BottleCollection } from './bottle-types';

const options = [
  ['pauseInCombat', '战斗时停止采集'],
  ['corpses', '敌人尸体采集'],
  ['ingredients', '炼金材料'],
  ['insects', '昆虫'],
  ['fish', '炼金鱼类'],
  ['potions', '药水（含毒药）'],
  ['food', '食物'],
  ['spellTomes', '法术书'],
  ['unknownSpellsOnly', '仅采集尚未学会的法术书'],
  ['divineBlood', '神血'],
  ['gold', '金币'],
  ['soulGems', '灵魂石'],
  ['gems', '宝石'],
  ['arrows', '箭矢'],
  ['bolts', '弩矢'],
] as const satisfies ReadonlyArray<readonly [Exclude<keyof BottleCollection, 'available'>, string]>;

export function BottleCollectionSettings({ collection, action, message }: { collection?: BottleCollection; action: WorkshopAction; message?: string }) {
  return <section className="arrow-card arrow-settings" aria-label="自动采集选项">
    <h2>自动采集</h2>
    <p>装备小能力「自动采集」，按龙吼键开启，持续 180 秒。再次使用可提前关闭。</p>
    <p>每株植物、每组散落物、每只昆虫或每条炼金鱼消耗 1 点法力，每具敌人尸体消耗 5 点。仅成功时扣费，法力恢复后自动继续。</p>
    <p>战斗时默认停止采集，能力继续计时。关闭此项后，战斗中可采集已启用的类别，包括敌人尸体。</p>
    {!collection?.available && <p role="status">请启用新版 MagicBottles.esp 后重新读档。</p>}
    <div>{options.map(([key, label]) => <label key={key} className="arrow-setting-toggle">
      <input type="checkbox" checked={collection?.[key] ?? (key !== 'bolts' && key !== 'unknownSpellsOnly')}
        disabled={!collection?.available || (key === 'unknownSpellsOnly' && collection.spellTomes === false)}
        onChange={event => action('bottleCollectionSetting', { key, enabled: event.target.checked })} />
      {label}
    </label>)}</div>
    <p className="arrow-muted" role="status">{message || '修改后自动保存。'}</p>
  </section>;
}
