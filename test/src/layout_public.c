/*UNCRUSTIFY-OFF*/
/**
 * @file layout_public.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Unit testing sources
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/

/* The layout of the public structs as an application sees them: this file includes only HeliOS.h. layout_harness.c compares these numbers with the
 * kernel's own definitions in types.h. */
#include <stddef.h>
#include "HeliOS.h"
#include "layout_fields.h"


const unsigned long layoutPublicFields[] = {
  LAYOUT_FIELDS(LAYOUT_FIELD_ENTRY) 0x0ul
};
const unsigned long layoutPublicStructs[] = {
  LAYOUT_STRUCTS(LAYOUT_STRUCT_ENTRY) 0x0ul
};
