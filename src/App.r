#include "Types.r"
resource 'SIZE' (-1) {
    reserved, acceptSuspendResumeEvents, reserved, canBackground,
    needsActivateOnFGSwitch, backgroundAndForeground, dontGetFrontClicks,
    ignoreChildDiedEvents, is32BitCompatible, notHighLevelEventAware,
    onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
    reserved, reserved, reserved, 768 * 1024, 768 * 1024
};

resource 'DLOG' (140) {
    {42, 32, 310, 480}, dBoxProc, invisible, noGoAway, 0x0, 140, "Preferences", 0
};
/* Page ranges match preferences-pages.inc. Keep each page contiguous. */
resource 'DITL' (140) {{
    {231, 350, 253, 432}, Button { enabled, "OK" };
    {231, 256, 253, 338}, Button { enabled, "Cancel" };
    {14, 14, 79, 104}, UserItem { enabled };
    {80, 14, 145, 104}, UserItem { enabled };
    {146, 14, 211, 104}, UserItem { enabled };
    {12, 122, 32, 428}, UserItem { disabled };
    /* Terminal, 7-20 */
    {43, 122, 61, 210}, StaticText {disabled, "Font:"};
    {40, 212, 62, 428}, UserItem { enabled };
    {75, 122, 93, 210}, StaticText {disabled, "Size:"};
    {72, 212, 94, 300}, UserItem { enabled };
    {76, 312, 94, 428}, StaticText {disabled, "points"};
    {107, 122, 125, 209}, StaticText {disabled, "Columns:"};
    {107, 215, 125, 260}, EditText {enabled, "70"};
    {107, 305, 125, 366}, StaticText {disabled, "Rows:"};
    {107, 380, 125, 425}, EditText {enabled, "24"};
    {142, 122, 160, 210}, StaticText {disabled, "Scrollback:"};
    {139, 212, 161, 355}, UserItem {enabled};
    {172, 122, 190, 278}, CheckBox { enabled, "Reverse colours" };
    {172, 292, 190, 430}, CheckBox { enabled, "Fill screen" };
    {196, 122, 214, 432}, CheckBox { enabled, "Redraw while dragging" };
    /* Shell, 21-29 */
    {45, 122, 63, 240}, StaticText {disabled, "Control key:"};
    {42, 256, 64, 428}, UserItem {enabled};
    {83, 122, 101, 184}, StaticText {disabled, "Prompt:"};
    {80, 312, 102, 428}, Button {enabled, "Edit..."};
    {122, 122, 140, 249}, StaticText {disabled, "Startup folder:"};
    {119, 312, 141, 428}, Button {enabled, "Change..."};
    {153, 122, 173, 428}, StaticText {disabled, "/home"};
    {183, 122, 215, 428}, StaticText {disabled, "The startup folder takes effect the next time you open Clarice."};
    {83, 187, 101, 305}, StaticText {disabled, ""};
    /* Services, 30-39 */
    {47, 122, 65, 220}, StaticText {disabled, "Telnet"};
    {47, 246, 65, 304}, StaticText {disabled, "Off"};
    {44, 312, 66, 428}, Button {enabled, "Settings..."};
    {86, 122, 104, 220}, StaticText {disabled, "Serial"};
    {86, 246, 104, 304}, StaticText {disabled, "Off"};
    {83, 312, 105, 428}, Button {enabled, "Settings..."};
    {125, 122, 143, 220}, StaticText {disabled, "FTP"};
    {125, 246, 143, 304}, StaticText {disabled, "Off"};
    {122, 312, 144, 428}, Button {enabled, "Settings..."};
    {169, 122, 211, 428}, StaticText {disabled, "Server changes take effect immediately. Cancel here leaves them in place."}
}};
resource 'ALRT' (141) {
    {100, 65, 220, 445},
    141,
    {OK, visible, sound1, OK, visible, sound1, OK, visible, sound1, OK, visible, sound1},
    0
};
resource 'DITL' (141) {{
    {78, 278, 100, 358}, Button {enabled, "OK"};
    {14, 70, 65, 360}, StaticText {disabled, "Select an installed size and positive columns and rows. Dimensions are clamped to the screen and selected font."}
}};

resource 'DLOG' (144) {
    {65, 60, 277, 452}, dBoxProc, visible, noGoAway, 0x0, 144, "Startup folder", 0
};
resource 'DITL' (144) {{
    {174, 290, 196, 372}, Button { enabled, "OK" };
    {174, 196, 196, 278}, Button { enabled, "Cancel" };
    {12, 16, 32, 372}, RadioButton { enabled, "Home (/home)" };
    {40, 16, 60, 372}, RadioButton { enabled, "Custom folder:" };
    {69, 16, 87, 372}, EditText { enabled, "" };
    {100, 16, 158, 372}, StaticText { disabled, "Absolute /path or native:Volume:Folder:. Up to 255 bytes. Used next launch; /etc/profile may change it." }
}};

resource 'DLOG' (145) {
    {60, 60, 258, 452}, dBoxProc, visible, noGoAway, 0x0, 145, "Shell prompt", 0
};
resource 'DITL' (145) {{
    {158, 290, 182, 372}, Button { enabled, "OK" };
    {158, 196, 182, 278}, Button { enabled, "Cancel" };
    {12, 14, 35, 118}, Button { enabled, "Default" };
    {12, 130, 35, 235}, Button { enabled, "Full path" };
    {12, 247, 35, 355}, Button { enabled, "Minimal" };
    {54, 16, 73, 370}, EditText { enabled, "" };
    {90, 16, 146, 372}, StaticText { disabled, "%m computer name, %1~ folder, %~ home-relative path, %/ absolute path, %% percent. Edit the format to customise it." };
    {162, 16, 182, 182}, StaticText { disabled, "" }
}};
resource 'ALRT' (151) {
    {80, 60, 210, 452},
    151,
    {OK, visible, silent, OK, visible, silent, OK, visible, silent, OK, visible, silent},
    0
};
resource 'DITL' (151) {{
    {92, 300, 114, 372}, Button {enabled, "OK"};
    {14, 16, 82, 370}, StaticText {disabled, "^0"}
}};

#include "update/version.h"
type 'CLUP' { longint; longint; integer; integer; integer; integer; };
resource 'CLUP' (128) {
    'CLU1',
    CLARICE_UPDATE_BUILD,
    0x0600,
    1,
    1,
    2
};

/* Display/package identity supplements CLUP without changing its update ABI. */
type 'CLID' { integer = 1; byte; byte = 0; longint; longint; pstring; pstring; };
resource 'CLID' (128) {
    CLARICE_IS_RELEASE, CLARICE_UPDATE_BUILD, CLARICE_LATEST_PUBLIC_BUILD,
    CLARICE_PUBLIC_VERSION, CLARICE_LATEST_PUBLIC_VERSION
};

resource 'DLOG' (142) {
    {40, 60, 300, 452},
    dBoxProc,
    visible,
    noGoAway,
    0x0,
    142,
    "Telnet server",
    0
};
resource 'DITL' (142) {{
    {228, 290, 250, 372}, Button {enabled, "Apply"};
    {228, 196, 250, 278}, Button {enabled, "Cancel"};
    {12, 16, 30, 170}, StaticText {disabled, "Allowed IP or network"};
    {12, 174, 30, 332}, EditText {enabled, ""};
    {42, 16, 60, 170}, StaticText {disabled, "Port:"};
    {42, 180, 60, 260}, EditText {enabled, "2323"};
    {96, 180, 114, 370}, EditText {enabled, ""};
    {130, 16, 148, 370}, CheckBox {enabled, "Enable now (off after Clarice restarts)"};
    {78, 16, 118, 172}, StaticText {disabled, "Password: blank keeps existing"};
    {164, 16, 198, 370}, StaticText {disabled, "One remote shell. Telnet sends passwords and data without encryption."};
    {10, 344, 32, 374}, Button {enabled, "?"};
    {199, 16, 218, 370}, StaticText {disabled, "Apply disconnects the current session."}
}};

resource 'DLOG' (143) {
    {40, 60, 300, 452},
    dBoxProc,
    visible,
    noGoAway,
    0x0,
    143,
    "Serial server",
    0
};
resource 'DITL' (143) {{
    {228, 290, 250, 372}, Button {enabled, "Apply"};
    {228, 196, 250, 278}, Button {enabled, "Cancel"};
    {12, 16, 30, 170}, StaticText {disabled, "Device:"};
    {12, 180, 30, 370}, EditText {enabled, ""};
    {42, 16, 60, 170}, StaticText {disabled, "Baud:"};
    {42, 180, 60, 260}, EditText {enabled, "57600"};
    {96, 180, 114, 370}, EditText {enabled, ""};
    {130, 16, 148, 370}, CheckBox {enabled, "Enable now (off after Clarice restarts)"};
    {78, 16, 118, 172}, StaticText {disabled, "Password: blank keeps existing"};
    {164, 16, 218, 370}, StaticText {disabled, "Modem or printer, 4800/9600/19200/38400/57600 baud, 8N1, no flow control. Password required. Plain text serial. Apply disconnects the serial session."}
}};

resource 'DLOG' (146) {
    {76, 54, 174, 458}, dBoxProc, visible, noGoAway, 0x0, 146, "Find", 0
};
resource 'DITL' (146) {{
    {64, 304, 86, 387}, Button { enabled, "Find" };
    {64, 202, 86, 286}, Button { enabled, "Cancel" };
    {8, 14, 26, 396}, StaticText { disabled, "Find in transcript (exact text, up to 63 characters):" };
    {32, 16, 52, 386}, EditText { enabled, "" }
}};

resource 'DLOG' (147) {
    {35, 28, 313, 484}, dBoxProc, visible, noGoAway, 0x0, 147, "FTP server", 0
};
resource 'DITL' (147) {{
    {246, 353, 268, 439}, Button {enabled, "Start"};
    {246, 252, 268, 337}, Button {enabled, "Cancel"};
    {12, 15, 30, 170}, StaticText {disabled, "Allowed IP or network"};
    {12, 175, 30, 396}, EditText {enabled, ""};
    {42, 15, 60, 134}, StaticText {disabled, "Control port:"};
    {42, 134, 60, 197}, EditText {enabled, "2121"};
    {72, 175, 90, 436}, EditText {enabled, ""};
    {72, 15, 90, 170}, StaticText {disabled, "Password:"};
    {42, 218, 60, 368}, StaticText {disabled, "Passive port:"};
    {42, 370, 60, 436}, EditText {enabled, "2122"};
    {102, 15, 120, 159}, StaticText {disabled, "Shared folder:"};
    {102, 160, 120, 436}, EditText {enabled, "/home/share"};
    {133, 14, 151, 207}, CheckBox {enabled, "Allow writes and deletes"};
    {133, 218, 151, 440}, CheckBox {enabled, "Allow file replacement"};
    {163, 14, 203, 440}, StaticText {disabled, "Use a trusted network. FTP sends passwords and files as plain text. Login: clarice. Settings last until stopped."};
    {209, 14, 242, 440}, StaticText {disabled, "Off. Share an existing folder. Read-only by default."};
    {10, 407, 32, 439}, Button {enabled, "?"}
}};

resource 'DLOG' (148) {
    {66, 46, 267, 466}, dBoxProc, visible, noGoAway, 0x0, 148, "Allowed IP or network", 0
};
resource 'DITL' (148) {{
    {166, 320, 188, 399}, Button {enabled, "OK"};
    {12, 16, 30, 404}, StaticText {disabled, "Who can connect?"};
    {40, 16, 58, 404}, StaticText {disabled, "One computer: 192.0.2.42 (or add /32)"};
    {64, 16, 82, 404}, StaticText {disabled, "One network: 192.0.2.0/24 (use /1 to /31)"};
    {96, 16, 157, 404}, StaticText {disabled, "Anyone in range can try to sign in. Use a trusted network. Telnet and FTP send passwords and data without encryption."}
}};

resource 'DLOG' (149) {
    {86, 48, 220, 464}, dBoxProc, visible, noGoAway, 0x0, 149, "Confirm", 0
};
resource 'DITL' (149) {{
    {96, 318, 118, 400}, Button {enabled, "OK"};
    {96, 216, 118, 298}, Button {enabled, "Cancel"};
    {14, 16, 86, 400}, StaticText {disabled, ""}
}};

resource 'DLOG' (150) {
    {76, 48, 243, 464}, dBoxProc, visible, noGoAway, 0x0, 150, "Prompt", 0
};
resource 'DITL' (150) {{
    {129, 318, 151, 400}, Button {enabled, "OK"};
    {129, 216, 151, 298}, Button {enabled, "Cancel"};
    {14, 16, 86, 400}, StaticText {disabled, ""};
    {92, 18, 111, 398}, EditText {enabled, ""}
}};

/* Keep a literal backslash in printf examples through Rez expansion. */
#define HELP_BACKSLASH $"5C"
#define HELP_PAGE(name, id, content) data 'CLhp' (id, purgeable) { content $"00" };
#include "shell-help.inc"
#undef HELP_PAGE
#undef HELP_BACKSLASH
