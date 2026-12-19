import re,glob,json,sys
files=sorted(glob.glob('src/core/*.cpp'))
lits={}
rx=re.compile(r'"((?:[^"\\\n]|\\.)*)"')
for f in files:
    for n,line in enumerate(open(f,encoding='utf-8'),1):
        if line.lstrip().startswith('//'): continue
        for m in rx.finditer(line):
            s=m.group(1)
            s=s.encode().decode('unicode_escape',errors='ignore') if False else s
            if len(re.findall(r'[A-Za-z]',s))<3: continue
            lits.setdefault(s,[]).append(f"{f}:{n}")
print(len(lits),file=sys.stderr)
json.dump(lits,open('/tmp/sv_lits.json','w'),ensure_ascii=False,indent=0)
