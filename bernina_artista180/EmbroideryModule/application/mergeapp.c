/* mergeapp -- put a compiled embroidery-module application into a full
 * memory dump.
 *
 *   mergeapp -a app_low.bin -c app_code.bin -m dump.bin -o merged.bin
 *
 * TWO PIECES, AND THE GAP BETWEEN THEM MATTERS
 * The application is built as two images, because the reconstructed code no
 * longer sits where the original's code does:
 *
 *   -a  H'200000  the entry table and the verbatim prologue, H'4B8 bytes
 *   -c  H'231000  the reconstructed C, in the erased flash above the
 *                 application
 *
 * Everything between -- H'2004B8 to H'22FFFF -- is the ORIGINAL's machine
 * code and is left exactly as the dump has it. That is the point of the
 * split: a routine that has not been rebuilt is still at its own address, so
 * a native call from the reconstruction reaches the original rather than
 * whatever the rebuild happens to have grown over. Splicing one flat image
 * across the gap would bury H'1F0000 bytes of the original under padding.
 *
 * H'250000-H'25FFFF held pattern data on this dump and H'260000 is erased;
 * later versions of the module carry a larger flash, so the code is allowed
 * up to H'270000 (stopping short of the H'270000 table and the H'280000 card
 * region). H'230000-H'2303BC holds the substitution tables, which is why the
 * code starts at H'231000 and not at H'230000. When the code runs past
 * H'250000 it buries the pattern data on this dump; the comparison suite is
 * what proves nothing tested reads it.
 *
 * This is a host program: build it with the system compiler, not the H8
 * cross-compiler.
 */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define APP_BASE      0x200000UL   /* where the entry table lives      */
#define LOW_LIMIT     0x2004B8UL   /* the low image ends here          */
#define CODE_BASE     0x231000UL   /* where the reconstructed C lives  */
#define CODE_LIMIT    0x270000UL   /* extended for a later, larger flash */
#define DATA_TOP      0x300000UL   /* a valid dump is at least this big */

static void usage(FILE *out, const char *argv0)
{
    fprintf(out,
        "usage: %s -a <app_low.bin> -c <app_code.bin> -m <dump> -o <out>\n"
        "\n"
        "  -a FILE  entry table and prologue, raw binary, linked at H'200000\n"
        "  -c FILE  reconstructed code, raw binary, linked at H'231000\n"
        "  -m FILE  full memory dump to merge it into (not modified)\n"
        "  -o FILE  merged dump to write\n"
        "  -h       this message\n"
        "\n"
        "H'2004B8-H'22FFFF is left as the dump has it: that is the original's\n"
        "code, and unrebuilt routines have to stay callable at their own\n"
        "addresses.\n",
        argv0);
}

static unsigned char *read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    long size;
    unsigned char *buf;

    if (!f) {
        fprintf(stderr, "mergeapp: cannot open %s: %s\n",
                path, strerror(errno));
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0) {
        fprintf(stderr, "mergeapp: cannot size %s\n", path);
        fclose(f);
        return NULL;
    }
    rewind(f);

    buf = malloc((size_t)size ? (size_t)size : 1);
    if (!buf) {
        fprintf(stderr, "mergeapp: out of memory reading %s\n", path);
        fclose(f);
        return NULL;
    }
    if (size > 0 && fread(buf, 1, (size_t)size, f) != (size_t)size) {
        fprintf(stderr, "mergeapp: short read on %s\n", path);
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *len = (size_t)size;
    return buf;
}

int main(int argc, char **argv)
{
    const char *app_path = NULL, *code_path = NULL;
    const char *dump_path = NULL, *out_path = NULL;
    unsigned char *app = NULL, *code = NULL, *dump = NULL;
    size_t app_len = 0, code_len = 0, dump_len = 0;
    FILE *out;
    int i, status = 1;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            usage(stdout, argv[0]);
            return 0;
        }
        if (strcmp(a, "-a") && strcmp(a, "-c") &&
            strcmp(a, "-m") && strcmp(a, "-o")) {
            fprintf(stderr, "mergeapp: unknown option %s\n", a);
            usage(stderr, argv[0]);
            return 2;
        }
        if (i + 1 >= argc) {
            fprintf(stderr, "mergeapp: %s needs a filename\n", a);
            usage(stderr, argv[0]);
            return 2;
        }
        if (!strcmp(a, "-a")) app_path = argv[++i];
        else if (!strcmp(a, "-c")) code_path = argv[++i];
        else if (!strcmp(a, "-m")) dump_path = argv[++i];
        else out_path = argv[++i];
    }

    if (!app_path || !code_path || !dump_path || !out_path) {
        fprintf(stderr, "mergeapp: -a, -c, -m and -o are all required\n");
        usage(stderr, argv[0]);
        return 2;
    }

    app = read_file(app_path, &app_len);
    if (!app) goto done;
    code = read_file(code_path, &code_len);
    if (!code) goto done;
    dump = read_file(dump_path, &dump_len);
    if (!dump) goto done;

    if (dump_len < DATA_TOP) {
        fprintf(stderr, "mergeapp: %s is %lu bytes; too short to be a memory "
                "dump (need at least %lu)\n", dump_path,
                (unsigned long)dump_len, DATA_TOP);
        goto done;
    }
    if (APP_BASE + app_len > LOW_LIMIT) {
        fprintf(stderr, "mergeapp: %s reaches H'%06lX, past H'%06lX where "
                "the original's own code begins -- the low image must not "
                "run into it\n", app_path,
                APP_BASE + (unsigned long)app_len, LOW_LIMIT);
        goto done;
    }
    if (CODE_BASE + code_len > CODE_LIMIT) {
        fprintf(stderr, "mergeapp: %s reaches H'%06lX, past the end of the "
                "erased flash at H'%06lX\n", code_path,
                CODE_BASE + (unsigned long)code_len, CODE_LIMIT);
        goto done;
    }

    memcpy(dump + APP_BASE, app, app_len);
    memcpy(dump + CODE_BASE, code, code_len);

    out = fopen(out_path, "wb");
    if (!out) {
        fprintf(stderr, "mergeapp: cannot write %s\n", out_path);
        goto done;
    }
    if (fwrite(dump, 1, dump_len, out) != dump_len) {
        fprintf(stderr, "mergeapp: short write on %s\n", out_path);
        fclose(out);
        goto done;
    }
    if (fclose(out) != 0) {
        fprintf(stderr, "mergeapp: error closing %s\n", out_path);
        goto done;
    }

    printf("merged %lu + %lu bytes into %lu-byte %s\n",
           (unsigned long)app_len, (unsigned long)code_len,
           (unsigned long)dump_len, out_path);
    printf("  table+prologue H'%06lX-H'%06lX\n",
           APP_BASE, APP_BASE + (unsigned long)app_len - 1);
    printf("  code           H'%06lX-H'%06lX\n",
           CODE_BASE, CODE_BASE + (unsigned long)code_len - 1);
    printf("  original's code H'%06lX-H'22FFFF left as it was\n", LOW_LIMIT);
    status = 0;

done:
    free(app);
    free(code);
    free(dump);
    return status;
}
