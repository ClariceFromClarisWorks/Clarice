# Install Clarice 0.9.0

Build 2026112107 includes Clarice, 59 standard utilities and the
recovery helper. The single installer contains everything you need.

## What you need

The target is a Macintosh SE with 4 MiB of RAM, System 6.0.8 and a
writable HFS disk. Allow room for the download, decoded installer,
temporary files and a backup. Under MultiFinder, Clarice requests a
768 KiB application partition. Finder alone can give it more memory.

## Install or upgrade

1. From the [0.9.0 release](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.0),
   download **Clarice-2107-Installer.bin** and **SHA256SUMS.txt**.
   Compare the installer's SHA-256 with the entry for that filename.
   Transfer the .bin file to the Macintosh in binary mode.
2. In an empty folder on the Macintosh, decode the file with a
   MacBinary II decoder. This gives you **Install Clarice**.
   There is no StuffIt archive to expand.
3. Quit Clarice. Open **Install Clarice** and check the locations.
   Normally Clarice goes at the top of the startup disk and Clarice
   Data goes in the System Folder. Both must be on the same HFS disk.
4. Keep the full backup selected for an upgrade. Choose
   **Install/Upgrade**, check the destinations and confirm. Leave the
   Mac running until Clarice confirms completion. Allow several
   minutes on an SE.

If decoding reports a checksum error, conflict or unsupported format,
stop and try a verified copy in a new folder. Do not reset the Mac
during installation.

## Keep your files safe

Keep existing locations when upgrading. Your preferences and files
stay in place. The full backup appears at the top of the disk as
**Clarice Backup** with a unique suffix. It includes the application,
data and saved locations when present. A failed backup may leave a
**Clarice Incomplete** folder. The installer stops before changing
the existing installation.

Clearing the backup checkbox requires confirmation. The installer
still prepares its normal rollback files. Keep an independent copy
of important files.

The installer now includes `macroman`, `rsrc`, `split` and `strings`.
Matching copies can stay in place. If a tool conflicts with an unmanaged
copy, keep the changed copy under a separate name before retrying.
Upgrades may retire verified stock copies of wc-sbase, tr-sbase,
sort-sbase, benchls and benchscan, including identical manual copies
with matching installation records.
Changed or unrecorded copies are preserved.

## Check your installation

At the Clarice prompt, type these commands one at a time.

```sh
clarice --version
clarice info
clarice list
clarice verify
help commands
```

Check for build **2026112107**. Finder can keep showing older icons
after an upgrade. Use **About Clarice** or `clarice --version` to
identify the application.

`clarice list` shows recorded versions. `clarice verify` checks the size
and CRC of each managed tool's data fork. The application record has a
build number but no installed fork checksums. This incomplete check
returns 1 even when all tools match. Read the individual results before
deciding whether to repair.

Services stay off until started. HTTP, Telnet and FTP are unencrypted.
Use them only on trusted networks. See the
[networking and serial notes](README.md#networking-and-serial).

## Add one command

Use a compatible third-party CLX from a trusted source. For example,
to install a command named `mytool` from `/tmp`, run

```sh
clarice check /tmp/mytool
clarice install /tmp/mytool mytool
mytool --help
```

Checking a CLX does not run it or authenticate its author. Installation
keeps existing files. Use `clarice replace FILE NAME` or
`clarice repair NAME DIRECTORY` for an intentional replacement.
Use `clarice recover NAME` to restore its saved copy. The older
`appinstall` command remains available.

## Update from a configured repository

For a normal upgrade use Install Clarice. If you have a compatible
repository configured, preview it with `clarice update --check`.
Use `clarice update` to review and accept an upgrade. Keep the previous
recovery package. The update tar file is for a configured repository.
Use the MacBinary installer for a standalone installation.

## If an upgrade stops

Keep the matching kit and retry. A reset may leave a Clarice Kit
folder beside the installer. Use the same version's installer for
a repair. For rollback, use **Recover Clarice** with the matching
files in **etc:clarice:Recovery Previous** inside Clarice Data.
Keep the helper with its own files. Never mix recovery generations.

**Uninstall** removes the application by default. Removing Clarice
Data needs a separate confirmation and deletes user files.
