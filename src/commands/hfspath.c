/* Convert between existing names only. Leave decoding and link policy to Core. */
#include "catalog-object.h"
#include "../help-output.h"
#include "../mount-spelling.h"
#include <ctype.h>

static int valid_path(const char *path, int native) {
    if (!*path || strpbrk(path, "\r\n"))
        return 0;
    if (native)
        return *path != ':' && strchr(path, ':') && !strstr(path, "::") && strlen(path) <= 255;
    for (const char *p = path; *p; p++)
        if (*p == '%') {
            if (!isxdigit((unsigned char)p[1]) || !isxdigit((unsigned char)p[2]))
                return 0;
            p += 2;
        }
    return 1;
}
static int same_object(const CInfoPBRec *original, const CInfoPBRec *check) {
    return original->hFileInfo.ioVRefNum &&
           original->hFileInfo.ioVRefNum == check->hFileInfo.ioVRefNum && catalog_id(original) &&
           catalog_id(original) == catalog_id(check) &&
           catalog_folder(original) == catalog_folder(check);
}

int clarice_main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--help"))
        return help_output(
            1, "Usage: hfspath [-r] PATH\n"
               "Print the absolute HFS path of an existing item.\n"
               "  -r\tConvert Disk:Folder:Item to a Clarice path.\n"
               "  native:\tOptional prefix for a full HFS path.\n"
               "Quote spaces. In volume labels use \\/ or %2F for a slash. Use %25 for %.\n"
               "Virtual paths have no HFS result. Final links and aliases name the link itself.\n");
    int reverse = argc == 3 && !strcmp(argv[1], "-r");
    int end = argc == 3 && !strcmp(argv[1], "--");
    if (!reverse && !end && (argc != 2 || argv[1][0] == '-')) {
        help_output(2, "Usage: hfspath [-r] PATH\n");
        return 2;
    }
    const char *path = argv[argc - 1];
    int prefixed = !strncmp(path, "native:", 7);
    const char *raw = prefixed ? path + 7 : path;
    char request[PATH_CAP], native[PATH_CAP], canonical[PATH_CAP];
    if (!valid_path(raw, reverse || prefixed))
        goto invalid;
    if (reverse && !prefixed) {
        strcpy(request, "native:");
        strcat(request, path);
        path = request;
    }
    CInfoPBRec original, check;
    int e = catalog_object(path, native, canonical, &original);
    if (e)
        goto failed;
    /* A literal HFS path may run through the physical backing folder of
       a virtual mount. Do not silently redirect it to a different volume. */
    if (reverse || prefixed) {
        e = info(raw, &check);
        if (e)
            goto failed;
        if (!same_object(&original, &check))
            goto invalid;
    }
    if ((reverse || prefixed) && raw[strlen(raw) - 1] == ':' && !catalog_folder(&original))
        goto invalid;
    if (strpbrk(native, "\r\n") || strpbrk(canonical, "\r\n"))
        goto invalid;
    /* Confirm the printed name through the other spelling. IDs are only
       meaningful on the same volume. Never keep catalog results across calls. */
    if (reverse) {
        e = resolve_ex(canonical, request, NULL, 0);
        if (!e)
            e = info(request, &check);
    } else {
        strcpy(request, "native:");
        strcat(request, native);
        e = resolve_ex(request, native, NULL, 0);
        if (!e)
            e = info(native, &check);
    }
    if (e)
        goto failed;
    if (!same_object(&original, &check)) {
        help_output(2, "hfspath: catalog identity changed\n");
        return 1;
    }
    if (reverse)
        mount_path_display(canonical);
    char *out = reverse ? canonical : request + 7;
    size_t n = strlen(out);
    out[n++] = '\n';
    return cli_write(1, out, n) != (long)n;
invalid:
    help_output(2, "hfspath: invalid or ambiguous path\n");
    return 1;
failed:
    if (e == paramErr || e == permErr)
        help_output(2, "hfspath: virtual or inaccessible path\n");
    else
        error("hfspath", e);
    return 1;
}
