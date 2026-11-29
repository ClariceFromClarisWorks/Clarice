# Development updater activation1986

Activated qualified build2026111986, product137a1ffc7ae96ed580a1a5c9e2e3ff53508c2832, from the verified
versioned stage. AFP first and HTTP second using the existing atomic index-last
mirror. No rebuild or product-source change. Both canonical repositories have
51entries/36distinctpayloads; all complete payloads read back identically viaHTTP
and the mountedAFPexchange location. Active indexSHA256:
77aa3d7018834f771f0fcd5f127f1c2e4dd4fc7fafccf6065d07b12706cfdacc

Prior1983indexes are archived asidx-b6b88f61bc632ecbfb0a.txt in both locations.
All584pre-existingHTTPfiles and610pre-existingAFPfiles other than the active
indexes retain their size/mtime; immutable prior payloads and every recovery/stage
generation remain. Previous root repository payloads were also read back viaHTTP
and compared withAFP. Tags and origin/main unchanged; no GitHub push or release.

Activation succeeded independently of physical acceptance. See verification.json
and tests/activation-1986/activate.py for the recorded protocol. Physical SE
installation/results must be recorded separately; activation is not hardware
acceptance. Serial remains excluded.
