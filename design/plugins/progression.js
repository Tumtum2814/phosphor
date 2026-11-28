// Independent prototype progression; elapsed simulation seconds only.
const Progression=(()=>{
 const fresh=()=>({version:1,elapsed:0,xp:0,lastCare:-30});
 const list=[{id:'grass',seconds:120,x:150,y:154,w:24,h:16},{id:'flowers',seconds:300,x:245,y:155,w:22,h:15},{id:'mushrooms',seconds:600,x:425,y:155,w:22,h:14},{id:'stump',level:2,x:190,y:151,w:28,h:20},{id:'pond',level:3,x:478,y:153,w:48,h:16},{id:'shelter',level:4,x:8,y:78,w:42,h:48}];
 const level=p=>Math.min(4,1+Math.floor(p.xp/30));
 const props=p=>list.filter(o=>o.seconds!==undefined?p.elapsed>=o.seconds:level(p)>=o.level);
 const reward=(p,meaningful)=>{if(meaningful&&p.elapsed-p.lastCare>=30&&p.xp<90){p.xp=Math.min(90,p.xp+10);p.lastCare=p.elapsed;return true}return false};
 const advance=(p,dt)=>{if(Number.isFinite(dt)&&dt>0)p.elapsed=Math.min(31536000,p.elapsed+dt)};
 const key='phosphor.habitat.v1';
 const load=s=>{try{const p=JSON.parse(s.getItem(key));if(p&&p.version===1&&Number.isFinite(p.elapsed)&&p.elapsed>=0&&p.elapsed<=31536000&&Number.isInteger(p.xp)&&p.xp>=0&&p.xp<=90&&p.xp%10===0&&Number.isFinite(p.lastCare)&&p.lastCare>=-30&&p.lastCare<=p.elapsed)return {version:1,elapsed:p.elapsed,xp:p.xp,lastCare:p.lastCare}}catch{}return fresh()};
 const save=(s,p)=>{try{s.setItem(key,JSON.stringify(p));return true}catch{return false}};
 const clear=s=>{try{s.removeItem(key);return true}catch{return false}};
 return {fresh,props,advance,list,level,reward,load,save,clear,key};
})();
