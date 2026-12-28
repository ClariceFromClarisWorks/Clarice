# Install Clarice

Clarice 0.9.5 (build 2026112212) includes 86 external tools, all three
helpers and recovery support. The commands `cat`, `cp`, `ls`, `mv` and `rm` run
inside Clarice. Their usual `/bin` paths still work in commands.
The installed `ftp` tool also provides `ftpget` and `ftpput`.
You do not need to install any of these commands separately.

This release adds `diff`, `patch`, `base64`, `uuencode`, `uudecode`,
`comm`, `paste`, `fold`, `expand`, `unexpand`, `nl`, `rev`, `seq`, `expr`, `dc`,
`cal`, `xxd`, `vis`, `unvis`, `ed`, `sponge`, `join` and `tar` to the standard install.

The installer places `ArchiveWorker`, `ArchiveWorker1M` and `AwkWorker` in
`/etc/clarice`. MultiFinder can open an archive helper when needed. Only
`awk --worker` requests the AWK helper. Finder alone runs these tools
locally. Keep all three helpers in place. If a different file already uses one of
those names, preserve it elsewhere and retry the installation.

## What you need

The target is a Macintosh SE with 4 MiB of RAM, System 6.0.8 and a
writable HFS disk. Allow room for the download, decoded installer,
temporary files and a backup. Under MultiFinder, Clarice requests a
768 KiB application partition. Finder alone can give it more memory.

A clean install worked in Snow with a 32 MiB startup disk and a separate
32 MiB transfer disk. Smaller disks may work. Allow about 4.3 MiB for the
MacBinary file and another 4.3 MiB for the decoded installer. Allow
additional space for any compressed download.

When you run the installer on HFS, it creates a temporary folder
beside itself. On the Basilisk II Unix share, it uses the selected
Core disk for temporary files. Allow about 4 MiB for the unpacked kit,
plus space for the installed files and any backup. If the shared folder
loses Macintosh resource forks, transfer the original download onto HFS
and decode it there.

## Install or upgrade

1. Transfer **Clarice-2212-Installer.bin** in binary mode to an empty
   folder on a writable HFS disk. If you received a StuffIt wrapper,
   expand it first using **File > Expand** in StuffIt Expander.
2. If **Install Clarice** has appeared, continue to step 3. If you see
   the `.bin` file, decode it as MacBinary II. If the Mac has no decoder,
   follow the [HFS image example](#decode-while-copying-to-an-hfs-image)
   below with the direct download.
3. Quit Clarice. Open **Install Clarice** and check the locations.
   Normally Clarice goes at the top of the startup disk and Clarice
   Data goes in the System Folder. Both must be on the same HFS disk.
4. Follow the guided installer. Allow several minutes on a Macintosh SE.
   Leave the Mac running until installation completes.

### Guided installation

- **Install** sets up Clarice and all standard tools. Use **Change...**
  to choose different folders when available.
- **Upgrade** shows the installed and new builds. It keeps the existing
  locations. **Repair** appears only with a matching build and restores
  missing or changed standard tools.
- Keep **Back up all Clarice files first** selected. If you clear it,
  choose **Go Back** to restore the default or click **Skip Backup** to
  proceed without a full copy. Pressing Return goes back.

The installer checks available space before copying. A full backup may
need more room, depending on your files. Moving stripes mean work is
underway. The tool count shows how many standard tools have been checked.
Choose **Cancel**, press Command-period or press Escape to stop at a safe
point. Cancellation is disabled during final activation. Keep completed
files and recovery copies, then run the same installer again to continue.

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
hcopy -m Clarice-2212-Installer.bin :Setup:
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

Check for build **2026112212** in Clarice 0.9.5. On a complete
installation, expect `Tools passed: 86 of 86` and `Core: verified`.
Finder
can keep showing older icons after an upgrade. Use **About Clarice** or
`clarice --version` to identify the application.

`clarice list` shows recorded versions. `clarice verify` checks the size
and CRC of each managed tool's data fork. When this installer copies
Clarice it records a check for both application forks. Verification
also checks the build, Finder type and creator. System-owned resource
header bytes are excluded after the layout check. A retained application
can lack a receipt. An incomplete check or mismatch returns 1 even when
all tools match. Read the individual results before
deciding whether to repair. On a small screen, use
`clarice verify > Check` with a new filename, then `less Check`. Press
`q` to quit. Save Transcript keeps only the retained scrollback.

Try the [offline check](README.md#check-your-mac-offline) with disposable
files. If installation or a command fails, [report a problem](README.md#report-a-problem)
using only the relevant details.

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

Use Install Clarice for a complete upgrade to 0.9.5. A repository update
does not install the two native archive helpers. If you have a compatible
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

Choose **Remove...**, check the paths and click **Remove** to confirm.
By default this removes only the application. Leave the data option unchecked
to keep your documents, preferences and recovery files. Selecting it
also deletes Clarice Data, including `/home`.
