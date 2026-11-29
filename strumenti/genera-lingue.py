#!/usr/bin/env python3
"""Genera palmo/sistema/lingue/<codice>.txt da palmo/lingue/traduzioni.txt e controlla:
segnaposto uguali, nessun testo del codice senza traduzione, nessuna traduzione inutile.
Esce con codice 1 se qualcosa non va."""
import os, re, subprocess, sys
here = os.path.dirname(os.path.abspath(__file__))
base = os.path.join(here, '..', 'palmo')
src = os.path.join(base, 'lingue', 'traduzioni.txt')
blocks, cur = [], {}
for n, line in enumerate(open(src, encoding='utf-8'), 1):
    line = line.rstrip('\n')
    if line.startswith('#'): continue
    if not line.strip():
        if cur: blocks.append(cur); cur = {}
        continue
    m = re.match(r'([a-z]{2}): (.*)$', line)
    if not m: sys.exit(f'riga {n} non valida: {line!r}')
    cur[m.group(1)] = m.group(2)
if cur: blocks.append(cur)
conv = lambda s: re.findall(r'%[-0-9.+ #]*[a-zA-Z%]', s)
errori = 0
langs = sorted({k for b in blocks for k in b} - {'it'})
testi = subprocess.run([sys.executable, '-I', os.path.join(here, 'estrai-testi.py')], capture_output=True, text=True, check=True).stdout.split('\n')
testi = [t for t in testi if t]
chiavi = [b['it'] for b in blocks]
for t in testi:
    if t not in chiavi: print('manca la traduzione:', t); errori += 1
for k in chiavi:
    if k not in testi: print('non usato nel codice:', k)
    if chiavi.count(k) > 1: print('doppio:', k); errori += 1
os.makedirs(os.path.join(base, 'sistema', 'lingue'), exist_ok=True)
for L in langs:
    out = [f'# Palmo — {L}. Generato da strumenti/genera-lingue.py: non modificare a mano.']
    for b in blocks:
        if L not in b: print(f'{L}: manca', b['it']); errori += 1; continue
        if [c for c in conv(b['it']) if c != '%%'] != [c for c in conv(b[L]) if c != '%%']:
            print(f'{L}: segnaposto diversi:', b['it']); errori += 1; continue
        if '\t' in b['it'] or '\t' in b[L]: print('tabulazione non ammessa:', b['it']); errori += 1; continue
        out.append(b['it'] + '\t' + b[L])
    open(os.path.join(base, 'sistema', 'lingue', L + '.txt'), 'w', encoding='utf-8').write('\n'.join(out) + '\n')
    print(f'{L}: {len(out)-1} testi')
sys.exit(1 if errori else 0)
