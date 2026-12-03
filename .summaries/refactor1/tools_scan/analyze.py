import re, os
os.chdir('/home/william-ament/Documents/Quantum2')
hot = ['src/StatsDashboard.cpp','src/StrategyTrainer.cpp','src/InputHandler.cpp','src/Game.cpp',
       'src/GameRenderer.cpp','src/SimLabSurface.cpp','src/ReplayView.cpp','src/ChartPrimitives.cpp',
       'src/DrillScorer.cpp','src/Challenge.cpp','src/DecisionFork.cpp','src/Simulator.cpp',
       'src/ValueControl.cpp','src/SimLabHistory.cpp','src/HUD.cpp','src/Replay.cpp','src/Achievement.cpp',
       'src/ChallengeManager.cpp','src/BetPolicy.cpp','src/ActionEV.cpp','src/ShoeShare.cpp','src/ToastQueue.cpp',
       'src/RoundEngine.cpp','src/Player.cpp','src/AchievementFeeder.cpp','src/BasicStrategy.cpp',
       'src/BettingHandler.cpp','src/SessionLifecycle.cpp','src/Tournament.cpp']

def analyze(path):
    lines=open(path,encoding='utf-8',errors='replace').read().split('\n')
    depth=0; stack=[]; funcs=[]
    for i,ln in enumerate(lines):
        code=re.sub(r'//.*','',ln)
        code=re.sub(r'"[^"]*"','""',code)
        for ch in code:
            if ch=='{':
                sig=''
                j=i
                while j>=0:
                    t=lines[j].strip()
                    if t and not t.startswith('//') and t not in ('{','}','};','}; ','{ ;'):
                        sig=t[:70]; break
                    j-=1

                stack.append((i+1, sig, depth)); depth+=1
            elif ch=='}':
                if stack:
                    s,name,d=stack.pop(); depth-=1
                    if d==1 and (i+1-s)>=90:
                        funcs.append((s, i+1-s, name))
                else:
                    depth-=1
    return funcs

print("=== LONG FUNCTIONS (>=90 lines, namespace-level) ===")
allf=[]
for f in hot:
    for s,l,name in analyze(f):
        allf.append((l,f,s,name))
allf.sort(key=lambda x:-x[0])
for l,f,s,name in allf:
    print(f"{l:4d}  {f}:{s}  {name}")
print("TOTAL:", len(allf))
