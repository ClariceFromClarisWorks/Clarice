/* Returning LC sublaunch, only under MultiFinder. Use only the checked
 * application. Never search an archive or the current PATH. */
static int launch_worker(const char *path, const CInfoPBRec *cat) {
    unsigned char name[256];
    short ref, previous;
    int e = update_open(path, 1, 0, &ref);
    if (e)
        return e;
    FCBPBRec f = {0};
    f.ioRefNum = ref;
    e = PBGetFCBInfoSync(&f);
    int closed = FSClose(ref);
    if (e || closed)
        return e ? e : closed;
    /* File IDs are volume-local. Bind the opened resource fork to
       the same application and enclosing directory we inspected. */
    if (f.ioFCBFlNm != cat->hFileInfo.ioDirID || f.ioFCBVRefNum != cat->hFileInfo.ioVRefNum ||
        f.ioFCBParID != cat->hFileInfo.ioFlParID)
        return fBsyErr;
    WDPBRec wd = {0};
    wd.ioVRefNum = f.ioFCBVRefNum;
    wd.ioWDDirID = f.ioFCBParID;
    wd.ioWDProcID = 'CaMx';
    e = GetVol(NULL, &previous);
    if (!e)
        e = PBOpenWDSync(&wd);
    if (e)
        return e;
    short opened = wd.ioVRefNum;
    e = SetVol(NULL, opened);
    update_pstr(name, strrchr(path, ':') + 1);
    struct __attribute__((packed, aligned(2))) {
        unsigned char *name;
        short param;
        char lc[2];
        long len;
        short flags;
        unsigned long options;
    } block = {name, 0, {'L', 'C'}, 6, cat->hFileInfo.ioFlFndrInfo.fdFlags, 0xc0000000UL};
    if (!e) {
        register void *a0 __asm__("a0") = &block;
        register long d0 __asm__("d0");
        __asm__ volatile(".word 0xa9f2" : "=d"(d0), "+a"(a0)::"d1", "a1", "cc", "memory");
        if ((short)d0 < 0)
            e = (short)d0;
    }
    int restored = SetVol(NULL, previous);
    wd.ioVRefNum = opened;
    closed = PBCloseWDSync(&wd);
    return e ? e : restored ? restored : closed;
}
