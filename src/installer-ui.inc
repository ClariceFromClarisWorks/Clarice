/* Native installer only. The transaction still owns all catalog changes. */
extern int shell_install_locations(char *, char *, int *);
extern int shell_install_choice(short, int, char *);
extern int shell_install_folder(const char *, short *, long *);
extern int shell_install_offline(char *, int, const char *, const char *, int);
extern int shell_uninstall(const char *, const char *, int);

enum InstallPage { OFFER, FOLDERS, SKIP_WARNING, REMOVE_WARNING, WORKING, RESULT };
enum {
    PRIMARY = 1,
    CANCEL_BUTTON,
    ALTERNATIVE,
    PANEL,
    BACKUP_BOX,
    DELETE_BOX,
    APP_FOLDER,
    DATA_FOLDER,
    DEFAULT_RING
};
static DialogPtr installer_dialog;
static enum InstallPage installer_page;
static InstallDetails details;
static int installer_fixed, installer_error, installer_backup, installer_remove_data;
static int installer_cancel, installer_committing, installer_choice, installer_removing;
static char installer_core[256], installer_data[256];
static char installer_heading[64], installer_detail[128], installer_message[256];
static char installer_line[256], installer_reason[256];
static unsigned installer_used, installer_step, installer_steps;
static unsigned long installer_last_poll, installer_frame;
static unsigned installer_visible;

static ControlHandle installer_control(short item) {
    short type;
    Handle handle;
    Rect r;
    GetDialogItem(installer_dialog, item, &type, &handle, &r);
    return (ControlHandle)handle;
}
static void installer_title(short item, const char *text) {
    unsigned char label[64];
    size_t n = strlen(text);
    if (n > sizeof label - 1)
        n = sizeof label - 1;
    label[0] = n;
    memcpy(label + 1, text, n);
    SetControlTitle(installer_control(item), label);
}

static void installer_row(int x, int y, const char *text) {
    int n = strlen(text);
    MoveTo(x, y);
    if (TextWidth((Ptr)text, 0, n) > 428 - x) {
        /* Preserve the volume and leaf, including the actual HFS spelling. */
        int prefix = n > 12 ? 12 : n;
        DrawText((Ptr)text, 0, prefix);
        DrawText("...", 0, 3);
        int left = 428 - x - TextWidth((Ptr)text, 0, prefix) - TextWidth("...", 0, 3);
        int at = prefix;
        while (at < n && TextWidth((Ptr)text, at, n - at) > left)
            at++;
        DrawText((Ptr)text, at, n - at);
    } else
        DrawText((Ptr)text, 0, n);
}

/* The hand is a single moving pixel pair inside a fixed watch silhouette.
   SetCursor copies the value. No per-frame resource handles are created. */
static void installer_watch(unsigned frame) {
    static const unsigned short rim[16] = {0x07e0, 0x0420, 0x0ff0, 0x1008, 0x2004, 0x4002,
                                           0x4002, 0x4002, 0x4182, 0x4002, 0x4002, 0x2004,
                                           0x1008, 0x0ff0, 0x0420, 0x07e0};
    static const signed char dx[] = {0, 1, 1, 1, 0, -1, -1, -1}, dy[] = {-1, -1, 0, 1, 1, 1, 0, -1};
    static const unsigned short mask[16] = {0x07e0, 0x07e0, 0x0ff0, 0x1ff8, 0x3ffc, 0x7ffe,
                                            0x7ffe, 0x7ffe, 0x7ffe, 0x7ffe, 0x7ffe, 0x3ffc,
                                            0x1ff8, 0x0ff0, 0x07e0, 0x07e0};
    Cursor watch;
    memcpy(watch.data, rim, sizeof rim);
    memcpy(watch.mask, mask, sizeof mask);
    for (int r = 1; r <= 3; r++)
        watch.data[8 + dy[frame & 7] * r] |= 0x8000u >> (7 + dx[frame & 7] * r);
    watch.hotSpot.h = watch.hotSpot.v = 7;
    SetCursor(&watch);
}

static void installer_badge(void) {
    Rect badge = {105, 20, 122, 139};
    char label[24];
    if (installer_steps) {
        unsigned percent = (unsigned)((long)installer_step * 100 / installer_steps);
        snprintf(label, sizeof label, "Progress: [%3u%%]", percent);
    } else
        strcpy(label, "Progress: [ -- ]");
    EraseRect(&badge);
    installer_row(24, 118, label);
    InvertRect(&badge);
}

static void installer_bar(unsigned frame) {
    Rect box = {105, 145, 122, 428};
    FrameRect(&box);
    InsetRect(&box, 3, 3);
    if (!installer_steps) {
        Pattern stripes;
        for (unsigned i = 0; i < 8; i++)
            stripes.pat[i] = (0x0f0fu >> ((i + frame) & 7)) & 255;
        FillRect(&box, &stripes);
    } else {
        Rect filled = box;
        filled.right = box.left + (long)(box.right - box.left) * installer_step / installer_steps;
        PaintRect(&filled);
        box.left = filled.right;
        EraseRect(&box);
    }
}

static void installer_count(void) {
    char count[48];
    snprintf(count, sizeof count, "%u of %u complete", installer_step, installer_steps);
    installer_row(269, 145, count);
}
static void installer_activity(void) {
    Rect phase = {70, 19, 100, 430}, detail = {129, 19, 154, 430};
    EraseRect(&phase);
    EraseRect(&detail);
    installer_row(20, 90, installer_cancel ? "Stopping..." : installer_message);
    installer_badge();
    installer_bar(installer_frame);
    if (installer_cancel)
        installer_row(20, 145, "Waiting for the current operation to finish.");
    else if (installer_steps) {
        installer_row(20, 145, installer_detail);
        installer_count();
    } else
        installer_row(20, 145,
                      installer_committing ? "Finishing safely. Please wait."
                                           : "Escape or Command-period cancels.");
}
static pascal void installer_panel(DialogPtr dialog, short item) {
    (void)dialog;
    if (item == DEFAULT_RING) {
        if (installer_visible & (1u << PRIMARY)) {
            Rect ring = {210, 324, 240, 432};
            PenSize(3, 3);
            FrameRoundRect(&ring, 16, 16);
            PenNormal();
        }
        return;
    }
    Rect icon = {17, 20, 49, 52};
    Handle image = GetResource('ICN#', 128);
    if (image)
        PlotIcon(&icon, image);
    TextFont(0);
    TextSize(12);
    installer_row(68, 28, installer_heading);
    TextFont(3);
    installer_row(68, 48,
                  installer_page == WORKING ? "Please leave your Macintosh on." : installer_detail);
    MoveTo(20, 63);
    LineTo(427, 63);
    if (installer_page == WORKING)
        installer_activity();
    else if (installer_page == OFFER || installer_page == FOLDERS ||
             installer_page == REMOVE_WARNING) {
        installer_row(20, 88, installer_core);
        installer_row(20, 110, installer_data);
        installer_row(20, 141, installer_message);
    } else {
        installer_row(20, 89, installer_message);
        installer_row(20, 112, installer_reason);
    }
    TextFont(0);
    TextSize(12);
}

static void installer_page_show(enum InstallPage page, const char *heading, const char *detail,
                                const char *message, const char *primary, const char *cancel,
                                const char *alternative) {
    installer_page = page;
    installer_choice = 0;
    snprintf(installer_heading, sizeof installer_heading, "%s", heading);
    snprintf(installer_detail, sizeof installer_detail, "%s", detail);
    snprintf(installer_message, sizeof installer_message, "%s", message);
    SetPort(installer_dialog);
    unsigned show = (primary ? 1u << PRIMARY : 0) | (cancel ? 1u << CANCEL_BUTTON : 0) |
                    (alternative ? 1u << ALTERNATIVE : 0);
    if (page == OFFER && details.previous)
        show |= 1u << BACKUP_BOX;
    if (page == REMOVE_WARNING)
        show |= 1u << DELETE_BOX;
    if (page == FOLDERS)
        show |= (1u << APP_FOLDER) | (1u << DATA_FOLDER);
    for (int i = PRIMARY; i <= DATA_FOLDER; i++) {
        if (i == PANEL)
            continue;
        if ((installer_visible ^ show) & (1u << i)) {
            if (show & (1u << i))
                ShowDialogItem(installer_dialog, i);
            else
                HideDialogItem(installer_dialog, i);
        }
    }
    installer_visible = show;
    if (primary)
        installer_title(PRIMARY, primary);
    if (cancel)
        installer_title(CANCEL_BUTTON, cancel);
    if (alternative)
        installer_title(ALTERNATIVE, alternative);
    SetControlValue(installer_control(BACKUP_BOX), installer_backup);
    SetControlValue(installer_control(DELETE_BOX), installer_remove_data);
    HiliteControl(installer_control(CANCEL_BUTTON), 0);
    EraseRect(&((GrafPtr)installer_dialog)->portRect);
    DrawDialog(installer_dialog);
}

static void installer_redraw_work(void) {
    GrafPtr old;
    GetPort(&old);
    SetPort(installer_dialog);
    TextFont(3);
    installer_activity();
    TextFont(0);
    SetPort(old);
}
void app_install_progress(const char *phase, unsigned step, unsigned total) {
    (void)step;
    (void)total;
    if (installer_page != WORKING || installer_cancel)
        return;
    if (!installer_steps && !strcmp(installer_message, phase))
        return;
    installer_steps = 0;
    snprintf(installer_message, sizeof installer_message, "%s", phase);
    installer_redraw_work();
}
void app_install_tool(const char *name, unsigned completed, unsigned count) {
    if (installer_cancel)
        return;
    int first = installer_steps != count;
    int changed = installer_step != completed;
    int new_tool = strcmp(installer_detail, name) != 0;
    installer_step = completed;
    installer_steps = count;
    if (new_tool)
        snprintf(installer_detail, sizeof installer_detail, "%s", name);
    if (first) {
        strcpy(installer_message,
               details.repair ? "Checking and repairing tools" : "Installing standard tools");
        installer_redraw_work();
        return;
    }
    /* On a slow display the phase and the controls can stay untouched
       between tools. Only the name or the verified count has changed. */
    GrafPtr old;
    GetPort(&old);
    SetPort(installer_dialog);
    TextFont(3);
    if (new_tool) {
        Rect label = {129, 19, 154, 269};
        EraseRect(&label);
        installer_row(20, 145, installer_detail);
    }
    if (changed) {
        Rect number = {129, 269, 154, 430};
        EraseRect(&number);
        installer_count();
        installer_badge();
        installer_bar(installer_frame);
    }
    TextFont(0);
    SetPort(old);
}

static void installer_text(const char *text, long length) {
    while (length-- > 0) {
        unsigned char c = *text++;
        if (c == '\n' || c == '\r') {
            if (installer_used) {
                installer_line[installer_used] = 0;
                strcpy(installer_reason, installer_line);
                installer_used = 0;
            }
        } else if (c >= 32 && installer_used < sizeof installer_line - 1)
            installer_line[installer_used++] = c;
    }
}

/* Only an explicit click can skip the backup or confirm removal. Escape
   returns to the safe page. Auto-repeat is consumed even on page changes. */
static void installer_event(EventRecord *event) {
    short item = 0;
    if (event->what == autoKey)
        return;
    if (event->what == keyDown) {
        unsigned char c = event->message & charCodeMask;
        if (c == 27 || ((event->modifiers & cmdKey) && (c == '.' || c == 'q')) ||
            ((event->modifiers & ControlKey) && (c == 3 || c == 'c'))) {
            item = installer_page == OFFER || installer_page == WORKING ? CANCEL_BUTTON : PRIMARY;
        } else if (c == 13 || c == 3)
            item = PRIMARY;
        else
            return;
    } else {
        DialogPtr dialog;
        if (!IsDialogEvent(event) || !DialogSelect(event, &dialog, &item) ||
            dialog != installer_dialog)
            return;
    }
    if (item < 1 || item > DATA_FOLDER || !(installer_visible & (1u << item)))
        return;
    if (installer_page == WORKING) {
        if (item == CANCEL_BUTTON && !installer_committing && !installer_cancel) {
            installer_cancel = 1;
            HiliteControl(installer_control(CANCEL_BUTTON), 255);
            installer_redraw_work();
        }
    } else
        installer_choice = item;
}

static int installer_poll(void) {
    unsigned long now = TickCount();
    if (now - installer_last_poll < 2)
        return installer_cancel;
    installer_last_poll = now;
    EventRecord event;
    for (int i = 0; i < 8; i++) {
        if (!WaitNextEvent(everyEvent, &event, 0, 0))
            break;
        installer_event(&event);
    }
    /* At 60 ticks/sec this caps animation at 7.5 frames/sec. */
    unsigned frame = now >> 3;
    if (installer_page == WORKING && frame != installer_frame) {
        installer_frame = frame;
        installer_watch(frame);
        if (!installer_steps) {
            GrafPtr old;
            GetPort(&old);
            SetPort(installer_dialog);
            installer_bar(frame);
            SetPort(old);
        }
    }
    return installer_cancel;
}

int app_install_commit(void) {
    installer_last_poll = TickCount() - 2;
    if (installer_poll())
        return 1;
    installer_committing = 1;
    HiliteControl(installer_control(CANCEL_BUTTON), 255);
    app_install_progress("Finishing the installation", 0, 0);
    return 0;
}
static short installer_wait(void) {
    EventRecord event;
    installer_choice = 0;
    while (!installer_choice) {
        if (WaitNextEvent(everyEvent, &event, 6, 0))
            installer_event(&event);
    }
    return installer_choice;
}
static int installer_same_disk(void) {
    const char *a = strchr(installer_core, ':'), *b = strchr(installer_data, ':');
    return a && b && a - installer_core == b - installer_data &&
           !memcmp(installer_core, installer_data, a - installer_core);
}

static void installer_offer(void) {
    char title[64], detail[128], note[160];
    const char *primary = NULL;
    const char *alternative = installer_fixed ? NULL : "Change...";
    memset(&details, 0, sizeof details);
    installer_error = installer_same_disk()
                          ? shell_install_details(installer_core, installer_data, &details)
                          : paramErr;
    installer_backup = details.previous;
    if (details.previous)
        alternative = "Remove...";
    if (installer_error) {
        primary = "Try Again";
        if (installer_error == dskFulErr) {
            strcpy(title, "More space needed");
            strcpy(detail, details.scratch_full ? "Free space on the installer disk."
                                                : "Free space on the destination disk.");
            strcpy(note, "Keep your backup and recovery files. Then try again.");
        } else {
            strcpy(title, "Check the installation folders");
            if (!installer_same_disk())
                strcpy(detail, "Choose both folders on the same disk.");
            else
                snprintf(detail, sizeof detail, "Cannot use this disk or installation (Mac OS %d).",
                         installer_error);
            strcpy(note, "Check the disk and existing Clarice files. Nothing changed.");
        }
    } else if (details.installed > CLARICE_UPDATE_BUILD) {
        strcpy(title, "A newer Clarice is installed");
        snprintf(detail, sizeof detail, "Use build %lu or later.",
                 (unsigned long)details.installed);
        strcpy(note, "This installer cannot downgrade Clarice.");
        primary = "Close";
        alternative = NULL;
        installer_error = paramErr;
    } else {
        primary = details.repair ? "Repair" : details.previous ? "Upgrade" : "Install";
        snprintf(title, sizeof title, "%s Clarice", primary);
        if (details.repair)
            snprintf(detail, sizeof detail, "Check the standard tools for build %lu.",
                     (unsigned long)details.installed);
        else if (details.previous)
            snprintf(detail, sizeof detail, "Build %lu to %lu", (unsigned long)details.installed,
                     (unsigned long)CLARICE_UPDATE_BUILD);
        else
            snprintf(detail, sizeof detail, "Build %lu includes all %u tools.",
                     (unsigned long)CLARICE_UPDATE_BUILD, details.tools);
        snprintf(note, sizeof note, "%lu KiB free on the destination disk.", details.available_kib);
    }
    installer_page_show(OFFER, title, detail, note, primary, "Cancel", alternative);
}

static __attribute__((noinline)) void installer_folders(void) {
    if (installer_fixed)
        return;
    const char *note = "Use the same writable HFS disk for both folders.";
    for (;;) {
        installer_page_show(FOLDERS, "Change folders",
                            "Choose a folder for the application or its data.", note, "Done", NULL,
                            NULL);
        short item = installer_wait();
        if (item == PRIMARY)
            break;
        int data = item == DATA_FOLDER;
        char *path = data ? installer_data : installer_core;
        short volume;
        long directory;
        int e = shell_install_folder(path, &volume, &directory);
        if (e) {
            note = "Cannot open this folder.";
            continue;
        }
        LMSetSFSaveDisk(-volume);
        LMSetCurDirStore(directory);
        SFReply reply;
        Point point = {40, 30};
        /* System 6 Standard File returns a working-directory reference.
           No file is created by choosing a folder. */
        SFPutFile(point,
                  (const unsigned char *)(data ? "\pChoose folder for Clarice Data"
                                               : "\pChoose folder for Clarice"),
                  (const unsigned char *)(data ? "\pClarice Data" : "\pClarice"), 0, &reply);
        SetPort(installer_dialog);
        if (reply.good) {
            char selected[256];
            if (shell_install_choice(reply.vRefNum, data, selected))
                note = "Cannot use this folder. Choose another.";
            else
                strcpy(path, selected);
        }
    }
}

static int installer_confirm(void) {
    installer_offer();
    for (;;) {
        short item = installer_wait();
        if (item == CANCEL_BUTTON)
            return 0;
        if (item == BACKUP_BOX) {
            installer_backup = !installer_backup;
            SetControlValue(installer_control(BACKUP_BOX), installer_backup);
        } else if (item == ALTERNATIVE) {
            if (!details.previous)
                installer_folders();
            else {
                installer_remove_data = 0;
                do {
                    installer_page_show(
                        REMOVE_WARNING, "Remove Clarice?",
                        installer_remove_data ? "Permanently delete the application and ALL data?"
                                              : "Remove the application only?",
                        installer_remove_data ? "You will lose /home, settings and recovery files."
                                              : "Your documents, settings and tools will be kept.",
                        "Go Back", NULL, "Remove");
                    item = installer_wait();
                    if (item == DELETE_BOX)
                        installer_remove_data = !installer_remove_data;
                } while (item == DELETE_BOX);
                if (item == ALTERNATIVE) {
                    installer_removing = 1;
                    return 1;
                }
            }
            installer_offer();
        } else if (item == PRIMARY) {
            if (details.installed > CLARICE_UPDATE_BUILD)
                return 0;
            if (installer_error) {
                installer_offer();
                continue;
            }
            if (installer_backup || !details.previous)
                return 1;
            installer_page_show(SKIP_WARNING, "Continue without a backup?",
                                "You could lose files or settings.",
                                "Rollback cannot restore all of your personal files.", "Go Back",
                                NULL, "Skip Backup");
            Rect alert = {9, 15, 58, 435};
            InvertRect(&alert);
            SysBeep(1);
            long wake;
            Delay(12, &wake);
            InvertRect(&alert);
            if (installer_wait() == ALTERNATIVE)
                return 1;
            installer_offer();
        }
    }
}

static void installer_result(int e, int launch_failed) {
    const char *title = "Installation stopped", *detail = "Keep your recovery files.",
               *message = "Correct the error, then run the installer again.";
    if (installer_removing) {
        title = e ? "Removal stopped" : "Clarice removed";
        detail = e                       ? "Files already removed cannot be restored here."
                 : installer_remove_data ? "Clarice and its data have been removed."
                                         : "Your data and recovery files were kept.";
        message = e ? "Check the remaining files before trying again." : "";
    } else if (launch_failed) {
        title = "Clarice is installed";
        detail = "Automatic opening failed.";
        message = "Open Clarice from its application folder.";
    } else if (e == 130 || e == userCanceledErr) {
        detail = "Keep any recovery files and completed tools.";
        message = "Run this installer again to continue.";
    } else if (e == dskFulErr) {
        detail = "There is not enough space on the disk.";
        message = "Keep recovery files. Free space and run this installer again.";
    } else if (e == fBsyErr) {
        detail = "A file is in use.";
        message = "Quit Clarice and try again.";
    }
    if (!e || e == 130 || e == userCanceledErr)
        installer_reason[0] = 0;
    else if (!*installer_reason)
        snprintf(installer_reason, sizeof installer_reason, "Mac OS error %d", e);
    installer_page_show(RESULT, title, detail, message, "Close", NULL, NULL);
    installer_wait();
}

/* MultiFinder places Clarice before releasing the installer. Its 768 KiB
 * hole alone cannot hold the 1536 KiB AWK worker. Reserve the difference
 * during a returning launch, then release it alongside the installer.
 * Leave headroom for partition bookkeeping and prefer a normal transfer
 * when a worker already fits or there is barely room for Clarice. */
static int installer_launch(const char *target) {
    enum {
        partition = 768L * 1024,
        worker = 1536L * 1024,
        margin = 32L * 1024,
        reserve = worker - partition + margin
    };
    if (NGetTrapAddress(0xa88f, 1) == NGetTrapAddress(0xa89f, 1))
        return update_native_launch(target);

    Size grow = 0;
    Size available = TempMaxMem(&grow);
    if (available < reserve + partition + margin || available >= worker + partition + margin)
        return update_native_launch(target);

    OSErr err = noErr;
    Handle gap = TempNewHandle(reserve, &err);
    if (!gap)
        return update_native_launch(target);
    TempHLock(gap, &err);
    int locked = !err;
    int can_launch = locked && TempMaxMem(&grow) >= partition + margin;
    int status = can_launch ? native_launch(target, 0xc0000000UL) : 0;
    if (locked)
        TempHUnlock(gap, &err);
    TempDisposeHandle(gap, &err);
    return can_launch ? status : update_native_launch(target);
}

static int installer_main(unsigned long launch) {
    (void)launch;
    installer_dialog = GetNewDialog(152, 0, (WindowPtr)-1);
    if (!installer_dialog)
        return 1;
    SetPort(installer_dialog);
    for (short item = PANEL; item <= DEFAULT_RING; item += DEFAULT_RING - PANEL) {
        short type;
        Handle handle;
        Rect box;
        GetDialogItem(installer_dialog, item, &type, &handle, &box);
        /* A stale dialog resource can contain a ControlHandle in this
           slot. Never treat one as a drawing callback. */
        if ((type & 127) != userItem) {
            DisposeDialog(installer_dialog);
            installer_dialog = NULL;
            return 1;
        }
        SetDialogItem(installer_dialog, item, type, (Handle)NewUserItemUPP(installer_panel), &box);
    }
    installer_visible = ~0u;
    ShowWindow(installer_dialog);
    int e = shell_install_locations(installer_core, installer_data, &installer_fixed);
    if (e) {
        installer_page_show(RESULT, "Check Clarice Locations",
                            "Cannot read the saved installation folders.",
                            "Check the System Folder. No files were changed.", "Close", NULL, NULL);
        installer_wait();
    } else if (installer_confirm()) {
        installer_reason[0] = 0;
        installer_used = 0;
        installer_page_show(WORKING,
                            installer_removing ? "Removing Clarice"
                            : details.repair   ? "Repairing Clarice"
                            : details.previous ? "Upgrading Clarice"
                                               : "Installing Clarice",
                            "", "Checking the disk", NULL, "Cancel", NULL);
        installer_watch(0);
        /* Reserve the existing working stack only after confirmation. */
        SetApplLimit(LMGetApplLimit() - 65536);
        MaxApplZone();
        MoreMasters();
        char target[256];
        if (installer_poll())
            e = userCanceledErr;
        else if (installer_removing)
            e = shell_uninstall(installer_core, installer_data, installer_remove_data);
        else
            e = shell_install_offline(target, details.repair, installer_core, installer_data,
                                      installer_backup);
        InitCursor();
        if (!e && !installer_removing) {
            installer_page_show(RESULT, "Clarice is ready", "Opening Clarice...", "", NULL, NULL,
                                NULL);
            e = installer_launch(target);
            if (e)
                installer_result(e, 1);
        } else
            installer_result(e, 0);
    }
    InitCursor();
    DisposeDialog(installer_dialog);
    installer_dialog = 0;
    return e ? 1 : 0;
}
