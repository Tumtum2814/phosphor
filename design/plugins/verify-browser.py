"""Real Chromium touch checks and deterministic canvas exports.
Requires playwright + pillow; run after build.py. No server/network needed.
"""
from pathlib import Path
import base64
import json
import hashlib
import io
from PIL import Image, ImageDraw, ImageFont
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parent
OUT = ROOT / 'renders'
URL = (ROOT / 'index.html').as_uri()
assert not any(token in (ROOT/'index.html').read_text() for token in ['__FONT_DATA__','__SPRITE_DATA__','__SPECIES_CATALOG__','__PROGRESSION_CODE__']), 'Unresolved build placeholders: integrate catalog/all 23 sprites and run build.py first'
checks = []
errors = []

def check(page, name, expression):
    assert page.evaluate(expression), name
    checks.append(name)

def touch(page, x, y):
    pet = page.locator('#pet')
    pet.scroll_into_view_if_needed()
    box = pet.bounding_box()
    page.touchscreen.tap(box['x'] + x * box['width'] / 640,
                        box['y'] + y * box['height'] / 172)

def png(page, name, canvas='pet'):
    data = page.evaluate(f"document.getElementById('{canvas}').toDataURL('image/png').split(',')[1]")
    (OUT / name).write_bytes(base64.b64decode(data))
    assert Image.open(OUT / name).size == (640, 172)

with sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page(viewport={'width': 1400, 'height': 1100}, has_touch=True)
    page.on('pageerror', lambda e: errors.append(str(e)))
    page.on('console', lambda m: errors.append(m.text) if m.type == 'error' else None)
    page.goto(URL)
    check(page, 'default habitat', "petView==='habitat'")
    initial = page.evaluate('petState.time')
    page.wait_for_timeout(450)
    check(page, 'real requestAnimationFrame advances time and frame', f'petState.time>{initial}&&petState.frame>0')
    page.wait_for_timeout(3000)
    check(page, 'real elapsed-time wandering', 'petState.x!==310')
    for theme in ['vfd', 'c64', 'amiga', 'atari']:
        page.locator(f'[data-theme={theme}]').click()
        check(page, theme+' theme', f"theme==='{theme}'")
        touch(page, 620, 86)
        check(page, theme+' touch opens care', "petView==='stats'")
        touch(page, 620, 86)
        check(page, theme+' same edge returns habitat', "petView==='habitat'")
    page.locator('#reset').click()
    touch(page, 620, 86)
    touch(page, 434, 136)
    check(page, 'touch sleep', 'sleeping&&petState.action===3')
    touch(page, 250, 136)
    check(page, 'sleep blocks feed', 'care.food===64')
    touch(page, 434, 136)
    touch(page, 250, 136)
    check(page, 'touch feed + real eat frames', 'care.food===84&&petState.action===4')
    touch(page, 342, 136)
    check(page, 'touch play', 'care.joy===97&&care.energy===61')
    touch(page, 526, 136)
    check(page, 'touch clean', 'care.hygiene===97')
    touch(page, 620, 86)
    page.locator('#reset').click()
    touch(page, 310, 100)
    check(page, 'touch creature pets', "care.joy===90&&petState.notice==='HAPPY'")
    page.wait_for_timeout(2100)
    check(page, 'feedback expires', "petState.notice===''")
    touch(page, 480, 124)
    check(page, 'terrain walk destination', 'petState.target===480')
    touch(page, 200, 155)
    check(page, 'terrain snack pending', 'petState.food===200&&care.food===64')
    page.wait_for_timeout(4500)
    check(page, 'walk to snack and eat', 'petState.food===null&&care.food===84')
    page.locator('#musicView').click()
    check(page, 'Spotify playlist preserved', 'musicView')
    page.locator('#play').click()
    check(page, 'Spotify pause preserved', '!playing')
    page.locator('#stockView').click()
    check(page, 'stock detail preserved', 'detail')
    page.locator('#fresh').click()
    check(page, 'stock stale preserved', 'stale')
    page.set_viewport_size({'width': 390, 'height': 900})
    touch(page, 620, 86)
    check(page, 'scaled narrow-window touch mapping', "petView==='stats'")
    touch(page, 620, 86)
    check(page, 'scaled return mapping', "petView==='habitat'")
    # Review controls are outside-device, explicitly demo; persistent model is shared.
    page.locator('#reset').click()
    page.locator('#demoTime').click()
    check(page, 'demo time independently unlocks grass', "habitat.elapsed>=120&&habitat.xp===0&&Progression.props(habitat).length===1")
    page.locator('#demoLevel').click()
    check(page, 'demo level independently adds stump', "Progression.level(habitat)===2&&Progression.props(habitat).length===2")
    check(page, 'demo triggers visible level-up event', 'petState.levelUp===2&&petState.levelUpUntil>petState.time')
    page.wait_for_timeout(2600)
    check(page, 'level-up event expires in real time', 'petState.levelUp===0')
    page.reload()
    check(page, 'actual localStorage reload retains progression', "habitat.elapsed>=120&&habitat.elapsed<125&&habitat.xp===30&&Progression.props(habitat).length===2")
    corrupt = browser.new_page()
    corrupt.add_init_script("localStorage.setItem('phosphor.habitat.v1','{malformed')")
    corrupt.goto(URL)
    check(corrupt, 'malformed actual storage recovers fresh', 'habitat.xp===0&&habitat.elapsed<1')
    corrupt.close()
    page.locator('#reset').click()
    touch(page, 310, 100)
    check(page, 'meaningful pet interaction earns XP', 'habitat.xp===10')
    touch(page, 310, 100)
    check(page, 'care spam earns no extra XP', 'habitat.xp===10')
    page.evaluate('tickPet(30)')
    touch(page, 310, 100)
    check(page, 'active simulation cooldown allows new reward', 'habitat.xp===20')
    page.evaluate('tickPet(30);care.joy=60')
    touch(page, page.evaluate('petState.x'), 100)
    check(page, 'care crossing level triggers celebration', 'habitat.xp===30&&petState.levelUp===2')
    for level in range(3, 7):
        page.locator('#demoLevel').click()
        check(page, f'demo reaches level {level}', f'Progression.level(habitat)==={level}&&petState.levelUp==={level}')
    page.reload()
    check(page, 'level six save reloads without replaying celebration', 'habitat.xp===150&&petState.levelUp===0&&Progression.props(habitat).length===5')
    page.emulate_media(reduced_motion='reduce')
    check(page, 'reduced motion preference recognized', 'reducedMotion()')
    page.emulate_media(reduced_motion='no-preference')
    page.locator('#reset').click()
    check(page, 'reset removes saved progression', 'localStorage.getItem(Progression.key)===null&&habitat.xp===0&&Progression.props(habitat).length===0')
    assert not errors, errors
    denied = browser.new_page()
    denied.on('pageerror', lambda e: errors.append(str(e)))
    denied.add_init_script("Storage.prototype.getItem=()=>{throw Error('denied')};Storage.prototype.setItem=()=>{throw Error('quota')};Storage.prototype.removeItem=()=>{throw Error('denied')}")
    denied.goto(URL)
    denied.locator('#demoTime').click()
    check(denied, 'storage denial leaves working in-memory habitat', "habitat.elapsed>=120&&document.getElementById('message').textContent.includes('storage unavailable')")
    denied.locator('#reset').click()
    check(denied, 'reset storage denial reported honestly', "habitat.xp===0&&Progression.props(habitat).length===0&&document.getElementById('message').textContent.includes('could not clear')")
    denied.close()

    # Prompted evolution: real touch, defer/reoffer, reload mid-animation, sequential consent.
    page.locator('#reset').click()
    page.locator('#demoEvolution').click()
    check(page, 'demo level16 pending only', 'Progression.level(habitat)===16&&habitat.species===4&&habitat.demo')
    page.reload()
    check(page, 'pending reload no automatic evolution', 'habitat.species===4&&Progression.pending(habitat)===5&&!habitat.evolution')
    touch(page,620,86)
    touch(page,100,55)
    check(page, 'stats pending action opens confirmation', 'evolutionPrompt')
    touch(page,430,133)
    check(page, 'later keeps Charmander', 'habitat.species===4&&habitat.deferredLevel===16&&!Progression.offer(habitat)')
    page.reload()
    check(page, 'deferral persists reload', 'habitat.species===4&&habitat.deferredLevel===16')
    page.locator('#demoLevel').click()
    check(page, 'future level reoffers transient hint', "Progression.offer(habitat)&&petState.notice==='EVOLUTION READY'")
    page.locator('#evolution').click()
    touch(page,220,133)
    check(page, 'explicit witness begins source transition', 'habitat.species===4&&habitat.evolution===5')
    page.reload()
    check(page, 'mid-evolution reload resumes source not skip', 'habitat.species===4&&habitat.evolution===5')
    page.wait_for_timeout(2800)
    check(page, 'source finishes as actual Charmeleon', 'habitat.species===5&&habitat.evolution===null')
    page.reload()
    check(page, 'completed evolution durable', "habitat.species===5&&document.getElementById('pet').getAttribute('aria-label').includes('CHARMELEON')")
    page.locator('#demoEvolution').click()
    check(page, 'demo level36 pending only', 'Progression.level(habitat)===36&&habitat.species===5')
    page.emulate_media(reduced_motion='reduce')
    page.locator('#evolution').click()
    page.locator('#witness').click()
    page.wait_for_timeout(450)
    check(page, 'reduced-motion reveal completes Charizard', 'habitat.species===6&&habitat.evolution===null')
    page.reload()
    check(page, 'Charizard reload and sprite selection', "habitat.species===6&&speciesName()==='CHARIZARD'")
    page.emulate_media(reduced_motion='no-preference')
    page.locator('#reset').click()
    page.evaluate('habitat.xp=1050;saveHabitat()')
    page.locator('#evolution').click()
    page.locator('#witness').click()
    page.wait_for_timeout(2800)
    check(page, 'jump to36 cannot skip Charmeleon', 'habitat.species===5&&Progression.pending(habitat)===6&&!habitat.evolution')
    page.locator('#evolution').click()
    page.locator('#witness').click()
    page.wait_for_timeout(2800)
    check(page, 'second explicit confirmation required', 'habitat.species===6&&!habitat.evolution')
    page.locator('#reset').click()
    page.evaluate('habitat.xp=440')
    touch(page,620,86)
    touch(page,250,136)
    touch(page,620,86)
    page.wait_for_timeout(2600)
    check(page, 'natural care crossing retains ready hint despite YUM feedback', 'habitat.xp===450&&habitat.species===4&&petState.time<petState.evolutionHintUntil&&petState.levelUp===0')
    touch(page,310,53)
    check(page, 'transient habitat hint is tappable', 'evolutionPrompt&&habitat.species===4')
    touch(page,430,133)
    page.locator('#reset').click()
    # Saved v1 progress, elapsed and cooldown migrate without loss.
    migration = browser.new_page()
    migration.add_init_script("localStorage.setItem('phosphor.habitat.v1',JSON.stringify({version:1,elapsed:600,xp:150,lastCare:590}))")
    migration.goto(URL)
    check(migration, 'actual v1 migration preserves cooldown', 'habitat.version===3&&habitat.elapsed>=600&&habitat.xp===150&&habitat.lastCare===590&&habitat.species===4')
    migration.close()
    page.locator('#reset').click()

    # Catalog-driven families: real accessible controls, independent saves, explicit methods.
    page.locator('#reset').click()
    for base in [1,7,25,92,16,10,13]:
        page.locator('#family').select_option(str(base))
        check(page, f'family {base} starts fresh', f'habitat.family==={base}&&habitat.species==={base}&&habitat.xp===0')
        page.locator('#demoLevel').click()
    page.reload()
    for base in [1,7,25,92,16,10,13]:
        page.locator('#family').select_option(str(base))
        check(page, f'family {base} independent reload', f'habitat.family==={base}&&habitat.xp===30')
        page.locator('#useMove').click()
        check(page, f'family {base} actual effect', 'moveFx&&moveFx.effect===CATALOG[habitat.species].moves[0].effect&&habitat.xp===30')
        page.locator('#useMove').click()
        check(page, f'family {base} cooldown', "petState.notice==='MOVE COOLING DOWN'")
    page.locator('#family').select_option('25')
    page.locator('#evolution').click()
    check(page, 'Thunder Stone explicitly labeled', "evolutionPrompt&&document.getElementById('witness').textContent.includes('THUNDER STONE')")
    page.locator('#defer').click()
    check(page, 'item Later never evolves', 'habitat.species===25&&!habitat.evolution')
    page.emulate_media(reduced_motion='reduce')
    page.locator('#evolution').click()
    page.locator('#witness').click()
    page.wait_for_timeout(450)
    check(page, 'explicit stone witness yields Raichu', 'habitat.species===26')
    page.locator('#family').select_option('92')
    page.locator('#demoEvolution').click()
    page.locator('#evolution').click()
    page.locator('#witness').click()
    page.wait_for_timeout(450)
    check(page, 'Gastly threshold yields only Haunter', 'habitat.species===93&&Progression.pending(habitat)===94')
    page.locator('#evolution').click()
    check(page, 'trade explicitly simulated no networking', "document.getElementById('witness').textContent.includes('SIMULATE TRADE')")
    page.locator('#witness').click()
    page.wait_for_timeout(450)
    check(page, 'separate simulated trade witness yields Gengar', 'habitat.species===94')
    page.locator('#useMove').click()
    check(page, 'move reduced-motion static alternative', 'moveFx.static&&moveFx.duration===1.2')
    page.emulate_media(reduced_motion='no-preference')
    page.locator('#reset').click()

    # Freeze only the export tab; the live test above used real animation/touches.
    export = browser.new_page(viewport={'width': 1400, 'height': 1100})
    export.add_init_script('window.requestAnimationFrame=()=>0')
    export.on('pageerror', lambda e: errors.append(str(e)))
    export.goto(URL)
    manifest = []
    for theme in ['vfd', 'c64', 'amiga', 'atari']:
        export.evaluate(f"theme='{theme}';musicView=false;playing=true;track=0;detail=false;selectedQuote=4;stockPage=0;stale=false;sleeping=false;habitat=Progression.fresh();care={{food:64,joy:82,energy:46,hygiene:72}};petState=freshPet();petView='habitat';render()")
        for canvas, state in [('spotify','now-playing'), ('stocks','watchlist'), ('pet','habitat')]:
            name = f'{theme}-{canvas}.png'
            png(export, name, canvas)
            manifest.append({'theme':theme,'plugin':canvas,'state':state,'filename':name,'width':640,'height':172})
        export.evaluate("musicView=true;detail=true;stale=true;petView='stats';render()")
        for canvas, state in [('spotify','playlists'), ('stocks','stale-detail'), ('pet','stats-care')]:
            name = f'{theme}-{canvas}-alternate.png'
            png(export, name, canvas)
            manifest.append({'theme':theme,'plugin':canvas,'state':state,'filename':name,'width':640,'height':172})
    assert len(manifest) == 24

    sheet = Image.new('RGB', (1984, 882), '#121414')
    d = ImageDraw.Draw(sheet)
    for row, theme in enumerate(['vfd','c64','amiga','atari']):
        for col, plugin in enumerate(['spotify','stocks','pet']):
            x, y = 16+col*656, 28+row*216
            d.text((x,y-19), f'{theme.upper()} / {plugin.upper()}'+(' / HABITAT' if plugin=='pet' else ''), fill='#c9ceca')
            sheet.paste(Image.open(OUT/f'{theme}-{plugin}.png').convert('RGB'), (x,y))
    sheet.save(OUT/'contact-sheet.png')
    compare = Image.new('RGB', (2608, 1576), '#121414')
    d = ImageDraw.Draw(compare)
    for row, theme in enumerate(['vfd','c64','amiga','atari']):
        for col, suffix in enumerate(['','-alternate']):
            x,y=16+col*1296,30+row*392
            label='IMMERSIVE HABITAT' if col==0 else 'SEPARATE STATS / CARE'
            d.text((x,y-19),f'{theme.upper()} / {label} / 2X NEAREST-NEIGHBOR',fill='#c9ceca')
            im=Image.open(OUT/f'{theme}-pet{suffix}.png').convert('RGB').resize((1280,344),Image.Resampling.NEAREST)
            compare.paste(im,(x,y))
            if row==0: im.save(OUT/('pet-habitat-2x.png' if col==0 else 'pet-stats-2x.png'))
    compare.save(OUT/'pet-habitat-stats-comparison.png')
    progression = Image.new('RGB', (3296, 882), '#121414')
    d = ImageDraw.Draw(progression)
    for row, theme in enumerate(['vfd','c64','amiga','atari']):
        for col, (seconds, xp, label) in enumerate([(0,0,'FRESH / LV 1'),(600,0,'10 ACTIVE MIN / LV 1'),(600,90,'10 ACTIVE MIN / LV 4'),(600,120,'LV 5 / WELL'),(600,150,'LV 6 / WINDMILL')]):
            export.evaluate(f"theme='{theme}';habitat=Progression.fresh();habitat.elapsed={seconds};habitat.xp={xp};petState=freshPet();petView='habitat';pet()")
            data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
            import io
            im=Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB')
            x,y=16+col*656,28+row*216
            d.text((x,y-19),f'{theme.upper()} / {label}',fill='#c9ceca')
            progression.paste(im,(x,y))
    progression.save(OUT/'habitat-progression.png')
    export.evaluate("theme='vfd';habitat=Progression.fresh();petView='habitat';sleeping=false;petState=freshPet();render()")
    frames=[]
    for i in range(80):
        if i==10: export.evaluate('touchPet(440,124)')
        if i==55: export.evaluate('touchPet(petState.x,100)')
        export.evaluate('tickPet(0.1);pet()')
        data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
        import io
        frames.append(Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB').resize((1280,344),Image.Resampling.NEAREST))
    frames[0].save(OUT/'pet-habitat-animated.gif',save_all=True,append_images=frames[1:],duration=100,loop=0)
    export.evaluate("habitat=Progression.fresh();petState=freshPet();petView='habitat'")
    demo_frames=[]
    for i in range(140):
        if i in [20,35,50]:
            seconds={20:120,35:300,50:600}[i]
            export.evaluate(f"progressChange(()=>Progression.advance(habitat,{seconds}-habitat.elapsed))")
        if i in [65,80,95,110,125]: export.evaluate("document.getElementById('demoLevel').click()")
        export.evaluate('tickPet(.1);pet()')
        data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
        native=Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB').resize((1280,344),Image.Resampling.NEAREST)
        labeled=Image.new('RGB',(1280,374),'#121414')
        labeled.paste(native,(0,30))
        elapsed,xp=export.evaluate('[habitat.elapsed,habitat.xp]')
        ImageDraw.Draw(labeled).text((12,9),f'DEMO / TIME + LEVEL SKIPS / {int(elapsed)} ACTIVE SECONDS / LEVEL {min(6,1+xp//30)} / NOT LIVE DATA',fill='#c9ceca')
        demo_frames.append(labeled)
    demo_frames[0].save(OUT/'habitat-progression.gif',save_all=True,append_images=demo_frames[1:],duration=100,loop=0)
    additions = Image.new('RGB', (1984, 882), '#121414')
    d = ImageDraw.Draw(additions)
    for row, theme in enumerate(['vfd','c64','amiga','atari']):
        for col, (xp, state) in enumerate([(120,'well'),(150,'windmill'),(120,'level-up')]):
            export.evaluate(f"theme='{theme}';habitat=Progression.fresh();habitat.elapsed=600;habitat.xp={xp};petState=freshPet();petView='habitat';sleeping=false")
            if state=='level-up':
                export.locator('#demoLevel').click()
                export.evaluate('tickPet(.4)')
            export.evaluate('pet()')
            name=f'{theme}-pet-{state}.png'
            png(export,name)
            manifest.append({'theme':theme,'plugin':'pet','state':state,'filename':name,'width':640,'height':172})
            x,y=16+col*656,28+row*216
            d.text((x,y-19),f'{theme.upper()} / {state.upper()}',fill='#c9ceca')
            additions.paste(Image.open(OUT/name).convert('RGB'),(x,y))
    additions.save(OUT/'habitat-additions-level-up.png')
    (OUT / 'export-manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
    for gif, start_xp in [('habitat-well-windmill.gif',150),('pet-level-up.gif',110)]:
        export.evaluate(f"theme='vfd';habitat=Progression.fresh();habitat.elapsed=600;habitat.xp={start_xp};petState=freshPet();petView='habitat';sleeping=false;care.food=64")
        sequence=[]
        for i in range(60):
            if gif=='pet-level-up.gif' and i==10:
                export.evaluate("careAction('feed')")
            export.evaluate('tickPet(.1);pet()')
            data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
            sequence.append(Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB').resize((1280,344),Image.Resampling.NEAREST))
        sequence[0].save(OUT/gif,save_all=True,append_images=sequence[1:],duration=100,loop=0)
    # Four-theme, three-species comparison from the actual renderer.
    evolution_sheet=Image.new('RGB',(1984,882),'#121414')
    d=ImageDraw.Draw(evolution_sheet)
    for row, theme in enumerate(['vfd','c64','amiga','atari']):
        for col,(species,name,xp) in enumerate([(4,'CHARMANDER',450),(5,'CHARMELEON',1050),(6,'CHARIZARD',1050)]):
            export.evaluate(f"theme='{theme}';habitat=Progression.fresh();habitat.elapsed=600;habitat.xp={xp};habitat.species={species};petState=freshPet();petView='habitat';evolutionPrompt=false;sleeping=false;pet()")
            data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
            x,y=16+col*656,28+row*216
            d.text((x,y-19),f'{theme.upper()} / {name} / LV {1+xp//30}',fill='#c9ceca')
            evolution_sheet.paste(Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB'),(x,y))
    evolution_sheet.save(OUT/'evolution-comparison.png')
    for row, theme in enumerate(['vfd','c64','amiga','atari']):
        for col,(species,name,xp) in enumerate([(4,'CHARMANDER',450),(5,'CHARMELEON',1050),(6,'CHARIZARD',1050)]):
            export.evaluate(f"theme='{theme}';habitat=Progression.fresh();habitat.elapsed=600;habitat.xp={xp};habitat.species={species};petState=freshPet();petView='stats';evolutionPrompt=false;sleeping=false;pet()")
            data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
            evolution_sheet.paste(Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB'),(16+col*656,28+row*216))
    evolution_sheet.save(OUT/'evolution-stats-comparison.png')
    # Two explicit prompt -> witness paths; no state substitution for the transition.
    export.evaluate("theme='vfd';habitat=Progression.fresh();habitat.elapsed=600;petState=freshPet();petView='habitat';evolutionPrompt=false;sleeping=false")
    evolution_frames=[]
    for i in range(140):
        if i in [10,75]: export.locator('#demoEvolution').click()
        if i in [18,83]: export.evaluate('openEvolution()')
        if i in [35,100]: export.evaluate('touchPet(220,133)')
        export.evaluate('tickPet(.1);pet()')
        data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
        im=Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB').resize((1280,344),Image.Resampling.NEAREST)
        labeled=Image.new('RGB',(1280,374),'#121414');labeled.paste(im,(0,30))
        name,level=export.evaluate('[speciesName(),Progression.level(habitat)]')
        ImageDraw.Draw(labeled).text((12,9),f'DEMO / LEVEL SKIPS + EXPLICIT WITNESS TAPS / {name} / LV {level} / NOT LIVE DATA',fill='#c9ceca')
        evolution_frames.append(labeled)
    assert export.evaluate('habitat.species===6&&!habitat.evolution')
    evolution_frames[0].save(OUT/'evolution-demo.gif',save_all=True,append_images=evolution_frames[1:],duration=100,loop=0)
    # Real canvas captures for all 23 forms; no generated substitute artwork.
    catalog=json.loads((ROOT/'species.json').read_text())
    ids=sorted(map(int,catalog))
    new_families=[1,7,25,92,16,10,13]
    assert len(ids)==23 and len(new_families)==7
    captures=[]
    sheet=Image.new('RGB',(1984,1756),'#121414')
    draw=ImageDraw.Draw(sheet)
    family_sheet=Image.new('RGB',(1984,1530),'#121414')
    fd=ImageDraw.Draw(family_sheet)
    for n,species in enumerate(ids):
        entry=catalog[str(species)]
        export.evaluate(f"theme='vfd';habitat=Progression.fresh({entry['family']});habitat.xp=2970;habitat.elapsed=600;habitat.species={species};petState=freshPet();petView='habitat';moveFx=null;evolutionPrompt=false;sleeping=false;pet()")
        data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
        im=Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB')
        x,y=16+(n%3)*656,28+(n//3)*216
        draw.text((x,y-19),f"#{species:03} / {entry['name'].upper()} / REAL SOURCE SPRITES",fill='#c9ceca')
        sheet.paste(im,(x,y))
        captures.append({'species':species,'family':entry['family'],'name':entry['name'],'source_frames':export.evaluate(f"Object.values(SPECIES[{species}].actions).reduce((s,a)=>s+a.frames.length,0)")})
        if entry['family'] in new_families:
            row=new_families.index(entry['family'])
            forms=[v for v in ids if catalog[str(v)]['family']==entry['family']]
            col=forms.index(species)
            x,y=16+col*656,28+row*216
            e=entry['evolution']
            method=('FINAL FORM' if not e else 'LV '+str(e['level']) if e['kind']=='level' else e.get('item','SIMULATED TRADE').upper())
            fd.text((x,y-19),entry['name'].upper()+' / '+method,fill='#c9ceca')
            family_sheet.paste(im,(x,y))
    sheet.save(OUT/'family-contact-sheet.png')
    family_sheet.save(OUT/'family-evolutions.png')
    assert len({c['species'] for c in captures})==23
    assert sorted({c['family'] for c in captures if c['family']!=4})==sorted(new_families)
    (OUT/'family-captures.json').write_text(json.dumps({'forms':captures,'new_families':new_families,'form_count':len(captures),'new_family_count':len(new_families)},indent=2)+'\n')
    move_frames=[]
    for base in new_families:
        export.evaluate(f"habitat=Progression.fresh({base});petState=freshPet();habitat.elapsed=600;petView='habitat';moveFx=null;evolutionPrompt=false;sleeping=false;useMove(CATALOG[{base}].moves[0].id)")
        for i in range(32):
            export.evaluate('tickPet(.1);pet()')
            data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
            im=Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB').resize((1280,344),Image.Resampling.NEAREST)
            labeled=Image.new('RGB',(1280,374),'#121414');labeled.paste(im,(0,30))
            ImageDraw.Draw(labeled).text((12,9),catalog[str(base)]['name'].upper()+' / '+catalog[str(base)]['moves'][0]['name'].upper()+' / VISUAL PLAY ONLY / NO XP',fill='#c9ceca')
            move_frames.append(labeled)
    move_frames[0].save(OUT/'moves-demo.gif',save_all=True,append_images=move_frames[1:],duration=100,loop=0)
    assert len(manifest)==36 and len({m['filename'] for m in manifest})==36
    assert not errors, errors
    report={'html_sha256':hashlib.sha256((ROOT/'index.html').read_bytes()).hexdigest(),'browser':'Chromium','live_touch_checks':len(checks),'checks':checks,'console_errors':errors,'native_exports':len(manifest),'gif_source_frames':len(frames),'progression_demo_source_frames':len(demo_frames),'progression_matrix_captures':20,'additions_matrix_captures':12,'well_windmill_gif_frames':60,'level_up_gif_frames':60}
    report.update(evolution_matrix_captures=24,evolution_demo_source_frames=len(evolution_frames),species_source_frames={c['species']:c['source_frames'] for c in captures},family_form_captures=len(captures),new_family_count=len(new_families),move_demo_source_frames=len(move_frames))
    report['artifact_sha256']={f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(OUT.iterdir()) if f.suffix in ['.png','.gif']}
    report['source_sha256']={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest() for name in ['prototype.html','progression.js','build.py','species.json']+[f'assets/p{id:03}.bin' for id in ids]}
    (OUT/'browser-verification.json').write_text(json.dumps(report,indent=2)+'\n')
    browser.close()
    print(json.dumps(report,indent=2))
