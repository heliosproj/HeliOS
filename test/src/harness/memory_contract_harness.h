/*UNCRUSTIFY-OFF*/
/**
 * @file memory_contract_harness.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for the memory and system syscalls
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef MEMORY_CONTRACT_HARNESS_H_
  #define MEMORY_CONTRACT_HARNESS_H_

  #include "unit.h"
  #include "config.h"
  #include "defines.h"
  #include "types.h"
  #include "port.h"
  #include "mem.h"
  #include "sys.h"

  #ifdef __cplusplus
    extern "C" {
  #endif /* ifdef __cplusplus */
  void memory_contract_harness(void);

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */
#endif /* ifndef MEMORY_CONTRACT_HARNESS_H_ */
