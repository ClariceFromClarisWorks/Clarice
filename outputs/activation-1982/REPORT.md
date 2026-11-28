# Development updater activation — build2026111982

29 November2026, explicitly authorised after verified integration/staging.
Product555ffd4, source/build unchanged from accepted1982 seal. No rebuild.

The existing atomic repository mirror prestaged every immutable payload in both
roots, preserved prior versioned indexes, then activated AFP followed by HTTP.
Active manifests are byte-identical, contain51 entries (Core +50 tools), all at
2026111982. All36 distinct payloads were verified against the accepted staging
hashes, read back through HTTP and compared against AFP bytes.

Active index SHA-256: `5db49930db3b018af3048c1d3e2e7dd49d8e2fc2668d767789db3ab49b10ae01`.

Active HTTP: http://192.168.1.112:8089/full/index.txt

Active AFP: /Volumes/Private/Macintosh Exchange/Clarice/index.txt

Previous index archives:

- /Users/williamprestwich/Documents/ChatGPT/Clarice-Main-SelfUpdate-Merge/work/publication/http/full/idx-3775f47adb270c864111.txt

- /Volumes/Private/Macintosh Exchange/Clarice/idx-3775f47adb270c864111.txt

Every prior root file except the intentionally replaced active index remains at
its original path with unchanged size/mtime:358 HTTP files and377 AFP files.
Immutable payloads are never overwritten; old Core, source, installer and recovery
packages remain available. Earlier full recovery-file hash verification is in
font-integration-1982/verification.json; this activation writes only verified
immutable repository payloads/versioned indexes and the two active index files.
Before/after manifests and detailed verification are retained alongside this report.

Published release assets and all tags remain unchanged. No GitHub push, public
release or physical-Macintosh access. Stop after successful activation.
