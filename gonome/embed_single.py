"""Create a single offline executable resource set and fail closed on glyph gaps."""
from pathlib import Path
import argparse, hashlib, io, json, struct, zipfile, re
from fontTools.ttLib import TTFont
from fontTools import subset
from fontTools.merge import Merger
from fontTools.ttLib.scaleUpem import scale_upem
def is_vs(c):return 0xfe00<=c<=0xfe0f or 0xe0100<=c<=0xe01ef
def sha(b):return hashlib.sha256(b).hexdigest()
def coverage(font):
    cmap=font.getBestCmap()
    variants={(cp,vs) for t in font['cmap'].tables if t.format==14 for vs,items in t.uvsDict.items() for cp,g in items if (g is not None or cp in cmap)}
    return set(cmap),variants
def icon(p):
    # 32x32 native ICO: simple red square with white Han-inspired strokes.
    n=32; pixels=bytearray()
    for y in reversed(range(n)):
        for x in range(n):
            white=(7<=x<=24 and y in range(7,10)) or (7<=x<=24 and y in range(22,25)) or (x in range(7,10) and 7<=y<=24) or (x in range(22,25) and 7<=y<=24) or (x in range(15,18) and 4<=y<=27) or (7<=x<=24 and y in range(15,18))
            pixels.extend((245,245,245,255) if white else (42,44,170,255))
    bmp=struct.pack('<IIIHHIIIIII',40,n,n*2,1,32,0,len(pixels),0,0,0,0)+pixels+bytes(n*4)
    p.write_bytes(struct.pack('<HHHBBBBHHII',0,1,1,n,n,0,0,1,32,len(bmp),22)+bmp)
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--dist',type=Path,required=True);ap.add_argument('--font-zip',type=Path,required=True);ap.add_argument('--nom-font',type=Path,required=True);ap.add_argument('--minh-font',type=Path,required=True);ap.add_argument('--out',type=Path,required=True);a=ap.parse_args()
    out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
    raw=a.font_zip.read_bytes()
    # Official page labels a 40-hex digest SHA256; check only if it is verifiable as SHA1.
    expected='2fb963ee7bba1d23ccfe81b228422f22da9dc574'
    if hashlib.sha1(raw).hexdigest()!=expected:
        raise SystemExit('Official font digest ambiguous or mismatch; stop for reviewed SHA256 lock')
    if sha(raw)!='5744c7386d129475d87607ca66d043c8793c65448adeaedc921b6931890e5d0b':
        raise SystemExit('Jigmo SHA256 lock mismatch')
    nom=a.nom_font.read_bytes()
    if sha(nom)!='67a1a68a85566275bbbf72b3501714bbe24628e74f1762ea812a5bd3a8d606e1':
        raise SystemExit('NomNaTong SHA256 mismatch')
    dictfile=a.dist/'hannom-telex.dict.yaml'
    rows=[l.split('\t') for l in dictfile.read_text(encoding='utf-8').splitlines() if l and not l.startswith('#') and len(l.split('\t'))>=3]
    bases={ord(c) for row in rows for c in row[0] if not is_vs(ord(c))}
    variants={(ord(s[i-1]),ord(c)) for row in rows for s in [row[0]] for i,c in enumerate(s) if i and is_vs(ord(c))}
    needed=set(bases)|set(range(32,127))|{ord(c) for line in (a.dist/'lua/hannom-telex-syllables.tsv').read_text(encoding='utf-8').splitlines() if not line.startswith('#') for c in (line.split('\t')[1] if '\t' in line else '')}
    minh=a.minh_font.read_bytes()
    if hashlib.sha1(b'blob '+str(len(minh)).encode()+b'\x00'+minh).hexdigest()!='906980b53acff826d5ca2bfde66685c6054b0641':
        raise SystemExit('Minh Nguyen pinned Git blob mismatch')
    sources=[('MinhNguyen-Regular.ttf',minh),('NomNaTong-Regular.ttf',nom)]
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        for name in ('Jigmo.ttf','Jigmo2.ttf','Jigmo3.ttf'):
            paths=[x for x in z.namelist() if x.rsplit('/',1)[-1]==name]
            if len(paths)!=1:raise SystemExit('Font archive inventory mismatch')
            sources.append((name,z.read(paths[0])))
    assigned=set();parts=[];src_report=[];allcp=set();allvs=set();upem=None
    # Select a source that actually defines each required IVS; reserve its base as well.
    ivs_owner={}
    for name,blob in sources:
        cp,vs=coverage(TTFont(io.BytesIO(blob)))
        for c,v in sorted(variants&vs):
            if c in cp:ivs_owner.setdefault(c,name)
    for name,blob in sources:
        font=TTFont(io.BytesIO(blob));cp,vs=coverage(font)
        allcp|=cp;allvs|=vs
        src_report.append({'name':name,'sha256':sha(blob),'base_covered':len(bases&cp),'exact_ivs_covered':[[f'U+{c:04X}',f'U+{v:04X}'] for c,v in sorted(variants&vs)]})
        take={c for c in (needed-assigned)&cp if c not in ivs_owner or ivs_owner[c]==name};assigned|=take
        # Keep preferred Nom Na Tong source glyphs, and only actual mapped UVS; never fabricate a variant.
        if not take:continue
        opt=subset.Options();opt.layout_features=[];opt.name_IDs=['*'];opt.name_languages=['*'];opt.notdef_outline=True
        sub=subset.Subsetter(options=opt);sub.populate(unicodes=take|{v for _,v in variants});sub.subset(font)
        for tag in ('GSUB','GPOS','GDEF','DSIG'):
            if tag in font:del font[tag]
        if upem is None:upem=font['head'].unitsPerEm
        elif font['head'].unitsPerEm!=upem:scale_upem(font,upem)
        part=out/name;font.save(part);parts.append(str(part))
    # Source-level audit: if unavailable in all approved fonts, there can be no 100% build.
    source_missing=sorted(needed-allcp);source_missingvs=sorted(variants-allvs)
    if source_missing or source_missingvs:
        report={'dictionary_rows':len(rows),'base_codepoints':len(bases),'missing_base':[f'U+{c:04X}' for c in source_missing],'ivs_sequences':len(variants),'missing_ivs':[[f'U+{c:04X}',f'U+{v:04X}'] for c,v in source_missingvs],'sources':src_report,'stage':'source-cmap','result':'FAIL'}
        (out/'glyph-audit.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
        print(json.dumps(report,ensure_ascii=False))
        raise SystemExit('Approved font sources do not cover every base and exact IVS; no release')
    merged=Merger().merge(parts)
    for rec in merged['name'].names:
        values={1:'goNom Han',2:'Regular',3:'goNom Han 1.1',4:'goNom Han',6:'goNomHan',16:'goNom Han',17:'Regular'}
        if rec.nameID in values:rec.string=values[rec.nameID].encode(rec.getEncoding())
    # Add explicit Windows Unicode name records.
    for nid,val in {1:'goNom Han',2:'Regular',4:'goNom Han',6:'goNomHan',16:'goNom Han',17:'Regular'}.items():
        merged['name'].setName(val,nid,3,1,0x409)
    # Font software itself is OFL; keep the application and dictionary licenses separate.
    merged['name'].setName('goNom Han font: SIL Open Font License 1.1; see embedded notices.',13,3,1,0x409)
    merged['name'].setName('https://openfontlicense.org/open-font-license-official-text/',14,3,1,0x409)
    fp=out/'goNomHan.ttf';merged.save(fp)
    final_font=TTFont(fp);cp,vs=coverage(final_font);missing=sorted(needed-cp);missingvs=sorted(variants-vs)
    report={'dictionary_rows':len(rows),'base_codepoints':len(bases),'missing_base':[f'U+{c:04X}' for c in missing],'ivs_sequences':len(variants),'missing_ivs':[[f'U+{c:04X}',f'U+{v:04X}'] for c,v in missingvs],'font_source':'https://kamichikoichi.github.io/jigmo/Jigmo-20250912.zip','font_source_sha256':sha(raw),'font_license':'SIL OFL-1.1 (merged font); upstream CC0-1.0 and MIT notices retained','sources':src_report,'font_sha256':sha(fp.read_bytes())}
    (out/'glyph-audit.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,ensure_ascii=False))
    if missing or missingvs:raise SystemExit('Glyph audit FAIL: no release')
    # Preserve upstream copyright/name metadata in the embedded attribution and font.
    mf=TTFont(io.BytesIO(minh))
    copyright_notes='\n'.join(sorted({rec.toUnicode() for rec in mf['name'].names if rec.nameID in (0,13,14)}))
    credit=out/'attribution.txt';credit.write_text('Minh Nguyen (TKYKmori), derived from Source Han Serif, SIL OFL 1.1. Merged goNom Han font distributed under SIL OFL 1.1. Upstream copyright notices:\n'+copyright_notes+'\n\n'+(Path(__file__).parent/'FONT-LICENSE-OFL.txt').read_text(encoding='utf-8')+'\n\nNom Na Tong (nomfoundation/font v5.20), MIT. Full notice below. Jigmo fonts (2025-09-12), Koichi Kamichi and GlyphWiki contributors. CC0 1.0. https://kamichikoichi.github.io/jigmo/ ; https://creativecommons.org/publicdomain/zero/1.0/ . Subset and merged as goNom Han. goNom dictionary and original Lua: Mike Vo, Keepout2010, MIT (see project LICENSE). UniKey: Pham Kim Long, fcitx5-unikey (build-time verification).\n\n'+(Path(__file__).parent/'FONT-LICENSE-NOMNATONG.txt').read_text(encoding='utf-8'),encoding='utf-8')
    data={101:dictfile,102:a.dist/'lua/gonome-vni.tsv',103:a.dist/'lua/hannom-telex-syllables.tsv',104:fp,105:credit,106:a.dist/'LICENSE-goNom.txt'}
    ico=out/'gonome.ico';icon(ico)
    def rcpath(p):return p.resolve().as_posix()
    (out/'embedded.rc').write_text('1 ICON "'+rcpath(ico)+'"\n'+''.join(f'{i} RCDATA "{rcpath(p)}"\n' for i,p in data.items()),encoding='utf-8')
    (out/'embedded_payload.h').write_text('struct EmbeddedItem { int id; const char* sha; };\nstatic constexpr EmbeddedItem embedded[]={\n'+''.join(f'{{{i},"{sha(p.read_bytes())}"}},\n' for i,p in data.items())+'};\n'+f'static constexpr size_t EXPECTED_ROWS={len(rows)}, EXPECTED_BASES={len(bases)};\n'+ 'struct VariantGlyph { unsigned base, selector, glyph; };\nstatic constexpr VariantGlyph variants[]={\n'+''.join(f'{{{c},{v},{final_font.getGlyphID(next((g or final_font.getBestCmap()[c] for t in final_font["cmap"].tables if t.format==14 for cp0,g in t.uvsDict.get(v,[]) if cp0==c)))}}},\n' for c,v in sorted(variants))+'};\n',encoding='utf-8')
if __name__=='__main__':main()
