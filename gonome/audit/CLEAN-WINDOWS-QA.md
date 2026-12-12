# Windows release QA — evidence required, not a certificate of safety
Do not run unsigned preview when Chrome/Defender blocks it. Never change UAC, Defender, SmartScreen or Safe Browsing to make a test pass.

## Required machines
- Windows 10 22H2 x86, fresh standard (non-Administrators) local user.
- Windows 10 22H2 x64, fresh standard user.
- Windows 11 x64, fresh standard user.
- No NomIME/Rime, Hana fonts or VC++ runtime separately installed for standalone test. Use only the signed single EXE in Documents. Test offline.
- Record OS build, architecture, user token, test time and SHA-256 of exact signed EXE. Run goNom.exe --standard-user-test from standard user's terminal and record exit code. Exit 0 is necessary, not sufficient.

## Visual and functional checks (each machine)
1. Explorer shows one application icon; opens with no UAC prompt; no sibling files created; no installation.
2. VNI nom6 -> 喃; Telex noom/noomz -> 喃; nam/namz -> 南; tooi -> 碎 (candidate may be one of several); hans/han1 -> 漢.
3. Type phi in Telex, verify first page has 12 of 33 candidates, use Left/Right, +/- and PageUp/PageDown, verify paging. Test arrows and choose rows 10–12 by button or mouse. Test 1–9 and VNI Tab selection priority.
4. Enter produces hán for hans. Space moves to next syllable in standalone editor by committing the current reading; standalone does not emulate Rime phrase segmentation. Verify output and case, cancellation/backspace, copy all. If full system TSF is part of product acceptance, this edition must fail that requirement.
5. Verify all 10 IVS sequences in glyph-audit.json against the approved reference font and the candidate popup; select each, copy and compare UTF-16/Unicode sequence including selector in an independent viewer. Check output editor rendering separately. Use screenshots of each variant, inspect shapes with Han-Nom reviewer.
6. Verify 100%, 125%, 150%, 200% display scaling; keyboard navigation; no clipped list rows. Missing glyph, dropped selector, overlapping UI, or unexpected input commit = FAIL.
7. Monitor process with a trusted test tool for no network, no HKLM/System32/Program Files writes, no new global keyboard hook and no admin prompt. Verify no persistent font installation. Record trace and reviewer.
8. Independent antivirus on exact signed SHA-256: at least Defender current signatures and a separately maintained scanner such as ClamAV (or approved enterprise endpoint scanner). Record version, signature date, complete results and scan timestamp; no quarantine or detection; never override flags.
9. Verify Authenticode valid, timestamp signer valid, and publisher/thumbprint expected by project owner; browser download review from official HTTPS link. A lack of warning does not establish safety; unresolved warning blocks public distribution.

## Signing
Only the owner/authorized signer may use its real code-signing certificate (hardware-backed or trusted signing service). No self-signed certificate accepted as public trust proof. Keep private key outside repo and CI logs. Build hash before signing, verify same PE code and resources after signing, scan final signed bytes, rerun clean-machine QA for final hash. Run Windows SDK SignTool verify /pa /all /v goNom.exe in addition to verify_release.ps1. A trusted reviewer must examine the raw evidence before release.
