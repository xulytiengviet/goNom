"""Build two additive Rime schemas, preserving original UI and source files."""
from pathlib import Path
import argparse, shutil, re
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser();p.add_argument('--aliases',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    if not a.aliases.is_file():raise SystemExit('Missing UniKey-validated alias table')
    out=a.out;out.mkdir(parents=True,exist_ok=True)
    shutil.copy2(ROOT/'hannom-telex.dict.yaml',out)
    (out/'lua').mkdir(exist_ok=True)
    for name in ('hannom_telex_enter.lua','hannom_telex_preedit_filter.lua','hannom_telex_preview.lua','hannom_telex_segmentor.lua','hannom-telex-syllables.tsv'):
        shutil.copy2(ROOT/'lua'/name,out/'lua'/name)
    # Repair the upstream local-name typo only in the packaged copy.
    enter=out/'lua/hannom_telex_enter.lua'
    enter.write_text(enter.read_text(encoding='utf-8').replace('enter.punctuation_needs_space(input:sub(-1))','M.punctuation_needs_space(input:sub(-1))'),encoding='utf-8')
    shutil.copy2(ROOT/'gonome/lua/gonome_keys.lua',out/'lua')
    shutil.copy2(a.aliases,out/'lua/gonome-vni.tsv')
    src=(ROOT/'hannom-telex.schema.yaml').read_text(encoding='utf-8')
    for mode in ('telex','vni'):
        sid='gonome-'+mode
        s=src.replace('schema_id: hannom-telex','schema_id: '+sid,1).replace('name: 漢喃Telex','name: goNom '+mode.upper(),1).replace('prism: hannom-telex','prism: '+sid,1)
        s=s.replace('  processors:\n','  processors:\n    - lua_processor@*gonome_keys\n',1)
        # Use original Rime translator comments (Vietnamese readings).
        s=s.replace('  spelling_hints: 10','  spelling_hints: 12',1)
        s=re.sub(r'(?m)^key_binder:\n  import_preset: default$', '''key_binder:
  import_preset: default
  bindings:
    - { when: has_menu, accept: Left, send: Page_Up }
    - { when: has_menu, accept: Right, send: Page_Down }
    - { when: has_menu, accept: minus, send: Page_Up }
    - { when: has_menu, accept: plus, send: Page_Down }''',s,count=1)
        s+='\nmenu:\n  page_size: 12\n  alternative_select_keys: "123456789"\n\nstyle:\n  font_face: "Hana Pro"\n  comment_font_face: "Hana Pro"\n'
        (out/(sid+'.schema.yaml')).write_text(s,encoding='utf-8')
    for name in ('HUONG-DAN.md','SECURITY.md'):
        shutil.copy2(ROOT/'gonome'/name,out/name)
    shutil.copy2(ROOT/'LICENSE',out/'LICENSE-goNom.txt')
if __name__=='__main__':main()
