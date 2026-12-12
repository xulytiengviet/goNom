# Security policy — native preview
Default delivery is Rime configuration + auditable Lua; no Windows executable scripts.
Optional native C++ Win32 installer is unsigned, asInvoker, no shell/PowerShell, network or new keyboard hooks. Only known files, fixed RoamingAppData/NomIME target, SHA-256 embedded at build, no overwrite on conflict, rejects reparse points, best-effort rollback. Same-user concurrent changes are outside the guarantee; do not run while modifying the target.
SHA256SUMS and embedded hashes detect corruption/tampering relative to the build; neither establishes publisher trust. SBOM.json is a file inventory, not a comprehensive dependency SBOM. No antivirus certification or Safe Browsing guarantee.
Build verifies UniKey conversions and strict UTF-8 inventory. Windows CI tests installer copy, idempotency, conflict and corruption rejection. Real NomIME/TSF interaction, Windows Sandbox, signing, independent malware scan and review remain release gates.
Never disable Chrome Safe Browsing, SmartScreen or Defender. Report security issues privately via GitHub Security if enabled.

Portable editor reads three hash-verified text tables and uses only local UI; no keyboard hooks, registry, network or machine-wide install. Windows matrix tests x86 and x64 PE architecture and self-tests under a restricted impersonation token with Administrators membership disabled; this is not a clean standard-user OS/TSF end-to-end test. NomIME upstream installer requires admin; it is not included.
