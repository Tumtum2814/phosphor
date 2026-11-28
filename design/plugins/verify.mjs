// Dependency-free syntax/state checks; browser rendering is verified separately.
import {readFileSync,readdirSync} from 'node:fs';
import {createHash} from 'node:crypto';
import vm from 'node:vm';
import assert from 'node:assert/strict';
const html=readFileSync(new URL('index.html',import.meta.url),'utf8');
assert(!html.includes('__FONT_DATA__'));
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
// Progression UI tracer: demo controls must use the same deterministic state.
test("typeof habitat!=='undefined'&&habitat.elapsed===0&&habitat.xp===0");
el('demoTime').onclick();test("habitat.elapsed===120&&Progression.props(habitat).some(o=>o.id==='grass')");
run('var originalRect=rect;var propDraws=0;rect=(...a)=>{propDraws++;originalRect(...a)};habitat=Progression.fresh();pet();var freshDraws=propDraws;propDraws=0;habitat.elapsed=600;habitat.xp=90;pet()');
test('propDraws>freshDraws');run('rect=originalRect;habitat=Progression.fresh()');
el('demoLevel').onclick();test("Progression.level(habitat)===2&&Progression.props(habitat).some(o=>o.id==='stump')");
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
run(`var originalPropRect=rect;var painted=[];rect=(x,y,w,h)=>painted.push({x,y,w,h});habitat.elapsed=600;habitat.xp=90;drawProps(['#000','#111','#222','#333','#444','#555','#666','#777']);rect=originalPropRect`);
test('painted.every(r=>Progression.list.some(o=>r.x>=o.x&&r.y>=o.y&&r.x+r.w<=o.x+o.w&&r.y+r.h<=o.y+o.h))');
test(`[0,1,2,3,4,7,9].every(id=>{const a=PMD.actions[id];return a.frames.every(f=>f.every((v,i)=>v===255||Progression.list.every(o=>{const left=96-a.w*1.5+(i%a.w)*3,right=568-a.w*1.5+(i%a.w)*3+3,top=148-a.baseline*3+Math.floor(i/a.w)*3;return top+3<=o.y||top>=o.y+o.h||right<=o.x||left>=o.x+o.w})))})`);
console.log(`PASS: ${checks} state behavior checks (before artifact verification)`);
assert(html.includes('AUDIO EXPERIMENTAL / UNVERIFIED'));
assert(html.includes('CC BY-NC 4.0')&&html.includes('not GPL firmware assets'));
assert(!html.includes('NEWLY DRAWN')&&!html.includes('No downloaded/copied sprites'));
assert(!/ORIGINAL PLACEHOLDER|ORIGINAL CREATURE|pending your Pokémon-versus-original/.test(html));
const manifest=JSON.parse(readFileSync(new URL('renders/export-manifest.json',import.meta.url)));
assert.equal(manifest.length,24);assert.equal(new Set(manifest.map(m=>m.filename)).size,24);
for(const theme of ['vfd','c64','amiga','atari'])for(const plugin of ['spotify','stocks','pet'])assert.equal(manifest.filter(m=>m.theme===theme&&m.plugin===plugin).length,2);
const derived={'habitat-progression.png':[1984,882],'contact-sheet.png':[1984,882],'pet-habitat-stats-comparison.png':[2608,1576],'pet-habitat-2x.png':[1280,344],'pet-stats-2x.png':[1280,344]};
const files=readdirSync(new URL('renders/',import.meta.url)).filter(f=>f.endsWith('.png'));
assert.equal(files.length,29);
for(const name of files){const b=readFileSync(new URL('renders/'+name,import.meta.url));assert.equal(b.toString('hex',0,8),'89504e470d0a1a0a');const [w,h]=derived[name]||[640,172];assert.equal(b.readUInt32BE(16),w);assert.equal(b.readUInt32BE(20),h)}
const asset=readFileSync(new URL('assets/p004.bin',import.meta.url));
assert.equal(createHash('sha256').update(asset).digest('hex'),'9c76c734948f1de831a97651019b51326caf9a4d8d4ffa469c160157a85acd04');
assert.equal(readFileSync(new URL('renders/pet-habitat-animated.gif',import.meta.url)).toString('ascii',0,3),'GIF');
const progressionGif=readFileSync(new URL('renders/habitat-progression.gif',import.meta.url));assert.equal(progressionGif.toString('ascii',0,3),'GIF');assert.equal(progressionGif.readUInt16LE(6),1280);assert.equal(progressionGif.readUInt16LE(8),374);
const browser=JSON.parse(readFileSync(new URL('renders/browser-verification.json',import.meta.url)));
assert.equal(browser.console_errors.length,0);assert.equal(browser.live_touch_checks,browser.checks.length);assert(browser.live_touch_checks>=31);
assert.equal(browser.html_sha256,createHash('sha256').update(html).digest('hex'),'Browser evidence is stale; rerun verify-browser.py');
console.log(`PASS: ${checks} state checks; ${browser.live_touch_checks} real Chromium touch/animation checks; original TPK2 SHA verified; 24 native PNGs + 5 derived PNGs + 2 GIFs; self-contained HTML.`);
