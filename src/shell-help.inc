/* Shared declarations for the compiler and Rez. Keep one copy of each page. */
HELP_PAGE(
    "test", 128,
    "Usage: test expression | [ expression ]\n"
    "\n"
    "Return 0 for true, 1 for false, 2 for invalid expressions.\n"
    "Files: -e exists, -f nondirectory, -d directory, -s nonempty data fork,\n"
    "-L/-h Clarice symbolic link. Follow links for other file tests.\n"
    "Use -c for a character stream. For example, test -c /dev/null.\n"
    "Listed devices with no stream, such as /dev/sound, fail both -e and -c.\n"
    "-t FD tests for a terminal on descriptors 0 to 9. Files, pipes and closed descriptors return false. Try [ -t 1 ] && echo ready\n"
    "HFS: left -ef right compares volume and file ID. -nt newer, -ot older.\n"
    "An existing file is newer than a missing file.\n"
    "Strings: -n nonempty, -z empty, left = right, left != right.\n"
    "Integers: -eq -ne -lt -le -gt -ge (signed native 32-bit decimal).\n"
    "! negates; quoted parentheses group a supported expression.\n"
    "Use shell && and ||, not legacy -a/-o. Quote expansions with spaces.\n"
    "Quote '<' and '>' for bytewise string order.\n"
    "-r checks for a local HFS file or directory. -w also checks file and volume locks. These checks do not open files, test Unix permissions or guarantee a successful write.\n"
    "\n"
    "Example:\n"
    "  test -f \"$path\" && printf '%s" HELP_BACKSLASH "n' \"$path\"\n")

HELP_PAGE("[", 129,
          "Usage: [ expression ]\n"
          "\n"
          "The test builtin with a required separate closing ] operand.\n"
          "Use help test for all operators, statuses and HFS differences.\n")

HELP_PAGE(
    "env", 130,
    "Usage: env [-i] [-u NAME] [--] [NAME=VALUE ...] [command [arg ...]]\n"
    "\n"
    "Run a command with scoped exports, or print NAME=value entries. Parent shell state is restored.\n"
    "\n"
    "TERM defaults to clarice locally and dumb remotely. COLUMNS and LINES track the window. Assign to override. See help stty for defaults.\n"
    "\n"
    "Options:\n"
    "  -i, -\tStart with an empty environment.\n"
    "  -u NAME\tRemove a shell identifier from the environment.\n"
    "Assignments follow options. Resolves builtins and commands without reparsing or starting Unix processes.\n"
    "\n"
    "Example:\n"
    "  env -i PATH=/bin sh -c 'echo ready'\n"
    "\n"
    "Exit status: command status, 0 printed, 2 usage/allocation failure.\n")

HELP_PAGE(
    "tty", 131,
    "Usage: tty [-s]\n"
    "Print the terminal on stdin as local, telnet, serial or remote (unknown). Use /dev/tty to access the controlling terminal.\n"
    "Use -s for silent status. Example: tty -s && echo interactive\n"
    "Status: 0 terminal, 1 no terminal or write error, 2 usage.\n")

HELP_PAGE(
    "stty", 132,
    "Usage: stty size | sane | [-]echo | raw | cooked\n"
    "size prints stdin rows and columns. Missing sizes default to 24 and 80.\n"
    "raw delivers keys immediately. Ctrl-C cancels and Ctrl-D ends input. cooked reads lines. sane restores cooked input and echo. Modes end at the next prompt. Example: stty -echo && read x\n")

HELP_PAGE("reset", 133,
          "Usage: reset\n"
          "Restore cooked input and echo. Requires terminal stdin.\n")

HELP_PAGE(
    "tput", 134,
    "Usage: tput cols | lines | clear | cup ROW COL\n"
    "Print the current width or height. Clear or move only on terminal output. Positions start at 0. Local movement cannot revisit previous lines. Example: tput clear && tput cup 2 5\n")

HELP_PAGE(
    "set", 135,
    "Usage: set\n"
    "       set [-Cefux] [+Cefux] [--|-] [argument ...]\n"
    "\n"
    "A bare set lists variables. Operands replace $1, $2, etc., keeping $0.\n"
    "Use -- before operands starting with - or +. set -- clears arguments.\n"
    "Use - to enable a flag and + to disable it. Check flags with echo \"$-\".\n"
    "\n"
    "-e stops on an unhandled failure. Conditions in if, while and until, negation with ! and non-final commands in && or || lists can fail safely. This applies inside tested functions and groups. A pipeline returns the last stage's status.\n"
    "-C protects existing files from > and 2>. Use >| to replace a data fork explicitly or >> to append. Device streams stay writable.\n"
    "-f disables filename expansion. -u stops on unset parameters.\n"
    "-x traces expanded commands to stderr. Traces may include private data. Use set +x to stop. A lone set - also stops tracing and keeps arguments.\n"
    "\n"
    "Example: set -eC\n"
    "A new sh starts with all flags off unless supplied on invocation.\n"
    "Status 2 stops the script on an unsupported flag or allocation failure.\n")

HELP_PAGE(
    "read", 136,
    "Usage: read [-r] [--] NAME ...\n"
    "\n"
    "Read one stdin record. Split using IFS and assign fields in order. The last variable receives remaining fields.\n"
    "\n"
    "Options:\n"
    "  -r\tKeep backslashes. Normally a backslash quotes the next byte or joins an escaped newline.\n"
    "LF and native CR terminate records. Records grow with memory. NUL is rejected.\n"
    "Allocation failure preserves previous values. EOF assigns collected input, then returns nonzero.\n"
    "\n"
    "Example:\n"
    "  IFS= read -r line < file\n"
    "\n"
    "Exit status: 0 record read, 1 EOF, 2 error, 130 cancelled.\n")

HELP_PAGE(
    "sh", 137,
    "Usage: sh [options] file [arg ...]\n"
    "       sh [options] -c command [name [arg ...]]\n"
    "       sh [options] -s [--] [arg ...]\n"
    "\n"
    "Run a private shell with exported values. With -c, name becomes $0.\n"
    "Use -s or omit the file to read commands from stdin up to EOF. On a terminal use Ctrl-D to finish. Input is read one complete command at a time. A read in the script can consume the next record.\n"
    "Options: -C -e -f -u -x. See help set.\n"
    "\n"
    "Example: sh -es -- Friday < plan\n"
    "There is no process ID. $$ expands to an empty string. Use mktemp for a new temporary file and stop on failure.\n"
    "  tmp=$(mktemp /tmp/report.XXXXXX) || exit 1\n"
    "  echo ready >\"$tmp\"\n"
    "  cat \"$tmp\"\n"
    "  rm \"$tmp\"\n"
    "\n"
    "Use help . to run a file in the current environment.\n"
    "Pipelines run in sequence using /tmp. Execution is limited to 16 levels and nested sources to eight, including the original input. No background jobs or Bash syntax.\n"
    "\n"
    "Returns the last command or exit status. 2 indicates an error and 130 can indicate cancellation. See help trap.\n")

HELP_PAGE(
    "getopts", 138,
    "Usage: getopts optstring name [arg ...]\n"
    "\n"
    "Read one short option from the arguments or from \"$@\". Put a colon after an option that needs a value. OPTARG holds that value. OPTIND starts at 1. Set OPTIND=1 before a fresh scan.\n"
    "\n"
    "Example:\n"
    "  set -- -a -b value file\n"
    "  while getopts ab: opt\n"
    "  do echo \"$opt $OPTARG\"\n"
    "  done\n"
    "  shift $((OPTIND - 1))\n"
    "\n"
    "A leading colon suppresses diagnostics. Then ? means unknown option and : means missing value. OPTARG holds the option letter. Otherwise either error gives ? and a diagnostic.\n"
    "Status 0 for an option, 1 at -- or end, 2 on usage or assignment error.\n")

HELP_PAGE(
    "readonly", 139,
    "Usage: readonly [-p]\n"
    "       readonly [--] NAME[=value] ...\n"
    "\n"
    "Set a value if supplied and protect the name against assignment and unset in this shell. Use export separately to pass a value to a new sh. The child can change its copy.\n"
    "\n"
    "With no names, print shell-quoted declarations. Example:\n"
    "  readonly folder=\"My Files\"\n"
    "Reassigning a protected name stops the script with status 2.\n")

HELP_PAGE(
    "exec", 140,
    "Usage: exec redirection ...\n"
    "\n"
    "Keep redirections for the rest of this script or submitted command list. The next prompt restores its streams. Child shells keep their own changes. Program replacement is unavailable.\n"
    "\n"
    "Example:\n"
    "  exec 3>log 4>&3\n"
    "  echo one >&3\n"
    "  exec 3>&-\n"
    "  echo two >&4\n"
    "  exec 4>&-\n"
    "\n"
    "Descriptors 0 to 9 are applied left to right. Copies share a file mark. Use <& for input copies. Use >&- or <&- to close. Up to 16 redirections per command, including up to eight here-documents. No <>. Failed exec redirections stop the script.\n")

HELP_PAGE(
    "trap", 141,
    "Usage: trap [--] action EXIT|INT ...\n"
    "       trap - EXIT|INT ...\n"
    "       trap\n"
    "\n"
    "In a script, quote the action to defer expansion. EXIT (0) runs once when this shell finishes. INT (2) runs first on local Ctrl-C or Command-period. Cleanup sees the status in $?. An explicit exit 130 alone does not trigger INT.\n"
    "\n"
    "Example:\n"
    "  trap 'echo \"finished with $?\" >&2' EXIT\n"
    "\n"
    "Use - to clear an action. With no arguments, list actions. Functions and dot scripts share the caller's traps. A child shell starts with none. Interrupts cannot be ignored. Remote disconnect and shutdown can prevent cleanup. Other signals are unavailable.\n")

HELP_PAGE(
    "eval", 142,
    "Usage: eval [word ...]\n"
    "\n"
    "Join arguments with spaces and parse them as commands in the current shell. Quote literal text to delay expansion until evaluation. Only evaluate trusted input.\n"
    "\n"
    "Example:\n"
    "  x=Friday\n"
    "  eval 'echo \"$x\"'\n"
    "\n"
    "Returns the command status or 0 with no arguments. The usual sh nesting limits apply. See help sh.\n")

HELP_PAGE("command", 143,
          "Usage: command -v [--] name | command [--] name [args ...]\n"
          "\n"
          "-v reports one alias, builtin, function, reserved word or executable.\n"
          "Run a command bypassing functions. Use normal builtin and PATH lookup.\n"
          "Returns its status. No -p or -V.\n"
          "Query status: 0 found (or no name), 127 missing, 2 usage.\n"
          "\n"
          "Example:\n"
          "  command -v ls\n")

HELP_PAGE("time", 144,
          "Usage: time [--] command [argument ...]\n"
          "\n"
          "Run a command and print elapsed wall time to stderr, in seconds.\n"
          "Native 60 Hz ticks; includes command loading and execution.\n"
          "No kernel CPU accounting: user/sys and -p are not fabricated.\n"
          "Times one command, not an entire surrounding pipeline.\n"
          "Parent shell state is restored; status is the command's status.\n"
          "\n"
          "Example:\n"
          "  time ls /mnt\n")

HELP_PAGE(
    "export", 145,
    "Usage: export [-p]\n"
    "       export NAME[=VALUE] ...\n"
    "\n"
    "Pass variables to child commands. An assignment also sets the value.\n"
    "\n"
    "Options:\n"
    "  -p\tPrint shell-quoted exports, including unset names. This is also the default with no operands.\n"
    "Private variables stay in the shell. Names, values and entries grow with available memory.\n"
    "\n"
    "Example:\n"
    "  export PATH=/bin:/usr/bin\n"
    "\n"
    "Exit status: 0 success, 2 invalid name/allocation failure. See help unset.\n")

HELP_PAGE("unset", 146,
          "Usage: unset [-v|-f] NAME ...\n"
          "\n"
          "Remove variables or functions. An absent name succeeds.\n"
          "\n"
          "Options:\n"
          "  -v\tRemove variables (default).\n"
          "  -f\tRemove functions.\n"
          "Read-only names are protected. See help readonly and help export.\n")

HELP_PAGE(
    "shift", 147,
    "Usage: shift [count]\n"
    "\n"
    "Drop positional arguments; default one. A decimal count must be 0 through $# inclusive.\n"
    "\n"
    "Exit status: 0 success, 1 negative/excessive count, 2 invalid or extra operand. Rejection preserves arguments.\n")

HELP_PAGE(
    ".", 148,
    "Usage: . file [argument ...]\n"
    "\n"
    "Read a script in the current shell. Variable and function changes persist.\n"
    "With no arguments, positional changes also persist. Explicit arguments are scoped to the script.\n"
    "Supply a file path; the shell does not search PATH.\n"
    "\n"
    "Exit status: script result, 2 read/parse error, 130 cancelled. See help sh.\n")

HELP_PAGE("return", 149,
          "Usage: return [status]\n"
          "\n"
          "Return from a function or script; default status is the last command's.\n"
          "Accept one signed decimal status in the native 32-bit int range.\n"
          "Invalid/extra operands or use outside a function/script return 2 without returning.\n")

HELP_PAGE(
    "exit", 150,
    "Usage: exit [status]\n"
    "\n"
    "Exit the script or remote session, or quit Clarice at the local interactive prompt.\n"
    "Default status is the last command's; accept one signed decimal status in the native 32-bit int range.\n"
    "Invalid/extra operands return 2 without exiting.\n")

HELP_PAGE("system-info", 151,
          "Usage: system-info\n"
          "\n"
          "Show the running Clarice build, hardware, System, application switching and network registration. "
          "Omit disk paths, computer names and addresses. No network driver is opened. "
          "Unknown means that the System could not confirm the value.\n"
          "\n"
          "Example: system-info > report\n"
          "Status 0 report written, 1 output error, 2 usage.\n")

HELP_PAGE("confirm", 152,
          "Usage: confirm MESSAGE\n"
          "\n"
          "Ask for approval. OK returns success without printing text.\n"
          "Use a local foreground terminal and a one-line message of 1 to 80 bytes.\n"
          "Status 0 accepted, 1 cancelled, 2 unavailable or error.\n")

HELP_PAGE("prompt", 153,
          "Usage: prompt MESSAGE\n"
          "\n"
          "Read one visible line, up to 255 bytes. Never use for passwords. Prints the line on success.\n"
          "Use a local foreground terminal and a one-line message of 1 to 80 bytes.\n"
          "Status 0 accepted, 1 cancelled, 2 unavailable or error.\n")

HELP_PAGE("choose", 154,
          "Usage: choose [MESSAGE]\n"
          "\n"
          "Open the Macintosh file picker. Print an absolute Clarice path on success. Quote the result when using it.\n"
          "Use a local foreground terminal and a one-line message of 1 to 80 bytes.\n"
          "Status 0 accepted, 1 cancelled, 2 unavailable or error.\n")

HELP_PAGE(
    "clarice", 155,
    "Usage: clarice COMMAND [ARGUMENTS]\n\n"
    "Inspect this installation or manage commands in /bin.\n"
    "Use Install Clarice for offline upgrades, repair or removal.\n\n"
    "Inspection:\n"
    "  --version\tShow the installed build.\n"
    "  info\tShow hardware and free application memory.\n"
    "  list\tList recorded versions.\n"
    "  verify\tCheck tool data forks and both Core forks when recorded. Missing checksums or mismatches return 1.\n\n"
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
    "Example:\n  clarice update --check\n")

HELP_PAGE(
    "alias", 156,
    "Usage: alias [NAME[=VALUE] ...]\nUse an identifier. Quote values containing spaces.\n"
    "Expand unquoted command names once, starting with the next parsed input.\n"
    "New sh scripts start without aliases. Example: alias ll='ls -l'\n")

HELP_PAGE(
    "unalias", 157,
    "Usage: unalias NAME ... | unalias -a\nRemove named aliases or all aliases.\n")

HELP_PAGE(
    "type", 158,
    "Usage: type [-a] NAME ...\nShow the effective command, or all matches in search order.\n")

HELP_PAGE(
    "which", 159,
    "Usage: which NAME ...\nPrint the first executable path. The /bin paths for cat, cp, ls, mv and rm can select builtins.\n")

HELP_PAGE(
    "builtin", 160,
    "Usage: builtin NAME [args ...] or /builtin/NAME [args ...]\nSelect the exact shell builtin, bypassing functions and PATH.\n")

HELP_PAGE(
    "appinstall", 161,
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
    "Exit status: 0 success, 1 install error, 2 usage, 126 bad CLX, 130 cancelled.\n")

HELP_PAGE(
    "open", 162,
    "Usage: open [--] file | open -a application document\n"
    "\n"
    "Launch a Macintosh APPL by path from the local terminal. Quote spaces.\n"
    "With MultiFinder, switch back to the same shell. With Finder alone, Clarice quits; reopen it from Finder.\n"
    "For documents, use Finder records on mounted disks. Choose an application with -a if missing or ambiguous.\n"
    "\n"
    "Exit status: 0 launch accepted, 1 launch error, 2 usage, 130 cancelled. A failed transfer after quit is reported by alert.\n")

HELP_PAGE(
    "umount", 163,
    "Usage: umount [--] /mnt/VOLUME | /dev/drive.N | native:VOLUME:\n"
    "\n"
    "Unmount one mounted HFS volume. Leave the disk inserted.\n"
    "Use mount or df to check the current volume and drive.\n"
    "Close open files and leave the volume first. The System, Clarice, and active or saved shell directories are protected.\n"
    "\n"
    "Example:\n"
    "  umount /mnt/Untitled\n"
    "\n"
    "Exit status: 0 unmounted, 1 refusal or error, 2 usage, 130 cancelled before unmount.\n")

HELP_PAGE(
    "eject", 164,
    "Usage: eject [--] /mnt/VOLUME | native:VOLUME:\n"
    "\n"
    "Unmount and eject one standard Apple HFS floppy.\n"
    "Close all files and leave the disk first. No force option.\n"
    "Other drives and whole SCSI targets are refused. If ejection fails after unmount, check the disk before continuing.\n"
    "\n"
    "Example:\n"
    "  eject /mnt/Untitled\n"
    "\n"
    "Exit status: 0 native eject succeeded, 1 refusal or error, 2 usage, 130 cancelled before unmount.\n")

HELP_PAGE(
    "cd", 165,
    "Usage: cd [directory]\n"
    "\n"
    "Change shell directory; the default is HOME. Mounted volumes are under /mnt.\n"
    "Use ls /builtin to list built-in commands. You cannot cd there.\n")

HELP_PAGE(
    "pwd", 166,
    "Usage: pwd\n"
    "\n"
    "Print the full current shell path.\n")

HELP_PAGE(
    "echo", 167,
    "Usage: echo [word ...]\n"
    "\n"
    "Print arguments separated by spaces and a newline; no option processing.\n")

HELP_PAGE(
    "printf", 168,
    "Usage: printf [--] format [argument ...]\n"
    "\n"
    "Format arguments to stdout. Repeat the format while arguments remain.\n"
    "Conversions: %s %b %c %d %i %u %o %x %X and %%.\n"
    "Use numbers or * for width and precision. Integer flags - + space 0 #.\n"
    "Each * takes a decimal argument. Negative width left-aligns; negative precision is omitted.\n"
    "Integers are 32-bit. No floating conversions. Example: printf '%*.*s' 6 3 abcde\n"
    "Missing arguments give empty strings or zero. Numbers accept base prefixes and a quoted character.\n"
    "%b decodes escapes; its " HELP_BACKSLASH "c stops all output.\n"
    "Escapes: " HELP_BACKSLASH "a " HELP_BACKSLASH "b " HELP_BACKSLASH "f " HELP_BACKSLASH "n " HELP_BACKSLASH "r " HELP_BACKSLASH "t " HELP_BACKSLASH "v " HELP_BACKSLASH HELP_BACKSLASH " and octal. Binary NUL is preserved.\n"
    "\n"
    "Example:\n"
    "  printf '%s" HELP_BACKSLASH "n' \"$@\"\n"
    "\n"
    "Exit status: 0 success, 1 bad number/output error, 2 bad format, 130 cancelled.\n")

HELP_PAGE(
    "true", 169,
    "Usage: true [argument ...]\n"
    "\n"
    "Return success.\n")

HELP_PAGE(
    "false", 170,
    "Usage: false [argument ...]\n"
    "\n"
    "Return status 1.\n")

HELP_PAGE(
    ":", 171,
    "Usage: : [argument ...]\n"
    "\n"
    "No operation; return success.\n")

HELP_PAGE(
    "break", 172,
    "Usage: break\n"
    "\n"
    "Leave the current loop; numeric levels unsupported.\n")

HELP_PAGE(
    "continue", 173,
    "Usage: continue\n"
    "\n"
    "Start the next iteration; numeric levels unsupported.\n")

HELP_PAGE(
    "history", 174,
    "Usage: history [on|off|clear]\n"
    "\n"
    "List up to 128 local commands. Use Up and Down to recall them.\n"
    "  off\tStop recording. Previously saved lines remain visible.\n"
    "  on\tResume recording.\n"
    "  clear\tErase the saved local list in /etc/clarice/clarice.history.\n"
    "Remote line recall is separate. Use the scrollbar for terminal output.\n")

HELP_PAGE(
    "prefs", 175,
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
    "Exit status: 0 success, 1 apply/save failure, 2 invalid setting.\n")

HELP_PAGE(
    "status", 176,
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
    "Exit status: 0 success, 2 invalid arguments.\n")

HELP_PAGE(
    "clear", 177,
    "Usage: clear\n"
    "\n"
    "Clear the terminal display.\n")

HELP_PAGE(
    "selftest", 178,
    "Usage: selftest\n\n"
    "Check text searches, drawing, parsing and command completion locally. "
    "Run 10,000 searches and print the time in ticks.\n"
    "Exit status: 0 passed, 1 failed, 2 usage, 130 cancelled.\n")

HELP_PAGE(
    "checks", 179,
    "Usage: checks\n\n"
    "Run selftest, check the /bin paths for the ls, cat, cp, mv and rm builtins and read the file signatures of grep and wc in /bin. "
    "Runs locally without executing the tools or writing test files.\n"
    "Exit status: 0 passed, 1 failed, 2 usage, 130 cancelled.\n")

HELP_PAGE(
    "scrollbench", 180,
    "Usage: scrollbench [quick|native|cached]\n\n"
    "Test local scrolling. This replaces the visible transcript. Use Monaco 9.\n"
    "  quick\tRun a shorter sample of the full test.\n"
    "  native, cached\tCompare each view with a full redraw. Use 80 columns.\n"
    "Show results and save a new report in /tmp only if absent. Existing reports are kept.\n"
    "Exit status: 0 passed, 1 failed, 2 usage or display, 130 cancelled.\n")

HELP_PAGE(
    "pbcopy", 181,
    "Usage: pbcopy\n\nRead local MacRoman text from standard input. End keyboard input with Ctrl+D on an empty line.\n\nExample:\n  ls | pbcopy\n")

HELP_PAGE(
    "pbpaste", 182,
    "Usage: pbpaste\n\nWrite local clipboard text with Unix line endings.\n\nExample:\n  pbpaste | sort\n")

HELP_PAGE("paths", 183,
          "Clarice paths\n"
          "  /home\tYour files and default startup folder.\n"
          "  /bin\tInstalled commands.\n"
          "  /etc\tConfiguration and startup scripts.\n"
          "  /sys\tRead-only mac, clarice and volumes facts. Use absolute paths.\n"
          "  /tmp\tTemporary files.\n"
          "  /mnt\tVolumes mounted in Finder.\n"
          "  FILE/..namedfork/rsrc\tRead raw resource bytes. Input only.\n"
          "Use df or ls /mnt to find disk names. Quote spaces.\n"
          "  ls '/mnt/My Disk'\n"
          "  ls 'native:My Disk:'\n"
          "For a slash in a disk name, quote the path and use " HELP_BACKSLASH "/.\n"
          "  cd '/mnt/Macintosh SE" HELP_BACKSLASH "/30'\n"
          "For a file called a/b, use cat 'a%2Fb'.\n"
          "Tab cycles matching disks. %2F and %25 still mean slash and percent.\n")

HELP_PAGE(
    "diagnostics", 184,
    "Diagnostics\n"
    "  status\tShow terminal and memory details.\n"
    "  status runtime\tShow the last utility's memory and timing.\n"
    "  selftest\tTest searches, drawing and parsing.\n"
    "  checks\tRun selftest and check builtin paths and tool headers.\n"
    "  scrollbench\tReplace the displayed text and save a new report in /tmp if absent.\n"
    "Use help NAME to read about a test without starting it.\n")

HELP_PAGE(
    "help", 185,
    "Usage: help [name]\n"
    "       help --help\n\n"
    "Use help NAME for a built-in or installed tool. Try help echo. "
    "Some commands treat --help as data or an operand.\n"
    "For a long page, try help ls | more. Press Space to continue or q to quit.\n"
    "See help builtins, help commands, help paths or help diagnostics.\n\n"
    "Exit status: 0 success, 1 unknown topic, 2 too many arguments.\n")

HELP_PAGE(
    "remote", 186,
    "Usage: remote status\n"
    "       remote off\n\n"
    "Use remote status to check Telnet, serial and FTP. All start disabled. "
    "Use Preferences to control one service.\n"
    "remote off requests a stop for ALL THREE services. It may be refused during a session "
    "or deferred while a transfer closes. Check remote status again.\n"
    "One remote shell and one executing shell command at a time. Local input stays editable.\n\n"
    "Exit status: 0 success, 1 stop pending or refused, 2 usage.\n")

HELP_PAGE(NULL, 187,
          "Use help NAME for options. Try help ls | more.\n"
          "Files    ls cp mv rm mkdir rmdir touch ln find\n"
          "         readlink file du df mktemp hfsattrib stat\n"
          "Paths    cd pwd basename dirname hfspath\n"
          "Text     cat grep sed awk sort cut tr wc uniq\n"
          "         head tail tee more less vi macroman\n"
          "Binary   cmp cksum dd od hexdump strings split rsrc gzip gunzip\n"
          "Mac      open umount eject macarchive prefs\n"
          "         clear pbcopy pbpaste tty stty reset tput\n"
          "Network  ipconfig ping wget ftp ftpget ftpput ftpd\n"
          "         telnet telnetd remote serial seriald kermit\n"
          "Storage  mount lsblk lsscsi lsdrivers lsadb\n"
          "System   clarice appinstall free sleep printenv\n"
          "         uname gestalt date macerr\n"
          "Shell    help history alias unalias env time command type which\n"
          "         builtin echo printf export unset set shift read sh . test [\n"
          "         getopts readonly trap exec eval true false :\n"
          "         break continue return exit\n"
          "Dialogs  confirm prompt choose\n"
          "Tests    system-info status selftest checks scrollbench\n"
          "help NAME | more   help commands | more\n"
          "help builtins      help paths   help diagnostics\n")
