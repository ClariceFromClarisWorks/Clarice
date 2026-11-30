Clarice 0.6.0 installer - build 2026111986
======================================

Use an existing System 6.0.8 HFS installation on a supported 68000 Macintosh
with 4 MiB RAM. The validated hardware is a stock 8 MHz Macintosh SE.
Core retains its 768 KiB minimum/preferred application partition.
The complete kit contains Core, Install Clarice, Recover Clarice, Release,
all 50 managed utilities and licence notices. No network is needed to install.

On the Macintosh, expand Clarice-1986-Installer.sit.bin with a compatible
StuffIt extractor. Keep the complete folder together. The three applications
are already decoded with both forks and Finder identities intact.
Quit the current Clarice and open Install Clarice. Choose Install/Upgrade,
retain existing Core/Data locations, and allow several minutes to complete.
The installer preserves user files and preferences. Do not delete Clarice Data.

The maintainer ZIP carries the same three applications in MacBinary format.
If using that format, transfer the entire folder in binary mode to writable HFS,
decode all three .bin files with a MacBinary-aware tool, and retain both forks.
Their Finder names must be Clarice, Install Clarice and Recover Clarice.
Do not open the enclosed Core as a substitute for installation.

Defaults are Core at the startup volume root and Clarice Data in the System
Folder. Alternative Core/Data destinations must be on the same HFS volume.
Repair needs matching-version media. Uninstall defaults to app-only removal;
full Data deletion requires a separate confirmation. Keep a separate backup.
If interrupted, retain the kit and retry. For rollback, use Recover Clarice
inside the installed Data folder's etc:clarice:Recovery Previous snapshot;
keep that snapshot's helper and files together.

The separate update .tar has the existing Core/Release/Utilities USTAR layout.
It is machine-readable input, not a Finder app or an updater index. See INSTALL.md
for configured updater and recovery instructions; publishing this GitHub release does
not change its activated development generation or erase older recoveries.

Telnetd is a separate optional package, disabled by default. Read its instructions
and password/unencrypted-transport limitations before installing or enabling it.
See Release Notes.txt and Third Party.txt for limitations and source attribution.
Matching source: @SOURCE_ARCHIVE@ (keep available alongside the binaries).
