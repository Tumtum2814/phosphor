// Dependency-free syntax/state checks; browser rendering is verified separately.
import {readFileSync,readdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const html=readFileSync(new URL('index.html',import.meta.url),'utf8');
assert(!/__FONT_DATA__|__SPRITE_DATA__|__SPECIES_CATALOG__|__PROGRESSION_CODE__/.test(html),'Build placeholders remain: run build.py after catalog/assets integration');
assert.equal((html.match(/width="640" height="172"/g)||[]).length,3);
assert(!/<(?:script|link)[^>]+(?:src|href)=/i.test(html));
const nodes=new Map();
function el(id){if(!nodes.has(id))nodes.set(id,{id,style:{},dataset:{},setAttribute(){},getContext(){return {fillRect(){},beginPath(){},moveTo(){},lineTo(){},stroke(){}}}});return nodes.get(id)}
const themes=['vfd','c64','amiga','atari'].map(t=>Object.assign(el(t),{dataset:{theme:t}}));
const cares=['feed','play','sleep','clean'].map(t=>Object.assign(el('care-'+t),{dataset:{care:t}}));
const document={getElementById:el,querySelectorAll:s=>s==='[data-theme]'?themes:s==='[data-care]'?cares:s==='canvas'?['spotify','stocks','pet'].map(el):[],body:{classList:{add(){}}}};
const ctx=vm.createContext({document,URLSearchParams,location:{search:''}});
new vm.Script(html.match(/<script>([\s\S]*?)<\/script>/)[1]).runInContext(ctx);
const run=s=>vm.runInContext(s,ctx);
let checks=0;
function test(s){assert.equal(run(s),true,s);checks++}
// Family UI tracer: changing selection preserves independent progression.
test("typeof CATALOG!=='undefined'&&Object.keys(CATALOG).length===23");
run('switchFamily(7)');test('habitat.species===7&&habitat.xp===0');
run('habitat.xp=450;switchFamily(25)');test('habitat.species===25&&Progression.pending(habitat)===26');
run('openEvolution()');test("evolutionPrompt&&evolutionMethod()==='USE THUNDER STONE'");
run('chooseEvolution(false);switchFamily(7)');test('habitat.xp===450&&habitat.species===7');
run("petView='stats';touchPet(570,136)");test("petView==='moves'");
run('touchPet(100,75)');test("moveFx?.effect==='water'&&petView==='habitat'&&habitat.xp===450");
run('tickPet(3);pet()');test('moveFx===null');
el('reset').onclick();
// Evolution UI tracer: the outside demo is explicit, the in-panel confirmation is required.
el('reset').onclick();el('demoEvolution').onclick?.();
test("Progression.level(habitat)===16&&habitat.species===4&&habitat.demo===true");
run("petView='stats';touchPet(100,55)");test("typeof evolutionPrompt!=='undefined'&&evolutionPrompt===true");
run('touchPet(430,133)');test('habitat.species===4&&habitat.deferredLevel===16&&!evolutionPrompt');
run("petView='stats';touchPet(100,55);touchPet(220,133)");test('habitat.species===4&&habitat.evolution===5');
run('tickPet(1)');test('habitat.species===4');
run('tickPet(2)');test('habitat.species===5&&habitat.evolution===null&&petState.action===7');
el('demoEvolution').onclick();test('Progression.level(habitat)===36&&habitat.species===5');
run("petView='stats';touchPet(100,55);touchPet(220,133);globalThis.matchMedia=()=>({matches:true});tickPet(.3)");test('habitat.species===6&&habitat.evolution===null&&petState.action===5');run('delete globalThis.matchMedia');
el('reset').onclick();
el('reset').onclick();run("habitat.xp=440;careAction('feed');tickPet(2.5);var readyLabels=[];var readyText=text;text=(s,...a)=>{readyLabels.push(s);return readyText(s,...a)};pet();text=readyText");
test("habitat.species===4&&Progression.level(habitat)===16&&readyLabels.includes('EVOLUTION READY')");
el('reset').onclick();
// Progression UI tracer: demo controls must use the same deterministic state.
test("typeof habitat!=='undefined'&&habitat.elapsed===0&&habitat.xp===0");
el('demoTime').onclick();test("habitat.elapsed===120&&Progression.props(habitat).some(o=>o.id==='grass')");
run('var originalRect=rect;var propDraws=0;rect=(...a)=>{propDraws++;originalRect(...a)};habitat=Progression.fresh();pet();var freshDraws=propDraws;propDraws=0;habitat.elapsed=600;habitat.xp=90;pet()');
test('propDraws>freshDraws');run('rect=originalRect;habitat=Progression.fresh()');
el('demoLevel').onclick();test("Progression.level(habitat)===2&&Progression.props(habitat).some(o=>o.id==='stump')");
test("petState.levelUp===2&&petState.levelUpUntil===petState.time+2.4");
run("var oldText=text;var celebrationLabels=[];text=(s,...a)=>{celebrationLabels.push(s);oldText(s,...a)};pet();text=oldText");test("celebrationLabels.includes('LEVEL UP!')&&celebrationLabels.includes('LEVEL 2')");
run('tickPet(2.4)');test('petState.levelUp===0');
el('reset').onclick();run('habitat.xp=20;careAction("feed")');test('habitat.xp===30&&petState.levelUp===2');
run('tickPet(2.5)');test('petState.levelUp===0');
el('reset').onclick();run('habitat.xp=20;touchPet(310,100)');test('habitat.xp===30&&petState.levelUp===2');
el('reset').onclick();run('habitat.xp=20;touchPet(200,155);tickPet(10);tickPet(.1)');test('habitat.xp===30&&petState.levelUp===2');
for(let n=3;n<=6;n++){el('demoLevel').onclick();test(`Progression.level(habitat)===${n}&&petState.levelUp===${n}`)}
run('tickPet(3)');el('demoLevel').onclick();test('habitat.xp===180&&petState.levelUp===7');
run("petView='stats';var statLabels=[];var savedSmall=small;small=(s,...a)=>{statLabels.push(s);savedSmall(s,...a)};pet();small=savedSmall");test("statLabels.includes('LV 7 / XP 180')");
el('reset').onclick();test('habitat.elapsed===0&&habitat.xp===0');
for(const t of themes){t.onclick();test(`theme==='${t.dataset.theme}'`)}
el('musicView').onclick();test('musicView===true');el('musicView').onclick();test('musicView===false');
el('play').onclick();test('playing===false');el('next').onclick();test('track===1');
el('stockView').onclick();test('detail===true');el('fresh').onclick();test('stale===true');
run('careAction("feed")');test('care.food===84');run('careAction("play")');test('care.joy===97&&care.energy===36');run('careAction("sleep")');test('sleeping&&care.energy===61');run('careAction("feed")');test('care.food===84');run('careAction("sleep")');run('careAction("clean")');test('care.hygiene===97');el('reset').onclick();test('care.food===64&&!sleeping');
test("quotes.map(q=>q[0]).join(',')==='DIS,GOOGL,NVDA,TSLA,AAPL,MSFT,AMZN,META'");
test("stockPage===0&&quotes.slice(0,3).map(q=>q[0]).join(',')==='DIS,GOOGL,NVDA'");
el('stockPage').onclick();test("stockPage===1&&!detail&&quotes.slice(3,6).map(q=>q[0]).join(',')==='TSLA,AAPL,MSFT'");
el('stockPage').onclick();test("stockPage===2&&quotes.slice(6).map(q=>q[0]).join(',')==='AMZN,META'");
el('stockPage').onclick();test('stockPage===0');
el('stocks').getBoundingClientRect=()=>({left:0,top:0,width:640,height:172});
for(let page=0;page<3;page++){
 for(let row=0;row<Math.min(3,8-page*3);row++){
  el('stocks').onclick({clientX:50,clientY:60+row*28});test(`detail&&selectedQuote===${page*3+row}`);
  el('stocks').onclick({clientX:50,clientY:60});test('!detail');
 }
 el('stocks').onclick({clientX:580,clientY:138});test(`stockPage===${(page+1)%3}`);
}
// Habitat is the default; the middle right edge alone toggles a separate care view.
el('pet').getBoundingClientRect=()=>({left:0,top:0,width:640,height:172});
test("typeof petView!=='undefined'&&petView==='habitat'");
el('pet').onclick({clientX:620,clientY:86});test("petView==='stats'");
el('pet').onclick({clientX:620,clientY:86});test("petView==='habitat'");
el('pet').onclick({clientX:620,clientY:20});test("petView==='habitat'");
test("typeof PMD!=='undefined'&&[0,1,2,3,4].every(id=>PMD.actions[id]?.frames.length>1)");
test("PMD.source==='TamaPoke/tools/sdcard/mons/p004.bin'&&PMD.palette.length>8");
// Elapsed time, not clicks, animates real frames and wandering.
test("typeof petState!=='undefined'&&petState.x===310");
run('tickPet(0.4)');test('petState.frame>0');
run('tickPet(3)');test('petState.target!==310');
run('tickPet(1)');test('petState.x!==310&&[1,2].includes(petState.action)');
run('careAction("sleep");var restX=petState.x;tickPet(4)');test('sleeping&&petState.x===restX&&petState.action===3');
run('careAction("sleep")');
// Touch the creature to pet; terrain sends it walking; low terrain drops food.
run('petState.x=310;petState.target=310');
el('pet').onclick({clientX:310,clientY:100});test("care.joy===90&&petState.notice==='HAPPY'");
run('tickPet(3)');test("petState.notice===''");
el('pet').onclick({clientX:480,clientY:124});test('petState.target===480');
el('pet').onclick({clientX:200,clientY:155});test('petState.food===200&&care.food===64');
run('tickPet(10);tickPet(0.1)');test('petState.food===null&&care.food===84&&petState.action===4');
run('careAction("sleep")');
el('pet').onclick({clientX:460,clientY:150});test("sleeping&&petState.food===null&&petState.notice==='RESTING'");
run('careAction("sleep")');
el('pet').onclick({clientX:620,clientY:86});
run('petState.action=0;petState.until=0');
el('pet').onclick({clientX:250,clientY:136});test('care.food===100');test('petState.action===4');
el('pet').onclick({clientX:434,clientY:136});test('sleeping');test('petState.action===3');
el('pet').onclick({clientX:620,clientY:86});test("petView==='habitat'");
el('reset').onclick();test("petState.x===310&&petState.time===0&&petView==='habitat'&&!sleeping");
test("typeof document.getElementById('pet').onkeydown==='function'");
run("document.getElementById('pet').onkeydown({key:'c',preventDefault(){}})");test("petView==='stats'");
run("document.getElementById('pet').onkeydown({key:'Escape',preventDefault(){}})");test("petView==='habitat'");
run("document.getElementById('pet').onkeydown({key:'ArrowRight',preventDefault(){}})");test('petState.target>petState.x');
run("document.getElementById('pet').onkeydown({key:'p',preventDefault(){}})");test("petState.notice==='HAPPY'");
el('reset').onclick();
run('var savedText=text;var labels=[];text=(s,...args)=>{labels.push(s);return savedText(s,...args)};pet()');test('labels.length===0');
run("petView='stats';pet();text=savedText");test("labels.includes('FOOD')&&labels.includes('FEED')&&labels.includes('CHARMANDER')");
el('reset').onclick();
// Redirecting a walk must not consume a snack left at another destination.
run('touchPet(200,155);touchPet(480,124);tickPet(10);tickPet(0.1)');
test('petState.x===480&&petState.food===200&&care.food===64&&habitat.xp===0');
run('touchPet(200,124);tickPet(10);tickPet(0.1)');
test('petState.x===200&&petState.food===null&&care.food===84&&habitat.xp===10&&petState.action===4');
el('reset').onclick();
run('touchPet(0,124)');test('petState.target>=96');
run(`var originalPropRect=rect;var painted=[];rect=(x,y,w,h)=>painted.push({x,y,w,h});habitat.elapsed=600;habitat.xp=150;drawProps(['#000','#111','#222','#333','#444','#555','#666','#777']);rect=originalPropRect`);
test('painted.every(r=>Progression.list.some(o=>r.x>=o.x&&r.y>=o.y&&r.x+r.w<=o.x+o.w&&r.y+r.h<=o.y+o.h))');
test("['well','windmill'].every(id=>{const o=Progression.list.find(o=>o.id===id);return painted.some(r=>r.x>=o.x&&r.y>=o.y&&r.x+r.w<=o.x+o.w&&r.y+r.h<=o.y+o.h)})");
run("var propSnapshot=t=>{painted=[];rect=(x,y,w,h)=>painted.push({x,y,w,h});petState.time=t;drawProps(['#000','#111','#222','#333','#444','#555','#666','#777']);rect=originalPropRect;return JSON.stringify(painted)};var bladeA=propSnapshot(0),bladeB=propSnapshot(.4)");test('bladeA!==bladeB');
run('globalThis.matchMedia=()=>({matches:true});var stillA=propSnapshot(0),stillB=propSnapshot(.4)');test('stillA===stillB');run('delete globalThis.matchMedia');
for(let phase=0;phase<24;phase++){run(`propSnapshot(${phase}/6)`);test('painted.every(r=>Progression.list.some(o=>r.x>=o.x&&r.y>=o.y&&r.x+r.w<=o.x+o.w&&r.y+r.h<=o.y+o.h))')}
for(const name of ['habitat-well-windmill.gif','pet-level-up.gif']){const b=readFileSync(new URL('renders/'+name,import.meta.url));assert.equal(b.toString('ascii',0,3),'GIF');assert.equal(b.readUInt16LE(6),1280);assert.equal(b.readUInt16LE(8),344)}
test(`[0,1,2,3,4,7,9].every(id=>{const a=PMD.actions[id];return a.frames.every(f=>f.every((v,i)=>v===255||Progression.list.every(o=>{const left=96-a.w*1.5+(i%a.w)*3,right=568-a.w*1.5+(i%a.w)*3+3,top=148-a.baseline*3+Math.floor(i/a.w)*3;return top+3<=o.y||top>=o.y+o.h||right<=o.x||left>=o.x+o.w})))})`);
// Every source action/frame, including attack/wing extremes, across the whole walk interval.
test(`Object.values(SPECIES).every(d=>Object.values(d.actions).every(a=>a.frames.every(f=>f.every((v,i)=>{if(v===255)return true;const s=a.scale,left=Math.round(132-a.w*s/2)+(i%a.w)*s,right=Math.round(516-a.w*s/2)+(i%a.w)*s+s,top=148-a.baseline*s+Math.floor(i/a.w)*s;return left>=54&&right<596&&top>=0&&top+s<=148&&Progression.list.every(o=>top+s<=o.y||top>=o.y+o.h||right<=o.x||left>=o.x+o.w)}))))`);
run(`habitat=Progression.fresh();habitat.xp=1050;habitat.species=5;petView='stats';var savedDrawRect=rect;var statPixels=[];rect=(x,y,w,h)=>statPixels.push({x,y,w,h});drawCreature(115,154,8,0,5,2);rect=savedDrawRect`);
test('statPixels.every(r=>r.y>=84&&r.x>=20&&r.x+r.w<=212&&r.y+r.h<=154)');
run(`var pendingStatsFit=true;for(const id of Object.keys(SPECIES).map(Number)){habitat=Progression.fresh(CATALOG[id].family);habitat.xp=2970;habitat.species=id;for(const [aid,a] of Object.entries(SPECIES[id].actions)){for(let f=0;f<a.frames.length;f++){statPixels=[];rect=(x,y,w,h)=>statPixels.push({x,y,w,h});drawCreature(115,154,+aid,f,id,2);rect=savedDrawRect;if(!statPixels.every(r=>r.y>=84&&r.x>=20&&r.x+r.w<=212&&r.y+r.h<=154))pendingStatsFit=false}}}`);
test('pendingStatsFit');
test('Object.keys(SPECIES).length===23&&Object.keys(SPECIES).every(id=>CATALOG[id])');
for(const id of Object.keys(catalogForChecks())){
 run(`habitat=Progression.fresh(CATALOG[${id}].family);habitat.xp=2970;habitat.species=${id};petState=freshPet();evolutionPrompt=false;sleeping=false;moveFx=null;petView='habitat'`);
 const moves=run(`CATALOG[${id}].moves.map(m=>m.id)`);
 for(const m of moves){run(`petState.time+=6;useMove(${JSON.stringify(m)});petState.time+=.4;var effectRects=[];var effectLines=[];var savedFxRect=rect,savedFxLine=line;rect=(x,y,w,h)=>effectRects.push({x,y,w,h});line=(x,y,x2,y2)=>effectLines.push({x,y,x2,y2});drawMoveEffect();rect=savedFxRect;line=savedFxLine`);test('effectRects.length+effectLines.length>0&&effectRects.every(r=>r.x>=0&&r.y>=0&&r.x+r.w<596&&r.y+r.h<172)&&effectLines.every(r=>r.x>=0&&r.x2<596&&r.y>=0&&r.y2<172)&&habitat.xp===2970');}
}
function catalogForChecks(){return JSON.parse(readFileSync(new URL('species.json',import.meta.url),'utf8'))}
console.log(`PASS: ${checks} state behavior checks (before artifact verification)`);
assert(html.includes('AUDIO EXPERIMENTAL / UNVERIFIED'));
assert(html.includes('CC BY-NC 4.0')&&html.includes('not GPL firmware assets'));
assert(!html.includes('NEWLY DRAWN')&&!html.includes('No downloaded/copied sprites'));
assert(!/ORIGINAL PLACEHOLDER|ORIGINAL CREATURE|pending your Pokémon-versus-original/.test(html));
const manifest=JSON.parse(readFileSync(new URL('renders/export-manifest.json',import.meta.url)));
assert.equal(manifest.length,36);assert.equal(new Set(manifest.map(m=>m.filename)).size,36);
for(const theme of ['vfd','c64','amiga','atari'])for(const plugin of ['spotify','stocks','pet'])assert.equal(manifest.filter(m=>m.theme===theme&&m.plugin===plugin).length,plugin==='pet'?5:2);
const derived={'family-contact-sheet.png':[1984,1756],'family-evolutions.png':[1984,1530],'evolution-stats-comparison.png':[1984,882],'evolution-comparison.png':[1984,882],'habitat-progression.png':[3296,882],'habitat-additions-level-up.png':[1984,882],'contact-sheet.png':[1984,882],'pet-habitat-stats-comparison.png':[2608,1576],'pet-habitat-2x.png':[1280,344],'pet-stats-2x.png':[1280,344]};
const files=readdirSync(new URL('renders/',import.meta.url)).filter(f=>f.endsWith('.png'));
assert.equal(files.length,46);
for(const name of files){const b=readFileSync(new URL('renders/'+name,import.meta.url));assert.equal(b.toString('hex',0,8),'89504e470d0a1a0a');const [w,h]=derived[name]||[640,172];assert.equal(b.readUInt32BE(16),w);assert.equal(b.readUInt32BE(20),h)}
const asset=readFileSync(new URL('assets/p004.bin',import.meta.url));
assert.equal(createHash('sha256').update(asset).digest('hex'),'9c76c734948f1de831a97651019b51326caf9a4d8d4ffa469c160157a85acd04');
assert.equal(readFileSync(new URL('renders/pet-habitat-animated.gif',import.meta.url)).toString('ascii',0,3),'GIF');
const progressionGif=readFileSync(new URL('renders/habitat-progression.gif',import.meta.url));assert.equal(progressionGif.toString('ascii',0,3),'GIF');assert.equal(progressionGif.readUInt16LE(6),1280);assert.equal(progressionGif.readUInt16LE(8),374);
const browser=JSON.parse(readFileSync(new URL('renders/browser-verification.json',import.meta.url)));
assert.equal(browser.console_errors.length,0);assert.equal(browser.live_touch_checks,browser.checks.length);assert(browser.live_touch_checks>=31);
assert.equal(browser.html_sha256,createHash('sha256').update(html).digest('hex'),'Browser evidence is stale; rerun verify-browser.py');
for(const [name,hash] of Object.entries(browser.artifact_sha256))assert.equal(createHash('sha256').update(readFileSync(new URL('renders/'+name,import.meta.url))).digest('hex'),hash,'stale artifact '+name);
for(const [name,hash] of Object.entries(browser.source_sha256))assert.equal(createHash('sha256').update(readFileSync(new URL(name,import.meta.url))).digest('hex'),hash,'stale source '+name);
for(const [id,hash] of [[5,'969eb795dc35366f727c64461de41d5f82a5b99acb5a47ec4a9f2ee504f30654'],[6,'a8f72bc46f5862faca6f936bb20b27ebb7261635ea62b44052405408bd568011']])assert.equal(createHash('sha256').update(readFileSync(new URL('assets/p00'+id+'.bin',import.meta.url))).digest('hex'),hash);
const evolutionGif=readFileSync(new URL('renders/evolution-demo.gif',import.meta.url));assert.equal(evolutionGif.toString('ascii',0,3),'GIF');assert.equal(evolutionGif.readUInt16LE(6),1280);assert.equal(evolutionGif.readUInt16LE(8),374);
const captures=JSON.parse(readFileSync(new URL('renders/family-captures.json',import.meta.url)));
assert.equal(captures.form_count,23);assert.equal(new Set(captures.forms.map(c=>c.species)).size,23);assert.equal(captures.new_family_count,7);assert.equal(captures.new_families.length,7);
assert.equal(browser.family_form_captures,23);assert.equal(browser.new_family_count,7);assert.equal(Object.keys(browser.species_source_frames).length,23);
const movesGif=readFileSync(new URL('renders/moves-demo.gif',import.meta.url));assert.equal(movesGif.toString('ascii',0,3),'GIF');assert.equal(movesGif.readUInt16LE(6),1280);assert.equal(movesGif.readUInt16LE(8),374);
console.log(`PASS: ${checks} state checks; ${browser.live_touch_checks} real Chromium checks; 23 source-artifact hashes current; 36 native + 10 derived PNGs + 6 GIFs; self-contained HTML.`);
