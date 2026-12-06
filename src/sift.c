/*
 * Phase 6 - the sift command-line tool.
 *
 *   sift [OPTIONS] PATTERN [FILE...]
 *
 * A small grep clone built on the Phase 5 AST matcher. The pattern is
 * compiled once and reused for every line and every file. With no FILE (or
 * with "-"), sift reads standard input. Directories are only descended into
 * when -r is given.
 *
 * Exit status: 0 = at least one line/file was selected,
 *              1 = nothing selected,
 *              2 = usage, pattern, file, or read error.
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <io.h>
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <unistd.h>
#endif

#include "regex.h"

#define COLOR_MATCH "\x1b[1;31m"
#define COLOR_RESET "\x1b[0m"
#define PATH_BUF    4096
#define MAX_WALK    64

typedef enum {
    COLOR_AUTO,
    COLOR_ALWAYS,
    COLOR_NEVER
} ColorWhen;

typedef enum {
    READ_OK,
    READ_EOF,
    READ_ERROR,
    READ_NOMEM
} ReadStatus;

typedef struct {
    int         icase;
    int         invert;
    int         count;
    int         line_numbers;
    int         list_files;
    int         only_matching;
    int         recursive;
    int         ast_mode;
    int         use_color;
    ColorWhen   color;
    const char *pattern;
    char      **files;
    int         nfiles;
} Options;

typedef struct {
    const Options *opt;
    const Regex   *re;
    int            show_filenames;
    int            had_error;
    int            any_selected;
} SearchState;

/* State reported by read_line(). */
static size_t     last_line_len;
static ReadStatus last_read_status;

/* --------------------------------------------------------------------------
 * Line reader
 * -------------------------------------------------------------------------- */

/*
 * Returns a malloc'd line WITHOUT its trailing newline. A trailing CR is
 * also stripped so Windows CRLF files behave like LF files. The caller frees
 * the result. NULL means EOF, a read error, or out of memory; last_read_status
 * says which.
 */
static char *read_line(FILE *f)
{
    size_t cap = 128;
    size_t len = 0;
    char  *buf = malloc(cap);

    last_line_len    = 0;
    last_read_status = READ_OK;

    if (buf == NULL) {
        last_read_status = READ_NOMEM;
        return NULL;
    }

    for (;;) {
        int c = fgetc(f);

        if (c == '\n' || c == EOF) {
            if (c == EOF && ferror(f)) {
                free(buf);
                last_read_status = READ_ERROR;
                return NULL;
            }
            break;
        }

        if (len + 1 >= cap) {
            size_t newcap;
            char  *nb;

            if (cap > ((size_t)-1) / 2) {
                free(buf);
                last_read_status = READ_NOMEM;
                return NULL;
            }
            newcap = cap * 2;
            nb = realloc(buf, newcap);
            if (nb == NULL) {
                free(buf);
                last_read_status = READ_NOMEM;
                return NULL;
            }
            buf = nb;
            cap = newcap;
        }
        buf[len++] = (char)c;
    }

    if (len == 0) {
        free(buf);
        last_read_status = READ_EOF;
        return NULL;
    }

    if (buf[len - 1] == '\r')
        len--;

    buf[len] = '\0';
    last_line_len    = len;
    last_read_status = READ_OK;
    return buf;
}

/* --------------------------------------------------------------------------
 * Small helpers
 * -------------------------------------------------------------------------- */

static void usage(FILE *out)
{
    fprintf(out,
        "Usage: sift [OPTIONS] PATTERN [FILE...]\n"
        "\n"
        "Search each line of each FILE for PATTERN. With no FILE, or with\n"
        "FILE '-', read standard input.\n"
        "\n"
        "  -i            case-insensitive match\n"
        "  -v            invert match (print non-matching lines)\n"
        "  -c            print only a count of matching lines\n"
        "  -n            prefix line numbers\n"
        "  -l            print only names of files with matches\n"
        "  -o            print only the matched text, one match per line\n"
        "  -r            recurse into directories\n"
        "  -h            show this help\n"
        "  --color=WHEN  always | auto | never   (default: auto)\n"
        "\n"
        "Exit status: 0 = lines selected, 1 = none, 2 = error.\n");
}

static void usage_error(const char *msg, const char *detail)
{
    if (detail != NULL)
        fprintf(stderr, "sift: %s '%s'\n", msg, detail);
    else
        fprintf(stderr, "sift: %s\n", msg);
    usage(stderr);
}

static void report_path_error(const char *path)
{
    fprintf(stderr, "sift: %s: %s\n", path, strerror(errno));
}

static void report_path_message(const char *path, const char *msg)
{
    fprintf(stderr, "sift: %s: %s\n", path, msg);
}

static char *duplicate_string(const char *s)
{
    size_t n = strlen(s) + 1;
    char  *p = malloc(n);

    if (p != NULL)
        memcpy(p, s, n);
    return p;
}

static int is_tty(FILE *f)
{
#ifdef _WIN32
    return _isatty(_fileno(f)) != 0;
#else
    return isatty(fileno(f)) != 0;
#endif
}

static void enable_ansi(void)
{
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD  mode = 0;

    if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode))
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
    (void)0;
#endif
}

static int path_is_directory(const char *path)
{
    struct stat st;

    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* --------------------------------------------------------------------------
 * Output
 * -------------------------------------------------------------------------- */

static void print_prefix(const SearchState *st, const char *name,
                         unsigned long line_no)
{
    if (st->show_filenames)
        printf("%s:", name);
    if (st->opt->line_numbers)
        printf("%lu:", line_no);
}

/*
 * Print a line with every non-empty match wrapped in ANSI red. Zero-length
 * matches are skipped one byte at a time so a pattern such as "x*" cannot
 * loop forever.
 */
static void print_highlighted(const Regex *re, const char *line)
{
    const char *pos = line;

    for (;;) {
        const char *ms;
        const char *me;

        if (!regex_find_from(re, line, pos, &ms, &me))
            break;

        if (me > ms) {
            fwrite(pos, 1, (size_t)(ms - pos), stdout);
            fputs(COLOR_MATCH, stdout);
            fwrite(ms, 1, (size_t)(me - ms), stdout);
            fputs(COLOR_RESET, stdout);
            pos = me;
        } else {
            if (*ms == '\0')
                break;
            fwrite(pos, 1, (size_t)(ms - pos + 1), stdout);
            pos = ms + 1;
        }
    }
    fputs(pos, stdout);
}

static void emit_line(const SearchState *st, const char *name,
                      unsigned long line_no, const char *line, int matched)
{
    print_prefix(st, name, line_no);

    if (st->opt->invert)
        fputs(line, stdout);
    else if (st->opt->use_color && matched)
        print_highlighted(st->re, line);
    else
        fputs(line, stdout);

    fputc('\n', stdout);
}

static int line_has_nonempty_match(const Regex *re, const char *line)
{
    const char *pos = line;

    for (;;) {
        const char *ms;
        const char *me;

        if (!regex_find_from(re, line, pos, &ms, &me))
            return 0;
        if (me > ms)
            return 1;
        if (*ms == '\0')
            return 0;
        pos = ms + 1;
    }
}

static void emit_matches(const SearchState *st, const char *name,
                         unsigned long line_no, const char *line)
{
    const char *pos = line;

    for (;;) {
        const char *ms;
        const char *me;

        if (!regex_find_from(st->re, line, pos, &ms, &me))
            break;

        if (me > ms) {
            print_prefix(st, name, line_no);
            if (st->opt->use_color) {
                fputs(COLOR_MATCH, stdout);
                fwrite(ms, 1, (size_t)(me - ms), stdout);
                fputs(COLOR_RESET, stdout);
            } else {
                fwrite(ms, 1, (size_t)(me - ms), stdout);
            }
            fputc('\n', stdout);
            pos = me;
        } else {
            if (*ms == '\0')
                break;
            pos = ms + 1;
        }
    }
}

/* --------------------------------------------------------------------------
 * Per-stream search
 * -------------------------------------------------------------------------- */

static void search_stream(FILE *fp, const char *name, SearchState *st)
{
    unsigned long line_no = 0;
    unsigned long selected_count = 0;

    for (;;) {
        char *line = read_line(fp);
        int   matched;
        int   selected;

        if (line == NULL) {
            if (last_read_status == READ_ERROR) {
                fprintf(stderr, "sift: %s: read error\n", name);
                st->had_error = 1;
            } else if (last_read_status == READ_NOMEM) {
                fprintf(stderr, "sift: %s: out of memory\n", name);
                st->had_error = 1;
            }
            break;
        }

        line_no++;

        /*
         * The matcher works on NUL-terminated strings. A line containing an
         * embedded NUL is binary data; skip it rather than silently matching
         * only the prefix. This keeps the CLI safe on binary files.
         */
        if (strlen(line) != last_line_len) {
            free(line);
            continue;
        }

        if (st->opt->only_matching) {
            selected = line_has_nonempty_match(st->re, line);
            matched  = selected;
        } else {
            matched  = regex_search(st->re, line);
            selected = st->opt->invert ? !matched : matched;
        }

        if (selected) {
            selected_count++;
            st->any_selected = 1;

            if (st->opt->list_files) {
                printf("%s\n", name);
                free(line);
                return;
            }

            if (!st->opt->count) {
                if (st->opt->only_matching)
                    emit_matches(st, name, line_no, line);
                else
                    emit_line(st, name, line_no, line, matched);
            }
        }

        free(line);
    }

    if (st->opt->count && !st->opt->list_files) {
        if (st->show_filenames)
            printf("%s:", name);
        printf("%lu\n", selected_count);
        if (selected_count > 0)
            st->any_selected = 1;
    }
}

/* --------------------------------------------------------------------------
 * File and directory walking
 * -------------------------------------------------------------------------- */

static void search_path(const char *path, int depth, SearchState *st);

static int name_compare(const void *a, const void *b)
{
    const char *const *sa = (const char *const *)a;
    const char *const *sb = (const char *const *)b;

    return strcmp(*sa, *sb);
}

static int names_push(char ***names, size_t *n, size_t *cap, char *name)
{
    if (*n == *cap) {
        size_t  newcap = *cap ? *cap * 2 : 16;
        char  **tmp = realloc(*names, newcap * sizeof **names);

        if (tmp == NULL)
            return 0;
        *names = tmp;
        *cap   = newcap;
    }
    (*names)[(*n)++] = name;
    return 1;
}

static void walk_directory(const char *path, int depth, SearchState *st)
{
    DIR           *dir;
    char         **names = NULL;
    size_t         n = 0;
    size_t         cap = 0;
    struct dirent *entry;
    size_t         i;

    if (depth >= MAX_WALK) {
        report_path_message(path, "directory nesting too deep");
        st->had_error = 1;
        return;
    }

    dir = opendir(path);
    if (dir == NULL) {
        report_path_error(path);
        st->had_error = 1;
        return;
    }

    for (;;) {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) {
            if (errno != 0) {
                report_path_error(path);
                st->had_error = 1;
            }
            break;
        }

        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0)
            continue;

        {
            char *copy = duplicate_string(entry->d_name);

            if (copy == NULL) {
                fprintf(stderr, "sift: %s: out of memory\n", path);
                st->had_error = 1;
                break;
            }
            if (!names_push(&names, &n, &cap, copy)) {
                free(copy);
                fprintf(stderr, "sift: %s: out of memory\n", path);
                st->had_error = 1;
                break;
            }
        }
    }

    if (closedir(dir) != 0) {
        report_path_error(path);
        st->had_error = 1;
    }

    if (n > 1)
        qsort(names, n, sizeof *names, name_compare);

    for (i = 0; i < n; i++) {
        char full[PATH_BUF];
        int  wrote = snprintf(full, sizeof full, "%s/%s", path, names[i]);

        if (wrote < 0 || (size_t)wrote >= sizeof full) {
            report_path_message(names[i], "path too long");
            st->had_error = 1;
        } else {
            search_path(full, depth + 1, st);
        }
        free(names[i]);
    }

    free(names);
}

static void search_path(const char *path, int depth, SearchState *st)
{
    struct stat info;

    if (stat(path, &info) != 0) {
        report_path_error(path);
        st->had_error = 1;
        return;
    }

    if (S_ISDIR(info.st_mode)) {
        if (!st->opt->recursive) {
            report_path_message(path, "Is a directory");
            st->had_error = 1;
            return;
        }
        walk_directory(path, depth, st);
        return;
    }

    {
        FILE *fp = fopen(path, "rb");

        if (fp == NULL) {
            report_path_error(path);
            st->had_error = 1;
            return;
        }

        search_stream(fp, path, st);

        if (fclose(fp) != 0) {
            report_path_error(path);
            st->had_error = 1;
        }
    }
}

/* --------------------------------------------------------------------------
 * Command-line parsing
 * -------------------------------------------------------------------------- */

static int parse_color(const char *arg, ColorWhen *out)
{
    if (strcmp(arg, "always") == 0)
        *out = COLOR_ALWAYS;
    else if (strcmp(arg, "auto") == 0)
        *out = COLOR_AUTO;
    else if (strcmp(arg, "never") == 0)
        *out = COLOR_NEVER;
    else
        return 0;
    return 1;
}

static int run_ast(const char *pattern, int flags)
{
    char   err[256];
    Regex *re = regex_compile_ex(pattern, flags, err, sizeof err);

    if (re == NULL) {
        fprintf(stderr, "sift: %s\n", err);
        return 2;
    }

    ast_print(regex_root(re), 0);
    regex_free(re);
    return 0;
}

int main(int argc, char **argv)
{
    Options     opt;
    SearchState st;
    Regex      *re;
    char        err[256];
    char       *stdin_operand = "-";
    int         i;

    memset(&opt, 0, sizeof opt);
    memset(&st, 0, sizeof st);
    opt.color = COLOR_AUTO;

    i = 1;
    while (i < argc) {
        const char *arg = argv[i];

        if (strcmp(arg, "--") == 0) {
            i++;
            break;
        }

        /* A lone "-" is an operand (stdin), not an option. */
        if (arg[0] != '-' || arg[1] == '\0')
            break;

        if (arg[1] == '-') {
            if (strcmp(arg, "--help") == 0) {
                usage(stdout);
                return 0;
            }
            if (strcmp(arg, "--ast") == 0) {
                opt.ast_mode = 1;
                i++;
                continue;
            }
            if (strncmp(arg, "--color=", 8) == 0) {
                if (!parse_color(arg + 8, &opt.color)) {
                    usage_error("invalid color setting", arg + 8);
                    return 2;
                }
                i++;
                continue;
            }
            usage_error("unknown option", arg);
            return 2;
        }

        {
            const char *p = arg + 1;

            for (; *p != '\0'; p++) {
                switch (*p) {
                    case 'i': opt.icase = 1; break;
                    case 'v': opt.invert = 1; break;
                    case 'c': opt.count = 1; break;
                    case 'n': opt.line_numbers = 1; break;
                    case 'l': opt.list_files = 1; break;
                    case 'o': opt.only_matching = 1; break;
                    case 'r': opt.recursive = 1; break;
                    case 'h':
                        usage(stdout);
                        return 0;
                    default: {
                        char bad[2];

                        bad[0] = *p;
                        bad[1] = '\0';
                        usage_error("unknown option", bad);
                        return 2;
                    }
                }
            }
        }
        i++;
    }

    if (i >= argc) {
        fprintf(stderr, "sift: missing pattern\n");
        usage(stderr);
        return 2;
    }

    opt.pattern = argv[i++];
    opt.files   = &argv[i];
    opt.nfiles  = argc - i;

    if (opt.invert && opt.only_matching) {
        fprintf(stderr, "sift: -v and -o cannot be combined\n");
        return 2;
    }

    if (opt.ast_mode) {
        if (opt.nfiles != 0) {
            fprintf(stderr, "sift: --ast takes only a pattern\n");
            return 2;
        }
        return run_ast(opt.pattern, opt.icase ? REGEX_ICASE : 0);
    }

    if (opt.nfiles == 0) {
        opt.files  = &stdin_operand;
        opt.nfiles = 1;
    }

    re = regex_compile_ex(opt.pattern, opt.icase ? REGEX_ICASE : 0,
                          err, sizeof err);
    if (re == NULL) {
        fprintf(stderr, "sift: %s\n", err);
        return 2;
    }

    opt.use_color = opt.color == COLOR_ALWAYS ||
                    (opt.color == COLOR_AUTO && is_tty(stdout));
    if (opt.use_color)
        enable_ansi();

    st.opt            = &opt;
    st.re             = re;
    st.show_filenames = opt.nfiles > 1 ||
                        (opt.recursive && opt.nfiles == 1 &&
                         path_is_directory(opt.files[0]));

    for (i = 0; i < opt.nfiles; i++) {
        const char *name = opt.files[i];

        if (strcmp(name, "-") == 0) {
            search_stream(stdin, "(standard input)", &st);
        } else {
            search_path(name, 0, &st);
        }
    }

    regex_free(re);

    if (st.had_error)
        return 2;
    return st.any_selected ? 0 : 1;
}
