#!/usr/bin/env python3
"""Append translations. usage: addlang7.py file.tsv   lines: key|en|sr|es|fr|de|zh   (key may be a dotted id; use KEY=EN to use the English text as key)"""
import os, re, sys
LANG = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'assets', 'lang', 'lang.txt')
have = set(re.findall(r'^\[([^\]]+)\]', open(LANG, encoding='utf-8').read(), re.M))
out = []; dup = 0
for ln in open(sys.argv[1], encoding='utf-8'):
    ln = ln.rstrip('\n')
    if not ln.strip() or ln.startswith('#'): continue
    p = ln.split('|')
    if len(p) != 7:
        print('BAD LINE (%d fields):' % len(p), ln[:90]); sys.exit(1)
    k = p[0].strip()
    if k == '=': k = p[1].strip()
    if k in have: dup += 1; continue
    have.add(k)
    out.append('\n[%s]\n' % k + ''.join('%s = %s\n' % (c, t.strip()) for c, t in zip(['en', 'sr', 'es', 'fr', 'de', 'zh'], p[1:])))
open(LANG, 'a', encoding='utf-8').write(''.join(out))
print('added', len(out), 'skipped duplicates', dup)
