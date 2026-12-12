"""Strict payload inventory, hashes, and native installer build-time allowlist."""
import argparse, hashlib, json
from pathlib import Path
DATA = {
 'gonome-telex.schema.yaml','gonome-vni.schema.yaml','hannom-telex.dict.yaml',
 'lua/gonome-vni.tsv','lua/hannom-telex-syllables.tsv','lua/gonome_keys.lua',
 'lua/hannom_telex_enter.lua','lua/hannom_telex_preedit_filter.lua',
 'lua/hannom_telex_preview.lua','lua/hannom_telex_segmentor.lua'}
DOCS={'HUONG-DAN.md','SECURITY.md','LICENSE-goNom.txt'}
def main():
 p=argparse.ArgumentParser();p.add_argument('directory',type=Path);p.add_argument('--header',type=Path,required=True);a=p.parse_args()
 root=a.directory
 found=set()
 for f in root.rglob('*'):
  if f.is_symlink():raise SystemExit('Symlink refused: '+str(f))
  if f.is_file():found.add(f.relative_to(root).as_posix())
 if found!=DATA|DOCS:raise SystemExit('Unexpected or missing payload: '+str(found^(DATA|DOCS)))
 rows={}
 for name in sorted(found):
  b=(root/name).read_bytes()
  if len(b)>8*1024*1024 or b'\x00' in b:raise SystemExit('Invalid text payload '+name)
  b.decode('utf-8')
  rows[name]=hashlib.sha256(b).hexdigest()
 (root/'SHA256SUMS.txt').write_text(''.join(f'{h}  {n}\n' for n,h in rows.items()),encoding='utf-8')
 (root/'SBOM.json').write_text(json.dumps({'format':'goNom-file-inventory-v1','files':rows,'upstream':{'fcitx5-unikey':'e1bd21c2a7990bcb6ace8fd459b2445c2ba53e10','goNom':'Rime dictionary and Lua','NomIME':'externally installed; not bundled'},'note':'File inventory, not full dependency SBOM or malware certification'},indent=2)+'\n',encoding='utf-8')
 a.header.parent.mkdir(parents=True,exist_ok=True)
 a.header.write_text('struct PayloadItem { const wchar_t* path; const char* sha; };\nstatic constexpr PayloadItem payload[] = {\n'+''.join(f'  {{L"{n}", "{rows[n]}"}},\n' for n in sorted(DATA))+'};\n',encoding='utf-8')
 print(f'{len(found)} UTF-8 files allowlisted; {len(DATA)} installation files hashed')
if __name__=='__main__':main()
