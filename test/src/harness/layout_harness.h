/*UNCRUSTIFY-OFF*/
/**
 * @file layout_harness.h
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
#ifndef LAYOUT_HARNESS_H_
  #define LAYOUT_HARNESS_H_

  #include <stddef.h>
  #include "config.h"
  #include "defines.h"
  #include "types.h"

  #include "unit.h"
  #include "layout_fields.h"

  #ifdef __cplusplus
    extern "C" {
  #endif /* ifdef __cplusplus */
  void layout_harness(void);

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */
#endif /* ifndef LAYOUT_HARNESS_H_ */
