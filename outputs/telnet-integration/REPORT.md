# Local main integration — qualified Telnet lifecycle correction

Starting main **3ec781d** (development Core build2026111985). Accepted product
**c1da829b0c02cfb92be7cf152c93c61283d41dc8** is its direct child. No intervening
product work exists; the qualification-record commit **ba3f189** changes only
documentation/evidence. Integration uses the existing sequential fast-forward
workflow, without duplicate cherry-picks or unrelated experimental branches.

The only product source differences are src/commands/remote/telnetd.c and
src/commands/telnet.c: a native waiting listener while an approved peer is
connected, safe handoff/teardown and the cancellation-only warning correction.
Peer/password policy, one authenticated shell, native ownership and low-memory
fallback remain as qualified. Main's renderer, fonts, shell/CLX, sort, sed and
native File Manager improvements are retained. No Core/runtime ABI change.

## Combined checks

All validation ran in an isolated worktree and private stopped-media Snow clones.
No SEControl command, Telnet connection to the physical SE, physical deployment
or serial access was performed in this integration task.

- `tests/network-4b/run-host.sh`: asynchronous native transport ownership/faults,
  FTP/HTTP consumers, Telnet/VT100/upstream protocol, session/server and serial
  mocks passed under ASan/UBSan.
- Shell host comparisons48/48 and cancellation3/3 passed. Import checks passed
  203normal and205profiling exact bindings.
- Both ordinary68000 Telnet images were rebuilt from current source and match
  the SE-qualified candidate byte-for-byte. Seriald remains byte-identical.
- The actual CLX loader/import validator accepted all50 managed command images
  plus optional Telnetd. The verified1985 Core and49 other managed payloads are
  byte-identical to the original sealed baseline; no unrelated rebuild was needed.
- The combined ordinary68000/System6 Snow guest also checked all50 installed
  images while the new service was active. These are image/compatibility checks,
  not50individual utility functional campaigns.
- Three64KiB NetBSD numeric sorts returned0 and produced exact expected bytes.
  Literal/regex sed, nested quoted shell function, pipelines, append redirection
  and live HFS create/rename/glob outputs matched exactly. False and invalid-option
  statuses were1and2; four runtime observations reported remaining=0.
- Twelve logout and12abrupt-disconnect connection cycles needed no retry.
  Authentication negatives/cooldown/pre-auth cancellation/recovery passed.
  Outbound cancellation130 had no false cleanup warning; normal close0,
  refusal1 and remote-off0/prompt recovery passed.
- Normal native scroll self-check:24bursts+20views, zero pixel mismatches;
  153scrollbar staging/reference checks, zero mismatches. Core is byte-identical,
  so this is a regression check, not a new renderer performance claim.

Combined guest app heap292908→292830bytes; largest292900→291630. System free/largest
stayed20920/20848 exactly. The small cold app difference/fragmentation is disclosed;
command-owned allocations returned to0. Sort guest elapsed times were51.91,
51.31and51.88seconds for this fixture; no matched speedup is claimed. Host capture
and network endpoint latency are not Macintosh rendering measurements.

## Build and memory disposition

Core remains the accepted449536-byte MacBinary, SHA256
b781a238244174456d9f438f6b0f6458fcf9ce4b93fdbc9214abcbae9f1ffbe5,
with the unchanged768KiB partition. No new coherent distribution build number,
installer, source archive, release seal or updater generation was assigned.
The private qualification set is explicitly identified as1985Core+updated external
images; it is not presented as a newly sealed1985release. The previous complete
1985seal and payloads are retained unchanged; their source-input guard prevents
using that old seal to publish the updated source accidentally.

Costs remain those accepted in the [hardware qualification](../telnet-lifecycle/REPORT.md):
optional server loaded image+680B/BSS+20B; one extra20692-byte system buffer while
an approved peer is connected, none extra while idle. System-heap headroom is tight
on the SE; low-memory reconnects may still require retry. Prior uncontrolled
physical login medians were2.03→2.35/2.45s, so no startup speedup is claimed.

## Preservation and integration boundary

The existing modified outputs/namespace/build.log is preserved byte-for-byte and
with its original mtime. Existing work/release/sealed.json, active development
HTTP index, v0.5.0/v0.5.1 tags and staged/published recovery material are unchanged.
No public/AFP/HTTP staging path was written. The physical SE remains on its prior
installation, with the prior known-good copy and serial-off state untouched.

Source integration and its accepted evidence are local only. No GitHub push,
publication, updater activation or further hardware update was performed.
Next step, when separately authorised, is a new coherent development build and
package validation using the existing publishing process. Stop after integration.
