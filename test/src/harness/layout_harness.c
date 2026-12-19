/*UNCRUSTIFY-OFF*/
/**
 * @file layout_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Public and kernel struct layouts must agree
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "layout_harness.h"


static const unsigned long kernelFields[] = {
  LAYOUT_FIELDS(LAYOUT_FIELD_ENTRY) 0x0ul
};
static const unsigned long kernelStructs[] = {
  LAYOUT_STRUCTS(LAYOUT_STRUCT_ENTRY) 0x0ul
};
static const char *fieldNames[] = {
  LAYOUT_FIELDS(LAYOUT_FIELD_NAME) null
};
static const char *structNames[] = {
  LAYOUT_STRUCTS(LAYOUT_STRUCT_NAME) null
};


void layout_harness(void) {
  int i = 0;
  char name[0x60];


  /* An application reads these structs through HeliOS.h while the kernel writes them through types.h. Any difference in a field's offset or size, or in a
   * struct's size, means the application reads the wrong bytes. */
  for(i = 0; null != structNames[i]; i++) {
    sprintf(name, "Layout sizeof(%s)", structNames[i]);
    unit_begin(name);
    unit_assert_equal(layoutPublicStructs[i], kernelStructs[i]);
    unit_end();
  }

  for(i = 0; null != fieldNames[i]; i++) {
    sprintf(name, "Layout %s", fieldNames[i]);
    unit_begin(name);
    unit_assert_equal(layoutPublicFields[2 * i], kernelFields[2 * i]);
    unit_assert_equal(layoutPublicFields[(2 * i) + 1], kernelFields[(2 * i) + 1]);
    unit_end();
  }

  return;
}
