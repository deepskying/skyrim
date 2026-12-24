import { useEffect, useLayoutEffect, useRef, useState } from 'react';
import { exchangePreview, type ExchangeData } from './Exchange';

const offers = [
  { name:'铁剑', stock:6, points:26, parts:[10,6,2,8,0,0,0], items:[{name:'蓝山花',group:'alchemy',count:8}] },
  { name:'钢制战斧', stock:2, points:43, parts:[12,8,5,18,0,0,0], items:[{name:'山蓟草',group:'alchemy',count:5},{name:'铁锭',group:'metal',count:4}] },
  exchangePreview,
  { name:'黑檀木盾牌', stock:1, points:105, parts:[50,8,12,35,0,0,0], items:[{name:'银锭',group:'metal',count:4},{name:'小型灵魂石',group:'filledSoul',count:2},{name:'龙葵',group:'alchemy',count:6},{name:'石榴石',group:'gem',count:2}] },
  { name:'生命药水', stock:5, points:0, parts:[], items:[] },
];

export function ExchangePreview({show}:{show:(data:ExchangeData|null)=>void}) {
  const [row,select]=useState(2);
  const [quantity,setQuantity]=useState(1);
  const [near,setNear]=useState(true);
  const [detail,setDetail]=useState(false);
  const active=useRef<HTMLButtonElement>(null);
  const offer=offers[row];
  const move=(index:number)=>{select(index);setQuantity(1)};
  useEffect(()=>{
    const onKey=(e:KeyboardEvent)=>{
      setDetail(e.shiftKey);
      if (e.type==='keyup') return;
      const dir=e.code==='Comma'?-1:e.code==='Period'?1:0;
      if (dir && near) setQuantity(q=>e.shiftKey?(dir>0?offer.stock:1):(q-1+dir+offer.stock)%offer.stock+1);
      if (e.key==='ArrowDown' || e.key==='ArrowUp') move((row+(e.key==='ArrowDown'?1:-1)+offers.length)%offers.length);
    };
    window.addEventListener('keydown',onKey);window.addEventListener('keyup',onKey);
    return ()=>{window.removeEventListener('keydown',onKey);window.removeEventListener('keyup',onKey)};
  },[row,near,offer]);
  useLayoutEffect(()=>{
    const position=()=>{
      const rect=active.current!.getBoundingClientRect();
      show(offer.points?{...exchangePreview,...offer,quantity,detail,reason:near?'':'请靠近商人，随从不能提供换购',
        anchor:[rect.right/innerWidth,(rect.y+rect.height/2)/innerHeight]}:null);
    };
    position();window.addEventListener('resize',position);
    return ()=>window.removeEventListener('resize',position);
  },[offer,quantity,detail,near,show]);
  return <section className="exchange-preview">
    <small>冒险工坊　/　背包模拟预览</small>
    <h2>物品栏</h2>
    {offers.map((o,i)=><button key={o.name} ref={row===i?active:null} aria-current={row===i} onMouseEnter={()=>move(i)} onClick={()=>move(i)}>{o.name}<span>{o.stock}</span></button>)}
    <label><input type="checkbox" checked={near} onChange={()=>{setNear(!near);setQuantity(1)}}/> 附近有商人</label>
    <p>↑ ↓ 切换物品　·　逗号减少 · 句号增加<br/>按住 Shift 查看明细，预览不会消耗物品。</p>
  </section>;
}
