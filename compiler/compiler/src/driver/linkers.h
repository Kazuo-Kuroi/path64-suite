/*
 * Copyright (c) 2026 Setsuna Software L.C.
 *
 * Path64 is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2, or (at your option)
 * any later version.
 *
 * Choice of the linker (-fuse-ld=) and the differences between linkers.
 */

#ifndef LINKERS_H
#define LINKERS_H

#include "basic.h"
#include "string_utils.h"

/* handle -fuse-ld=<name> */
extern void set_linker (const char *name);

/* full path of the linker to run, or NULL after reporting an error */
extern char *get_linker_path (void);

/* the argument of -fuse-ld=, or NULL if it was not given */
extern const char *get_fuse_ld_name (void);

/* fit a GNU ld command line to the chosen linker */
extern void adapt_linker_args (string_list_t *args);

#endif /* LINKERS_H */
