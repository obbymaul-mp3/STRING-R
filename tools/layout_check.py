# Opens every screen of the riff deck against the real engine (node tools/dev.js must be running) and reports any text that is clipped,
# off-screen or overlapping. "worst" fills every slot and uses the longest names. TH and BH set the two screen heights.
import sys, asyncio, json, os
TH=int(os.environ.get('TH',1080)); BH=int(os.environ.get('BH',1080))
from playwright.async_api import async_playwright
JS = r"""() => {
  const out = [], vis = (e) => { const r = e.getBoundingClientRect(); if (r.width < 2 || r.height < 2) return false; for (let p = e; p; p = p.parentElement) { const s = getComputedStyle(p); if (s.display === 'none' || s.visibility === 'hidden') return false; } return true; };
  const leaves = [];
  const walk = (n) => { for (const c of n.childNodes) { if (c.nodeType === 3 && c.textContent.trim()) { const e = c.parentElement; if (!vis(e)) continue; const rg = document.createRange(); rg.selectNodeContents(c); const r = rg.getBoundingClientRect(); if (r.width > 1) leaves.push({ t: c.textContent.trim().slice(0, 40), r, e }); } else if (c.nodeType === 1 && c.tagName !== 'SCRIPT' && c.tagName !== 'STYLE' && c.getAttribute('aria-hidden') !== 'true') walk(c); } };
  { const pops = document.querySelectorAll('.dk-pop'); walk(document.getElementById('fitpop') || document.querySelector('.pop') || (pops.length ? pops[pops.length - 1] : document.body)); }
  const sr = document.getElementById('stage').getBoundingClientRect(), W = sr.right, H = sr.bottom, X0 = sr.left, Y0 = sr.top;
  for (const l of leaves) {
    const r = l.r; if (l.e.closest('#toast,#busy')) continue;
    if ((r.right > W + 1 || r.left < X0 - 1 || r.bottom > H + 1 || r.top < Y0 - 1) && !l.e.closest('.scroll')) out.push('OFFSCREEN ' + l.t);
    // clipped by a box (button / lcd / anything with overflow hidden or a clip-path), unless inside a scroller
    if (l.e.closest('.dk-blk,.dk-riff .nm,.dk-mi .nm,.dk-it,.dk-cell .v,[data-cut]')) continue;
    for (let p = l.e; p && p !== document.body; p = p.parentElement) { const s = getComputedStyle(p); if (/auto|scroll/.test(s.overflowX + s.overflowY)) break; const clip = s.overflow !== 'visible' || s.clipPath !== 'none' || p.tagName === 'BUTTON' || p.classList.contains('lcd'); if (!clip) continue; const b = p.getBoundingClientRect(); if (r.left < b.left - 1.5 || r.right > b.right + 1.5 || r.top < b.top - 3 || r.bottom > b.bottom + 3) { out.push(`CLIPPED "${l.t}" by ${Math.round(Math.max(b.left - r.left, r.right - b.right, b.top - r.top, r.bottom - b.bottom))}px in <${p.tagName.toLowerCase()} ${p.className}>`); break; } }
  }
  for (let i = 0; i < leaves.length; i++) for (let j = i + 1; j < leaves.length; j++) { const a = leaves[i], b = leaves[j]; if (a.e === b.e || a.e.contains(b.e) || b.e.contains(a.e)) continue; if (a.e.closest('#toast,#busy,svg,.dk-blk,.dk-riff .nm,.dk-mi .nm,.dk-it') || b.e.closest('#toast,#busy,svg,.dk-blk,.dk-riff .nm,.dk-mi .nm,.dk-it')) continue; const sa = a.e.closest('.scroll,.scrollx'), sb = b.e.closest('.scroll,.scrollx'); if (sa || sb) { const c = (sa || sb).getBoundingClientRect(); const inside = (r) => r.left >= c.left - 1 && r.right <= c.right + 1 && r.top >= c.top - 1 && r.bottom <= c.bottom + 1; if (!inside(a.r) || !inside(b.r)) continue; }
    const ox = Math.min(a.r.right, b.r.right) - Math.max(a.r.left, b.r.left), oy = Math.min(a.r.bottom, b.r.bottom) - Math.max(a.r.top, b.r.top); if (ox > 2 && oy > 3) out.push(`OVERLAP "${a.t}" × "${b.t}" (${Math.round(ox)}×${Math.round(oy)}px)`); }
  // text drawn on the plates (svg) against html boxes
  for (const t of document.querySelectorAll('#plates text')) { const r = t.getBoundingClientRect(); for (const e of document.querySelectorAll('#app .lcd, #app .btn')) { if (!vis(e)) continue; const b = e.getBoundingClientRect(); const ox = Math.min(r.right, b.right) - Math.max(r.left, b.left), oy = Math.min(r.bottom, b.bottom) - Math.max(r.top, b.top); if (ox > 2 && oy > 2) { out.push(`PLATE TEXT "${t.textContent.slice(0, 30)}" under a control`); break; } } }
  // smallest text
  let min = 99, who = ''; for (const l of leaves) { const f = parseFloat(getComputedStyle(l.e).fontSize) / parseFloat(getComputedStyle(document.documentElement).fontSize) * 20; if (f < min) { min = f; who = l.t; } }
  out.push(`(smallest text ${min.toFixed(1)}px of design: "${who}")`);
  return [...new Set(out)];
}"""
async def main():
    async with async_playwright() as p:
        b = await p.chromium.launch(args=['--no-sandbox']); errs = []; total = 0; worst = 'worst' in sys.argv
        top = await b.new_page(viewport={'width':1920,'height':TH}); bot = await b.new_page(viewport={'width':1240,'height':BH})
        for pg,n in ((top,'top'),(bot,'bottom')):
            pg.on('pageerror', lambda e,n=n: errs.append(n+': '+str(e))); pg.on('console', lambda m,n=n: errs.append(n+' console: '+m.text) if m.type=='error' else None)
            await pg.add_init_script("try{localStorage.setItem('smfitAskT','1');localStorage.setItem('smfitAskB','1')}catch(e){}"); await pg.goto(f'http://localhost:8377/{n}.html'); await pg.wait_for_timeout(900)
        async def cmd(pg,c): await pg.evaluate("c=>{C(c);sync()}",c)
        async def press(*acts):
            for a in acts: await top.evaluate("a => { const x = new XMLHttpRequest(); x.open('POST','/sm',false); x.send(JSON.stringify(['pad', JSON.stringify({act:a})])); }", a); await top.wait_for_timeout(130)
        async def shot(pg,name):
            nonlocal total
            await pg.wait_for_timeout(450); await pg.screenshot(path=f'/tmp/s_{name}.png'); r = await pg.evaluate(JS); bad=[x for x in r if not x.startswith('(')]; total+=len(bad)
            print(f'--- {name}: {len(bad)} problems  {[x for x in r if x.startswith("(")][0]}'); [print('   ',x) for x in bad[:14]]
        async def tab(n): await bot.click(f'.dk-tab:has-text("{n}")'); await bot.wait_for_timeout(250)
        await top.evaluate("()=>{SMB.fresh('blank');sync(true)}"); await top.wait_for_timeout(500)
        await shot(top,'top_empty'); await shot(bot,'bot_empty_riff')
        for n in ('STEPS','EFFECTS','MIXER','MASTER','SONG'): await tab(n); await shot(bot,'bot_empty_'+n.lower())
        await tab('RIFF')
        # fill some slots (every slot, with the longest names, for "worst")
        lst = await top.evaluate("()=>JSON.parse(SMB.browse(JSON.parse(SMB.browse('')).dirs[0].p)).files.map(f=>f.p)")
        want = lst if worst else [f for f in lst if any(k in f for k in ('KICK 4x4','BASS ROLL','PAD Am','STAB','KICK.wav'))]
        for k,f in enumerate(want[:16]):
            await top.evaluate("([k,f])=>{C('sel track '+k);SMB.load(f,'track');sync(true)}",[k,f]); await top.wait_for_timeout(700)
        if worst:
            for k in range(16): await cmd(top,f'trk name {k} "WWWWWWWWWWWWWWWWWWWWWWWW"')
            await cmd(top,'title "WWWWWWWWWWWWWWWWWWWWWWWW"'); await top.evaluate("()=>dkSong('bpm 240','key 10 1')"); await top.evaluate("()=>{for(let k=0;k<16;k++){C(`trk meta ${k} 3 -24`);C(`trk mute ${k} 1`)}sync()}")
        n = await top.evaluate("()=>S.st.tracks.filter(T=>T.meta[0]).length"); print('riffs loaded:', n)
        # lay them on the grid: riff k on channel k, end to end
        for k in range(min(n,16)):
            await top.evaluate("k=>{C('sel track '+k);sync();TU.row=k;TU.bar=0;TU.focus=0;render()}",k); await press('A1','A1','A1')
        await cmd(top,'loop 1 4 12'); await shot(top,'top_song'); await press('VIEW'); await shot(top,'top_riffs_focus'); await press('VIEW')
        loop = await top.evaluate("()=>S.st.tracks.findIndex(T=>T.meta[0]===1)"); one = await top.evaluate("()=>S.st.tracks.findIndex(T=>T.meta[0]===2)")
        await press('Y'); await shot(top,'top_menu'); 
        for i,nm in ((9,'bars'),(12,'songmenu')):
            await top.evaluate(f"()=>{{popTop().i={i};popTop().draw()}}"); await press('A1'); await shot(top,'top_'+nm); await press('B')
        await top.evaluate("()=>{popTop().i=12;popTop().draw()}"); await press('A1'); await top.evaluate("()=>{popTop().i=3;popTop().draw()}"); await press('A1'); await shot(top,'top_yesno'); await press('B','B','B')
        for k,nm in ((loop,'loop'),(one,'oneshot')):
            if k < 0: continue
            await cmd(top,f'sel track {k}'); await top.evaluate("k=>riffMenu(k)",k); await shot(top,'top_riffmenu_'+nm); await top.evaluate("()=>{popTop().i=9;popTop().draw()}"); await shot(top,'top_riffmenu2_'+nm); await press('B')
            for t in ('RIFF','STEPS','EFFECTS'): await tab(t); await shot(bot,f'bot_{nm}_{t.lower()}')
            if nm == 'oneshot':
                await tab('STEPS'); await bot.click('.dk-step >> nth=5'); await bot.wait_for_timeout(200); await bot.click('.dk-step >> nth=9'); await bot.wait_for_timeout(200); await shot(bot,'bot_oneshot_steps_hit')
            await tab('RIFF'); await bot.click('.btn:has-text("▾")'); await shot(bot,'bot_keypop_'+nm); await bot.evaluate("()=>closePop()")
        await tab('EFFECTS'); await bot.click('.btn:has-text("DUCKING")'); await shot(bot,'bot_duckpop'); await bot.evaluate("()=>closePop()")
        for t in ('MIXER','MASTER','SONG'): await tab(t); await shot(bot,'bot_'+t.lower())
        await tab('RIFF'); await bot.evaluate("()=>filesPop(dkSlot())"); await shot(bot,'bot_files_root'); await bot.click('.dk-it >> nth=0'); await shot(bot,'bot_files'); await bot.evaluate("()=>closePop()")
        await top.evaluate("()=>{try{localStorage.removeItem('dkpath')}catch(e){}files(15)}"); await shot(top,'top_files_root'); await press('A1'); await shot(top,'top_files'); await press('B','B')
        await top.evaluate("()=>fitPop()"); await shot(top,'top_fit'); await press('A1'); await bot.evaluate("()=>fitPop()"); await shot(bot,'bot_fit'); await bot.evaluate("()=>FIT.pop.done()")
        print('JS errors:', errs[:6] if errs else 'none'); print('TOTAL', total + len(errs)); await b.close()
asyncio.run(main())
