#!/usr/bin/env python3
"""Elenca i testi da tradurre (_("..."), N_("..."), trs(x, "...")) e controlla i file sistema/lingue/*.txt.
Uso: strumenti/estrai-testi.py [lingua]  -> stampa i testi mancanti in quella lingua (formato del file)."""
import re, sys, glob, os
base = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'palmo')
L = r'"((?:[^"\\]|\\.)*)"'
testi = []
for p in sorted(glob.glob(os.path.join(base, 'src', '*.c'))):
    s = open(p, encoding='utf-8').read()
    for m in re.finditer(r'\b(?:N_|_)\(\s*((?:' + L + r'\s*)+)\)|\btrs\([^,]+,\s*' + L + r'\)', s):
        if m.group(1):
            t = ''.join(re.findall(L, m.group(1)))
        else:
            t = m.group(3)
        if t not in testi: testi.append(t)
def esc(t): return t.replace('\t', '\\t')
lang = sys.argv[1] if len(sys.argv) > 1 else None
if not lang:
    for t in testi: print(esc(t))
    sys.exit(0)
f = os.path.join(base, 'sistema', 'lingue', lang + '.txt')
have = {}
if os.path.exists(f):
    for line in open(f, encoding='utf-8'):
        line = line.rstrip('\n')
        if not line or line.startswith('#') or '\t' not in line: continue
        k, v = line.split('\t', 1); have[k] = v
mancanti = [t for t in testi if esc(t) not in have]
inutili = [k for k in have if k not in [esc(t) for t in testi]]
for t in mancanti: print(esc(t) + '\t')
print(f'# {len(testi)} testi, {len(mancanti)} mancanti, {len(inutili)} non più usati', file=sys.stderr)
for k in inutili: print('# non usato: ' + k, file=sys.stderr)
