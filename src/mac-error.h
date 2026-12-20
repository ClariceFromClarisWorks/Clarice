/* Inside Macintosh: Files, File Manager result codes.
 * https://dev.os9.ca/techpubs/mac/Files/Files-301A.html
 * Only the on-demand macerr command includes names and MacTCP results.
 * Keep the shell's short descriptions and unknown-code fallback unchanged. */
#ifdef CLARICE_ERROR_NAMES
#define MAC_RESULT(name, context, text) #name " (" context ")\n  " text
#else
#define MAC_RESULT(name, context, text) text
#endif

static const char *mac_error_description(int code) {
    switch (code) {
        case 0:
            return MAC_RESULT(noErr, "General", "No error");
        case -33:
            return MAC_RESULT(dirFulErr, "File Manager", "Directory is full");
        case -34:
            return MAC_RESULT(dskFulErr, "File Manager", "Volume has no free allocation blocks");
        case -35:
            return MAC_RESULT(nsvErr, "File Manager", "Volume not found");
        case -36:
            return MAC_RESULT(ioErr, "File Manager", "Input/output failure");
        case -37:
            return MAC_RESULT(bdNamErr, "File Manager", "Invalid file or volume name");
        case -38:
            return MAC_RESULT(fnOpnErr, "File Manager", "File is not open");
        case -39:
            return MAC_RESULT(eofErr, "File Manager", "End of file");
        case -40:
            return MAC_RESULT(posErr, "File Manager", "Position precedes start of file");
        case -42:
            return MAC_RESULT(tmfoErr, "File Manager", "Too many open files");
        case -43:
            return MAC_RESULT(fnfErr, "File Manager", "File or path not found");
        case -44:
            return MAC_RESULT(wPrErr, "File Manager", "Volume is hardware write-protected");
        case -45:
            return MAC_RESULT(fLckdErr, "File Manager", "File is locked");
        case -46:
            return MAC_RESULT(vLckdErr, "File Manager", "Volume is software locked");
        case -47:
            return MAC_RESULT(fBsyErr, "File Manager", "File or directory is busy or not empty");
        case -48:
            return MAC_RESULT(dupFNErr, "File Manager", "Name already exists");
        case -49:
            return MAC_RESULT(opWrErr, "File Manager", "File already open for writing");
        case -50:
            return MAC_RESULT(paramErr, "General", "Invalid parameter");
        case -51:
            return MAC_RESULT(rfNumErr, "File Manager",
                              "Invalid file or working-directory reference");
        case -53:
            return MAC_RESULT(volOffLinErr, "File Manager", "Volume is offline");
        case -54:
            return MAC_RESULT(permErr, "File Manager", "Cannot open locked file for writing");
        case -59:
            return MAC_RESULT(fsRnErr, "File Manager", "Rename failed");
        case -60:
            return MAC_RESULT(badMDBErr, "File Manager", "Invalid master directory block");
        case -61:
            return MAC_RESULT(wrPermErr, "File Manager",
                              "File access mode does not permit writing");
        case -108:
            return MAC_RESULT(memFullErr, "Memory Manager", "Insufficient memory");
        case -120:
            return MAC_RESULT(dirNFErr, "File Manager", "Directory not found");
        case -121:
            return MAC_RESULT(tmwdoErr, "File Manager", "Too many open working directories");
        case -122:
            return MAC_RESULT(badMovErr, "File Manager", "Cannot move a directory inside itself");
        case -123:
            return MAC_RESULT(wrgVolTypErr, "File Manager", "Volume is not HFS");
        case -124:
            return MAC_RESULT(volGoneErr, "File Manager", "Server volume disconnected");
        case -127:
            return MAC_RESULT(fsDSIntErr, "File Manager", "Internal filesystem error");
#ifdef CLARICE_ERROR_NAMES
        /* MacTCP Programmer's Guide, result codes. */
        case -23004:
            return MAC_RESULT(ipBadAddr, "MacTCP", "IP address unavailable or already in use");
        case -23005:
            return MAC_RESULT(connectionClosing, "MacTCP", "Peer is closing the connection");
        case -23008:
            return MAC_RESULT(connectionDoesntExist, "MacTCP", "No open connection on this stream");
        case -23009:
            return MAC_RESULT(insufficientResources, "MacTCP", "No stream resources available");
        case -23010:
            return MAC_RESULT(invalidStreamPtr, "MacTCP", "Invalid stream reference");
        case -23012:
            return MAC_RESULT(connectionTerminated, "MacTCP", "Connection ended unexpectedly");
        case -23015:
            return MAC_RESULT(openFailed, "MacTCP", "Could not establish the connection");
        case -23016:
            return MAC_RESULT(commandTimeout, "MacTCP", "Command timed out");
#endif
        default:
            return 0;
    }
}
#undef MAC_RESULT
