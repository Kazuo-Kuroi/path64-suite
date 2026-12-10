/*
 *  Copyright (C) 2008 PathScale, LLC.  All Rights Reserved.
 */

/*
 * Copyright 2004 PathScale, Inc.  All Rights Reserved.
 */

/*

  Copyright (C) 2000, 2001 Silicon Graphics, Inc.  All Rights Reserved.

   Path64 is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   Path64 is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
   or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
   License for more details.

   You should have received a copy of the GNU General Public License
   along with Path64; see the file COPYING.  If not, write to the Free
   Software Foundation, 51 Franklin Street, Fifth Floor, Boston, MA
   02110-1301, USA.

   Special thanks goes to SGI for their continued support to open source

*/

#include "defs.h"
#include "errors.h"
#include "config.h"
#include "ti_init.h"

void Initialize_Targ_Info(void)
{
  FmtAssert(Target_ABI == ABI_I64 && Target_ISA == TARGET_ISA_I1 &&
            Target == TARGET_ITANIUM,
            ("IA-64 backend requires the i64 ABI, intel1 ISA and Itanium processor"));
  TI_Initialize(ABI_PROPERTIES_ABI_i64, ISA_SUBSET_intel1, PROCESSOR_itanium,
                Targ_Path);
}
