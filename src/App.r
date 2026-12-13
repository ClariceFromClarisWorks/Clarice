#include "Types.r"
resource 'SIZE' (-1) {
    reserved, acceptSuspendResumeEvents, reserved, canBackground,
    needsActivateOnFGSwitch, backgroundAndForeground, dontGetFrontClicks,
    ignoreChildDiedEvents, is32BitCompatible, notHighLevelEventAware,
    onlyLocalHLEvents, notStationeryAware, dontUseTextEditServices,
    reserved, reserved, reserved, 768 * 1024, 768 * 1024
};

resource 'DLOG' (140) {
    {36, 75, 306, 435}, dBoxProc, visible, noGoAway, 0x0, 140, "Preferences", 0
};
resource 'DITL' (140) {{
    {238, 260, 260, 340}, Button { enabled, "OK" };
    {238, 168, 260, 248}, Button { enabled, "Cancel" };
    {10, 16, 28, 125}, StaticText { disabled, "Bitmap fonts" };
    {38, 16, 56, 125}, StaticText { disabled, "Installed font:" };
    {36, 132, 58, 338}, UserItem { enabled };
    {70, 16, 88, 120}, StaticText { disabled, "Size (6-24):" };
    {68, 132, 90, 236}, UserItem { enabled };
    {98, 16, 116, 120}, StaticText { disabled, "Columns:" };
    {98, 132, 116, 174}, EditText { enabled, "66" };
    {70, 244, 88, 348}, CheckBox { enabled, "Dark" };
    {128, 16, 146, 125}, StaticText { disabled, "Scrollback:" };
    {126, 132, 148, 338}, UserItem { enabled };
    {212, 16, 230, 172}, CheckBox { enabled, "Fill screen" };
    {186, 16, 204, 125}, StaticText { disabled, "Control key:" };
    {184, 132, 206, 338}, UserItem { enabled };
    {154, 16, 176, 172}, Button { enabled, "Telnet server..." };
    {154, 180, 176, 338}, Button { enabled, "Serial server..." };
    {98, 190, 116, 275}, StaticText { disabled, "Rows:" };
    {98, 290, 116, 338}, EditText { enabled, "24" };
    {210, 180, 232, 338}, Button { enabled, "Startup folder..." };
    {10, 132, 28, 338}, CheckBox { enabled, "Redraw while dragging" };
    {238, 16, 260, 152}, Button { enabled, "Prompt..." }
}};
resource 'ALRT' (141) {
    {100, 65, 220, 445},
    141,
    {OK, visible, sound1, OK, visible, sound1, OK, visible, sound1, OK, visible, sound1},
    0
};
resource 'DITL' (141) {{
    {78, 278, 100, 358}, Button {enabled, "OK"};
    {14, 70, 65, 360}, StaticText {disabled, "Use size 6-24 and positive columns/rows. Dimensions are clamped to the screen and selected font."}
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
    {130, 16, 150, 372}, StaticText { disabled, "" }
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
    {12, 16, 30, 170}, StaticText {disabled, "Allowed peer (IPv4):"};
    {12, 180, 30, 370}, EditText {enabled, ""};
    {42, 16, 60, 170}, StaticText {disabled, "Port:"};
    {42, 180, 60, 260}, EditText {enabled, "2323"};
    {96, 180, 114, 370}, EditText {enabled, ""};
    {130, 16, 148, 370}, CheckBox {enabled, "Enable now (off after Clarice restarts)"};
    {78, 16, 118, 172}, StaticText {disabled, "Password: blank keeps existing"};
    {164, 16, 218, 370}, StaticText {disabled, "One remote shell. Password required. Telnet sends data without encryption; use only a trusted network. Apply disconnects any remote session."}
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
