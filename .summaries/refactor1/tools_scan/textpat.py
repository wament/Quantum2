import re, os
os.chdir('/home/william-ament/Documents/Quantum2')
files=[]
for d in ('src',):
    for fn in sorted(os.listdir(d)):
        if fn.endswith('.cpp'):
            files.append(os.path.join(d,fn))
pat_text = re.compile(r'sf::Text\s+\w+\s*\(')
pat_fill = re.compile(r'\.setFillColor\(')
pat_pos  = re.compile(r'\.setPosition\(')
pat_draw = re.compile(r'window\.draw\(|\.draw\(')
pat_style= re.compile(r'\.setStyle\(')
pat_outline = re.compile(r'\.setOutline')
total_text=0; total_fill=0; total_pos=0; total_draw=0; total_style=0
per={}
for f in files:
    txt=open(f,encoding='utf-8',errors='replace').read()
    n_t=len(pat_text.findall(txt)); n_f=len(pat_fill.findall(txt))
    n_p=len(pat_pos.findall(txt)); n_d=len(pat_draw.findall(txt))
    n_s=len(pat_style.findall(txt))
    total_text+=n_t; total_fill+=n_f; total_pos+=n_p; total_draw+=n_d; total_style+=n_s
    if n_t: per[f]=(n_t,n_f,n_p,n_d,n_s)
print("file  Text  Fill  Pos  Draw  Style")
for f,(a,b,c,d,e) in sorted(per.items(), key=lambda x:-x[1][0]):
    print(f"{a:4d} {b:4d} {c:4d} {d:4d} {e:4d}  {f}")
print(f"TOTALS: Text={total_text} Fill={total_fill} Pos={total_pos} Draw={total_draw} Style={total_style}")
