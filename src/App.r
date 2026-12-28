#include "Types.r"
resource 'SIZE' (-1) {
    reserved, acceptSuspendResumeEvents, reserved, canBackground,
    needsActivateOnFGSwitch, backgroundAndForeground, dontGetFrontClicks,
    ignoreChildDiedEvents, is32BitCompatible, notHighLevelEventAware,
    onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
    reserved, reserved, reserved,
#ifdef CLARICE_AWK_RESOURCE
    1536 * 1024, 1536 * 1024
#else
    768 * 1024, 768 * 1024
#endif
};

resource 'DLOG' (140) {
    {42, 32, 310, 480}, dBoxProc, invisible, noGoAway, 0x0, 140, "Preferences", 0
};
/* Keep each page contiguous for preferences-pages.inc. Values start at 232.
 * Dialog Manager frames extend three pixels outside an EditText rectangle. */
resource 'DITL' (140) {{
    {231, 350, 253, 432}, Button { enabled, "OK" };
    {231, 256, 253, 338}, Button { enabled, "Cancel" };
    {14, 14, 79, 104}, UserItem { enabled };
    {80, 14, 145, 104}, UserItem { enabled };
    {146, 14, 211, 104}, UserItem { enabled };
    {12, 122, 32, 428}, UserItem { disabled };
    /* Terminal, 7-20 */
    {44, 122, 62, 224}, StaticText {disabled, "Font:"};
    {40, 232, 62, 428}, UserItem { enabled };
    {76, 122, 94, 224}, StaticText {disabled, "Size:"};
    {72, 232, 94, 296}, UserItem { enabled };
    {76, 310, 94, 428}, StaticText {disabled, "points"};
    {108, 122, 124, 224}, StaticText {disabled, "Columns:"};
    {108, 235, 124, 293}, EditText {enabled, "70"};
    {108, 310, 124, 360}, StaticText {disabled, "Rows:"};
    {108, 367, 124, 425}, EditText {enabled, "24"};
    {140, 122, 158, 224}, StaticText {disabled, "Scrollback:"};
    {136, 232, 158, 428}, UserItem {enabled};
    {170, 120, 188, 296}, CheckBox { enabled, "Reverse colours" };
    {170, 308, 188, 428}, CheckBox { enabled, "Fill screen" };
    {194, 120, 212, 428}, CheckBox { enabled, "Redraw while dragging" };
    /* Shell, 21-29 */
    {44, 122, 62, 224}, StaticText {disabled, "Control key:"};
    {40, 232, 62, 428}, UserItem {enabled};
    {84, 122, 102, 224}, StaticText {disabled, "Prompt:"};
    {80, 338, 102, 428}, Button {enabled, "Edit..."};
    {124, 122, 142, 224}, StaticText {disabled, "Startup folder:"};
    {120, 338, 142, 428}, Button {enabled, "Change..."};
    {124, 232, 142, 330}, StaticText {disabled, "/home"};
    {170, 122, 208, 428}, StaticText {disabled, "The startup folder takes effect the next time you open Clarice."};
    {84, 232, 102, 330}, StaticText {disabled, ""};
    /* Services, 30-39 */
    {44, 122, 62, 224}, StaticText {disabled, "Telnet"};
    {44, 232, 62, 330}, StaticText {disabled, "Off"};
    {40, 338, 62, 428}, Button {enabled, "Settings..."};
    {84, 122, 102, 224}, StaticText {disabled, "Serial"};
    {84, 232, 102, 330}, StaticText {disabled, "Off"};
    {80, 338, 102, 428}, Button {enabled, "Settings..."};
    {124, 122, 142, 224}, StaticText {disabled, "FTP"};
    {124, 232, 142, 330}, StaticText {disabled, "Off"};
    {120, 338, 142, 428}, Button {enabled, "Settings..."};
    {170, 122, 208, 428}, StaticText {disabled, "Server changes take effect immediately. Cancel here leaves them in place."}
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
    {12, 14, 32, 372}, RadioButton { enabled, "Home (/home)" };
    {40, 14, 60, 372}, RadioButton { enabled, "Custom folder:" };
    {71, 19, 89, 369}, EditText { enabled, "" };
    {104, 16, 162, 372}, StaticText { disabled, "Absolute /path or native:Volume:Folder:. Up to 255 bytes. Used next launch; /etc/profile may change it." }
}};

resource 'DLOG' (145) {
    {60, 60, 258, 452}, dBoxProc, visible, noGoAway, 0x0, 145, "Shell prompt", 0
};
resource 'DITL' (145) {{
    {160, 290, 182, 372}, Button { enabled, "OK" };
    {160, 196, 182, 278}, Button { enabled, "Cancel" };
    {14, 16, 36, 128}, Button { enabled, "Default" };
    {14, 138, 36, 250}, Button { enabled, "Full path" };
    {14, 260, 36, 372}, Button { enabled, "Minimal" };
    {55, 19, 73, 369}, EditText { enabled, "" };
    {92, 16, 148, 372}, StaticText { disabled, "%m computer name, %1~ folder, %~ home-relative path, %/ absolute path, %% percent. Edit the format to customise it." };
    {164, 16, 182, 182}, StaticText { disabled, "" }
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
/* Service dialogs use the same field inset. Keep the password at item 7. */
resource 'DITL' (142) {{
    {228, 290, 250, 372}, Button {enabled, "Apply"};
    {228, 196, 250, 278}, Button {enabled, "Cancel"};
    {16, 16, 34, 171}, StaticText {disabled, "Allowed IP or network:"};
    {16, 185, 34, 329}, EditText {enabled, ""};
    {48, 16, 66, 171}, StaticText {disabled, "Port:"};
    {48, 185, 66, 249}, EditText {enabled, "2323"};
    {80, 185, 98, 369}, EditText {enabled, ""};
    {130, 14, 148, 372}, CheckBox {enabled, "Enable now (off after Clarice restarts)"};
    {80, 16, 117, 171}, StaticText {disabled, "Password:\rBlank for no change"};
    {164, 16, 198, 370}, StaticText {disabled, "One remote shell. Telnet sends passwords and data without encryption."};
    {14, 342, 36, 372}, Button {enabled, "?"};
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
    {16, 16, 34, 171}, StaticText {disabled, "Device:"};
    {16, 185, 34, 369}, EditText {enabled, ""};
    {48, 16, 66, 171}, StaticText {disabled, "Baud:"};
    {48, 185, 66, 249}, EditText {enabled, "57600"};
    {80, 185, 98, 369}, EditText {enabled, ""};
    {130, 14, 148, 372}, CheckBox {enabled, "Enable now (off after Clarice restarts)"};
    {80, 16, 117, 171}, StaticText {disabled, "Password:\rBlank for no change"};
    {164, 16, 218, 370}, StaticText {disabled, "Modem or printer, 4800/9600/19200/38400/57600 baud, 8N1, no flow control. Password required. Plain text serial. Apply disconnects the serial session."}
}};

resource 'DLOG' (146) {
    {76, 54, 174, 458}, dBoxProc, visible, noGoAway, 0x0, 146, "Find", 0
};
resource 'DITL' (146) {{
    {64, 304, 86, 387}, Button { enabled, "Find" };
    {64, 202, 86, 286}, Button { enabled, "Cancel" };
    {8, 14, 26, 396}, StaticText { disabled, "Find in transcript (exact text, up to 63 characters):" };
    {32, 16, 52, 386}, EditText { enabled, "" };
    {60, 300, 90, 391}, UserItem { disabled }
}};

resource 'DLOG' (147) {
    {35, 28, 313, 484}, dBoxProc, visible, noGoAway, 0x0, 147, "FTP server", 0
};
resource 'DITL' (147) {{
    {246, 353, 268, 439}, Button {enabled, "Start"};
    {246, 252, 268, 337}, Button {enabled, "Cancel"};
    {16, 16, 34, 171}, StaticText {disabled, "Allowed IP or network:"};
    {16, 185, 34, 396}, EditText {enabled, ""};
    {48, 16, 66, 171}, StaticText {disabled, "Control port:"};
    {48, 185, 66, 249}, EditText {enabled, "2121"};
    {80, 185, 98, 436}, EditText {enabled, ""};
    {80, 16, 98, 171}, StaticText {disabled, "Password:"};
    {48, 264, 66, 361}, StaticText {disabled, "Passive port:"};
    {48, 372, 66, 436}, EditText {enabled, "2122"};
    {112, 16, 130, 171}, StaticText {disabled, "Shared folder:"};
    {112, 185, 130, 436}, EditText {enabled, "/home/share"};
    {143, 14, 161, 216}, CheckBox {enabled, "Allow writes and deletes"};
    {143, 262, 161, 439}, CheckBox {enabled, "Allow file replacement"};
    {173, 16, 207, 439}, StaticText {disabled, "Use a trusted network. FTP sends passwords and files as plain text. Login: clarice. Settings last until stopped."};
    {211, 16, 245, 439}, StaticText {disabled, "Off. Share an existing folder. Read-only by default."};
    {14, 409, 36, 439}, Button {enabled, "?"}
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
