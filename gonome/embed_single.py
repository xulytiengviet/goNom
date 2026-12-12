"""Create a single offline executable resource set and fail closed on glyph gaps."""
from pathlib import Path
import argparse, hashlib, io, json, struct, zipfile, re
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools import subset
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.recordingPen import DecomposingRecordingPen
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.misc.roundTools import otRound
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
    ap=argparse.ArgumentParser();ap.add_argument('--dist',type=Path,required=True);ap.add_argument('--font-zip',type=Path,required=True);ap.add_argument('--nom-font',type=Path,required=True);ap.add_argument('--minh-font',type=Path,required=True);ap.add_argument('--ui-font',type=Path,required=True);ap.add_argument('--out',type=Path,required=True);a=ap.parse_args()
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
    if sha(minh)!='17464861b90a10f97d4184939a613d4dad77ee7fa4d21bdac30517b20dd80bae':
        raise SystemExit('Minh Nguyen SHA256 lock mismatch')
    if hashlib.sha1(b'blob '+str(len(minh)).encode()+b'\x00'+minh).hexdigest()!='906980b53acff826d5ca2bfde66685c6054b0641':
        raise SystemExit('Minh Nguyen pinned Git blob mismatch')
    sources=[('MinhNguyen-Regular.ttf',minh),('NomNaTong-Regular.ttf',nom)]
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        for name in ('Jigmo.ttf','Jigmo2.ttf','Jigmo3.ttf'):
            paths=[x for x in z.namelist() if x.rsplit('/',1)[-1]==name]
            if len(paths)!=1:raise SystemExit('Font archive inventory mismatch')
            sources.append((name,z.read(paths[0])))
    # Audit source cmaps independently before touching outlines.
    fonts=[];src_report=[];allcp=set();allvs=set();uvs_sources={}
    for name,blob in sources:
        font=TTFont(io.BytesIO(blob))
        cp,vs=coverage(font);allcp|=cp;allvs|=vs
        cmap=font.getBestCmap()
        uvs={(c,v):g for t in font['cmap'].tables if t.format==14 for v,items in t.uvsDict.items() for c,g in items}
        fonts.append((name,font,cmap,uvs,font.getGlyphSet()))
        src_report.append({'name':name,'sha256':sha(blob),'base_covered':len(bases&cp),'exact_ivs_covered':[[f'U+{c:04X}',f'U+{v:04X}'] for c,v in sorted(variants&vs)]})
        for c,v in sorted(variants&vs):
            if c in cmap:uvs_sources.setdefault((c,v),len(fonts)-1)
    source_missing=sorted(needed-allcp);source_missingvs=sorted(variants-set(uvs_sources))
    report={'dictionary_rows':len(rows),'base_codepoints':len(bases),'missing_base':[f'U+{c:04X}' for c in sorted(bases-allcp)],'missing_ui_codepoints':[f'U+{c:04X}' for c in source_missing if c not in bases],'ivs_sequences':len(variants),'missing_ivs':[[f'U+{c:04X}',f'U+{v:04X}'] for c,v in source_missingvs],'sources':src_report,'stage':'source-cmap','result':'FAIL' if source_missing or source_missingvs else 'PASS'}
    (out/'glyph-audit.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,ensure_ascii=False),flush=True)
    if source_missing or source_missingvs:raise SystemExit('Approved source coverage incomplete; no release')
    # Rebuild horizontal TrueType outlines rather than merging incompatible OS/2,
    # vhea and hint-program tables. Preserve exact selected cmap14 glyph provenance.
    upem=2048;glyphs={};metrics={};cmap={};uvs=[];provenance=[]
    def copy_glyph(index,source_name,target):
        name,font,source_cmap,source_uvs,gs=fonts[index]
        scale=upem/font['head'].unitsPerEm
        rec=DecomposingRecordingPen(gs);gs[source_name].draw(rec)
        pen=TTGlyphPen(None)
        rec.replay(TransformPen(Cu2QuPen(pen,max_err=0.5,reverse_direction=False),(scale,0,0,scale,0,0)))
        glyphs[target]=pen.glyph()
        advance,lsb=font['hmtx'].metrics[source_name]
        metrics[target]=(max(0,otRound(advance*scale)),otRound(lsb*scale))
    copy_glyph(0,'.notdef','.notdef')
    # Prefer a source with explicit IVS for that base (default variation stays valid).
    preferred={c:i for (c,v),i in uvs_sources.items()}
    for c in sorted(needed):
        i=preferred.get(c,next(j for j,(_,_,cm,_,_) in enumerate(fonts) if c in cm))
        source=fonts[i][2][c];target=f'u{c:06X}'
        copy_glyph(i,source,target);cmap[c]=target
        if c in bases and c not in (0x20,0x3000) and glyphs[target].numberOfContours==0:
            raise SystemExit(f'Empty base outline U+{c:04X}')
    for c,v in sorted(variants):
        i=uvs_sources[c,v];name,font,cm,uv,gs=fonts[i]
        source=uv[c,v]
        if source is None and preferred.get(c)==i:
            target=cmap[c]
        else:
            source=source or cm[c];target=f'u{c:06X}.vs{v:06X}';copy_glyph(i,source,target)
            if glyphs[target].numberOfContours==0:raise SystemExit('Empty IVS outline')
        uvs.append((c,v,target));provenance.append({'base':f'U+{c:04X}','selector':f'U+{v:04X}','source':name,'source_glyph':source or cm[c],'output_glyph':target})
    fb=FontBuilder(upem,isTTF=True)
    fb.setupGlyphOrder(list(glyphs));fb.setupCharacterMap(cmap,uvs=uvs)
    fb.setupGlyf(glyphs);fb.setupHorizontalMetrics(metrics)
    fb.setupHorizontalHeader(ascent=1900,descent=-500)
    fb.setupNameTable({'familyName':'goNom Han','styleName':'Regular','uniqueFontIdentifier':'goNom Han 1.1','fullName':'goNom Han','psName':'goNomHan','version':'Version 1.1','copyright':'Derived from Minh Nguyen / Source Han Serif, Nom Na Tong and Jigmo. Embedded attribution lists notices.','licenseDescription':'SIL Open Font License 1.1','licenseInfoURL':'https://openfontlicense.org/open-font-license-official-text/'})
    fb.setupOS2(sTypoAscender=1900,sTypoDescender=-500,usWinAscent=2100,usWinDescent=600,fsType=0)
    fb.setupPost(keepGlyphNames=True);fb.setupMaxp()
    fp=out/'goNomHan.ttf';fb.font.recalcTimestamp=False;fb.font['head'].created=3850000000;fb.font['head'].modified=3850000000;fb.save(fp)
    final_font=TTFont(fp);cp,vs=coverage(final_font);missing=sorted(needed-cp);missingvs=sorted(variants-vs)
    report={'dictionary_rows':len(rows),'base_codepoints':len(bases),'missing_base':[f'U+{c:04X}' for c in missing],'ivs_sequences':len(variants),'missing_ivs':[[f'U+{c:04X}',f'U+{v:04X}'] for c,v in missingvs],'font_source':'https://kamichikoichi.github.io/jigmo/Jigmo-20250912.zip','font_source_sha256':sha(raw),'font_license':'SIL OFL-1.1 (merged font); upstream CC0-1.0 and MIT notices retained','sources':src_report,'ivs_provenance':provenance,'font_sha256':sha(fp.read_bytes()),'stage':'rebuilt-font','result':'FAIL' if missing or missingvs else 'PASS'}
    (out/'glyph-audit.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(json.dumps(report,ensure_ascii=False))
    if missing or missingvs:raise SystemExit('Glyph audit FAIL: no release')
    # Preserve upstream copyright/name metadata in the embedded attribution and font.
    mf=TTFont(io.BytesIO(minh))
    copyright_notes='\n'.join(sorted({rec.toUnicode() for rec in mf['name'].names if rec.nameID in (0,13,14)}))
    credit=out/'attribution.txt';credit.write_text('Minh Nguyen (TKYKmori), derived from Source Han Serif, SIL OFL 1.1. Merged goNom Han font distributed under SIL OFL 1.1. Upstream copyright notices:\n'+copyright_notes+'\n\n'+(Path(__file__).parent/'FONT-LICENSE-OFL.txt').read_text(encoding='utf-8')+'\n\nNom Na Tong (nomfoundation/font v5.20), MIT. Full notice below. Jigmo fonts (2025-09-12), Koichi Kamichi and GlyphWiki contributors. CC0 1.0. https://kamichikoichi.github.io/jigmo/ ; https://creativecommons.org/publicdomain/zero/1.0/ . Subset and merged as goNom Han. goNom dictionary and original Lua: Mike Vo, Keepout2010, MIT (see project LICENSE). UniKey: Pham Kim Long, fcitx5-unikey (build-time verification).\n\n'+(Path(__file__).parent/'FONT-LICENSE-NOMNATONG.txt').read_text(encoding='utf-8'),encoding='utf-8')
    # Static Noto Sans regular, scoped to Latin/Vietnamese and UI symbols.
    ui_raw=a.ui_font.read_bytes()
    if hashlib.sha1(b'blob '+str(len(ui_raw)).encode()+b'\x00'+ui_raw).hexdigest()!='75575046c015ff623a848096a15779867ba71453':
        raise SystemExit('Noto Sans pinned Git blob mismatch')
    ui=instantiateVariableFont(TTFont(io.BytesIO(ui_raw)),{'wdth':100,'wght':400},inplace=True)
    ui_required=set(range(32,127))|set(range(0x1ea0,0x1efa))|{ord(c) for c in 'ÀÁÂÃÈÉÊÌÍÒÓÔÕÙÚÝàáâãèéêìíòóôõùúýĂăĐđĨĩŨũƠơƯư←→↑↓—–…·'}|{0x300,0x301,0x303,0x309,0x323,0x302,0x306,0x31b}
    opt=subset.Options();opt.layout_features=['*'];opt.name_IDs=['*'];opt.name_languages=['*']
    sub=subset.Subsetter(options=opt);sub.populate(unicodes=ui_required|set(range(0xa0,0x250)));sub.subset(ui)
    for rec in ui['name'].names:
        value={1:'goNom UI',2:'Regular',3:'goNom UI Regular 1.3',4:'goNom UI',6:'goNomUI',16:'goNom UI',17:'Regular',21:'goNom UI',22:'Regular'}.get(rec.nameID)
        if value is not None:rec.string=value.encode(rec.getEncoding())
    for nid,val in {1:'goNom UI',2:'Regular',4:'goNom UI',6:'goNomUI',16:'goNom UI',17:'Regular'}.items():ui['name'].setName(val,nid,3,1,0x409)
    uip=out/'goNomUI.ttf';ui.recalcTimestamp=False;ui.save(uip)
    missing_ui=sorted(ui_required-set(TTFont(uip).getBestCmap()))
    if missing_ui:raise SystemExit('Noto Sans UI glyphs missing: '+str(missing_ui))
    ui_license=(Path(__file__).parent/'FONT-LICENSE-NOTO.txt').read_text(encoding='utf-8')
    credit.write_text(credit.read_text(encoding='utf-8')+'\n\nGoogle Fonts Noto Sans (static subset renamed goNom UI):\n'+ui_license,encoding='utf-8')
    report['ui_font']={'source':'google/fonts@97b86ff6f36da243cc5de16185f9e82eebec2970/ofl/notosans','source_sha256':sha(ui_raw),'embedded_sha256':sha(uip.read_bytes()),'required_codepoints':len(ui_required),'missing':missing_ui}
    (out/'glyph-audit.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    data={107:uip,101:dictfile,102:a.dist/'lua/gonome-vni.tsv',103:a.dist/'lua/hannom-telex-syllables.tsv',104:fp,105:credit,106:a.dist/'LICENSE-goNom.txt'}
    ico=out/'gonome.ico';icon(ico)
    def rcpath(p):return p.resolve().as_posix()
    (out/'embedded.rc').write_text('1 ICON "'+rcpath(ico)+'"\n'+''.join(f'{i} RCDATA "{rcpath(p)}"\n' for i,p in data.items()),encoding='utf-8')
    (out/'embedded_payload.h').write_text('struct EmbeddedItem { int id; const char* sha; };\nstatic constexpr EmbeddedItem embedded[]={\n'+''.join(f'{{{i},"{sha(p.read_bytes())}"}},\n' for i,p in data.items())+'};\n'+f'static constexpr size_t EXPECTED_ROWS={len(rows)}, EXPECTED_BASES={len(bases)};\n'+ 'struct VariantGlyph { unsigned base, selector, glyph; };\nstatic constexpr VariantGlyph variants[]={\n'+''.join(f'{{{c},{v},{final_font.getGlyphID(next((g or final_font.getBestCmap()[c] for t in final_font["cmap"].tables if t.format==14 for cp0,g in t.uvsDict.get(v,[]) if cp0==c)))}}},\n' for c,v in sorted(variants))+'};\n',encoding='utf-8')
if __name__=='__main__':main()
