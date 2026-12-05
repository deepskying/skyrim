import {useEffect,useState} from "react";
import type {Snapshot,GameFollower} from "./bridge";
import {defaultBehavior,validBehavior,type BehaviorSettings} from "./behavior";
type Props={snapshot:Snapshot|null;enabled:boolean;initialActor:string;command:(op:string,data?:Record<string,unknown>)=>boolean};
export function Management({snapshot:s,enabled,initialActor,command}:Props) {
  const followers=s?.followers.filter(f=>f.managed)??[];
  const [actorId,setActorId]=useState(initialActor),[tab,setTab]=useState("通用设置");
  const f=followers.find(x=>x.id===actorId);
  const config=f?.behavior??s?.automation?.defaults??defaultBehavior;
  const [draft,setDraft]=useState<BehaviorSettings>(config);
  useEffect(()=>setActorId(initialActor),[initialActor]);
  useEffect(()=>setDraft(config),[JSON.stringify(config),actorId,s?.session]);
  const toggle=(key:"outfits"|"requests"|"helmet",label:string,note:string)=><label className="cm-auto-switch"><span><strong>{label}</strong><small>{note}</small></span><input type="checkbox" checked={draft[key]} disabled={!enabled} onChange={e=>setDraft({...draft,[key]:e.target.checked})}/></label>;
  return <section className="cm-management">
    <div className="cm-management-bar"><h2>行为管理</h2><select aria-label="选择行为管理伙伴" value={actorId} onChange={e=>setActorId(e.target.value)}><option value="">全队默认</option>{followers.map(f=><option key={f.id} value={f.id}>{f.name}</option>)}</select></div>
    <div className="tabs cm-management-tabs">{["通用设置","自动穿搭","主动对话","活动记录"].map(t=><button key={t} className={tab===t?"active":""} onClick={()=>setTab(t)}>{t}</button>)}</div>
    {tab==="通用设置"?<General f={f} followers={followers} enabled={enabled} command={command}/>:tab==="活动记录"?<div className="panel cm-activity-log">{s?.automation?.history?.length?s.automation.history.map((text,i)=><p key={i}>{text}</p>):<p>尚无活动记录。</p>}</div>:<div className="panel cm-auto-settings">
      {tab==="自动穿搭"&&<>{toggle("outfits","自动调整穿搭","闲暇时选用已保存套装或从收藏服饰重新组合。")}
        <label className="cm-auto-number">换装间隔<span><input type="number" aria-label="换装间隔" min={1} max={72} disabled={!enabled} value={draft.outfitHours} onChange={e=>setDraft({...draft,outfitHours:Number(e.target.value)})}/>游戏小时</span></label>
        {toggle("helmet","允许佩戴头盔","关闭后自动摘下头部装备；身体与头部一体的长袍除外。")}
        <p>在伙伴穿搭中收藏服饰，管理随机穿搭候选；武器、盾牌和弹药不参与穿搭。</p></>}
      {tab==="主动对话"&&<>{toggle("requests","主动征求建议与交接","负重接近上限时请求交接，换装后可征求穿搭建议。")}<p>接受后打开伙伴穿搭；可通过交换物资调整背包。</p></>}
      <div className="button-row"><button className="primary" disabled={!enabled||!validBehavior(draft)} onClick={()=>command(f?"behavior":"behaviorDefaults",{...(f?{actorId:f.id}:{}),settings:{...draft,loot:false,sell:false}})}>{f?"保存个人规则":"保存全队默认"}</button>{f&&<button disabled={!enabled||!f.behaviorOverride} onClick={()=>command("behavior",{actorId:f.id,inherit:true})}>恢复沿用全队</button>}</div>
    </div>}
  </section>;
}
function General({f,followers,enabled,command}:{f?:GameFollower;followers:GameFollower[];enabled:boolean;command:Props["command"]}) {
  const targets=f?[f]:followers.filter(x=>x.group==="party");
  const [message,setMessage]=useState("");
  const execute=(op:string,data:Record<string,unknown>={})=>{
    if(!f){setMessage("请先选择一位伙伴来修改个人行动设置。");return;}
    command(op,{actorId:f.id,...data});
  };
  return <div className="panel cm-auto-settings"><h3>{f?`${f.name}的行动安排`:`全队 · ${targets.length} 位在队伙伴`}</h3>
    {!f?<><p>选择伙伴可调整自由活动、自动跟上、战斗偏好和死亡保护。</p><div className="button-row"><button disabled={!enabled} onClick={()=>command("group",{action:"follow"})}>全队跟随</button><button disabled={!enabled} onClick={()=>command("group",{action:"wait"})}>全队等待</button></div></>:<>
      {([['wait','原地等待',f.waiting],['sandbox','自由活动',f.sandbox],['leash','自动跟上',f.leash],['passive','避免交战',f.passive],['protection','死亡保护',f.essential]] as const).map(([op,label,value])=><label className="cm-auto-switch" key={op}><strong>{label}</strong><input type="checkbox" checked={value} disabled={!enabled||f.dead||f.unavailable||(op==='wait'&&f.group!=='party')} onChange={e=>execute(op,{value:e.target.checked})}/></label>)}
      <div className="button-row"><button disabled={!enabled||f.dead} onClick={()=>execute("summon")}>召回身边</button><button disabled={!enabled||f.dead} onClick={()=>execute(f.group==="party"?"dismiss":"recruit")}>{f.group==="party"?"解散随从":"重新入队"}</button>{(f.group==="registry"||f.dead)&&<button disabled={!enabled} onClick={()=>execute("forget")}>释放名册记录</button>}</div>
      <p>居所在伙伴概览顶部设置。</p>
    </>}{message&&<p>{message}</p>}</div>;
}
