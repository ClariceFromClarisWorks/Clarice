/* Explicit topics preserve argument-sensitive builtins such as echo and test. */
#include "help-output.h"

#ifdef __m68k__
/* Cold pages live in the application resource fork. The handle stays
 * locked across paging and cooperative yields until the last byte is sent. */
static int resource_help(short id) {
    short prior = CurResFile();
    UseResFile(self_update_resources);
    Handle page = ResError() ? NULL : Get1Resource('CLhp', id);
    UseResFile(prior);
    if (!page) {
        errsay("help: cannot load this page\n");
        return 1;
    }
    HLock(page);
    long size = GetHandleSize(page);
    int result = 1;
    if (*page && size > 0 && !(*page)[size - 1])
        result = help_output(1, *page);
    else
        errsay("help: page unavailable\n");
    HUnlock(page);
    ReleaseResource(page);
    return result;
}

#endif

static int builtin_help(const char *topic) {
#ifdef __m68k__
    static const struct {
        const char *topic;
        short page;
    } pages[] = {
#define HELP_PAGE(name, id, content) {name, id},
#include "shell-help.inc"
#undef HELP_PAGE
    };
    for (unsigned i = 0; i < sizeof pages / sizeof pages[0]; ++i)
        if (!strcmp(topic, pages[i].topic))
            return resource_help(pages[i].page);
#endif

    static const struct {
        const char *name, *text;
    } entries[] = {
#ifndef __m68k__
#define HELP_BACKSLASH "\\"
#define HELP_PAGE(name, id, content) {name, content},
#include "shell-help.inc"
#undef HELP_PAGE
#undef HELP_BACKSLASH
#endif
        {"alias",
         "Usage: alias [NAME[=VALUE] ...]\nUse an identifier. Quote values containing spaces.\n"
         "Expand unquoted command names once, starting with the next parsed input.\n"
         "New sh scripts start without aliases. Example: alias ll='ls -l'\n"},
        {"unalias", "Usage: unalias NAME ... | unalias -a\nRemove named aliases or all aliases.\n"},
        {"type",
         "Usage: type [-a] NAME ...\nShow the effective command, or all matches in search order.\n"},
        {"which", "Usage: which NAME ...\nPrint the first external executable in PATH.\n"},
        {"builtin",
         "Usage: builtin NAME [args ...] or /builtin/NAME [args ...]\nSelect the exact shell builtin, bypassing functions and PATH.\n"},
        {"clarice",
         "Usage: clarice COMMAND [ARGUMENTS]\n\n"
         "Inspect this installation or manage commands in /bin.\n"
         "Use Install Clarice for offline upgrades, repair or removal.\n\n"
         "Inspection:\n"
         "  --version\tShow the installed build.\n"
         "  info\tShow hardware and free application memory.\n"
         "  list\tList recorded versions.\n"
         "  verify\tCheck managed tool data forks. Core has no stored fork checksums, so an incomplete check returns 1.\n\n"
         "Commands:\n"
         "  check FILE\tCheck a CLX without running it.\n"
         "  install FILE NAME\tKeep existing files.\n"
         "  replace FILE NAME\tKeep a backup of the old command.\n"
         "  repair NAME DIRECTORY\tReplace from the named directory.\n"
         "  recover NAME\tRestore the manual backup.\n"
         "  setup DIRECTORY\tInstall missing tools. See help appinstall.\n\n"
         "Updates:\n"
         "  clarice update [-y] [--check] [--source PATH_OR_HTTP_URL]\n"
         "Use --check to preview and -y to accept. Use a mounted path or trusted private HTTP. CRC-32 does not authenticate downloads.\n\n"
         "Example:\n  clarice update --check\n"},
        {"appinstall",
         "Usage: appinstall setup DIRECTORY\n"
         "       appinstall install FILE NAME\n"
         "       appinstall check FILE\n"
         "       appinstall replace FILE NAME\n"
         "       appinstall repair NAME DIRECTORY\n"
         "       appinstall recover NAME\n"
         "\n"
         "Install or verify commands in /bin. NAME uses 1 to 20 letters, digits, _ or -.\n"
         "\n"
         "Actions:\n"
         "  setup\tInstall the offline standard collection.\n"
         "  install\tInstall one file. Like setup, keep existing files, even if damaged.\n"
         "  check\tVerify a file without executing it.\n"
         "  replace\tReplace explicitly, retaining a backup.\n"
         "  repair\tReplace with DIRECTORY/NAME.\n"
         "  recover\tRestore .clx-NAME.old.\n"
         "Backups keep both forks. Replacement preserves Finder metadata; the new CLX is data-only.\n"
         "Existing .old/.new files block replacement. Inspect and move them first.\n"
         "CLX_VERIFY=strict verifies on each launch. The installed mode uses receipts.\n"
         "\n"
         "Exit status: 0 success, 1 install error, 2 usage, 126 bad CLX, 130 cancelled.\n"},
        {"open",
         "Usage: open [--] file | open -a application document\n"
         "\n"
         "Launch a Macintosh APPL by path from the local terminal. Quote spaces.\n"
         "With MultiFinder, switch back to the same shell. With Finder alone, Clarice quits; reopen it from Finder.\n"
         "For documents, use Finder records on mounted disks. Choose an application with -a if missing or ambiguous.\n"
         "\n"
         "Exit status: 0 launch accepted, 1 launch error, 2 usage, 130 cancelled. A failed transfer after quit is reported by alert.\n"},
        {"umount",
         "Usage: umount [--] /mnt/VOLUME | /dev/drive.N | native:VOLUME:\n"
         "\n"
         "Unmount one mounted HFS volume. Leave the disk inserted.\n"
         "Use mount or df to check the current volume and drive.\n"
         "Close open files and leave the volume first. The System, Clarice, and active or saved shell directories are protected.\n"
         "\n"
         "Example:\n"
         "  umount /mnt/Untitled\n"
         "\n"
         "Exit status: 0 unmounted, 1 refusal or error, 2 usage, 130 cancelled before unmount.\n"},
        {"eject",
         "Usage: eject [--] /mnt/VOLUME | native:VOLUME:\n"
         "\n"
         "Unmount and eject one standard Apple HFS floppy.\n"
         "Close all files and leave the disk first. No force option.\n"
         "Other drives and whole SCSI targets are refused. If ejection fails after unmount, check the disk before continuing.\n"
         "\n"
         "Example:\n"
         "  eject /mnt/Untitled\n"
         "\n"
         "Exit status: 0 native eject succeeded, 1 refusal or error, 2 usage, 130 cancelled before unmount.\n"},
        {"cd", "Usage: cd [directory]\n"
               "\n"
               "Change shell directory; the default is HOME. Mounted volumes are under /mnt.\n"},
        {"pwd", "Usage: pwd\n"
                "\n"
                "Print the full current shell path.\n"},
        {"echo", "Usage: echo [word ...]\n"
                 "\n"
                 "Print arguments separated by spaces and a newline; no option processing.\n"},
        {"printf",
         "Usage: printf [--] format [argument ...]\n"
         "\n"
         "Format arguments to stdout. Repeat the format while arguments remain.\n"
         "Conversions: %s %b %c %d %i %u %o %x %X and %%.\n"
         "Use numbers or * for width and precision. Integer flags - + space 0 #.\n"
         "Each * takes a decimal argument. Negative width left-aligns; negative precision is omitted.\n"
         "Integers are 32-bit. No floating conversions. Example: printf '%*.*s' 6 3 abcde\n"
         "Missing arguments give empty strings or zero. Numbers accept base prefixes and a quoted character.\n"
         "%b decodes escapes; its \\c stops all output.\n"
         "Escapes: \\a \\b \\f \\n \\r \\t \\v \\\\ and octal. Binary NUL is preserved.\n"
         "\n"
         "Example:\n"
         "  printf '%s\\n' \"$@\"\n"
         "\n"
         "Exit status: 0 success, 1 bad number/output error, 2 bad format, 130 cancelled.\n"},
        {"true", "Usage: true [argument ...]\n"
                 "\n"
                 "Return success.\n"},
        {"false", "Usage: false [argument ...]\n"
                  "\n"
                  "Return status 1.\n"},
        {":", "Usage: : [argument ...]\n"
              "\n"
              "No operation; return success.\n"},
        {"break", "Usage: break\n"
                  "\n"
                  "Leave the current loop; numeric levels unsupported.\n"},
        {"continue", "Usage: continue\n"
                     "\n"
                     "Start the next iteration; numeric levels unsupported.\n"},
        {"history", "Usage: history [on|off|clear]\n"
                    "\n"
                    "List up to 128 local commands. Use Up and Down to recall them.\n"
                    "  off\tStop recording. Previously saved lines remain visible.\n"
                    "  on\tResume recording.\n"
                    "  clear\tErase the saved local list in /etc/clarice/clarice.history.\n"
                    "Remote line recall is separate. Use the scrollbar for terminal output.\n"},
        {"prefs",
         "Usage: prefs [setting [value]]\n"
         "\n"
         "Show or change terminal preferences. With no arguments, show settings.\n"
         "Settings:\n"
         "  window\tOpen Preferences.\n"
         "  fonts\tList installed fonts.\n"
         "  font NAME\tSelect a font; quote names with spaces.\n"
         "  size N\tSet 6 to 24 points.\n"
         "  colours dark|light\tApply a theme immediately.\n"
         "  fill\tToggle full-screen.\n"
         "  control KEY\tChoose control, option (default) or command as the Control substitute.\n"
         "  scrollback N\tRetain 32, 64, 128 (default), 256 or 512 lines. Reducing it discards older lines.\n"
         "  drag live|release\tRedraw text during scrollbar dragging (default), or on release.\n"
         "  columns N, rows N\tSet a positive grid size, clamped to the screen and font.\n"
         "  startup home|PATH\tChoose /home (default) or an existing absolute startup folder.\n"
         "Startup paths use /path or native:Volume:Folder: spelling, up to 255 bytes; quote spaces.\n"
         "The folder is selected at the next local launch, before /etc/profile; a profile cd wins.\n"
         "HOME, child scripts and supplementary Telnet/serial shells are unchanged.\n"
         "Changes persist in /etc/clarice/clarice.conf.\n"
         "Physical Control always works. In Command mode, add Option for shortcut conflicts. Command-period cancels locally.\n"
         "\n"
         "Exit status: 0 success, 1 apply/save failure, 2 invalid setting.\n"},
        {"status",
         "Usage: status [-h]\n"
         "       status runtime\n"
         "\n"
         "Show terminal and application metrics.\n"
         "\n"
         "Options:\n"
         "  -h\tAccepted for compatibility. Sizes are readable by default.\n"
         "  runtime\tReport timing, memory and loader phases for the last CLX command.\n"
         "Heap and largest free block refer to Clarice's partition. No machine-wide RAM, CPU usage or Unix process statistics.\n"
         "\n"
         "Exit status: 0 success, 2 invalid arguments.\n"},
        {"clear", "Usage: clear\n"
                  "\n"
                  "Clear the terminal display.\n"},
        {"selftest", "Usage: selftest\n\n"
                     "Check text searches, drawing, parsing and command completion locally. "
                     "Run 10,000 searches and print the time in ticks.\n"
                     "Exit status: 0 passed, 1 failed, 2 usage, 130 cancelled.\n"},
        {"checks", "Usage: checks\n\n"
                   "Run selftest and check the file signatures of ls, cat and grep in /bin. "
                   "Runs locally without executing the tools or writing test files.\n"
                   "Exit status: 0 passed, 1 failed, 2 usage, 130 cancelled.\n"},
        {"scrollbench",
         "Usage: scrollbench [quick|native|cached]\n\n"
         "Test local scrolling. This replaces the visible transcript. Use Monaco 9.\n"
         "  quick\tRun a shorter sample of the full test.\n"
         "  native, cached\tCompare each view with a full redraw. Use 80 columns.\n"
         "Show results and save a new report in /tmp only if absent. Existing reports are kept.\n"
         "Exit status: 0 passed, 1 failed, 2 usage or display, 130 cancelled.\n"},
        {"pbcopy",
         "Usage: pbcopy\n\nRead local MacRoman text from standard input. End keyboard input with Ctrl+D on an empty line.\n\nExample:\n  ls | pbcopy\n"},
        {"pbpaste",
         "Usage: pbpaste\n\nWrite local clipboard text with Unix line endings.\n\nExample:\n  pbpaste | sort\n"},
        {"paths", "Clarice paths\n"
                  "  /home\tYour files and default startup folder.\n"
                  "  /bin\tInstalled commands.\n"
                  "  /etc\tConfiguration and startup scripts.\n"
                  "  /tmp\tTemporary files.\n"
                  "  /mnt\tVolumes mounted in Finder.\n"
                  "Use df or ls /mnt to find disk names. Quote spaces.\n"
                  "  ls '/mnt/My Disk'\n"
                  "  ls 'native:My Disk:'\n"
                  "Unix paths spell a literal HFS slash as %2F and percent as %25.\n"},
        {"diagnostics",
         "Diagnostics\n"
         "  status\tShow terminal and memory details.\n"
         "  status runtime\tShow the last utility's memory and timing.\n"
         "  selftest\tTest searches, drawing and parsing.\n"
         "  checks\tRun selftest and read three tool headers.\n"
         "  scrollbench\tReplace the displayed text and save a new report in /tmp if absent.\n"
         "Use help NAME to read about a test without starting it.\n"},
        {"help", "Usage: help [name]\n"
                 "       help --help\n\n"
                 "Use help NAME for a built-in or installed tool. Try help echo. "
                 "Some commands treat --help as data or an operand.\n"
                 "For a long page, try help ls | more. Press Space to continue or q to quit.\n"
                 "See help builtins, help commands, help paths or help diagnostics.\n\n"
                 "Exit status: 0 success, 1 unknown topic, 2 too many arguments.\n"},
        {"remote",
         "Usage: remote status\n"
         "       remote off\n\n"
         "Use remote status to check Telnet, serial and FTP. All start disabled. "
         "Use Preferences to control one service.\n"
         "remote off requests a stop for ALL THREE services. It may be refused during a session "
         "or deferred while a transfer closes. Check remote status again.\n"
         "One remote shell and one executing shell command at a time. Local input stays editable.\n\n"
         "Exit status: 0 success, 1 stop pending or refused, 2 usage.\n"},
    };
    for (unsigned i = 0; i < sizeof entries / sizeof entries[0]; i++)
        if (!strcmp(topic, entries[i].name))
            return help_output(1, entries[i].text);
    errsay("help: unknown topic. Try help commands or help builtins.\n");
    return 1;
}

static int help_command(int argc, char **av) {
    if (argc > 2)
        return 2;
    if (argc == 2) {
        return shell_topic(!strcmp(av[1], "--help") ? "help" : av[1]);
    }
    return help_output(1, "Use help NAME for options. Try help ls | more.\n"
                          "Files    ls cp mv rm mkdir rmdir touch ln find\n"
                          "         readlink file du df mktemp hfsattrib\n"
                          "Paths    cd pwd basename dirname\n"
                          "Text     cat grep sed awk sort cut tr wc uniq\n"
                          "         head tail tee more less vi macroman\n"
                          "Binary   cmp cksum dd od strings split rsrc\n"
                          "Mac      open umount eject macarchive prefs\n"
                          "         clear pbcopy pbpaste tty stty reset tput\n"
                          "Network  ipconfig ping wget ftp telnet telnetd\n"
                          "         ftpd remote serial seriald kermit\n"
                          "Storage  mount lsblk lsscsi lsdrivers lsadb\n"
                          "System   clarice appinstall free sleep printenv\n"
                          "Shell    help history alias unalias env time\n"
                          "         command type which builtin echo printf\n"
                          "         export unset set shift read sh . test [\n"
                          "         getopts readonly trap exec eval\n"
                          "         true false : break continue return exit\n"
                          "Tests    status selftest checks scrollbench\n"
                          "help NAME | more   help commands | more\n"
                          "help builtins      help paths   help diagnostics\n");
}
