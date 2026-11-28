import {readFileSync} from 'node:fs';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const code=readFileSync(new URL('progression.js',import.meta.url),'utf8');
const ctx=vm.createContext({});new vm.Script(code).runInContext(ctx);
const run=s=>vm.runInContext(s,ctx);
let checks=0;function test(name,s){assert.equal(run(s),true,name);checks++;}
run('var p=Progression.fresh()');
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
test('finite six unique props','Progression.props(q).length===6&&new Set(Progression.props(q).map(o=>o.id)).size===6');
test('props do not overlap walk shelf or edge or one another',`Progression.list.every((a,i,all)=>a.y>=151||a.x+a.w<=54)&&Progression.list.every((a,i,all)=>a.x>=0&&a.x+a.w<596&&a.y+a.h<=172&&all.slice(i+1).every(b=>a.x+a.w<=b.x||b.x+b.w<=a.x||a.y+a.h<=b.y||b.y+b.h<=a.y))`);
run(`var storage={value:null,getItem(){return this.value},setItem(k,v){this.value=v},removeItem(){this.value=null}};Progression.save?.(storage,q);var restored=Progression.load?.(storage)`);
test('validated progression reload roundtrip','restored?.xp===q.xp&&restored?.elapsed===q.elapsed');
for(const value of ['{broken','null','{"version":2}', '{"version":1,"elapsed":-1,"xp":30,"lastCare":0}','{"version":1,"elapsed":0,"xp":999,"lastCare":0}']){run(`storage.value=${JSON.stringify(value)};restored=Progression.load(storage)`);test('malformed data resets safely','restored.xp===0&&restored.elapsed===0');}
run('var bad={getItem(){throw Error("denied")},setItem(){throw Error("quota")},removeItem(){throw Error("denied")}}');
test('read denial safe','Progression.load(bad).xp===0');test('quota denial safe','Progression.save(bad,q)===false');
run('Progression.save(storage,q);Progression.clear(storage)');test('reset clears storage','storage.value===null');
for(const milestone of [120,300,600]){run(`p=Progression.fresh();Progression.advance(p,${milestone}-.001)`);test('time threshold not early '+milestone,`Progression.props(p).length===${[120,300,600].indexOf(milestone)}`);run('Progression.advance(p,.001)');test('time threshold exact '+milestone,`Progression.props(p).length===${[120,300,600].indexOf(milestone)+1}`);}
for(const xp of [30,60,90]){run(`p=Progression.fresh();p.xp=${xp}-10;p.elapsed=60;Progression.reward(p,true)`);test('level exact threshold '+xp,`Progression.level(p)===${xp/30+1}&&Progression.props(p).length===${xp/30}`);}
run('var partitioned=Progression.fresh(),whole=Progression.fresh();for(let i=0;i<1200;i++)Progression.advance(partitioned,.5);Progression.advance(whole,600)');
test('simulation partition deterministic','partitioned.elapsed===whole.elapsed&&JSON.stringify(Progression.props(partitioned))===JSON.stringify(Progression.props(whole))');
run('Progression.save(storage,q);var beforeOffline=Progression.load(storage);var afterOffline=Progression.load(storage)');test('reload has explicitly no offline catchup','beforeOffline.elapsed===afterOffline.elapsed');
console.log(`PASS: ${checks} progression checks`);
