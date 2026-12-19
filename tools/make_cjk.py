#!/usr/bin/env python3
"""Subset Noto Sans CJK SC to the glyphs used by the zh strings in assets/lang/lang.txt and write compressed .inc files.
usage: tools/make_cjk.py   (needs fontTools/pyftsubset and the binary_to_compressed_c tool built from imgui/misc/fonts)"""
import re, subprocess, os, sys
root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
txt = open(root + '/assets/lang/lang.txt', encoding='utf8').read()
chars = set()
for m in re.finditer(r'^zh = (.*)$', txt, re.M): chars.update(m.group(1))
chars.update('，。：；！？（）“”‘’、《》【】·…—～％＋－×÷°')
chars = sorted(c for c in chars if ord(c) > 0x2E7F or 0x3000 <= ord(c) <= 0x303F)
cjk = [c for c in chars if 0x3000 <= ord(c)]
open('/tmp/cjk_chars.txt', 'w', encoding='utf8').write(''.join(cjk))
print('glyphs', len(cjk))
for name, src in (('regular', 'Regular'), ('bold', 'Bold')):
    out = '/tmp/cjk_%s.ttf' % name
    subprocess.check_call(['pyftsubset', '/usr/share/fonts/opentype/noto/NotoSansCJK-%s.ttc' % src, '--font-number=2', '--text-file=/tmp/cjk_chars.txt',
                           '--output-file=' + out, '--layout-features=', '--no-hinting', '--desubroutinize', '--drop-tables+=GSUB,GPOS,GDEF'])
    print(out, os.path.getsize(out))
b2c = root + '/tools/b2c'
for name in ('regular', 'bold'):
    with open('%s/src/gui/font_cjk_%s.inc' % (root, name), 'w') as f:
        subprocess.check_call([b2c, '-u8', '/tmp/cjk_%s.ttf' % name, 'font_cjk_' + name], stdout=f)
