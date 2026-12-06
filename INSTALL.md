# Installation, updates and recovery

## Requirements

The validated configuration is a stock 8 MHz Macintosh SE with 4 MiB RAM and
System 6.0.8 on writable HFS storage. Core retains its 768 KiB application
partition. Other 68k/System 7 configurations require their own qualification.
No Apple System software, ROMs or driver images are included.

## Pager compatibility

The standard `less` pager requires Core runtime 1.12 (development build 2001). When moving from an earlier Core, install the complete matching offline kit with its own installer. Keep the previous installation and its recovery copy until the new Core and pager open successfully.

## Offline installation

Use the installer and checksums from the matching GitHub release. On the
Macintosh, transfer the `.sit.bin` file in binary mode. Expand it with a
compatible StuffIt extractor into a new, empty folder on writable HFS. The
MacBinary wrapper contains a StuffIt archive. The extractor must restore the
original names, data and resource forks, and Finder type and creator codes.

If the extractor asks to replace files, cancel and choose a fresh folder. If
it reports an unsupported format, a checksum error or an interrupted extraction,
leave the existing installation alone and retry from the verified download in
another empty folder. After successful extraction, keep the complete folder
together, quit Clarice, and open **Install Clarice**.
Choose **Install/Upgrade**, retaining existing Core/Data locations and preferences.
Allow several minutes on an SE. Do not open the enclosed Core instead of installing.

The maintainer ZIP contains MacBinary applications. Decode all three applications
with a MacBinary-aware tool onto writable HFS, preserving both forks and Finder
identities: **Clarice**, **Install Clarice**, **Recover Clarice**. Transfer encoded
files in binary mode. Default destinations are Core at the startup volume root
and Clarice Data in the System Folder. Alternative Core/Data locations must be
on the same HFS volume. User files and preferences are preserved during upgrade.

## Configured updater

The updater requires an explicitly configured, compatible source. GitHub releases
and development updater activation are separate operations; installing a release
does not change a repository's active development generation. With a configured
source, `clarice update --check` checks availability and `clarice update -y`
performs an update. Use `help clarice` for current options. Preserve recovery
packages before updating. The separate update USTAR is machine-readable input,
not an application or an updater index.

HTTP/FTP/Telnet are unencrypted. Use trusted networks and do not expose the
optional Telnet server to an untrusted network. It requires separate installation,
configuration and a password; Core can operate offline.

Development build 1998 retires the stock comparison tools `wc-sbase`,
`tr-sbase`, `sort-sbase`, `benchls` and `benchscan`. Upgrades verify the
old installation receipt, both forks, Finder information and the recovery copy
before removal. A manually supplied copy matching the stock tool and its receipt
also qualifies. Changed and unreceipted copies stay in place. If an older
updater stops because a tool differs from its catalog, use the matching new
offline installer to preserve it and complete the upgrade.

## Repair and rollback

Keep a separate backup. Repair requires matching-version media. If installation
is interrupted, retain the kit and retry. For rollback, use **Recover Clarice**
with the matching files in `etc:clarice:Recovery Previous` inside the Data folder.
Keep that snapshot's helper and payload together. Never combine recovery files
from different generations. Uninstall defaults to app-only removal; deleting
Data requires a separate confirmation and removes user content.

## Editor and runtime limits

The standard kit includes BusyBox `vi` and `less`; it is not a complete Unix host. Pipelines
are sequential file-backed spools, not concurrent processes. Full PTY/job control
and Unix process isolation are unavailable. Large inputs depend on available heap
and disk space; do not equate a host test with hardware acceptance. Serial/Kermit
interoperability remains experimental. See [build instructions](README.md) and
[upstream notices](THIRD_PARTY.md).
