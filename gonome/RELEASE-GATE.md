# goNom v1.1 — release gate
One executable per architecture (goNom.exe), embedded dictionary, VNI aliases, syllable table, font, icon and attribution. No administrator, no separate data directory. Independent portable editor, not a registered global TSF. Default font **goNom Han** from Jigmo 2025-09-12 (CC0); not Hana Pro or Hana KaiTi, whose redistribution rights have not been confirmed. CJK glyph style may differ from Vietnamese preferred variants.
Do not publish GitHub Releases or call this accepted until ALL gates pass:
1. Exact trusted font source digest verified; full SHA256 recorded. Official source's 40-hex value is ambiguous; fail closed if SHA1 does not match and require independent review of source hash.
2. Dictionary original rows retained; base codepoint and IVS coverage 100% by cmap (no dropping missing entries).
3. x86/x64 PE build, embedded resource hash verification, isolated single-exe self-tests using restricted token and DirectWrite glyph indices. Explicit regression for nam/noom/tooi, VNI tieng61.
4. Human Windows 10 x86/Windows 10/11 x64 clean standard-user UI tests including 12 candidates, VNI/Telex, supplementary glyphs, IVS shaping, copy/paste roundtrip, no admin, no writes outside profile, no network. Restricted-token tests do not substitute.
5. Security review, current antivirus scan on final binaries, Authenticode signature and verification, test Chrome/SmartScreen without disabling protections. No signature or scan means no accepted release.
6. User acceptance: one downloadable executable per architecture; no external font/data/installer; no unsupported global IME claim.
CI produces INTERNAL-AUDIT artifacts only on automated gate success. No release publishing action. Release requires documented human evidence; do not call absence of Chrome warning proof of safety.
