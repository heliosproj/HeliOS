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

/* A standard header included after HeliOS.h: in C++ it fails to compile if HeliOS.h redefines the true and false keywords. */
#include <stdio.h>


static void taskMain(Task_t *task_, TaskParm_t *parm_) {
  (void) task_;
  (void) parm_;
}


int main(void) {
  Task_t *task = null;
  Volume_t *volume = null;
  File_t *file = null;

  if(OK(xSystemInit())) {
    if(OK(xTaskCreate(&task, (const Byte_t *) "TASKMAIN", taskMain, null))) {
      (void) xTaskDelete(task);
    }

    /* Only compiled, never run: the filesystem also needs the block device and RAM disk drivers. */
    if(OK(xFSMount(&volume))) {
      if(OK(xFileOpen(&file, volume, (const Byte_t *) "/check.txt", FS_MODE_CREATE | FS_MODE_WRITE))) {
        (void) xFileSeek(file, 0x0u, FS_SEEK_SET);
        (void) xFileClose(file);
      }
    }
  }

  return (0);
}