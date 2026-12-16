# Install Clarice

Public build 2026112112 (0.9.1) includes Clarice, 59 standard utilities and the
recovery helper. The single installer contains everything you need.

## What you need

The target is a Macintosh SE with 4 MiB of RAM, System 6.0.8 and a
writable HFS disk. Allow room for the download, decoded installer,
temporary files and a backup. Under MultiFinder, Clarice requests a
768 KiB application partition. Finder alone can give it more memory.

A clean install worked in Snow with a 32 MiB startup disk and a separate
32 MiB transfer disk. Smaller disks may work. Allow about 2.7 MiB each
for the download and decoded installer. The installer needs space on its
own writable disk for a temporary folder beside it. An upgrade also needs
space on the startup disk for a copy of your existing installation and data.

## Install or upgrade

1. From the [0.9.1 release](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.1),
   download **Clarice-2112-Installer.bin** and **SHA256SUMS.txt**.
   Compare the installer's SHA-256 with the entry for that filename.
   If the Mac has a MacBinary II decoder, transfer the .bin file in
   binary mode. Otherwise, follow the [HFS image example](#decode-while-copying-to-an-hfs-image)
   below and continue at step 3.
2. In an empty folder on the Macintosh, decode the file with a
   MacBinary II decoder. This gives you **Install Clarice**.
   There is no StuffIt archive to expand.
3. Quit Clarice. Open **Install Clarice** and check the locations.
   Normally Clarice goes at the top of the startup disk and Clarice
   Data goes in the System Folder. Both must be on the same HFS disk.
4. Keep the full backup selected for an upgrade. Choose
   **Install/Upgrade** after checking the destinations. A clean install
   can start immediately. Confirm any prompts that appear. Leave the
   Mac running until Clarice confirms completion. Allow several
   minutes on an SE. Clarice opens automatically after installation.

If decoding reports a checksum error, conflict or unsupported format,
stop and try a verified copy in a new folder. Do not reset the Mac
during installation.

### Decode while copying to an HFS image

For example, on a host with hfsutils, use a writable copy of an HFS
transfer image named `Exchange.hda`. Quit the emulator and unmount the
image on the host first. Check that `hmount` shows the intended volume.
Use a new folder and stop on errors.

```sh
hmount Exchange.hda
hmkdir :Setup
hcopy -m Clarice-2112-Installer.bin :Setup:
hls -l :Setup
humount
```

The listing should show **Install Clarice**, type/creator `APPL/CLIN`,
with both forks nonempty. Open the image on the Macintosh and continue
at step 3. Copy the decoded application only by a method that preserves
both forks. With another build, substitute its actual installer filename.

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

For the public 0.9.1 installer, check for build **2026112112**.
For a development kit, compare with its supplied build number. Finder
can keep showing older icons after an upgrade. Use **About Clarice** or
`clarice --version` to identify the application.

`clarice list` shows recorded versions. `clarice verify` checks the size
and CRC of each managed tool's data fork. The application record has a
build number but no installed fork checksums. This incomplete check
returns 1 even when all tools match. Read the individual results before
deciding whether to repair. On a small screen, use
`clarice verify > Check` with a new filename, then `less Check`. Press
`q` to quit. Save Transcript keeps only the retained scrollback.

If Finder shows an old name or icon, close and reopen the folder.
To read a text file inside Clarice, use `less` followed by its path.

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

When upgrading from 0.9.0 with `clarice update`, allow an extra 1 MiB
of temporary disk space for Finder registration. Clarice can restart
twice. Wait for the update to finish before quitting. You can then
double-click a Clarice text document in Finder without reopening
Clarice first. If registration was interrupted, free space if needed
and run `clarice update --finish` in the upgraded application.

## If an upgrade stops

Keep the matching kit and retry. A reset may leave a Clarice Kit
folder beside the installer. Use the same version's installer for
a repair. For rollback, use **Recover Clarice** with the matching
files in **etc:clarice:Recovery Previous** inside Clarice Data.
Keep the helper with its own files. Never mix recovery generations.

**Uninstall** removes the application by default. Removing Clarice
Data needs a separate confirmation and deletes user files.
