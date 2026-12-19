/*UNCRUSTIFY-OFF*/
/**
 * @file header_check.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Public header compile check
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/

/* A minimal application that includes only the public HeliOS.h header, the way a user's application does. The unit tests include the internal headers instead,
 * so they cannot catch errors in HeliOS.h itself. "make check-header" compiles this file as C and as C++ with each set of optional features. */
#include "HeliOS.h"


static void taskMain(Task_t *task_, TaskParm_t *parm_) {
  (void) task_;
  (void) parm_;
}


int main(void) {
  Task_t *task = null;

  if(OK(xSystemInit())) {
    if(OK(xTaskCreate(&task, (const Byte_t *) "TASKMAIN", taskMain, null))) {
      (void) xTaskDelete(task);
    }
  }

  return (0);
}