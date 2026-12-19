#!/usr/bin/env python3
"""Wrap display literals passed to ImGui/ui widget calls in TR(...).  usage: wrap_tr.py file.cpp  -> prints the literals it wrapped"""
import re, sys
CALLS = r'(SectionTitle|TextUnformatted|ImGui::Button|SmallButton|PillButton|Checkbox|TextDim|TextDisabled|TextWrapped|SetTooltip|CopyButton|BeginCombo|MenuItem|HelpMarker|InputTextWithHint|BeginMenu|TabItem|OpenPopup_)'
p = sys.argv[1]
s = open(p, encoding='utf8').read()
wrapped = []
def sub(m):
    pre, lit = m.group(1), m.group(2)
    if not re.search(r'[A-Za-z]{3}', lit) or lit.startswith('##'): return m.group(0)
    wrapped.append(lit)
    return pre + 'TR("' + lit + '")'
# first literal argument
pat = re.compile(r'(\b' + CALLS + r'\((?:[^"()\n]*,\s*)?)"((?:[^"\\\n]|\\.)*)"')
# the InputTextWithHint has the hint as 2nd argument; the pattern above handles "##id", "hint" via the optional prefix
s2 = pat.sub(lambda m: sub(type('M', (), {'group': lambda self, i: {0: m.group(0), 1: m.group(1), 2: m.group(3)}[i]})()), s)
open(p, 'w', encoding='utf8').write(s2)
seen = []
for w in wrapped:
    if w not in seen: seen.append(w)
print('\n'.join(seen))
