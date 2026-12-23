/*
 * Copyright (c) 2026 Setsuna Software L.C.
 *
 * Path64 is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * Path64 is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
 * License for more details.
 *
 * Choice of the linker (-fuse-ld=) and the differences between linkers.
 *
 * The rest of the driver builds a GNU ld command line. adapt_linker_args()
 * then fits it to the linker in use:
 *
 *   bfd        nothing to do.
 *   mold       takes GNU ld's options but has no library directories of
 *              its own, so it is given the system's.
 *   illumos    the illumos link-editor. It has its own options, applies
 *              -L only to the libraries after it, and cannot read the GNU
 *              ld scripts that glibc installs as libc.so and libm.so.
 */

#if defined(__linux) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE /* For asprintf */
#endif

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "driver_defs.h"
#include "linkers.h"
#include "errors.h"
#include "file_utils.h"
#include "lang_defs.h"
#include "opt_actions.h"
#include "option_names.h"
#include "option_seen.h"
#include "run.h"
#include "targets.h"

typedef enum { LINKER_GNU, LINKER_MOLD, LINKER_ILLUMOS } linker_kind_t;

typedef struct {
    const char *name;       /* argument of -fuse-ld= */
    linker_kind_t kind;
    const char *program;
    const char *env;        /* environment variable naming the program */
    const char *configured; /* path given to cmake */
} linker_t;

static const linker_t linkers[] = {
    { "bfd",     LINKER_GNU,     "ld.bfd",     NULL, NULL },
    { "mold",    LINKER_MOLD,    "ld.mold",    "PATH64_MOLD",
#ifdef PATH64_MOLD
      PATH64_MOLD
#else
      NULL
#endif
    },
    { "illumos", LINKER_ILLUMOS, "ld.illumos", "PATH64_ILLUMOS_LD",
#ifdef PATH64_ILLUMOS_LD
      PATH64_ILLUMOS_LD
#else
      NULL
#endif
    },
};

/* NULL is the binutils linker named plain "ld". */
static const linker_t *linker = NULL;
static boolean linker_chosen = FALSE;   /* -fuse-ld= was given */


void
set_linker (const char *name)
{
    size_t i;
    for (i = 0; i < sizeof(linkers) / sizeof(linkers[0]); i++) {
        if (strcmp(name, linkers[i].name) == 0) {
            linker = &linkers[i];
            linker_chosen = TRUE;
            return;
        }
    }
    error("unknown linker in -fuse-ld=%s; use bfd, mold or illumos", name);
}


static linker_kind_t
linker_kind (void)
{
    return linker == NULL ? LINKER_GNU : linker->kind;
}


static char *
find_program_in_path (const char *program)
{
    const char *dir = getenv("PATH");
    while (dir != NULL && *dir != '\0') {
        size_t len = strcspn(dir, ":");
        if (len > 0) {
            char *path;
            asprintf(&path, "%.*s/%s", (int) len, dir, program);
            if (is_executable(path) && !is_directory(path))
                return path;
            free(path);
        }
        dir += len;
        if (*dir == ':')
            dir++;
    }
    return NULL;
}


/* The linker that writes the output file, or NULL after an error. */
static char *
get_final_linker_path (void)
{
    char *path;

#ifdef PATH64_DEFAULT_LINKER
    if (!linker_chosen) {
        set_linker(PATH64_DEFAULT_LINKER);
        linker_chosen = FALSE;
    }
#endif

#ifdef TARG_X8664
    const boolean x86 = is_target_arch_X8664();
#else
    const boolean x86 = FALSE;
#endif
    if (linker_kind() != LINKER_GNU && !x86 && !linker_chosen)
        linker = NULL;          /* the configured default is for x86 */

    if (linker == NULL)
        return string_copy(PSC_BINUTILS_DIR "/" CROSS_PFX "ld");

    if (linker_kind() != LINKER_GNU && !x86) {
        error("-fuse-ld=%s does not support target %s", linker->name,
              current_target->targ_name);
        return NULL;
    }

    if (linker->env != NULL) {
        const char *env = getenv(linker->env);
        if (env != NULL && *env != '\0')
            return string_copy(env);
    }

    /* A linker built with the compiler is next to the driver. */
    if (linker_kind() != LINKER_GNU) {
        path = concat_path(get_executable_dir(), (char *) linker->program);
        if (is_executable(path))
            return path;
        if (linker->configured != NULL)
            return string_copy(linker->configured);
    }

    asprintf(&path, PSC_BINUTILS_DIR "/" CROSS_PFX "%s", linker->program);
    if (is_executable(path))
        return path;

    if (linker_kind() != LINKER_GNU) {
        path = find_program_in_path(linker->program);
        if (path != NULL)
            return path;
    }

    if (linker->env != NULL)
        error("cannot find %s for -fuse-ld=%s; set %s to its path",
              linker->program, linker->name, linker->env);
    else
        error("cannot find %s for -fuse-ld=%s in %s",
              linker->program, linker->name, PSC_BINUTILS_DIR);
    return NULL;
}


char *
get_linker_path (void)
{
    char *path = get_final_linker_path();

    /* ipa_link takes GNU ld's options. It has the driver do the final link
     * of what it has compiled, with the linker from get_fuse_ld_name(). */
    if (ipa == TRUE && path != NULL)
        return get_full_phase_name(P_ipa_link);
    return path;
}


const char *
get_fuse_ld_name (void)
{
    return linker_chosen ? linker->name : NULL;
}


/* The directories GNU ld searches on its own, as far as they exist. */
static void
add_system_library_dirs (string_list_t *args)
{
    static const char *const dirs64[] =
        { "/usr/lib64", "/usr/local/lib64", "/lib64" };
    static const char *const dirs[] =
        { "/usr/local/lib", "/lib", "/usr/lib" };
    size_t i;

    add_arg(args, "-L%s", target_runtime_path());
    if (abi != ABI_M32) {
        for (i = 0; i < sizeof(dirs64) / sizeof(dirs64[0]); i++)
            if (is_directory((char *) dirs64[i]))
                add_arg(args, "-L%s", dirs64[i]);
    }
    for (i = 0; i < sizeof(dirs) / sizeof(dirs[0]); i++)
        if (is_directory((char *) dirs[i]))
            add_arg(args, "-L%s", dirs[i]);
}


/* ------------------------- illumos link-editor ------------------------- */

/*
 * If arg is the option name (with one dash or two) return its value, from
 * "name=value" or from the following argument, and move *item to the last
 * argument used. Otherwise return NULL.
 */
static const char *
option_value (string_item_t **item, const char *name)
{
    const char *arg = (*item)->name;
    size_t len = strlen(name);

    if (arg[0] != '-')
        return NULL;
    arg += arg[1] == '-' ? 2 : 1;
    if (strncmp(arg, name, len) != 0)
        return NULL;
    if (arg[len] == '=')
        return arg + len + 1;
    if (arg[len] == '\0' && (*item)->next != NULL) {
        *item = (*item)->next;
        return (*item)->name;
    }
    return NULL;
}


/* Is arg the option name, with one dash or two? */
static boolean
is_option (const char *arg, const char *name)
{
    if (arg[0] != '-')
        return FALSE;
    arg += arg[1] == '-' ? 2 : 1;
    return strcmp(arg, name) == 0;
}


/* Does arg start with option name, with one dash or two? */
static boolean
has_option_prefix (const char *arg, const char *name)
{
    if (arg[0] != '-')
        return FALSE;
    arg += arg[1] == '-' ? 2 : 1;
    return strncmp(arg, name, strlen(name)) == 0;
}


static void
add_z (string_list_t *out, const char *value)
{
    add_string(out, "-z");
    add_string(out, value);
}


/* GNU ld options that are not needed, or only tune the output. */
static boolean
is_ignored_option (const char *arg)
{
    static const char *const names[] = {
        "demangle", "no-demangle", "eh-frame-hdr", "no-eh-frame-hdr",
        "export-dynamic", "E", "gc-sections", "no-gc-sections",
        "enable-new-dtags", "disable-new-dtags", "add-needed",
        "no-add-needed", "copy-dt-needed-entries",
        "no-copy-dt-needed-entries", "no-pie", "S", "strip-debug", "g",
        "x", "discard-all", "X", "discard-locals",
        "warn-common", "relax", "no-relax", "build-id",
    };
    size_t i;

    if (has_option_prefix(arg, "hash-style=") ||
        has_option_prefix(arg, "build-id=") ||
        has_option_prefix(arg, "sort-common") ||
        (strncmp(arg, "-O", 2) == 0 && (arg[2] == '\0' || isdigit((unsigned char) arg[2]))))
        return TRUE;
    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++)
        if (is_option(arg, names[i]))
            return TRUE;
    return FALSE;
}


/* GNU ld's -z keywords that the illumos linker rejects. */
static boolean
is_ignored_z (const char *keyword)
{
    static const char *const keywords[] = {
        "relro", "norelro", "noexecstack", "execstack", "lazy",
        "separate-code", "noseparate-code", "notext", "nognustack",
    };
    size_t i;
    for (i = 0; i < sizeof(keywords) / sizeof(keywords[0]); i++)
        if (strcmp(keyword, keywords[i]) == 0)
            return TRUE;
    return strncmp(keyword, "max-page-size=", 14) == 0 ||
           strncmp(keyword, "common-page-size=", 17) == 0;
}


/* Libraries: what has been found, for expanding GNU ld scripts. */
typedef struct {
    string_list_t *dirs;       /* -L directories */
    string_list_t *shared;     /* shared objects from scripts */
    boolean archives_only;     /* -static or -Bstatic is in effect */
    int depth;                 /* nested scripts */
} library_search_t;

typedef enum { FILE_NONE, FILE_BINARY, FILE_EMPTY_ARCHIVE, FILE_TEXT } file_type_t;


static file_type_t
get_file_type (const char *path)
{
    char head[64];
    struct stat st;
    size_t i, n;
    FILE *f;

    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
        return FILE_NONE;
    f = fopen(path, "r");
    if (f == NULL)
        return FILE_NONE;
    n = fread(head, 1, sizeof(head), f);
    fclose(f);

    if (n >= 8 && memcmp(head, "!<arch>\n", 8) == 0)
        return n == 8 ? FILE_EMPTY_ARCHIVE : FILE_BINARY;
    for (i = 0; i < n; i++)
        if (!isprint((unsigned char) head[i]) && !isspace((unsigned char) head[i]))
            return FILE_BINARY;
    return n == 0 ? FILE_BINARY : FILE_TEXT;
}


/* Path of the library that -l<name> refers to, or NULL. */
static char *
find_library (const library_search_t *libs, const char *name)
{
    string_item_t *dir;
    char *path;

    FOREACH_STRING(dir, libs->dirs) {
        if (!libs->archives_only) {
            asprintf(&path, "%s/lib%s.so", dir->name, name);
            if (get_file_type(path) != FILE_NONE)
                return path;
            free(path);
        }
        asprintf(&path, "%s/lib%s.a", dir->name, name);
        if (get_file_type(path) != FILE_NONE)
            return path;
        free(path);
    }
    return NULL;
}


static void add_library_file (string_list_t *out, library_search_t *libs,
                              const char *arg);


/* Next token of a GNU ld script, or NULL at its end. */
static char *
next_token (const char **script)
{
    const char *s = *script;
    size_t len;

    for (;;) {
        while (isspace((unsigned char) *s) || *s == ',' || *s == ';')
            s++;
        if (s[0] != '/' || s[1] != '*')
            break;
        s = strstr(s + 2, "*/");
        if (s == NULL)
            return NULL;
        s += 2;
    }
    if (*s == '\0')
        return NULL;
    if (*s == '"') {
        len = strcspn(++s, "\"");
        *script = s + len + (s[len] == '"');
    } else {
        len = (*s == '(' || *s == ')') ? 1 : strcspn(s, " \t\r\n,;()\"");
        *script = s + len;
    }
    return substring_copy(s, 0, len);
}


/*
 * Add the files that a GNU ld script names. Only the commands that make a
 * library out of other files are understood: INPUT, GROUP, AS_NEEDED and
 * OUTPUT_FORMAT. Returns FALSE for any other script.
 */
static boolean
add_script_files (string_list_t *out, library_search_t *libs, const char *path)
{
    char *text;
    const char *script;
    char *token;
    long size;
    FILE *f;
    int depth = 0;          /* parentheses */
    int needed_depth = 0;   /* depth of AS_NEEDED's, if inside it */
    boolean skip = FALSE;   /* in OUTPUT_FORMAT */
    boolean ok = TRUE;

    if (libs->depth >= 10 || (f = fopen(path, "r")) == NULL)
        return FALSE;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    rewind(f);
    text = malloc(size + 1);
    text[fread(text, 1, size, f)] = '\0';
    fclose(f);

    libs->depth++;
    script = text;
    while (ok && (token = next_token(&script)) != NULL) {
        if (strcmp(token, "(") == 0) {
            depth++;
        } else if (strcmp(token, ")") == 0) {
            if (depth == needed_depth && depth > 0) {
                add_z(out, "record");
                needed_depth = 0;
            }
            if (--depth == 0)
                skip = FALSE;
            ok = depth >= 0;
        } else if (depth == 0) {
            if (strcmp(token, "OUTPUT_FORMAT") == 0)
                skip = TRUE;
            else
                ok = strcmp(token, "GROUP") == 0 || strcmp(token, "INPUT") == 0;
        } else if (skip) {
            continue;
        } else if (strcmp(token, "AS_NEEDED") == 0) {
            add_z(out, "ignore");
            needed_depth = depth + 1;
        } else if (token[0] == '/' || token[0] == '-') {
            add_library_file(out, libs, token);
        } else {
            /* relative to the script, else a file in the -L directories */
            char *dir = directory_path((char *) path);
            char *file = concat_path(dir, token);
            string_item_t *d;
            if (get_file_type(file) == FILE_NONE) {
                FOREACH_STRING(d, libs->dirs) {
                    file = concat_path(d->name, token);
                    if (get_file_type(file) != FILE_NONE)
                        break;
                }
            }
            add_library_file(out, libs, file);
        }
    }
    libs->depth--;
    free(text);
    return ok && depth == 0;
}


/* Add a file or -l<name>, replacing GNU ld scripts by what they name. */
static void
add_library_file (string_list_t *out, library_search_t *libs, const char *arg)
{
    const boolean by_name = strncmp(arg, "-l", 2) == 0;
    char *path = by_name ? find_library(libs, arg + 2) : string_copy(arg);

    switch (path == NULL ? FILE_NONE : get_file_type(path)) {
    case FILE_EMPTY_ARCHIVE:
        /* glibc's libpthread.a and libdl.a; the linker would warn */
        return;
    case FILE_TEXT:
        if (!add_script_files(out, libs, path))
            error("%s is a linker script that -fuse-ld=illumos cannot use", path);
        return;
    default:
        break;
    }

    if (libs->depth > 0 && strstr(arg, ".so") != NULL) {
        /* The linker warns when it is given a shared object twice. */
        string_item_t *seen;
        FOREACH_STRING(seen, libs->shared)
            if (strcmp(seen->name, arg) == 0)
                return;
        add_string(libs->shared, arg);
    }
    add_string(out, arg);
}


static void
adapt_illumos_args (string_list_t *args)
{
    string_list_t *options = init_string_list();
    string_list_t *out = init_string_list();
    library_search_t libs = { init_string_list(), init_string_list(), FALSE, 0 };
    string_item_t *p;
    const char *value;
    const char *interp = NULL;
    boolean is_static = FALSE;

    /*
     * -L applies to every library for GNU ld, but here only to those after
     * it, so all the directories go first.
     */
    string_list_t *all = init_string_list();
    append_string_lists(all, args);
    add_system_library_dirs(all);
    add_string(options, abi == ABI_M32 ? "-32" : "-64");
    FOREACH_STRING(p, all) {
        if (strcmp(p->name, "-o") == 0 && p->next != NULL) {
            p = p->next;
            continue;
        }
        if (strncmp(p->name, "-L", 2) != 0)
            continue;
        if (p->name[2] != '\0')
            value = p->name + 2;
        else if (p->next != NULL)
            value = (p = p->next)->name;
        else
            continue;
        add_string(libs.dirs, value);
        add_arg(options, "-L%s", value);
    }

    /*
     * glibc's loader needs DT_VERSYM, which this linker does not write, and
     * refuses shared objects that are marked as Solaris ones.
     */
    if (strcmp(target_os(), "linux") == 0) {
        add_z(options, "noversion");
        add_z(options, "noosabi");
    }

    FOREACH_STRING(p, args) {
        const char *arg = p->name;

        if (arg[0] == '\0') {
            continue;
        } else if (strcmp(arg, "-o") == 0 || strcmp(arg, "-u") == 0 ||
                   strcmp(arg, "-e") == 0 || strcmp(arg, "-h") == 0 ||
                   strcmp(arg, "-M") == 0) {
            add_string(out, arg);
            if (p->next != NULL)
                add_string(out, (p = p->next)->name);
        } else if (strncmp(arg, "-L", 2) == 0) {
            if (arg[2] == '\0' && p->next != NULL)
                p = p->next;
        } else if (strncmp(arg, "-l", 2) == 0 && arg[2] != '\0') {
            add_library_file(out, &libs, arg);
        } else if (arg[0] != '-') {
            add_library_file(out, &libs, arg);
        } else if (strcmp(arg, "-z") == 0 && p->next != NULL) {
            p = p->next;
            if (!is_ignored_z(p->name))
                add_z(out, p->name);
        } else if (strncmp(arg, "-melf", 5) == 0) {
            continue;                                   /* -32 or -64 */
        } else if (strcmp(arg, "-m") == 0 && p->next != NULL &&
                   strncmp(p->next->name, "elf", 3) == 0) {
            p = p->next;
        } else if (is_option(arg, "static") || is_option(arg, "non_shared")) {
            add_string(out, "-dn");
            libs.archives_only = TRUE;
            is_static = TRUE;
        } else if (is_option(arg, "Bstatic")) {
            add_string(out, "-Bstatic");
            libs.archives_only = TRUE;
        } else if (is_option(arg, "Bdynamic")) {
            add_string(out, "-Bdynamic");
            libs.archives_only = FALSE;
        } else if (strcmp(arg, "-v") == 0) {
            add_string(out, "-V");
        } else if (is_option(arg, "as-needed")) {
            add_z(out, "ignore");
        } else if (is_option(arg, "no-as-needed")) {
            add_z(out, "record");
        } else if (is_option(arg, "pie") || is_option(arg, "pic-executable")) {
            add_z(out, "type=pie");
        } else if ((value = option_value(&p, "dynamic-linker")) != NULL) {
            if (interp == NULL)
                interp = value;
        } else if ((value = option_value(&p, "rpath")) != NULL) {
            add_string(out, "-R");
            add_string(out, value);
        } else if (option_value(&p, "rpath-link") != NULL) {
            continue;
        } else if ((value = option_value(&p, "soname")) != NULL) {
            add_string(out, "-h");
            add_string(out, value);
        } else if ((value = option_value(&p, "version-script")) != NULL) {
            add_string(out, "-M");
            add_string(out, value);
        } else if (!is_ignored_option(arg)) {
            add_string(out, arg);
        }
    }

    /* Given one, the linker makes even a static program ask for a loader. */
    if (interp != NULL && !is_static) {
        add_string(options, "-I");
        add_string(options, interp);
    }

    args->head = args->tail = NULL;
    append_string_lists(args, options);
    append_string_lists(args, out);
}


void
adapt_linker_args (string_list_t *args)
{
    if (ipa == TRUE)
        return;
    switch (linker_kind()) {
    case LINKER_GNU:
        break;
    case LINKER_MOLD:
        add_system_library_dirs(args);
        break;
    case LINKER_ILLUMOS:
        adapt_illumos_args(args);
        break;
    }
}
