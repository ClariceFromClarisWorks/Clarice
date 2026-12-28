# Clarice

**Clarice is a Unix-like command-line environment for 68k Macs running
System 6 or System 7.** It runs as a native Macintosh application. You can
write shell scripts, pipe text between utilities, edit files in `vi` and
transfer them over a network or serial connection.

[Download v0.9.5](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.5) · [Installation](INSTALL.md) · [Why Clarice?](#why-i-built-clarice) · [Design FAQ](#why-clarice-works-this-way) · [Command inventory](#command-inventory) · [Build](#build-from-source) · [Porting](#developing-clarice-and-porting-commands) · [Releases](#release-registry)

## Why I built Clarice

I bought a few compact Macs and PowerBooks, all with something wrong with
them. I learnt to replace capacitors and track down faults on the boards.
Getting each Mac to boot again was a thrill. Then I wanted to sit down
and actually use it.

On an 8 MHz Mac, opening Finder window after Finder window just to reach
a file could take ages. I wanted to download an archive, work out why
Finder didn't recognise it and unpack it, all from the same prompt.

Today I can fetch a StuffIt archive over HTTP with `wget`. A quick
`ls -la` shows its Finder type and creator codes, file flags and the
sizes of both the data and resource forks. If the codes are missing,
I can restore them with `hfsattrib`. For formats that `macarchive`
supports, I can unpack the archive right there and open the files in Finder.

### How does Clarice compare to MacRelix, MacShell and MacMiNT?

- **MacRelix** can run both ends of a pipe at once. Clarice runs each
  stage in turn, so the next command waits for the previous one to finish.
- **MacShell** uses classic Mac paths such as `Archive:Weather:Readings`.
  Clarice gives the same file a Unix-style path, `/mnt/Archive/Weather/Readings`.
- **MacMiNT** runs shells such as `tcsh` on the MiNT kernel. Clarice runs
  directly as a Macintosh application, with no Unix accounts or root user.

My priority is keeping everyday commands responsive on an **8 MHz
Macintosh SE with 4 MiB of RAM, System 6.0.8 and HFS**. The shell and
utilities run locally, even on a standalone Mac. Under MultiFinder, Core
and the active utility share a 768 KiB application partition. With Finder
alone, Clarice can use more memory.

## Getting started

**Clarice 0.9.5** (build 2026112212) has
**86 standard utilities plus shell built-ins**. The
[MacBinary installer](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.9.5/Clarice-2212-Installer.bin)
contains the full collection, including `vi`, `macarchive` and the
FTP, Telnet and serial servers. Services start disabled.

**Quit** is the last item in the File menu. Open **File > Preferences**
for Terminal, Shell and Services. In **About Clarice**, click the credits
or press Space to pause and scroll back. Repeat to resume the roll.

When two mounted disks share a name prefix, press Tab again to cycle
through them. For a disk named Macintosh SE/30, type
`cd '/mnt/Macintosh SE\/30'`. Older paths using `%2F` still work.
`df` keeps the columns aligned for drives numbered 10 and above.

If StuffIt hides the MacBinary file, download the
[StuffIt archive](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.9.5/Clarice-2212-Installer.sit)
that expands straight to **Install Clarice**. The [installation guide](INSTALL.md)
also covers the MacBinary file wrapped in StuffIt. If Expander 3.5.2
lists a StuffIt archive but does nothing, check its Finder type
`SIT!` and creator `SITx` on the Macintosh.

Use **Install Clarice** for a complete upgrade. The repository updater
does not install the archive or AWK helpers. Keep the full backup selected.

<p align="center">
  <img src="images/clarice-weather.png" width="512" alt="The Weather folder open in Finder above a dark Clarice window. grep finds rain at 10:00 and 12:00 in the Readings file.">
</p>

**When did it rain?** The screenshots use a disk called Archive.
To try the same example on your own Mac, run these commands one at a
time. If the folder already exists, choose a new name before continuing.

```sh
mkdir /home/Weather
cd /home/Weather
printf 'Time Temp Wind Conditions\n' > Readings
printf '06:00 11 4 Fog\n' >> Readings
printf '08:00 13 7 Cloudy\n' >> Readings
printf '10:00 15 14 Rain\n' >> Readings
printf '12:00 16 18 Rain\n' >> Readings
printf '14:00 19 10 Cloudy\n' >> Readings
printf '16:00 21 8 Clear\n' >> Readings
printf '18:00 17 5 Clear\n' >> Readings
grep -i rain Readings
```

You should see the 10:00 and 12:00 rows. The `Readings` document in
Finder is the same file that `grep` searches. With default installation
locations, look in **System Folder → Clarice Data → home → Weather**.

These three screenshots show a development build of Clarice running
under System 6.0.8 in Snow. The weather observations are fictional.

### Check your Mac offline

Use the Weather example above in a **new** folder. Stop on any error.
If `mkdir` reports that the name exists, choose another name such as
Weather2 in both commands. Never reuse an old folder for this test.
Run one line at a time and wait for the prompt. No network is needed.
Check the verification result before continuing to the report commands.

```sh
system-info
clarice verify
echo $?
grep -i rain Readings > Report
cat Report
```

Note the build, Mac, System, RAM and Finder mode. On a complete installation,
expect 86 of 86 tools for the 0.9.5 or 65 of 65 for 0.9.4,
a verified Core and status 0. Stop on 1 and note the first changed or missing item.
[Verification limits](INSTALL.md#check-your-installation) include missing
receipts on retained installations. Verification cannot test every command.
Reopening Report should show only the 10:00 and 12:00 rain observations.

Run this line and press **Command-period** while the rows repeat.

```sh
for n in 1 2 3 4 5 6 7 8; do cat Report; sleep 1; done
```

Run `echo $?` immediately. Expect 130 after interruption. If you missed
it, the loop stops on its own. Run `cat Report` again. Both rows should
still be there.

**Optional two-fork check.** Use the closed, decoded **Install Clarice**
application, not the .bin download. Allow 4 MiB free. The example assumes
the installer is at the top of a disk named Sys6Unix. Substitute its actual
path in both lines. In your new Weather folder, first check in Finder that
Sample does not exist. Decline any request to replace a file.

```sh
stat '/mnt/Sys6Unix/Install Clarice'
cp -p '/mnt/Sys6Unix/Install Clarice' Sample
echo $?
stat Sample
```

Expect status 0 and matching nonzero data and resource lengths, type
APPL and creator CLIN. These fields alone cannot prove identical content.
`cmp` normally compares only data forks. Do not launch Sample. Quit
Clarice and use Finder to trash only the test folder you just created,
including Sample. Leave the original installer alone.

| Build | Mac and System | RAM and desktop | Evidence |
| --- | --- | --- | --- |
| 2177 development | Snow SE, 68000, 6.0.8 | 4 MiB, Finder and MultiFinder (768 KiB) | Offline checks, 512 × 342 |
| 2177 development | Physical SE, SE/30 and PowerBook 180 | Any | Walkthrough untested |

If something differs, [report a problem](#report-a-problem).

## Why Clarice works this way

### Where is `/` in Finder?

The root directory, `/`, is **Clarice Data**. With the default
installation, `/home/Weather/Readings` and **System Folder → Clarice Data
→ home → Weather → Readings** name the same HFS document. Open it from
Finder or the shell and you see the same contents. A script can use
`/home` even when the startup disk has a different name.

### Can I reach the rest of the disk?

Yes. Try `ls /mnt` to see mounted volumes. On a disk named Sys6Unix,
`ls '/mnt/Sys6Unix'` and `ls 'native:Sys6Unix:'` list the same top folder.
Quote names with spaces. For a disk named **Macintosh SE/30**, type
`cd '/mnt/Macintosh SE\/30'`. For a file named **a/b**, use `cat 'a%2Fb'`.
The unescaped `a/b` means the file **b** in folder **a**.

**Changes outside Clarice Data affect real files too.** `rm` bypasses
the Trash. The `mount` command lists volumes the Mac has already mounted.
Open a disk image with a Macintosh disk utility first.

### Am I logged in as root?

Clarice has no Unix accounts and no root superuser. Everyone using
this installation shares `/home`. A locked file or write-protected disk
can prevent changes. A password can limit access to a
remote service. It doesn’t give the caller a private home or ownership
of the files they create.

### How can an application be zero bytes long?

`wc -c` counts the data fork. An application can keep its code in the
resource fork and leave the data fork empty. Use `ls -l` to see both
lengths and the Finder type and creator. Use `cp` to copy both forks
and those Finder codes. A pipeline like `cat Readings | grep -i rain`
carries only the data fork.

### Why does `/bin/ls` work if Finder shows no file called ls?

Keeping commonly used commands in Core saves repeated disk reads.
Try these commands to see where they come from.

| Command | What it shows |
| --- | --- |
| `ls /bin` | Files in the installation’s bin folder |
| `ls /builtin` | Names the shell implements itself |
| `help commands` | Built-ins and installed tools together |
| `type ls` | Which implementation the shell selects |

In 0.9.4, `cat`, `cp` and `ls` can run from Core when their usual files
in `/bin` are absent. The 0.9.5 adds `mv` and `rm`.
A replacement in `/bin` takes precedence. Even a dangling link occupies
that name, so the command can fail until the link is fixed.

Why not put a symbolic link there? A Clarice link names a file or
folder. `/builtin/ls` tells the shell to run its own `ls` directly.
There’s no HFS file there for a link to open. Similarly, `/dev/tty`
refers to the terminal.

### Why share 768 KiB when my Mac has 4 MiB?

MultiFinder needs room for the System, Finder and other applications.
Clarice shares its 768 KiB partition between the shell, scrollback
and active tool. It loads tools as needed and runs pipeline stages one
at a time. With Finder alone, Clarice can use more of the available RAM.
Try `free` to see how much is left and the largest block available.

### Do I need TCP/IP?

You can edit files, run scripts and try the Weather example offline.
Network tools such as `ftp` and `telnet` use the Mac’s installed TCP/IP
software through the MacTCP interface. Configure it in the Mac’s control
panel. `ipconfig` reports the address and mask, and `ipconfig -v` adds
driver details where available. Neither command changes the settings.

## What carries over from Unix?

```sh
tail -n +2 Readings | awk '{print $4}' | sort | uniq -c
```

Skip the heading, pick out the weather condition and count how often
each one occurs. As in `sh`, stderr stays on the terminal and `$?` normally
reports the status of `uniq`. Two differences matter here.

- **Each stage finishes before the next starts.** Clarice stores
  intermediate output in temporary files on HFS.
- **The input and output are data forks.** Neither the resource fork nor
  the Finder type and creator enter the pipeline.

| Area | Supported | Where Unix assumptions break |
| --- | --- | --- |
| [Shell](#shell-and-execution-model) | Scripts, functions, expansions, compound commands, redirection and finite pipelines | No `fork`/`exec` process model, background jobs, signals or concurrent pipe readers |
| [Filesystem](#hfs-and-the-unix-namespace) | Slash paths, globbing, symlinks, recursive traversal and cross-volume copies and moves | HFS case folding, two forks, Finder metadata, no Unix owners or mode bits |
| [Userland](#standard-utilities) | Ports from sbase, BusyBox, NetBSD and One True Awk alongside native Macintosh commands | Options vary by port. A familiar command name doesn't imply GNU extensions |
| [Terminal](#terminal-and-sessions) | Local line editing, history, completion, scrollback, `vi`, pagers and remote shells | One command executor shared by local and remote sessions, no general Unix PTY layer |
| [Networking](#networking-and-serial) | IPv4, ICMP, HTTP, FTP, Telnet, serial and Kermit | MacTCP, plaintext protocols, no SSH or HTTPS |

## Shell and execution model

Clarice uses the [mrsh parser](THIRD_PARTY.md) and its own [executor](src/sh.inc).
Built-ins run in Core. External commands are relocatable 68000 modules
[loaded on demand](src/module.inc) from CLX files. A subshell can have
its own variables and working directory. Every module shares Core's
address space, runtime and access to the Macintosh filesystem.

| Facility | Behaviour |
| --- | --- |
| Shell language | Quoting, pathname and parameter expansion, command substitution, arithmetic, functions, `if`, `case`, loops, groups, `&&`, `\|\|` and here-documents |
| Environment | `sh file`, `sh -s` and `sh -c` inherit exports. `. file` runs in the current scope and takes an explicit path. Parenthesised groups restore shell state. Execution depth is limited to 16, sourced files to eight levels |
| Lookup | `type -a` reports matches in resolution order. `which` reports the selected command path on `PATH`. `command` bypasses functions. `builtin echo` and `/builtin/echo` select the built-in even if `/bin/echo` exists |
| Streams | Descriptors 0 through 9 support redirection, duplication and closure. Copies share a file mark. Use `exec 3>log` to keep a redirection in this script or command list. Order matters for `2>&1 >file` versus `>file 2>&1`. Pipes preserve binary data including NUL |
| Pipeline scope | `read x <file` changes the current shell. `echo value \| read x` leaves the caller's `x` unchanged. `false \| true` returns 0 |
| Tests | String and signed 32-bit integer comparisons, file types, links, timestamps and HFS identity. Use `test -t FD` for terminal streams. `-r` and `-w` use local HFS metadata and lock flags. Unix permissions are unavailable |
| Interrupts | Control-C and Command-period request cooperative cancellation. Scripts can trap local `INT` and shell `EXIT`. An ordinary child status of 130 does not trigger an interrupt. There is no job control |
| Timing and memory | `time` measures elapsed time including loading, in 1/60-second ticks. `status runtime` reports the last CLX run. `free` reports the application heap and largest free block, including its own image |

Two consequences for existing scripts are particularly easy to miss.

- `tail -f log | grep error` cannot display live matches. The consumer
  starts only after the producer exits. A middle stage can require
  enough space in `/tmp` for both its input and its output.
- `set -e` stops a script on an unhandled failure. Conditions, negation
  and non-final commands in `&&` and `||` lists can fail safely. A pipeline
  reports its final stage. Use `set -C` to protect an existing file from `>`.
  `>|` explicitly permits replacement and `>>` still appends.
  `set -x` traces expanded commands to stderr and can reveal private data.

For short options use `getopts`. Protect shell variables with `readonly`.
`sh -s -- arg <script` reads commands from stdin up to EOF, one complete
command at a time. A `read` in that script can consume the next record.
`eval` parses trusted arguments in the same shell under the usual nesting
limits. `exec` accepts redirections only. Each command supports up to 16
redirections including eight here-documents. Use `help NAME` for examples.

Clarice has no process ID. `$$` expands to an empty string, so a name
like `report.$$` would be the same on every run. Use `mktemp` to create a
new file and stop if creation fails. Quote the path and remove it after use.

```sh
tmp=$(mktemp /tmp/report.XXXXXX) || exit 1
echo ready >"$tmp"
cat "$tmp"
rm "$tmp"
```

### Run a larger AWK job under MultiFinder

Plain `awk` and executable AWK scripts run locally. For a job that builds
large arrays, request a separate 1536 KiB partition explicitly.

```sh
awk --worker -f report.awk records.txt
```

Put `--worker` first. Launching a second application takes extra time.
Use the local MultiFinder console with the matching installed worker.
Finder alone, remote sessions and insufficient memory cannot use it.
A failed job is never retried automatically. Check output files before
trying again, especially if the program writes files itself.

The job uses one temporary HFS exchange in `/etc/clarice`. It contains
arguments and exported variables (16 KiB combined) and buffers stream
data. The worker accepts up to 128 arguments including the program name.
Keep the data folder private. If an interrupted session leaves `AWK Exchange`
behind, quit both applications before removing that file.

### Run an AWK script directly

Start the file with exactly `#!/bin/awk -f` on its own line. Use LF or CRLF
line endings. With classic Mac CR-only text, AWK can treat the program as
one long comment, so direct execution rejects a CR-only first line.

```awk
#!/bin/awk -f
{ print $2, $1 }
```

Save this as `swap`. Try `echo one two | ./swap` or `./swap 'my input'`.
Clarice passes the script path and arguments directly to the installed
`/bin/awk`, as in `/bin/awk -f ./swap 'my input'`. Normal shell quoting
applies. Use a directory in `PATH` to run it by name. Other interpreter
paths and extra flags on the first line are unsupported. Shell scripts
can still use `#!/bin/sh`, `#!/usr/bin/sh` or a plain `.sh` file.

### Macintosh dialogs in scripts

In a script run from the local Clarice window, ask before choosing a file
and quote the returned path so spaces stay intact.

```sh
confirm "Check an archive?" || exit 1
archive=$(choose "Choose an archive") || exit 1
macarchive test "$archive"
```

`prompt "Report name"` prints one visible line of text. Never use it for
passwords. Each dialog returns 0 for OK, 1 for Cancel and 2 for an error.
Cancel produces no output. Dialogs need interactive input in the foreground.
They are unavailable during startup, over a remote session or with redirected
input.

## HFS and the Unix namespace

[Clarice paths](src/namespace.inc) map to native HFS catalog entries.
Clarice uses the Macintosh File Manager to handle both forks and Finder
metadata. A Unix-style byte stream normally carries just the data fork.

`/home`, `/bin`, `/etc` and `/tmp` are directories in **Clarice Data**.
`/mnt` exposes the volumes mounted in Finder, including the startup disk.
Scripts can reach files outside Clarice Data through `/mnt`.

To read a file’s resource fork as raw bytes, append `/..namedfork/rsrc`.
Try `cksum MyApp/..namedfork/rsrc` or `wc -c <MyApp/..namedfork/rsrc`.
This input-only form includes the system header. Ordinary reads still use
the data fork. Use `rsrc` to inspect individual resources. A real folder
named `..namedfork` inside a directory keeps its ordinary HFS meaning.

### System facts

Use `ls /sys/mac`, `ls /sys/clarice` and `ls /sys/volumes` to discover
read-only values. For example, `cat /sys/mac/model` prints the model and
`cat /sys/clarice/heap-largest` shows the largest free heap block at open.
Try `cat "/sys/volumes/Macintosh HD/free"` with your own volume name.

Use absolute paths. The requested partition comes from the application’s
SIZE resource. The actual partition can be unavailable. Volume labels use
the same escapes as `/mnt`. Drive numbers can change when media changes.
A real `sys` entry in Clarice Data takes precedence over this view.

You can browse and copy the active **Clarice Data** folder through `/mnt`.
`rm`, `rmdir` and `mv` refuse to remove, move or rename that folder or
any folder containing it. Files inside it remain editable and deletable.

<p align="center">
  <img src="images/clarice-hfs.png" width="512" alt="The light terminal shows separate listings for the Clarice application at the root of Macintosh HD and the contents of /mnt/Archive/Weather.">
</p>

Clarice normally installs at the root of the startup disk, **Macintosh HD**
in this example. The weather files are on a second disk, **Archive**.
To try this with the files you created, use `/home/Weather` in place
of `/mnt/Archive/Weather` and substitute your startup disk name.

```sh
cd "/mnt/Macintosh HD"
ls -la --legend Clarice /mnt/Archive/Weather
```

If the disks **Macintosh SE** and **Macintosh SE/30** are both mounted,
type `cd /mnt/Mac` and press Tab again to cycle through the matches. To
enter the second disk by hand, use `cd '/mnt/Macintosh SE\/30'`. The
quotes keep the backslash in the disk name. Without quotes, type
`cd /mnt/Macintosh\ SE\\/30`. The older `%2F` spelling still works.
The command `cd '/mnt/Macintosh SE/30'` opens the folder **30** on
**Macintosh SE**. A literal backslash in a disk name is written as `%5C`.

In this screenshot, the application (`APPL`) has 514,644 bytes in its
resource fork and an empty data fork. The `Readings` document (`TEXT`)
has 339 bytes in its data fork and an empty resource fork. Both carry
the Finder creator code `CLRC`, which identifies Clarice.

Try `find /home -ftype TEXT -creator CLRC` to find Clarice text files.
Finder codes are case-sensitive. Quote codes containing spaces.
Use `-hasrsrc` for nonempty resource forks, `-locked` for locked files
and `-invisible` for files or folders hidden by Finder. A leading dot
alone does not set that flag.

| Unix concept | Macintosh semantics |
| --- | --- |
| Pathnames | `/mnt/My Disk/Read Me` and `native:My Disk:Read Me` address the same file. HFS preserves case but folds it on lookup. File and folder names are limited to 31 bytes. In a mounted disk name, a literal slash appears as `\/`. The escapes `%2F` and `%25` still represent slash and percent in path components |
| File identity | `test a -ef b` compares volume and file ID. `ln -s` creates Clarice symbolic links. Hard links are unavailable and Finder aliases use a different format |
| File size | `ls -l` shows both fork lengths, type and creator. `du` counts disk allocation for both forks. `test -s`, `wc`, `cmp` and `cksum` see the data fork only |
| Metadata | Finder locks, invisibility, type and creator have their own semantics. Dot names and Finder invisibility are independent. `touch` sets modification time. HFS has no Unix access time |
| Copy and move | `cp` and `mv` carry both forks, type and creator across volumes. `cp -p` also preserves file dates and lock state. Cross-volume directory moves require a fresh destination. After an interrupted move, check both locations |
| Writes | `>` truncates the data fork. `>>` seeks to the end at open time, with no atomic append guarantee across writers. `rm` bypasses the Trash |
| Finder integration | `open` identifies the application by creator or explicit `-a`. Under Finder alone the handoff closes Clarice. Under MultiFinder it can remain open |

A resource-only application and an empty file can compare equal with
`cmp`. `rsrc` enumerates resources by type and ID or writes
a selected payload to stdout. `macarchive encode` wraps both forks and Finder
information in MacBinary II for a byte-stream transfer.

### Volumes and devices

- `mount` lists mounted volumes. It cannot attach a disk image. `df` maps
  mount points to logical drives. `lsblk` includes empty drives. Several
  `/dev/drive.N` entries can belong to one physical disk. Numbers can be
  reused after a media change.
- `umount` detaches an HFS volume by path or logical drive. `eject`
  unmounts and physically ejects a supported Apple HFS floppy in one
  operation. Whole SCSI targets are unsupported. A failed eject can leave
  unmounted media in the drive. After reinsertion, check `mount` before
  accessing the disk. A write-protected floppy may fail to reappear.
- `lsdrivers` now shows driver functions, open state, devices and
  volume labels. One driver can appear on several lines. `unknown`
  means the records could not confirm a mapping. Use `lsdrivers -v`
  for signed references and device paths. For scripts that expect the
  former four columns, use `lsdrivers --raw`.
- `lsscsi` reports driver registrations passively. An unlisted ID may
  still be occupied. `lsscsi --inquiry ID` actively addresses one target
  (0–6). **Save work first. An unresponsive target can freeze the Mac
  and block disk access even after a timeout.**
- `/dev/stdin`, `/dev/stdout` and `/dev/stderr` follow redirection.
  `/dev/tty` refers to the controlling terminal. `/dev/null` and `/dev/zero`
  are streams. A listed drive, ADB or sound entry can be informational
  only. `ls -l`, `test -e` and `test -c` can disagree on these entries.

### Archive formats

Use `macarchive list INPUT` to see names. A partial listing can precede
an error. Use `macarchive test INPUT` to decode both forks and check
available checksums without extracting files. MacBinary protects only its
header, so damaged payload bytes can go undetected. A successful test
cannot predict destination conflicts or available disk space.
Use `macarchive extract INPUT NEW-FOLDER` for a single unencrypted volume.
System 6 can update reserved resource-header bytes
on extraction, and Clarice clears the Finder initialisation bit on new
applications so Finder can register them.

| Format | Supported subset |
| --- | --- |
| StuffIt | v1 stored or LZW, v2 method 13 with a 22-byte header, v5 stored or non-randomised Arsenic |
| Compact Pro | Flat archives using RLE or LZH with RLE |
| BinHex 4 | Single-file decoding |
| MacBinary | II, III and CRC-checked Retro68 decoding, II encoding. A `.sit.bin` has two layers |

### Automatic extraction under MultiFinder

`macarchive extract INPUT NEW-FOLDER` uses its own readers under
Finder alone. Under MultiFinder it can send the decoding work to a separate
background application. Clarice keeps its 768 KiB partition and owns the
destination files. The shell waits while other applications can run.

The 0.9.5 installer places the matching applications at `/etc/clarice/ArchiveWorker`
(512 KiB) and `/etc/clarice/ArchiveWorker1M` (1 MiB). Automatic extraction
uses only those locations. Keep the directory writable and allow one job
at a time. Neither helper stays resident between commands.

| Input | Automatic choice |
| --- | --- |
| MacBinary, stored or LZW StuffIt, StuffIt 5 | Local reader |
| Flat Compact Pro with LZH | 512 KiB from 10 KiB expanded, averaging at least 4 KiB per file |
| Classic StuffIt with method 13 | 512 KiB from 72 KiB expanded, averaging at least 16 KiB per file |
| BinHex 4 | 512 KiB from 208 KiB encoded |
| ZIP, gzip, tar and other helper formats | Normally 512 KiB |
| ShrinkIt (NuFX) | 1 MiB for BZip2 threads over 32 KiB expanded, BZip2 disk images, wrappers or uncertain record sizes. Otherwise 512 KiB |

The size check is bounded. It inspects up to 64 StuffIt headers or one
4 KiB Compact Pro directory and recognises a BinHex banner in the first
1 KiB. Small archives in these formats stay local. Unsupported combinations
can fail. Missing helpers leave the local readers available.
A missing required helper or a job too large for its partition fails
without retrying a partially extracted archive.

Interactive extraction shows progress and decoded bytes. Command-period
cancels. Scripts and redirected commands do not get a progress bar.
Listing and testing use the local readers unless you specify a helper.
You can also choose a trusted application explicitly for extraction.

```sh
macarchive extract tools.zip Tools
macarchive --worker /etc/clarice/ArchiveWorker list tools.zip
macarchive --worker /etc/clarice/ArchiveWorker test tools.zip
macarchive --worker /etc/clarice/ArchiveWorker1M extract disk.shk Disk
```

The helpers use [MacExtract](src/ports/macarchive/UPSTREAM.md#archiveworker-for-multifinder)
for single-volume archives. Use the ordinary command for StuffIt 5 and
encoding. Extract one layer at a time. Encrypted archives, split sets and
SpaceSaver are unsupported. Extraction refuses unsafe paths, unrepresentable
names and overwrite conflicts. It does not restore desktop comments, window
layout or locked state.

Two temporary files beside the helper carry the request and up to 8 KiB
of decoded data at a time. Clarice stages output on the destination volume.
The worker bar tracks the current file where its size is known. Completion
follows the successful rename. If an interrupted job leaves exchange files,
check for a running helper before moving those files aside.

The standard build includes both applications and their notices. No separate
download is required. An existing matching helper is kept. If the installer
reports a different application at either location, preserve it elsewhere
before retrying. The installer will not replace an unknown copy.

### gzip transfers

The installer includes both `gzip` and `gunzip`. Use
`gunzip` or `gzip -d` to decompress a stream.

```sh
gzip -o notes.gz notes
gzip -t notes.gz
gunzip -o copy notes.gz
```

These commands keep the input. Use `-o` for a new destination. Without
it, output goes to stdout and a later error can leave partial output.
Use `-` or omit the input to read stdin. Decoding checks all concatenated
members, ignores embedded filenames and rejects trailing junk. Only the
data fork travels. For both forks and Finder information, create a
MacBinary file with `macarchive` before compression.


## Terminal and sessions

Use `[ -t 0 ]`, `[ -t 1 ]` and `[ -t 2 ]` to test stdin, stdout and
stderr after redirection. `tty` prints the logical stdin terminal name
(`local`, `telnet`, `serial` or `remote` for an unknown transport).
`tty -s` checks silently. For the controlling terminal, use
`tty </dev/tty` even when stdin comes from a file.

`stty size` prints rows then columns. It reads the current window or
reported peer dimensions, defaulting missing remote values to 24 rows
and 80 columns. Editors may use a smaller working area. This query
leaves input modes unchanged.

Use `stty -echo && read answer` for a hidden line of input. The mode
lasts through the current command or script and ends at the prompt.
`stty raw` delivers single keystrokes. `stty cooked` restores line
editing. `stty sane` and `reset` restore line editing and echo.
Ctrl-C still cancels, Ctrl-D signals EOF and Return gives a newline.
Modes require terminal input. A peer can still echo its own input.
Neither Telnet nor serial encrypts data.

`tput cols` and `tput lines` print the current dimensions. On a
terminal, `tput clear` clears the screen and `tput cup ROW COL` moves
the cursor using zero-based coordinates. The local transcript cannot
move back into previous rows. Remote positioning assumes a VT100-compatible
display. Redirected screen controls return 1 without writing escapes.

Scripts and exported environments get `TERM=clarice` in the local
window. Inbound Telnet and serial sessions default to `TERM=dumb`
because no terminal type is reported. `COLUMNS` and `LINES` follow
the current session even when a stream is redirected. The same size
defaults apply as for `stty size`. Explicit values, including empty
ones, take precedence. `unset`, `env -u` and `env -i` suppress these
defaults in their scope. Use `stty size </dev/tty` for the actual
dimensions regardless of overrides.

A new window defaults to 70 columns and 24 rows in Monaco 9. Saved
window sizes still take precedence. Local command output wraps at spaces
when possible. A word wider than the window continues on the next row.
These display breaks leave the text in pipes, files and transcripts intact.

The local terminal supports command and pathname completion, persistent
history, word editing, wrapped input, searchable scrollback, selection,
transcript saving and Macintosh Clipboard text. **File → Save Transcript**
writes only the lines still in scrollback. To keep the full output of a
long command, redirect it from the start, for example
`clarice verify > Check`. Use a new filename to avoid replacing a file.

Use **Edit → Find** (Command-F) to search the transcript and
**Find Again** (Command-G) to repeat the search. Escape or Command-period
dismisses Find without changing the search. Checkmarks in **View** show
whether **Reverse Colours** and **Fill Screen** are on. Choose **Fill Screen**
again to restore the previous window size.

**File → Cancel Command** (Command-period) interrupts a running command.
**Quit** (Command-Q) is the last item in **File**.

Fonts, geometry, prompt,
startup directory, colour and Control-key substitution are configurable.
`pbpaste` supplies text with LF line endings. `pbcopy` expects MacRoman.

<p align="center">
  <img src="images/clarice-vi.png" width="512" alt="BusyBox vi editing the Daily shell script in Clarice. It counts weather conditions and finds the warmest reading.">
</p>

In `vi`, press `i` to insert text. Press Escape or Control+[ to finish
inserting, then type `:wq` and press Return to save and quit. On keyboards
without Escape, use Option+[ when Option is set to act as Control.

Return to the example with `cd /home/Weather`, then use `vi Daily` to
save these two lines.

```sh
tail -n +2 "$1" | awk '{print $4}' | sort | uniq -c
tail -n +2 "$1" | sort -k2,2nr | head -1
```

Run `sh Daily Readings > Report` and `cat Report`. Expect two Clear,
two Cloudy, one Fog and two Rain observations, then the warmest reading,
`16:00 21 8 Clear`. You can drag the report onto the desktop.
Switch between the light and dark terminals shown here with
`prefs colours light` and `prefs colours dark`.

After installing 0.9.5, quit Clarice and double-click `Report` in Finder. Clarice opens a single text document in `less`. Press
`q` to return to the prompt. You can read a script this way without
running it. If Clarice is already running, use `less Report` or `vi Report`
from the file's folder.

A Telnet or serial login gets a separate working directory, prompt,
environment and streams. It shares the local filesystem and the single
command executor. Local input can queue during remote execution.
`exit` ends a remote shell or script. At the local interactive prompt it
quits the application. MultiFinder schedules Macintosh applications,
including Clarice, cooperatively.

## Networking and serial

Use `ipconfig` for the IPv4 address and mask. Add `-v` to see which
stack answers through `.IPP` and which Ethernet driver is open. The
MacTCP API version can differ from the control panel version. A loaded
copy of Open Transport or an open link driver alone cannot establish
the route taken by traffic. Unconfirmed providers appear as `unknown`.

| Interface | Scope and limits |
| --- | --- |
| MacTCP | IPv4 address and mask, DNS lookups and ICMP echo. Network configuration stays in the Macintosh control panel |
| HTTP | Downloads to new files, up to five redirects, no TLS or resume |
| FTP | Passive binary transfers. Downloads require new files. Uploads can overwrite or leave partial files. The server shares one directory with one client at a time and defaults to read-only |
| Telnet | Outbound VT100, dumb and line modes. The inbound shell supports authentication, command history, completion and remote `vi` with BINARY negotiation |
| Serial | Exclusive modem or printer port, 8N1 without flow control. Terminal and shell default to 57600 baud. Direct redirection to `/dev/tty.modem` or `/dev/tty.printer` uses 9600. AppleTalk must release the printer port. Disconnect detection is limited |
| Kermit | One binary data fork over serial or a supported remote session. Over Telnet the peer needs BINARY in both directions, CRC-16 and window 1. Outbound `telnet` is terminal-only |

**HTTP, FTP and Telnet are plaintext.** FTP and Telnet can expose
passwords. Services start disabled. `telnetd` and `seriald` share one
remote session slot managed by `remote`. Prefer the modem port for
serial use. Printer-port interoperability remains uncertain.

In **Preferences → Services → Telnet** or **Preferences → Services → FTP**, enter one IPv4
address such as `192.0.2.42` or a trusted network such as
`192.0.2.0/24`. The latter lets any computer on that network try to
sign in. Use the network address with a prefix from 1 to 32. A /32
allows one address. Both dialogs require a password. Telnet keeps its
saved settings across launches but starts disabled. Passwordless Telnet
requires one explicit address on the command line.

Use **Preferences → Services → FTP** to share an existing folder while you work.
Set a temporary password. The login is `clarice`.
The default control and passive data ports are 2121 and 2122. Transfers
pause during long foreground commands. Check `remote status` and stop
FTP in Preferences when finished. Settings last until stopped. You can
also run `ftpd` in the foreground. `remote off` stops all three services.

### Connecting two Clarice Macs

On the server, use `telnetd --preferences` or `ftpd --preferences` to
allow the client address, set a password and start the service. For FTP,
choose the folder to share. On the other Mac, replace `server` with the
server's name or IP address and use the port shown in Preferences.

| Service | Client command with initial Clarice port | Port if omitted | Disconnect |
| --- | --- | --- | --- |
| Telnet | `telnet server 2323` | 23 | Press Ctrl+] then q |
| FTP | `ftp clarice@server 2121` | 21 | Type `bye` or `quit` |

FTP accepts `ftp [user@]host [port]`. The default user is anonymous.
For a named user, enter the password at the hidden prompt. The network
connection still carries clear text. Never put a password in a command.

At the `ftp>` prompt, use `pwd`, `cd` and `ls` for the server. Use
`lpwd` and `lcd` for the local Mac. The shell keeps its working directory.
For example, to download a file into an existing folder, type these
commands one at a time.

```text
lcd /tmp
ls
get "Meeting notes"
bye
```

With one name, `get` and `put` use the last path component as the
destination. Choose a simple name up to 31 bytes or specify both names.
Downloads require a new file. For a one-name upload, Clarice checks the
remote name and asks before sending. An FTP server can still overwrite a
file. Use MacBinary to transfer both forks and Finder information.

Scripts can still use `ftp get server remote.bin /tmp/new.bin` and
`ftp put server /tmp/local.bin remote.bin`. Both use source first.
For named logins with redirected input, use `-u USER --password-stdin`
with the password on the first line. Subsequent lines are session
commands. Give both names for scripted uploads. Use `-P PORT` instead of
a positional port if preferred.

For one transfer, you can also use BusyBox operand order. The source
comes last. Both names run the installed `ftp` client.

```text
ftpget -P 2121 -u clarice server /tmp/copy.bin "Release notes.bin"
ftpput -P 2121 -u clarice server backup.bin /tmp/copy.bin
```

Omit the destination to use the last component of the source name.
Downloads need a new local file. An inferred upload requires terminal
confirmation and refuses a known collision. An explicit remote name
may overwrite a file if the server permits it. Use `--password-stdin`
for scripts. Clarice does not accept a password on the command line
or offer BusyBox resume mode. FTP sends passwords and files in clear text.

A background FTP transfer pauses while another command owns the
filesystem. It can resume when the command finishes, provided the other
client waits long enough. A stalled connection can still time out.

## Command inventory

`help builtins` and `help commands` describe the running installation.
Use `help NAME` for options, for example `help ls | more`. Some shell
built-ins treat `--help` as an ordinary argument. For commands outside the
standard set, `help NAME` shows the resolved path without running the
program. If you trust the program, try that path with `--help`.

Run `system-info` for the build, hardware, System, application switching
and network registration. It opens no connection and omits paths,
hostnames and IP addresses. Use `ipconfig -v` separately for connection
details. See [Report a problem](#report-a-problem) before sharing anything.

`clarice list` reports recorded versions. `clarice verify` checks the
managed utilities' data forks. For a Core copied by the current offline
installer it also checks the application build, Finder type and creator,
and both forks. A mismatch or an incomplete check returns 1. A retained
older installation can lack a fork receipt even if its version matches.

### Shell built-ins

The [Core registry](src/shell-builtins.h) counts callable names, including
punctuation and diagnostics. `/builtin` is a virtual directory.

In the 0.9.5, `cat`, `cp`, `ls`, `mv` and `rm` run in Core when lookup
reaches their former location in `/bin` and the file is absent. Existing
files and earlier entries on `PATH` take precedence. An explicit command
such as `/bin/cat message` still works. Use `type cat` to identify the
implementation, `command -v cat` to test availability, or `builtin cat`
to select the built-in directly. Directory listings, file tests and
`appinstall check FILE` operate on actual files. Use `checks` to check
the five built-ins and a sample of the installed CLX tools.

| Interface | Names |
| --- | --- |
| File operations | `cat` `cp` `ls` `mv` `rm` |
| Shell and scope | `sh` `.` `set` `shift` `env` `export` `unset` `readonly` |
| Script arguments, execution and cleanup | `getopts` `eval` `exec` `trap` |
| Flow and predicates | `test` `[` `true` `false` `:` `break` `continue` `return` `exit` |
| Standard I/O | `read` `printf` `echo` |
| Lookup and aliases | `help` `type` `which` `command` `builtin` `alias` `unalias` |
| Directory and terminal | `cd` `pwd` `history` `clear` `prefs` `tty` `stty` `tput` `reset` |
| Macintosh dialogs | `confirm` `prompt` `choose` |
| Finder, Clipboard and media | `open` `pbcopy` `pbpaste` `umount` `eject` |
| Installation and services | `clarice` `appinstall` `remote` |
| Timing and diagnostics | `system-info` `time` `status` `checks` `selftest` `scrollbench` |

`echo` has no option processing. `printf` supports integer formatting and
binary NUL, with 32-bit integers and no floating-point conversions.
`read` accepts LF or native CR record terminators and rejects embedded NUL.

### Standard utilities

The [installer manifest](src/standard-commands.inc) names the standard
CLX commands. Version 0.9.5 adds `diff`, `patch`, `base64`, `uuencode`,
`uudecode`, `comm`, `paste`, `fold`, `expand`, `unexpand`, `nl`, `rev`, `seq`,
`expr`, `dc`, `cal`, `xxd`, `vis`, `unvis`, `ed`, `sponge`, `join` and `tar` for a total of 86 external tools.
The 0.9.4 release installed 65. The two commands `mv` and `rm` have
moved into Core. The names `ftpget` and `ftpput` share the `ftp` file.
[Third-party notices](THIRD_PARTY.md) cover supporting libraries,
port-specific changes and licences.

| Files and devices | Origin | Capabilities and differences |
| --- | --- | --- |
| `ls` `file` | Clarice | HFS catalog data, fork lengths and Finder metadata. `file` supplements them with a 512-byte signature sample |
| `find` | Clarice | Paths, names, ages, sizes, grouping and depth controls. Filter by Finder type, creator, lock, invisibility and nonempty resource fork. No `-exec` or `-print0` |
| `cp` `mv` `rm` | Clarice | Recursive copy and removal, cross-volume moves, interactive replacement or deletion |
| `mkdir` `rmdir` `touch` | Clarice | Parent creation, empty-directory removal, file creation and modification-time updates |
| `ln` `readlink` | Clarice | Symbolic links only. `readlink -f` permits a missing final component, `-e` requires the full path |
| `basename` `dirname` `mktemp` | sbase | Single-path operations and exclusive temporary creation. HFS provides no mode-based privacy |
| `hfsattrib` `rsrc` | Clarice | Type, creator, lock and invisibility flags. Read-only resource inspection and extraction on closed files, excluding compressed and system resources |
| `macarchive` | Clarice, hfsutils and Berkeley compress | Classic archive testing, extraction and MacBinary encoding |
| `df` `du` | Clarice | Mounted volume capacity and allocated fork space. `du` excludes catalog overhead |
| `mount` `lsblk` `lsscsi` | Clarice | Mounted volumes, logical drives and SCSI registrations. Device relationships depend on driver information |
| `lsadb` `lsdrivers` | Clarice | ADB addresses and handlers, driver records and NuBus slots where available |
| `uname` `gestalt` | Clarice | `uname -a` shows Mac OS, installed System release, model and CPU. `gestalt mach`, `proc`, `fpu`, `ram` or `sysv` reads one raw numeric value when available |
| `stat` | Clarice | Inspect HFS metadata. `stat -f resource FILE` prints resource bytes. Dates are local Macintosh seconds, `-` means unavailable |
| `hfspath` | Clarice | Convert one existing path to HFS, or use `hfspath -r "Disk:Folder:File"` to convert back. Quote the result when using it |
| `macerr` | Clarice | Look up signed Macintosh result codes, for example `macerr -43 -108`. Unknown codes go to standard error |
| `date` | Clarice | Local clock, read only. Use `date +%Y%m%d-%H%M%S` for filenames and `%%` for a percent sign |

| Text and binary data | Origin | Capabilities and differences |
| --- | --- | --- |
| `grep` | sbase, musl regex | BRE, ERE, fixed strings, recursive search, context and match limits |
| `sed` | sbase, musl regex | Addresses, ranges, branches, captures and substitutions. `-i` targets existing LF text files, with no links, NUL, `w` or backup suffixes |
| `awk` | One True Awk | Arrays, multiple input files, CSV and `ENVIRON`. No `system()` or command pipes inside awk |
| `sort` | NetBSD | Key, numeric, stable, unique and merge modes. Byte collation, with disk spill |
| `head` `tail` `cut` | sbase | Lines, bytes and fields. `cut -c` uses UTF-8 character boundaries. `tail -f` follows a single file |
| `tee` `uniq` | sbase | Stream duplication and append, adjacent comparison and counts |
| `wc` `tr` | BusyBox 1.37.0 | `wc -m` counts bytes here. `tr` operates on bytes with ASCII classes |
| `cat` `more` | Clarice | Byte concatenation and forward paging with bounded scrollback |
| `less` | BusyBox 1.37.0, OpenBSD regex | Local search and backward paging. Retained lines consume application memory |
| `vi` | BusyBox 1.37.0 | HFS-aware saves, undo, recovery, literal search and substitution. No regex substitution, shell filters or `.exrc` |
| `macroman` | Clarice | Strict conversion between System 6 MacRoman and UTF-8. Line endings are preserved unless you select `--mac` (CR), `--unix` (LF) or `--dos` (CRLF). These also work alone |
| `strings` | BusyBox 1.37.0 | Printable ASCII runs and offsets in a data fork |
| `hexdump` | BusyBox 1.37.0 | Hexadecimal words or a byte and ASCII view with `-C` |
| `gzip`, `gunzip` | Clarice with zlib 1.4 | Compress, verify and decompress data forks and streams |
| `od` | Clarice | Bytes and big-endian 16-bit words |
| `diff` | BusyBox 1.37.0 | Compare two data forks or read one side from stdin. Unified output by default. Returns 0 for equal, 1 for different and 2 on error |
| `patch` | Adapted from NetBSD | Apply a unified diff to one explicit existing text file. Supports dry run, reverse and stdin. Requires exact positions and text |
| `fold` | sbase | Wrap at 80 columns. Try `fold -sw 66 notes` to break on blanks. |
| `expand` `unexpand` | sbase and BusyBox | Replace tabs with spaces or compress leading blanks. Use `-t 4` for a repeating width or `-t 4,8,16` for explicit stops. |
| `nl` | sbase and OpenBSD | Number lines, optionally by section or pattern. Try `nl -ba -w3 notes`. For simple numbering use `cat -n` or `cat -b`. |
| `rev` | Toybox | Reverse each line, preserving a missing final newline. |
| `seq` | Toybox and sbase | Count with exact decimal steps. Try `seq 1 2 9`. The `-f` option supports a single fixed-point conversion. |
| `expr` | OpenBSD | Evaluate integer or string expressions. Quote shell punctuation, as in `expr 2 '*' 3`. |
| `dc` | sbase | Use a decimal stack calculator. Try `dc -e '4 k 1 8 / p'`. Shell escapes are disabled. |
| `cal` | sbase and BusyBox | Show a month or year. Try `cal 2 2000`. Uses the British calendar change in September 1752. |
| `comm` | sbase | Compare sorted lines. Use `comm -12 old new` to list shared lines. |
| `join` | sbase | Match byte-sorted text by field. Use `join -t : -1 2 -2 1 users groups`. One input may be stdin. Equal keys produce every pairing, so put smaller duplicate groups on the right. |
| `paste` | sbase | Join corresponding lines with tabs. Use `paste -sd , names` to make a comma-separated row. |
| `base64` | FreeBSD, BusyBox and sbase | Encode or decode raw Base64. The default width is 76 characters. Use `-w 0` to disable wrapping and `-d` to decode |
| `tar` | microtar and Clarice | Create, list and extract USTAR archives. Use a new destination directory for extraction |
| `ed` | sbase | Run a text editing script with `ed file < script`. Use `w` to save and `q` to quit. Scratch uses RAM. Shell escapes and append writes are disabled |
| `sponge` | sbase | Stage input before saving, as in `cat file \| sponge file`. Use `-a` to append. Open destinations are refused. Check producer errors separately because a failed pipeline can still supply partial data |
| `xxd` | Toybox | Inspect bytes, make C arrays or decode plain hex with `-rp`. Use `-Srp` to reject malformed input |
| `vis` `unvis` | OpenBSD | Encode and decode escaped text. Use `vis -o` for a binary round trip |
| `uuencode` `uudecode` | FreeBSD, BusyBox and sbase | One traditional message or a Base64 message with a header and trailer. Use `uuencode -m` for the latter. The decoder accepts either format |
| `cmp` `cksum` | sbase | Byte comparison and POSIX CRC with data-fork length |
| `dd` `split` | sbase | Block I/O with signed 32-bit file offsets. Splitting by lines or bytes refuses existing part names |

The line filters split at LF. For wrapping, tab stops and reversal, a valid
UTF-8 sequence counts as one character. Other bytes stand alone. Use `-B`
for MacRoman to avoid grouping neighbouring bytes. Combining marks and
wide characters each count as one cell. `fold -b` counts raw bytes and
may split UTF-8. The commands leave the terminal settings unchanged.

Use `tar -cf source.tar src` to archive a local folder, `tar -tf source.tar` to
list it, and `tar -xf source.tar -C copy` to extract into a new folder.
To read one member use `tar -xOf source.tar src/readme`. A dash in place of
the archive selects stdin or stdout, as in `gunzip -c source.tgz | tar -tf -`.
Check the command status before using streamed output. A late error can occur
after some bytes have been written.

This is a data-fork interchange format. Encode complete Macintosh files as
MacBinary first. Creation rejects files with resource forks and omits Finder
metadata. Use plain ASCII names up to 31 characters per component, without
colon, percent or backslash. Links, special files, parent traversal and
colliding output names are refused during extraction. Archive creation takes
local file or folder names and requires a new archive name. The updater uses
its own separate package reader.

For a checked hex round trip use `xxd -p demo.bin > demo.hex` then
`xxd --output copy.bin -Srp demo.hex`. The three byte tools accept
`--output NEW` first. They create a new data fork only after success and
refuse existing files. A regular shell redirect can truncate a file before
the tool starts. Permissive `-rp` skips malformed line tails. Reverse input
must be plain hex, without display addresses. Use MacBinary first for forks
and Finder information.

To send a file as text, run `uuencode -m sample.bin sample.bin > message`.
Decode it with `uudecode -o copy.bin message`. The header takes a plain
filename and carries mode 600 for interchange. The decoder ignores the
mode and never writes to the embedded name. All three commands default
to stdout, which can receive partial output on error. Use `-o FILE` for
a new file. Clarice stages it until the operation succeeds and refuses
to replace an existing file. Use MacBinary first to carry both forks.
Wrapped input accepts LF, CR or CRLF and lines up to 1024 bytes.

To check a change before applying it, run `diff -u original edited > changes`,
then `patch --dry-run original changes`. Run `patch original changes` to
apply it. Use `patch -R original changes` to undo it. Keep a separate backup.
The header names are only labels. A second file section, a missing target,
a mismatched hunk or a creation or deletion request using `/dev/null` fails.
Removing all lines leaves an empty file. Clarice writes a temporary sibling
and preserves the resource fork and Finder information. The disk needs
space for both versions. Dry run checks the text without allocating disk
space for the replacement. Use LF line endings for line-based comparisons.

| Communications and runtime | Origin | Capabilities and differences |
| --- | --- | --- |
| `ipconfig` `ping` | Clarice, MacTCP | IPv4 configuration reporting and ICMP echo with tick-resolution timing |
| `wget` | Clarice, picohttpparser | HTTP downloads with chunked or length-delimited bodies |
| `ftp` `ftpget` `ftpput` `ftpd` | Clarice, MacTCP, libtelnet parsing in the server | Passive binary client and single-peer folder server |
| `telnet` `telnetd` | Clarice, libtelnet | Terminal client and authenticated shell service |
| `serial` `seriald` | Clarice | Serial terminal and authenticated shell service |
| `kermit` | Columbia E-Kermit 1.8 | Single-file binary transfer |
| `sleep` `printenv` | sbase | Script delays and exported environment queries |
| `free` | Clarice | Installed RAM and application heap statistics. No swap or system-wide process accounting |

## Report a problem

A few lines are enough. If Clarice opens, run `system-info` and copy just
the relevant details. Before launch, note the installer filename, the
last dialog or progress message, and whatever Mac and System details you
know. Mark missing facts unknown.

* Give the build or installer, Mac or emulator, System, Finder mode,
  memory and relevant extensions.
* Describe your goal, exact steps and last successful action. Include
  the expected result, what happened and the exact error if shown.
* For a hang or intermittent issue, note the last visible change,
  other open apps and whether a remote control utility was running.
  Say whether Command-period or a safe retry worked. Never repeat a
  destructive step to collect evidence.

Use invented names. Omit personal filenames, passwords, addresses,
hostnames and network identifiers. Skip the full transcript.

**Before launch** (invented details)

> Install Clarice 2177, Snow SE, System 6.0.8, 4 MiB, Finder only.
> Extensions unknown. Decoded OK. Opening Install Clarice showed
> “Disk full” before the welcome screen. I stopped there.

**After interruption** (invented details)

> 2177, Snow SE, 6.0.8, 4 MiB, MultiFinder, no extensions or apps.
> No control utility. Command-period stopped a repeating display.
> The prompt returned. Then `cat /home/Demo/Report` showed no rows
> instead of two. No error. A second read showed both rows.

## Build from source

Use a fresh checkout, Docker with Linux/AMD64 support, Python 3, a POSIX shell,
`patch`, and Internet access to fetch the checksum-pinned BusyBox and zlib archives.
No Macintosh ROM, System software or Apple driver image is needed to compile.

```sh
retro68=ghcr.io/autc04/retro68@sha256:dd923969100f408943f73c9618b3c7628686aae819583eecb0ddd1837da6943c
docker pull --platform linux/amd64 "$retro68"
sh scripts/build.sh
sh scripts/build-installer.sh
```

Build the installer after the complete Core build. The installer records the
sealed Core fork checksums and checks the matching kit before installation.
It also produces `work/distribution/Clarice-NNNN-Installer.bin`, a self-contained
MacBinary application carrying the complete uncompressed installation kit.
Decode it on writable HFS and open **Install Clarice**.

| Build output | Contents |
| --- | --- |
| `work/build/Clarice.bin` | MacBinary application with both forks |
| `work/distribution/kit/` | Core, managed utilities, both archive helpers and notices |
| `work/distribution/Clarice-release.tar` | USTAR package for the updater, excluding the two native archive helpers |
| `work/install-ux/build/Clarice.bin` | Install Clarice |
| `work/update-helper/ClariceUpdater.bin` | Recover Clarice |

## Developing Clarice and porting commands

Clarice loads each external command as a native 68000 module called a CLX.
You can build and install a new command independently of the Core application.
For a port, start by checking which services the original program needs against
the [functions the Core exports](src/clx-imports.inc). In particular, pipelines
run one stage at a time using temporary files. A program that needs another
process to consume its output while it runs will need a different approach.

### Where to start in the source

Start with the file that owns the state you need. Many `.inc` files share
private helpers and storage with the C file that includes them. Follow the
includes in order when a function seems to be missing from the build list.

* **Window and input.** In [app.c](src/app.c), follow `key` to `execute` for
  submitted input. For a redraw, start at `paint_window`. It selects cached
  drawing or tries scrolling, [whole rows](src/direct-view.inc) and native
  drawing. The application owns the window and event loop throughout.
* **Command selection.** [shell.c](src/shell.c) owns the invocation.
  Follow `sh_dispatch` and `sh_selected` in [sh.inc](src/sh.inc) back to
  `select_program` in the shell. The resident `cat`, `ls` and `cp` take their
  usual place in the search path when their corresponding `/bin` file is
  absent. Look near the end of `shell.c` for the shared command sources.
* **Lifetime.** [module_load_selected_source](src/module.inc) closes the
  selected file and normally frees the command image on return. A registered
  [service](src/service.inc) keeps the image containing its callbacks until
  it stops successfully. [session.inc](src/session.inc) switches shell state
  between local and remote commands.

| Task | Files to read first |
| --- | --- |
| Change the window, event loop or terminal | [app.c](src/app.c) and [sys6.h](src/sys6.h) |
| Trace a shell command | [shell.c](src/shell.c) includes [sh.inc](src/sh.inc) for execution and [streams.inc](src/streams.inc) for input and output |
| Work with Macintosh files | [namespace.inc](src/namespace.inc) resolves paths. [files.c](src/commands/files.c) shows how to copy both HFS forks and Finder metadata. |
| Understand the CLX format | [pack-command.py](scripts/pack-command.py) creates the image. [module.inc](src/module.inc) validates, relocates and runs it. |
| Adapt an existing Unix utility | Follow the [hexdump port](src/ports/busybox-hexdump/entry.c) and its [build script](scripts/build-busybox-hexdump.sh) |
| Call the Macintosh Toolbox from a command | See the [resource inspector](src/commands/rsrc.c) and its [build script](scripts/build-rsrc.sh) |

### Worked example — porting hexdump

The standard `hexdump` command displays the bytes in a file's data fork or
a pipeline. It builds separately and takes no space in a standard install.
The port uses BusyBox 1.37.0 and the included
[hexdump build script](scripts/build-busybox-hexdump.sh).

1. **Choose the behaviour.** The [source adapter](scripts/prepare-busybox-hexdump.py)
   keeps BusyBox's built-in formats. It reads 16-bit words high byte first,
   including on an odd final byte. Custom formats (`-e`, `-f`) and size
   suffixes are outside this port. Keep [the upstream notices](src/ports/busybox-hexdump/UPSTREAM.md)
   with the port.
2. **Connect the command to Clarice.** The [entry point](src/ports/busybox-hexdump/entry.c)
   handles help and gives the option parser a private copy of the arguments.
   The [reader](src/ports/busybox-hexdump/input.inc) buffers 512 bytes,
   seeks in named files and reads through skipped bytes on standard input.
   It limits each read to the remaining `-n` count. The [row formatter](src/ports/busybox-hexdump/rows.h)
   writes a complete line at once for the common formats. Partial rows and
   combined options still use BusyBox. When porting a similar tool, compare
   terminal and redirected output separately. Check exact bytes, short reads,
   cancellation and write failures before keeping a faster path. Look in the
   [port runtime](src/ports/runtime.c) for Unix I/O calls and the
   [BusyBox adapters](src/ports/busybox-tools/platform.c) for helpers
   such as `open_or_warn_stdin`.
3. **Resolve dependencies.** The build links BusyBox's `skip_whitespace.c`
   directly. Leaving it out would require a function the Core doesn't export.
   Pass the linked `work/busybox-hexdump/linked.o.gdb` to the packer with
   `--runtime 1.9`. The build script does this for you. The packer checks
   remaining imports against this checkout. Use `clarice check` on the
   target Mac as installed versions can differ.

Run the first two lines of [Build from source](#build-from-source) to fetch
the compiler. To rebuild just this command, run the following in the checkout root.

```sh
sh scripts/build-busybox-hexdump.sh
```

The script verifies the BusyBox archive and downloads it if missing. For an
offline build with the compiler already present, you can first extract the
same archive from the [v0.9.5 source package](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.9.5/Clarice-0.9.5-2026112212-Source.tar.gz)
in the checkout root.

```sh
tar -xzf Clarice-0.9.5-2026112212-Source.tar.gz work/busybox/busybox-1.37.0.tar.bz2
```

The full build installs `hexdump` automatically. To check a separate
build, transfer `work/busybox-hexdump/hexdump.clx` in binary mode to
`/tmp/hexdump.clx` on a test Mac and run `clarice check /tmp/hexdump.clx`.
For a modified port, follow the installation steps below with a fresh
name to keep the standard command intact.

Try the installed version at the Clarice prompt.

```sh
which hexdump
hexdump --help
hexdump -n 16 /bin/strings
printf ABC | hexdump
```

Expect `/bin/hexdump` from `which`. The last command shows `4142 4300`
and a final byte count of `0000003`. Use the compact default on a narrow
screen. For individual bytes and ASCII, `-C` uses up to 78 columns. Use
an 80-column window or redirect the output to a new file.

```sh
hexdump -C -n 32 /bin/strings > Dump
```

<details>
<summary>Minimal CLX example without an upstream dependency</summary>

### Your first CLX command

Save this as `hello.c` in the checkout root. Clarice calls `clarice_main` and
uses its return value as the shell exit status. Writing to descriptor 1 through
`cli_write` lets the shell redirect the greeting to a file or a pipeline.

```c
extern long cli_write(int fd, const void *data, unsigned long count);

int clarice_main(int argc, char **argv) {
    static const char greeting[] = "Hello, Clarice!\n";
    const long length = sizeof greeting - 1;
    return cli_write(1, greeting, length) == length ? 0 : 1;
}
```

Run the first two lines of [Build from source](#build-from-source) to set
`retro68` and fetch the compiler. From the checkout root in the same shell,
build just the command with Docker and Python 3.

```sh
mkdir -p work/hello
docker run --rm --platform linux/amd64 --network none -v "$PWD:/src" -w /src \
    "$retro68" m68k-apple-macos-gcc -m68000 -Os -c hello.c -o work/hello/hello.o
python3 scripts/pack-command.py work/hello/hello.o work/hello/hello.clx --runtime 1.9
```

Transfer `work/hello/hello.clx` as binary data to `/tmp/hello.clx` on a test
installation of Clarice. At the Clarice prompt, use an unused command name.
`clarice check` validates the module without running it, and `clarice install` keeps
any existing file with that name.

```sh
clarice check /tmp/hello.clx && clarice install /tmp/hello.clx hello
hello
```

Expect `Hello, Clarice!` followed by the prompt. For longer commands, call
`app_yield()` regularly, release resources on every exit path and return 130
on cancellation.

</details>

### Starter prompt for an AI coding assistant

Replace the bracketed task with your goal and give the assistant access to a checkout.

> My task is [describe the change or utility to port]. Work from
> https://github.com/ClariceFromClarisWorks/Clarice and identify the revision
> you are using. Read the developer guide and build instructions in README.md,
> then INSTALL.md and THIRD_PARTY.md. Trace the closest existing implementation
> before editing. Target the stock 8 MHz Motorola 68000 Macintosh SE running
> System 6.0.8 with 4 MiB RAM and a 768 KiB application partition. For a command,
> prefer a standalone CLX and reuse suitably licensed upstream code. Check
> src/clx-imports.inc for available services and src/ports/ for adapters.
> Account for cooperative multitasking and sequential pipelines. Preserve
> standard streams, exit statuses, cancellation, HFS forks, Finder metadata
> and upstream notices. Build with the pinned Retro68 toolchain. Test the
> changed behaviour in a 68000 System 6 emulator such as Snow where available.
> Report what changed, what you verified and what remains untested.

## Third-party software

Clarice uses utilities from BusyBox and sbase, NetBSD sort, One True Awk,
and the mrsh parser. Its text and networking tools also use musl/TRE,
libtelnet, picohttpparser, the Macinclaude MacTCP adapter and E-Kermit.
See the [third-party notices](THIRD_PARTY.md) for credits and component
licences, and the [licensing scope](LICENSING-DECISIONS.md) for Clarice's
own [GPLv2 grant](licenses/Clarice-GPL-2.0-only.txt).

## Corresponding source

For a binary distribution, obtain the source companion named in the installer
or beside the updater download. It includes the project source, build scripts,
the pinned BusyBox archive and the linked runtime sources. The public Git checkout
downloads some of those inputs during a build. See [licence terms](LICENSE).

## Release registry

The product revision identifies the build source. The published tag resolves to the release commit, which can also include packaging, notices and documentation. For 0.9.2 and later, look for the `digest` field beside each filename in the linked GitHub release data. Each earlier checksum link opens the list of downloads and their SHA-256 digests. Where the link shows a digest prefix, its title gives the full SHA-256 of the list itself.

| Published version | Internal build | Product source | Release commit | Package SHA-256 |
| --- | --- | --- | --- | --- |
| [v0.1.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.1.0) | Unrecorded | [9a27266](https://github.com/ClariceFromClarisWorks/Clarice/commit/9a27266638f53dff7cda841e4498cfd2610fb834) | [9a27266](https://github.com/ClariceFromClarisWorks/Clarice/commit/9a27266638f53dff7cda841e4498cfd2610fb834) | [f72d79bf0b0f](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.1.0/release-SHA256SUMS.txt "f72d79bf0b0f6231a5043077e83ac5f893c378d888b5f4ed3a438862dd057210") |
| [v0.2.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.2.0) | Unrecorded | [61bc8e2](https://github.com/ClariceFromClarisWorks/Clarice/commit/61bc8e28715c31c7cc795193aff28c8848b35b82) | [6fc74fc](https://github.com/ClariceFromClarisWorks/Clarice/commit/6fc74fc831fc9f0f72691d75cce8b309a0cfd9df) | [69693defd719](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.2.0/SHA256SUMS.txt "69693defd719a92b220293f0c65dbe4b48348b4f5303d702b811a57ea331b347") |
| [v0.3.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.3.0) | Unrecorded | [c99b352](https://github.com/ClariceFromClarisWorks/Clarice/commit/c99b352524897257bb2c4ba385ccec091ca6ecf5) | [c99b352](https://github.com/ClariceFromClarisWorks/Clarice/commit/c99b352524897257bb2c4ba385ccec091ca6ecf5) | [86c7470cbebd](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.3.0/release-0.3-SHA256SUMS.txt "86c7470cbebdb57738a12b905a4523c8dd6b1f2695a36a4e61f4cfd5a3fb035a") |
| [v0.4.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.4.0) | Unrecorded | [f218eca](https://github.com/ClariceFromClarisWorks/Clarice/commit/f218ecaf741b0aa8d460ce245a72324b35d69903) | [f218eca](https://github.com/ClariceFromClarisWorks/Clarice/commit/f218ecaf741b0aa8d460ce245a72324b35d69903) | [a8b2401513dd](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.4.0/SHA256SUMS.txt "a8b2401513dd5bf39cea59a9a9cd9b262f21760a345d1a24fad66bf3d1e92889") |
| [v0.5.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.5.0) | 2026111978 | [61b7d99](https://github.com/ClariceFromClarisWorks/Clarice/commit/61b7d99863222caf087cc6ccaeafaa6167bb72fc) | [7df881d](https://github.com/ClariceFromClarisWorks/Clarice/commit/7df881dea8c549fddbd2759006530d1719c932a5) | [4deab5a01ede](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.5.0/SHA256SUMS.txt "4deab5a01edeed586a70c52c0223368596a6b4a27fe61fba5c0f37ea6ddf50b3") |
| [v0.5.1](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.5.1) | 2026111979 | [0229205](https://github.com/ClariceFromClarisWorks/Clarice/commit/0229205526a97e4c3d7cb1ccf935eb8bbc016186) | [b24d38f](https://github.com/ClariceFromClarisWorks/Clarice/commit/b24d38f9689b908dd1182f6972d4cf939697b904) | [c752ade0aa36](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.5.1/SHA256SUMS.txt "c752ade0aa36dedf2a2a82cc1538ecf04c17e430aa5a0e7145bac9c42786af39") |
| [v0.6.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.0) | 2026111986 | [cbb144d](https://github.com/ClariceFromClarisWorks/Clarice/commit/cbb144d3667ac5e48bf2be76b6950e6d37ece66b) | [7e1ad49](https://github.com/ClariceFromClarisWorks/Clarice/commit/7e1ad497a47e2e2f8b6f70930c17e7b00fa75f57) | [29f6fa386234](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.6.0/SHA256SUMS.txt "29f6fa3862347043f80a61ba362b5c666ba31af834389e6fd8973203575cf952") |
| [v0.6.1](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.6.1) | 2026111991 | [864ec5c](https://github.com/ClariceFromClarisWorks/Clarice/commit/864ec5c04f999043c33bb26b9d1e6c8ccd477bd4) | [a276df4](https://github.com/ClariceFromClarisWorks/Clarice/commit/a276df45ecc491aadf885cf40c2ec1ae7cc158b8) | [58a604baa1f6](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.6.1/SHA256SUMS.txt "58a604baa1f6abb5b2d55d44ff48056ad45c60ea2df99bbe44109624e0458dcf") |
| [v0.7.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.7.0) | 2026112028 | [c476dc8](https://github.com/ClariceFromClarisWorks/Clarice/commit/c476dc8f0b58a928e081ef40209c5eca000ec686) | [c476dc8](https://github.com/ClariceFromClarisWorks/Clarice/commit/c476dc8f0b58a928e081ef40209c5eca000ec686) | [835c2dd39933](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.7.0/SHA256SUMS.txt "835c2dd39933b404ebd3769c1ed0e2579b65f106a92465462ba6bf76c53ae238") |
| [v0.8.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.8.0) | 2026112029 | [2f642b8](https://github.com/ClariceFromClarisWorks/Clarice/commit/2f642b8353b1093f43e37e7be6514d0b79613638) | [2f642b8](https://github.com/ClariceFromClarisWorks/Clarice/commit/2f642b8353b1093f43e37e7be6514d0b79613638) | [869ff8a5096b](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.8.0/SHA256SUMS.txt "869ff8a5096b6566a22517d179ba036b744c12485c2ca309560b1d51a7bdd18d") |
| [v0.9.0](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.0) | 2026112107 | [6e2322c](https://github.com/ClariceFromClarisWorks/Clarice/commit/6e2322c391301e3b64f63cd60c62fbf8451d8ede) | [6e2322c](https://github.com/ClariceFromClarisWorks/Clarice/commit/6e2322c391301e3b64f63cd60c62fbf8451d8ede) | [a918e70046d9](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.9.0/SHA256SUMS.txt "a918e70046d948ebf1b1537d9af896a658e1c9cb67268f112355af4761cf6055") |
| [v0.9.1](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.1) | 2026112112 | [d2ce1f9](https://github.com/ClariceFromClarisWorks/Clarice/commit/d2ce1f9c596b7cca855d6aff7262e4ad6fac00ce) | [d2ce1f9](https://github.com/ClariceFromClarisWorks/Clarice/commit/d2ce1f9c596b7cca855d6aff7262e4ad6fac00ce) | [f2186a362393](https://github.com/ClariceFromClarisWorks/Clarice/releases/download/v0.9.1/SHA256SUMS.txt "f2186a362393145a144a1f5fdf989e00c6812a8c7e74e761b61c2b3e9d0dba6c") |
| [v0.9.2](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.2) | 2026112148 | [045f4c2](https://github.com/ClariceFromClarisWorks/Clarice/commit/045f4c2b142dac3596923de511c00bb6f9904af2) | [045f4c2](https://github.com/ClariceFromClarisWorks/Clarice/commit/045f4c2b142dac3596923de511c00bb6f9904af2) | [All seven SHA-256 digests](https://api.github.com/repos/ClariceFromClarisWorks/Clarice/releases/tags/v0.9.2) |
| [v0.9.3](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.3) | 2026112166 | [9ce058c](https://github.com/ClariceFromClarisWorks/Clarice/commit/9ce058cfb339f48f72f5ae68f521bc1ab836423e) | [9ce058c](https://github.com/ClariceFromClarisWorks/Clarice/commit/9ce058cfb339f48f72f5ae68f521bc1ab836423e) | [All seven SHA-256 digests](https://api.github.com/repos/ClariceFromClarisWorks/Clarice/releases/tags/v0.9.3) |
| [v0.9.4](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.4) | 2026112173 | [3dafce7](https://github.com/ClariceFromClarisWorks/Clarice/commit/3dafce7d060ad12dd8d27d60f2c1a0cebc98fb47) | [3dafce7](https://github.com/ClariceFromClarisWorks/Clarice/commit/3dafce7d060ad12dd8d27d60f2c1a0cebc98fb47) | [All seven SHA-256 digests](https://api.github.com/repos/ClariceFromClarisWorks/Clarice/releases/tags/v0.9.4) |
| [v0.9.5](https://github.com/ClariceFromClarisWorks/Clarice/releases/tag/v0.9.5) | 2026112212 | [d4224ca](https://github.com/ClariceFromClarisWorks/Clarice/commit/d4224ca32397c073d3d8e269641b39bec981b46e) | [d4224ca](https://github.com/ClariceFromClarisWorks/Clarice/commit/d4224ca32397c073d3d8e269641b39bec981b46e) | [All seven SHA-256 digests](https://api.github.com/repos/ClariceFromClarisWorks/Clarice/releases/tags/v0.9.5) |

For v0.1.0 through v0.4.0, the packaged source, patches and build scripts match the tagged trees. An internal build number could not be established. For v0.2.0, the tag adds the checksum inventory to the product source revision. Its inventory covers the MacBinary and disk image. The separately verified SHA-256 of the distributed `Clarice.zip` is `c03b6dfb153092939095bb9bf5a98ee272978d88b4bc0eb15ddb65c0890fad28`.
