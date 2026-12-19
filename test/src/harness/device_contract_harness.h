/*UNCRUSTIFY-OFF*/
/**
 * @file device_contract_harness.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for the device I/O syscalls, the bundled drivers and
 * the console
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef DEVICE_CONTRACT_HARNESS_H_
  #define DEVICE_CONTRACT_HARNESS_H_

  #include "config.h"
  #include "defines.h"
  #include "types.h"
  #include "port.h"
  #include "device.h"
  #include "mem.h"
  #include "task.h"

  #include "unit.h"

  #ifdef __cplusplus
    extern "C" {
  #endif /* ifdef __cplusplus */
  void device_contract_harness(void);

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */
#endif /* ifndef DEVICE_CONTRACT_HARNESS_H_ */
