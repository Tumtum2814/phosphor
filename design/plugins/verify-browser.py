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
    page.reload()
    check(page, 'actual localStorage reload retains progression', "habitat.elapsed>=120&&habitat.elapsed<125&&habitat.xp===30&&Progression.props(habitat).length===2")
    page.add_init_script("localStorage.setItem('phosphor.habitat.v1','{malformed')")
    page.reload()
    check(page, 'malformed actual storage recovers fresh', 'habitat.xp===0&&habitat.elapsed<1')
    page.locator('#reset').click()
    touch(page, 310, 100)
    check(page, 'meaningful pet interaction earns XP', 'habitat.xp===10')
    touch(page, 310, 100)
    check(page, 'care spam earns no extra XP', 'habitat.xp===10')
    page.evaluate('tickPet(30)')
    touch(page, 310, 100)
    check(page, 'active simulation cooldown allows new reward', 'habitat.xp===20')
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
    (OUT / 'export-manifest.json').write_text(json.dumps(manifest, indent=2)+'\n')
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
    progression = Image.new('RGB', (1984, 882), '#121414')
    d = ImageDraw.Draw(progression)
    for row, theme in enumerate(['vfd','c64','amiga','atari']):
        for col, (seconds, xp, label) in enumerate([(0,0,'FRESH / LV 1'),(600,0,'10 ACTIVE MIN / LV 1'),(600,90,'10 ACTIVE MIN / LV 4')]):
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
    for i in range(100):
        if i in [20,35,50]:
            seconds={20:120,35:300,50:600}[i]
            export.evaluate(f"progressChange(()=>Progression.advance(habitat,{seconds}-habitat.elapsed))")
        if i in [65,78,90]: export.evaluate("document.getElementById('demoLevel').click()")
        export.evaluate('tickPet(.1);pet()')
        data=export.evaluate("document.getElementById('pet').toDataURL('image/png').split(',')[1]")
        native=Image.open(io.BytesIO(base64.b64decode(data))).convert('RGB').resize((1280,344),Image.Resampling.NEAREST)
        labeled=Image.new('RGB',(1280,374),'#121414')
        labeled.paste(native,(0,30))
        elapsed,xp=export.evaluate('[habitat.elapsed,habitat.xp]')
        ImageDraw.Draw(labeled).text((12,9),f'DEMO / TIME + LEVEL SKIPS / {int(elapsed)} ACTIVE SECONDS / LEVEL {min(4,1+xp//30)} / NOT LIVE DATA',fill='#c9ceca')
        demo_frames.append(labeled)
    demo_frames[0].save(OUT/'habitat-progression.gif',save_all=True,append_images=demo_frames[1:],duration=100,loop=0)
    assert not errors, errors
    report={'html_sha256':hashlib.sha256((ROOT/'index.html').read_bytes()).hexdigest(),'browser':'Chromium','live_touch_checks':len(checks),'checks':checks,'console_errors':errors,'native_exports':len(manifest),'gif_source_frames':len(frames),'progression_demo_source_frames':len(demo_frames),'progression_matrix_captures':12}
    (OUT/'browser-verification.json').write_text(json.dumps(report,indent=2)+'\n')
    browser.close()
    print(json.dumps(report,indent=2))
