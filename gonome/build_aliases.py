"""Generate only goNom syllable aliases validated by the actual UniKey core."""
import argparse
import pathlib
import subprocess
import unicodedata as ud
from collections import defaultdict

ROOT = pathlib.Path(__file__).resolve().parents[1]
TONES = {'\u0301':'1','\u0300':'2','\u0309':'3','\u0303':'4','\u0323':'5'}
SHAPES = {'\u0302':'6','\u031b':'7','\u0306':'8'}
TELEX = {'6':None,'7':'w','8':'w','9':'d'}
TKEY = {'1':'s','2':'f','3':'r','4':'x','5':'j'}

def forms(word):
    pieces=[]; tone=''
    for ch in word:
        if ch=='đ': pieces.append(('d','9')); continue
        d=ud.normalize('NFD',ch)
        if not d[0].isascii() or not d[0].isalpha(): return set(), ''
        shape=''
        for m in d[1:]:
            if m in TONES: tone=TONES[m]
            elif m in SHAPES: shape=SHAPES[m]
            else: return set(), ''
        pieces.append((d[0],shape))
    base=''.join(c for c,_ in pieces)
    local=''.join(c+s for c,s in pieces)
    marks=''.join(s for _,s in pieces)
    telex=''.join(c+(c if s=='6' else TELEX.get(s,'') or '') for c,s in pieces)+TKEY.get(tone,'')
    options={local+tone,base+marks+tone,base+''.join(dict.fromkeys(marks))+tone}
    if marks=='77':
        options.add(base+'7'+tone)
        options.add(local.replace('u7o7','uo7')+tone)
    if tone:
        for i in range(1,len(local)+1):
            if local[i-1] in 'aeiouy678':
                options.add(local[:i]+tone+local[i:])
    return options,telex

def run_core(exe, method, keys):
    result=subprocess.run([str(exe),method],input=''.join(k+'\n' for k in keys),
        text=True,encoding='utf-8',capture_output=True,check=True).stdout.splitlines()
    if len(result)!=len(keys): raise RuntimeError('core output count mismatch')
    return dict(zip(keys,map(lambda s:ud.normalize('NFC',s),result)))

def main():
    p=argparse.ArgumentParser();p.add_argument('--core',type=pathlib.Path,required=True);p.add_argument('--out',type=pathlib.Path,required=True);a=p.parse_args()
    readings=defaultdict(set)
    for line in (ROOT/'lua/hannom-telex-syllables.tsv').read_text(encoding='utf-8').splitlines():
        if not line or line.startswith('#'):continue
        code,word,rank=line.split('\t')
        readings[ud.normalize('NFC',word)].add(code)
    candidates=defaultdict(set); canonical={}
    for word,codes in sorted(readings.items()):
        aliases,telex=forms(word)
        if not aliases:continue
        # Prefer actual dictionary spelling; never use an ambiguous bare spelling.
        opts=[telex,telex.replace('uwow','uow')]
        canonical[word]=next((x for x in opts if x in codes),telex)
        for key in aliases:candidates[key].add(word)
    keys=sorted(candidates)
    actual=run_core(a.core.resolve(),'vni',keys)
    tkeys=sorted(set(canonical.values()))
    tactual=run_core(a.core.resolve(),'telex',tkeys)
    rows=[]
    for key in keys:
        word=actual[key]
        if word in candidates[key] and canonical.get(word) and tactual.get(canonical[word])==word:
            rows.append((key,canonical[word],word))
    if len(rows)<1000: raise RuntimeError(f'Only {len(rows)} validated aliases')
    a.out.parent.mkdir(parents=True,exist_ok=True)
    a.out.write_text('# VNI\tTelex\tUnicode (UniKey validated)\n'+''.join('\t'.join(r)+'\n' for r in rows),encoding='utf-8')
    print(f'{len(rows)} validated aliases; {len({r[2] for r in rows})} distinct syllables')
if __name__=='__main__':main()
