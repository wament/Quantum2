import re, os, subprocess
os.chdir('/home/william-ament/Documents/Quantum2')
mods = ['ValueControl','ToastQueue','SimLabHistory','PracticeChooser','DrillScorer',
        'ActionEV','ShoeShare','BetPolicy','ForkStrip','DecisionFork','ChartPrimitives',
        'TextOverlapGuard','LayoutDump','ReplayLayout','SimLabSurface','AchievementFeeder']
# collect all source text once
corpus = {}
for root in ('src','include','tests'):
    for fn in os.listdir(root):
        if fn.endswith(('.cpp','.hpp')):
            corpus[os.path.join(root,fn)] = open(os.path.join(root,fn),encoding='utf-8',errors='replace').read()
corpus['main.cpp'] = open('main.cpp',encoding='utf-8',errors='replace').read()

def refs_total(name, selfhdr):
    n=0; locs=[]
    pat=re.compile(r'\b'+re.escape(name)+r'\b')
    for path,txt in corpus.items():
        c=len(pat.findall(txt))
        if c:
            n+=c
            locs.append((path,c))
    return n, locs

for mod in mods:
    hdr='include/%s.hpp'%mod
    if not os.path.exists(hdr): 
        print(f"--- {mod}: (no header) ---"); continue
    txt=corpus.get(hdr,'')
    names=set()
    for ln in txt.split('\n'):
        s=ln.strip()
        if s.startswith('//') or 'class ' in s or 'struct ' in s: continue
        for nm in re.findall(r'\b([A-Za-z_][A-Za-z0-9_]*)\s*\(', s):
            if nm in ('if','for','while','switch','return','sizeof','static_cast','auto'): continue
            names.add(nm)
    dead=[]
    for nm in sorted(names):
        n,locs=refs_total(nm, hdr)
        # definition is 1 occurrence in the header; if total==1, it is defined and used NOWHERE
        if n<=1:
            dead.append((nm,n,locs))
    print(f"--- {mod}: {len(names)} names, {len(dead)} DEFINED-NEVER-USED (total refs<=1) ---")
    for nm,n,locs in dead:
        print(f"    {nm} (total={n} at {locs})")

