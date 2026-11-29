// Independent prototype progression; elapsed simulation seconds only.
const Progression=(()=>{
 const families=Object.keys(CATALOG).map(Number).filter(id=>CATALOG[id].family===id);
 const fresh=(family=4)=>({version:3,family:families.includes(family)?family:4,elapsed:0,xp:0,lastCare:-30,species:families.includes(family)?family:4,evolution:null,deferredLevel:0,demo:false,records:{}});
 const list=[{id:'grass',seconds:120,x:150,y:154,w:24,h:16},{id:'flowers',seconds:300,x:245,y:155,w:22,h:15},{id:'mushrooms',seconds:600,x:425,y:155,w:22,h:14},{id:'stump',level:2,x:190,y:151,w:28,h:20},{id:'pond',level:3,x:478,y:153,w:48,h:16},{id:'shelter',level:4,x:8,y:78,w:42,h:48},{id:'well',level:5,x:350,y:151,w:32,h:21},{id:'windmill',level:6,x:4,y:4,w:44,h:68}];
 const level=p=>Math.min(100,1+Math.floor(p.xp/30));
 const props=p=>list.filter(o=>o.seconds!==undefined?p.elapsed>=o.seconds:level(p)>=o.level);
 const reward=(p,meaningful)=>{if(meaningful&&p.elapsed-p.lastCare>=30&&p.xp<2970){p.xp=Math.min(2970,p.xp+10);p.lastCare=p.elapsed;return true}return false};
 const advance=(p,dt)=>{if(Number.isFinite(dt)&&dt>0)p.elapsed=Math.min(31536000,p.elapsed+dt)};
 const key='phosphor.habitat.v1';
 const valid=p=>{
  if(!p||!families.includes(p.family)||!Number.isFinite(p.elapsed)||p.elapsed<0||p.elapsed>31536000||!Number.isInteger(p.xp)||p.xp<0||p.xp>2970||p.xp%10||!Number.isFinite(p.lastCare)||p.lastCare< -30||p.lastCare>p.elapsed||!Number.isInteger(p.species)||CATALOG[p.species]?.family!==p.family||typeof p.demo!=='boolean'||!Number.isInteger(p.deferredLevel)||p.deferredLevel<0||p.deferredLevel>level(p))return false;
  let id=p.family;while(id!==p.species){const e=CATALOG[id]?.evolution;if(!e||e.kind==='level'&&level(p)<e.level)return false;id=e.to}
  return p.evolution===null||p.evolution===pending(p);
 };
 const record=p=>Object.fromEntries(['version','family','elapsed','xp','lastCare','species','evolution','deferredLevel','demo'].map(k=>[k,p[k]]));
 const switchFamily=(p,family)=>{if(!families.includes(family))return p;const records={...p.records,[p.family]:record(p)};return {...(records[family]||fresh(family)),records}};
 const load=s=>{try{let p=JSON.parse(s.getItem(key));if(p?.version===1){if(!Number.isInteger(p.xp)||p.xp>150)return fresh();p={...fresh(),elapsed:p.elapsed,xp:p.xp,lastCare:p.lastCare}}else if(p?.version===2)p={...p,version:3,family:4,records:{}};if(p?.version!==3||!valid(p)||!p.records||typeof p.records!=='object'||Array.isArray(p.records))return fresh();for(const [id,r] of Object.entries(p.records))if(String(r.family)!==id||r.version!==3||!valid(r))return fresh();return {...record(p),records:p.records}}catch{return fresh()}};
 const save=(s,p)=>{try{s.setItem(key,JSON.stringify(p));return true}catch{return false}};
 const clear=s=>{try{s.removeItem(key);return true}catch{return false}};
 const pending=p=>{const e=CATALOG[p.species]?.evolution;return e&&(e.kind!=='level'||level(p)>=e.level)?e.to:null};
 const offer=p=>!!pending(p)&&!p.evolution&&p.deferredLevel<level(p);
 const defer=p=>{if(!p.evolution)p.deferredLevel=level(p)};
 const accept=p=>{if(!p.evolution&&pending(p)){p.evolution=pending(p);return true}return false};
 const finish=p=>{if(p.evolution&&p.evolution===pending(p)){p.species=p.evolution;p.evolution=null;p.deferredLevel=0;return true}return false};
 const moveTimes=new WeakMap();
 const move=(p,id,now,reduced=false)=>{const m=CATALOG[p.species]?.moves.find(m=>m.id===id);if(!m||!Number.isFinite(now)||p.evolution||now-(moveTimes.get(p)??-5)<5)return null;moveTimes.set(p,now);return {...m,start:now,duration:reduced?1.2:2.4,static:reduced}};
 const moveActive=(fx,now)=>!!fx&&now>=fx.start&&now<fx.start+fx.duration;
 return {move,moveActive,families,switchFamily,fresh,props,advance,list,level,reward,load,save,clear,key,pending,offer,defer,accept,finish};
})();
