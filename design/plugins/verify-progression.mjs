import {readFileSync} from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const code=readFileSync(new URL('progression.js',import.meta.url),'utf8');
// Explicit contract fixture until the asset producer writes the real catalog.
const lines=[[1,2,3,16,32],[4,5,6,16,36],[7,8,9,16,36],[16,17,18,18,36],[10,11,12,7,10],[13,14,15,7,10],[92,93,94,25,'trade'],[25,26,null,'item']];
const fixture={};for(const [base,b,c,l,m] of lines){for(const [id,to,at] of [[base,b,l],[b,c,m],...(c?[[c,null,null]]:[])])fixture[id]={name:String(id),family:base,evolution:to?{to,kind:typeof at==='number'?'level':at,...(typeof at==='number'?{level:at}:at==='item'?{item:'Thunder Stone'}:{})}:null,moves:[{id:'test',name:'TEST',effect:'fire'}]};}
let catalog;try{catalog=JSON.parse(readFileSync(new URL('species.json',import.meta.url),'utf8'))}catch{catalog=fixture;console.log('Using declared catalog contract fixture (asset integration pending)')}
const ctx=vm.createContext({CATALOG:catalog});new vm.Script(code).runInContext(ctx);
const run=s=>vm.runInContext(s,ctx);
let checks=0;function test(name,s){assert.equal(run(s),true,name);checks++;}
run('var p=Progression.fresh(7)');
test('family selector starts Squirtle independently','p.species===7&&p.family===7');
run('var p=Progression.fresh()');
for(const xp of [120,150]){
 run(`var memory={getItem(){return JSON.stringify({version:1,elapsed:600,xp:${xp},lastCare:30})}};var high=Progression.load(memory)`);
 test('version 1 extended save level '+xp,`high.xp===${xp}&&Progression.level(high)===${xp/30+1}&&Progression.props(high).some(o=>o.id==='${xp===120?'well':'windmill'}')`);
}
run('var old=Progression.load({getItem(){return JSON.stringify({version:1,elapsed:600,xp:90,lastCare:30})}})');
test('old version 1 save remains intact','old.xp===90&&old.elapsed===600&&old.lastCare===30&&Progression.level(old)===4');
run('var capped=Progression.fresh();for(let i=0;i<30;i++){Progression.advance(capped,30);Progression.reward(capped,true)}');
test('meaningful care continues beyond old level six cap','capped.xp===300&&Progression.level(capped)===11');
run('p=Progression.fresh();p.xp=1050');
test('level 36 does not automatically evolve','Progression.level(p)===36&&p.species===4');
run('p=Progression.fresh()');
test('fresh habitat has no props','Progression.props(p).length===0');
run('Progression.advance(p,119.999)');test('before exact time threshold','Progression.props(p).length===0');
run('Progression.advance(p,.001)');test('exact threshold unlocks grass once',"Progression.props(p).map(x=>x.id).join(',')==='grass'");
run('Progression.advance(p,0)');test('repeat threshold does not duplicate','Progression.props(p).length===1');
run('var q=Progression.fresh();Progression.reward?.(q,true)');
test('meaningful care awards 10 XP','q.xp===10');
run('Progression.reward(q,true)');test('global cooldown blocks spam','q.xp===10');
run('Progression.advance(q,30);Progression.reward(q,false)');test('no gain for no changed need','q.xp===10');
run('Progression.reward(q,true);Progression.advance(q,30);Progression.reward(q,true)');
test('level two at 30 XP, independently unlocks stump',"Progression.level(q)===2&&Progression.props(q).map(o=>o.id).join(',')==='stump'");
test('time alone does not level','p.xp===0&&Progression.level(p)===1');
run('Progression.advance(q,540);for(let i=0;i<20;i++){Progression.advance(q,30);Progression.reward(q,true)}');
test('finite eight unique props','Progression.props(q).length===8&&new Set(Progression.props(q).map(o=>o.id)).size===8');
test('props do not overlap walk shelf or edge or one another',`Progression.list.every((a,i,all)=>a.y>=151||a.x+a.w<=54||a.y+a.h<=54)&&Progression.list.every((a,i,all)=>a.x>=0&&a.x+a.w<596&&a.y+a.h<=172&&all.slice(i+1).every(b=>a.x+a.w<=b.x||b.x+b.w<=a.x||a.y+a.h<=b.y||b.y+b.h<=a.y))`);
run(`var storage={value:null,getItem(){return this.value},setItem(k,v){this.value=v},removeItem(){this.value=null}};Progression.save?.(storage,q);var restored=Progression.load?.(storage)`);
test('validated progression reload roundtrip','restored?.xp===q.xp&&restored?.elapsed===q.elapsed');
for(const value of ['{broken','null','{"version":2}', '{"version":1,"elapsed":-1,"xp":30,"lastCare":0}','{"version":1,"elapsed":0,"xp":999,"lastCare":0}']){run(`storage.value=${JSON.stringify(value)};restored=Progression.load(storage)`);test('malformed data resets safely','restored.xp===0&&restored.elapsed===0');}
run('var bad={getItem(){throw Error("denied")},setItem(){throw Error("quota")},removeItem(){throw Error("denied")}}');
test('read denial safe','Progression.load(bad).xp===0');test('quota denial safe','Progression.save(bad,q)===false');
run('Progression.save(storage,q);Progression.clear(storage)');test('reset clears storage','storage.value===null');
for(const milestone of [120,300,600]){run(`p=Progression.fresh();Progression.advance(p,${milestone}-.001)`);test('time threshold not early '+milestone,`Progression.props(p).length===${[120,300,600].indexOf(milestone)}`);run('Progression.advance(p,.001)');test('time threshold exact '+milestone,`Progression.props(p).length===${[120,300,600].indexOf(milestone)+1}`);}
for(const xp of [30,60,90,120,150]){run(`p=Progression.fresh();p.xp=${xp}-10;p.elapsed=60;Progression.reward(p,true)`);test('level exact threshold '+xp,`Progression.level(p)===${xp/30+1}&&Progression.props(p).length===${xp/30}`);}
run('var partitioned=Progression.fresh(),whole=Progression.fresh();for(let i=0;i<1200;i++)Progression.advance(partitioned,.5);Progression.advance(whole,600)');
test('simulation partition deterministic','partitioned.elapsed===whole.elapsed&&JSON.stringify(Progression.props(partitioned))===JSON.stringify(Progression.props(whole))');
run('Progression.save(storage,q);var beforeOffline=Progression.load(storage);var afterOffline=Progression.load(storage)');test('reload has explicitly no offline catchup','beforeOffline.elapsed===afterOffline.elapsed');
run('p=Progression.fresh();p.xp=440');test('evolution not early','!Progression.pending?.(p)');
run('p.xp=450');test('exact level16 offers Charmeleon, never mutates species','Progression.pending?.(p)===5&&p.species===4');
run('Progression.defer?.(p)');test('defer keeps species and suppresses same-level reoffer','p.species===4&&p.deferredLevel===16&&Progression.offer?.(p)===false&&Progression.pending(p)===5');
run('p.xp=480');test('next level reoffers','Progression.offer?.(p)===true');
run('p.xp=1050;Progression.accept?.(p)');test('jump to36 begins only first witnessed evolution','p.species===4&&p.evolution===5');
run('Progression.save(storage,p);p=Progression.load(storage)');test('reload midway preserves source and resumes target','p.species===4&&p.evolution===5');
run('Progression.finish?.(p)');test('complete first reveals Charmeleon, next still pending','p.species===5&&p.evolution===null&&Progression.pending(p)===6');
run('p.xp=1040');test('Charizard not early','Progression.pending(p)===null');
run('p.xp=1050;Progression.accept?.(p);Progression.finish?.(p);Progression.save(storage,p);p=Progression.load(storage)');test('second witnessed transition survives reload','p.species===6&&p.evolution===null&&Progression.pending(p)===null');
for(const patch of [{species:7},{species:'4'},{species:6,xp:450},{species:4,evolution:6},{evolution:5,xp:440},{deferredLevel:101},{demo:'yes'}]){run(`storage.value=JSON.stringify({...Progression.fresh(),xp:1050,...${JSON.stringify(patch)}});p=Progression.load(storage)`);test('invalid species/evolution/save rejected '+JSON.stringify(patch),'p.xp===0&&p.species===4');}
run('p=Progression.fresh();Progression.finish(p)');test('finish without consent cannot corrupt species','p.species===4&&p.evolution===null');
run('p=Progression.load({getItem(){return JSON.stringify({version:1,elapsed:600,xp:150,lastCare:590})}})');test('v1 migration retains active cooldown, not just XP','p.version===3&&!Progression.reward(p,true)&&p.xp===150&&p.elapsed===600&&p.lastCare===590');
run('Progression.advance(p,20);Progression.reward(p,true)');test('migrated cooldown releases at original exact time','p.xp===160&&p.lastCare===620');
run('p=Progression.fresh();for(let i=0;i<105;i++){Progression.advance(p,30);Progression.reward(p,true)}');test('meaningful care reaches level36 without evolving','Progression.level(p)===36&&p.species===4&&Progression.pending(p)===5');
run('p.demo=true;Progression.save(storage,p);p=Progression.load(storage)');test('demo marker survives save and reload','p.demo===true');
run('p.xp=2970;Progression.advance(p,30)');test('level100 cap rejects further rewards','Progression.level(p)===100&&!Progression.reward(p,true)');
test('catalog contains exact 23 forms','Object.keys(CATALOG).map(Number).sort((a,b)=>a-b).join() === "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,25,26,92,93,94"');
for(const [id,data] of Object.entries(catalog))if(data.evolution){const e=data.evolution;run(`p=Progression.fresh(${data.family});p.species=${id};p.xp=2970`);if(e.kind==='level'){run(`p.xp=${(e.level-1)*30-10}`);test('threshold not early '+id,'Progression.pending(p)===null');run('p.xp+=10')}
 test('eligible catalog transition '+id,`Progression.pending(p)===${e.to}&&p.species===${id}`);run('Progression.finish(p)');test('no consent '+id,`p.species===${id}`);run('Progression.defer(p)');test('defer '+id,'!Progression.offer(p)');run('Progression.accept(p);Progression.save(storage,p);p=Progression.load(storage)');test('accepted reload '+id,`p.species===${id}&&p.evolution===${e.to}`);run('Progression.finish(p)');test('finish adjacent '+id,`p.species===${e.to}`);
}
run('p=Progression.fresh();p.xp=1050;p.elapsed=600;p.demo=true;Progression.accept(p);p=Progression.switchFamily(p,7)');test('switch starts untouched family','p.species===7&&p.xp===0&&p.elapsed===0');run('p.xp=450;p=Progression.switchFamily(p,4);Progression.save(storage,p);p=Progression.load(storage)');test('switch restores all independent fields','p.species===4&&p.xp===1050&&p.elapsed===600&&p.demo&&p.evolution===5');run('p=Progression.switchFamily(p,7)');test('other family retained XP','p.xp===450&&p.species===7');
run('p=Progression.load({getItem(){return JSON.stringify({version:2,elapsed:601,xp:1050,lastCare:590,species:5,evolution:6,deferredLevel:0,demo:true})}})');test('v2 accepted evolution migration intact','p.family===4&&p.species===5&&p.evolution===6&&p.elapsed===601&&p.demo');
test('move dispatch has bounded duration and no XP reward',`(()=>{const q=Progression.fresh();const fx=Progression.move?.(q,CATALOG[4].moves[0].id,0);return fx?.effect===CATALOG[4].moves[0].effect&&fx.duration<=3&&q.xp===0})()`);
for(const [id,d] of Object.entries(catalog))for(const m of d.moves){
 run(`p=Progression.fresh(${d.family});p.species=${id};p.xp=2970;var fx=Progression.move(p,${JSON.stringify(m.id)},0)`);
 test('effect dispatch '+id+'/'+m.id,`fx.effect===${JSON.stringify(m.effect)}&&Progression.moveActive(fx,2.399)&&!Progression.moveActive(fx,2.4)&&p.xp===2970`);
 test('cooldown blocks repeated move '+id+'/'+m.id,`Progression.move(p,${JSON.stringify(m.id)},4.999)===null`);
 run(`fx=Progression.move(p,${JSON.stringify(m.id)},5,true)`);test('reduced static and cooldown release '+id+'/'+m.id,'fx.static&&fx.duration===1.2&&!Progression.moveActive(fx,6.2)');
}
for(const patch of [{family:7},{records:{7:{}}},{records:[]},{records:{bogus:{family:7}}}]){run(`storage.value=JSON.stringify({...Progression.fresh(),xp:450,...${JSON.stringify(patch)}});p=Progression.load(storage)`);test('malformed multifamily save resets '+JSON.stringify(patch),'p.xp===0&&p.family===4');}
console.log(`PASS: ${checks} progression checks`);
