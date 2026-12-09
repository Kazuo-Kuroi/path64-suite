/*
 * Copyright 2002, 2003, 2004 PathScale, Inc.  All Rights Reserved.
 */

/*

  Copyright (C) 2000, 2001 Silicon Graphics, Inc.  All Rights Reserved.

  This program is free software; you can redistribute it and/or modify it
  under the terms of version 2 of the GNU General Public License as
  published by the Free Software Foundation.

  This program is distributed in the hope that it would be useful, but
  WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

  Further, this software is distributed without any warranty that it is
  free of the rightful claim of any third person regarding infringement
  or the like.  Any license provided herein, whether implied or
  otherwise, applies only to this software file.  Patent licenses, if
  any, provided herein do not apply to combinations of this program with
  other software, or any other product whatsoever.

  You should have received a copy of the GNU General Public License along
  with this program; if not, write the Free Software Foundation, Inc., 59
  Temple Place - Suite 330, Boston MA 02111-1307, USA.

  Contact information:  Silicon Graphics, Inc., 1600 Amphitheatre Pky,
  Mountain View, CA 94043, or:

  http://www.sgi.com

  For further information regarding this notice, see:

  http://oss.sgi.com/projects/GenInfo/NoticeExplan

*/


/* ====================================================================
 * ====================================================================
 *
 * $Source: /proj/osprey/CVS/open64/osprey1.0/common/com/ia64/config_targ_opt.cxx,v $
 *
 * Revision history:
 *  26-Feb-97 - Original Version, extracted from config.c.
 *
 * Description:
 *
 * Configure the -TARG group (included in config.c).
 * See config_targ_opt.h for usage conventions.
 * See config_targ.* for more general target configuration support.
 *
 * NOTE:  There is an approximate distinction between -TARG option
 * group flags and their configuration (in this file), and more generic
 * target configuration (in config_targ.c).  Note that the related
 * header file config_targ.h is included in config.h, and hence in most
 * source files, whereas config_targ_opt.h is only included directly, so
 * putting new -TARG option-related variables in here is to be
 * preferred to putting them in config_targ.[hc].
 *
 * ====================================================================
 * ====================================================================
 */

/* This file is included in config.c, so it doesn't need its own set of
 * standard includes -- only the following:
 */
#include "config_targ_opt.h"
#include "flags.h"

/* Included by common/com/config.cxx with the other option groups. */
char *ABI_Name;
char *ISA_Name;
char *Processor_Name;
static char *Platform_Name;
BOOL Force_Jalr;
BOOL Force_Memory_Dismiss;
INT32 Target_FPRs;
char *FP_Excp_Max;
char *FP_Excp_Min;

static OPTION_DESC Options_TARG[] = {
  { OVK_NAME, OV_VISIBLE, FALSE, "abi", "ab",
    0, 0, 0, &ABI_Name, NULL, "Specify the IA-64 ABI (i64)" },
  { OVK_NAME, OV_VISIBLE, FALSE, "isa", "is",
    0, 0, 0, &ISA_Name, NULL, "Specify the IA-64 ISA (intel1)" },
  { OVK_NAME, OV_VISIBLE, FALSE, "processor", "pr",
    0, 0, 0, &Processor_Name, NULL, "Specify the IA-64 processor (itanium)" },
  { OVK_NAME, OV_VISIBLE, FALSE, "platform", "pl",
    0, 0, 0, &Platform_Name, NULL, "Specify the IA-64 platform" },
  { OVK_INT32, OV_INTERNAL, FALSE, "fp_regs", "fp_r",
    128, 128, 128, &Target_FPRs, NULL, "Use 128 floating-point registers" },
  { OVK_NAME, OV_VISIBLE, FALSE, "exc_max", "exc_ma",
    0, 0, 0, &FP_Excp_Max, NULL, "Specify the floating-point traps allowed" },
  { OVK_NAME, OV_VISIBLE, FALSE, "exc_min", "exc_mi",
    0, 0, 0, &FP_Excp_Min, NULL, "Specify the floating-point traps required" },
  { OVK_COUNT }
};
