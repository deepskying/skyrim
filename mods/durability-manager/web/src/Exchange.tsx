import { useLayoutEffect, useRef, useState } from 'react';
import { recyclingKeyLabel } from './recycling-hotkey';
import type { WorkshopAction } from './bridge';
import './exchange.css';

const defaults = {
  enabled: true, preview: true, confirmSpecial: true, repeat: true, wrap: true,
  radius: 500, submit: 184, left: 51, right: 52, position: 'row',
  x: 16, y: 0, scale: 100, opacity: 90, motion: 80, avoid: true, scoreRate: 1, priceRate: 1,
};
export type ExchangeSettings = typeof defaults;
export type ExchangeData = {
  settings: ExchangeSettings; name: string; anchor: number[]; points: number; parts: number[];
  items: { name: string; group: string; count: number }[]; merchant: string; reason: string;
  quantity: number; stock: number; detail: boolean; confirm: boolean;
};
const labels = ['基础价值','重量','材质','战斗属性','附魔','强化','稀有度'];
const keyName = (code: number) => code === 51 ? ',' : code === 52 ? '.' : code === 203 ? '←' : code === 205 ? '→' : recyclingKeyLabel(code);

export function ExchangeHud({ data: d }: { data: ExchangeData }) {
  const ref = useRef<HTMLElement>(null);
  const s = d.settings;
  useLayoutEffect(() => {
    const el = ref.current!;
    function place() {
      const scale = Math.min(s.scale / 100, (innerWidth - 24) / el.offsetWidth, (innerHeight - 24) / el.offsetHeight);
      const x = innerWidth * d.anchor[0] + s.x;
      const y = innerHeight * d.anchor[1] + s.y - 24 * scale;
      const fit = (v: number, max: number) => s.avoid ? Math.max(12, Math.min(v, max - 12)) : v;
      el.style.left = fit(x, innerWidth - el.offsetWidth * scale) + 'px';
      el.style.top = fit(y, innerHeight - el.offsetHeight * scale) + 'px';
      el.style.transform = 'scale(' + scale + ')';
    }
    place();
    const observer = new ResizeObserver(place);
    observer.observe(el);
    window.addEventListener('resize',place);
    return () => { observer.disconnect(); window.removeEventListener('resize',place); };
  }, [d,s]);
  return <aside ref={ref} className="exchange-hud" style={{transitionDuration:s.motion+'ms', backgroundColor:'rgba(14,26,34,'+s.opacity/100+')'}}>
    <header><strong>装备换购</strong><span className={d.reason?'blocked':'alchemy'}>{d.reason?'仅预览':'● 可换购'}</span></header>
    <h3>{d.name}</h3>
    <div><span className="score">✦ 价值 {d.points > 0 ? d.points*d.quantity : '—'}</span><span>库存 {d.stock}</span></div>
    {d.detail && d.points > 0 && <section>{d.parts.map((p,i)=><small key={i}>{labels[i]} <b>{p*d.quantity}</b></small>)}<small>价值倍率 ×{s.scoreRate}</small></section>}
    {!!d.items.length && <div className="exchange-items">{d.items.map((m,i)=><span key={i} className={m.group}>{m.name}{m.group==='filledSoul'?' · 已填充':m.group==='soul'?' · 空':''} <b>×{m.count*d.quantity}</b></span>)}</div>}
    {!d.reason && d.stock > 1 && <div className="exchange-amount">
      <label>换购数量 <b>{d.quantity} / {d.stock}</b></label>
      <kbd>{keyName(s.left)}</kbd>
      <div className="exchange-track" role="meter" aria-label="换购数量" aria-valuemin={1} aria-valuemax={d.stock} aria-valuenow={d.quantity}>
        <i style={{width: ((d.quantity-1)/(d.stock-1)*100)+'%',transitionDuration:s.motion+'ms'}}/>
      </div>
      <kbd>{keyName(s.right)}</kbd>
    </div>}
    <footer>{d.reason || (d.confirm ? '3 秒内再次按下换购键，确认交出这件装备' : '附近商人 · '+d.merchant)}</footer>
    {!d.reason && <div className="exchange-keys"><kbd>Shift</kbd> 明细 <kbd>{keyName(s.submit)}</kbd> {d.confirm?'确认':'换购'}</div>}
  </aside>;
}

const keys=[51,52,203,205,184,56,29,157,211,57, ...Array.from({length:10},(_,i)=>59+i),87,88,
  ...Array.from({length:35},(_,i)=>16+i).filter(k=>!recyclingKeyLabel(k).startsWith('Scan') && ![29,42].includes(k))];
export function ExchangeOptions({ value, send }: { value?: ExchangeSettings; send: WorkshopAction }) {
  const [s,set] = useState(value ?? defaults);
  const saved = JSON.stringify(value ?? defaults);
  useLayoutEffect(() => set(JSON.parse(saved)), [saved]);
  const conflict = new Set([s.left,s.right,s.submit]).size !== 3;
  const toggles = {enabled:'启用换购',preview:'无商人时预览',confirmSpecial:'特殊装备二次确认',repeat:'长按连续调整',wrap:'数量循环',avoid:'避让屏幕边缘'};
  const ranges = {radius:['商人距离',50,5000,50],scoreRate:['装备价值倍率',0.1,10,0.1],priceRate:['材料价格倍率',0.1,10,0.1],
    x:['水平偏移 px',-3000,3000,1],y:['垂直偏移 px',-3000,3000,1],scale:['面板缩放 %',60,160,5],opacity:['背景不透明度 %',30,100,5],motion:['过渡时间 ms',0,500,10]} as const;
  const field = (key: keyof typeof ranges) => {
    const [text,min,max,step] = ranges[key];
    return <label key={key}>{text}<input type="number" min={min} max={max} step={step} required
      key={s[key]} defaultValue={s[key]} onBlur={e=>{
        const n=e.currentTarget.valueAsNumber;
        if (!Number.isFinite(n)) { e.currentTarget.value=String(s[key]); return; }
        const next=Math.max(min,Math.min(max,n));
        e.currentTarget.value=String(next);
        set(prev=>({...prev,[key]:next}));
      }}/></label>;
  };
  const toggle = (key:keyof typeof toggles) => <label key={key}><input type="checkbox" checked={s[key]}
    onChange={e=>set({...s,[key]:e.target.checked})}/>{toggles[key]}</label>;
  return <details className="shortcut-box">
    <summary>装备换购 <span>{s.enabled ? '数量 ' + keyName(s.left) + ' / ' + keyName(s.right) + '　提交 ' + keyName(s.submit) : '已关闭'}</span></summary>
    <h4>商人与估值</h4>
    <div className="shortcut-grid">{toggle('enabled')}{toggle('preview')}{toggle('confirmSpecial')}
      {field('radius')}{field('scoreRate')}{field('priceRate')}</div>
    <h4>背包快捷键</h4>
    <div className="shortcut-grid">
      {(['left','right','submit'] as const).map((k,i)=><label key={k}>{['减少数量','增加数量','提交换购'][i]}<select value={s[k]} onChange={e=>set({...s,[k]:Number(e.target.value)})}>{keys.map(n=><option key={n} value={n}>{keyName(n)}</option>)}</select></label>)}
      {toggle('repeat')}{toggle('wrap')}
    </div>
    <p>靠近商人后可在背包换购，随从除外。按住 Shift 查看价值明细，配合数量键跳至最少或全部。</p>
    <h4>悬浮面板</h4>
    <div className="shortcut-grid">
      <label>面板位置<select value={s.position} onChange={e=>set({...s,position:e.target.value})}><option value="row">跟随选中行</option><option value="mouse">跟随鼠标</option><option value="fixed">固定位置</option></select></label>
      {field('x')}{field('y')}{field('scale')}{field('opacity')}{field('motion')}{toggle('avoid')}
    </div>
    <footer>{conflict ? <span role="alert">三个按键不能重复</span> : <span>过渡时间设为 0 可关闭动画。</span>}
      <button type="button" onClick={()=>set(defaults)}>恢复默认</button>
      <button type="button" disabled={conflict} onClick={()=>send('saveExchange',{settings:s})}>保存换购设置</button></footer>
  </details>;
}

export const exchangePreview: ExchangeData = {
  settings:defaults,name:'乌木火焰长剑',anchor:[.38,.38],points:135,parts:[63,7,12,28,25,0,0],
  items:[{name:'蓝山花',group:'alchemy',count:9},{name:'钢锭',group:'metal',count:3},{name:'火盐',group:'alchemy',count:4},{name:'紫水晶',group:'gem',count:2}],
  merchant:'贝莱托尔',reason:'',quantity:1,stock:3,detail:false,confirm:false,
};
