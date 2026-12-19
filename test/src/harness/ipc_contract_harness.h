/*UNCRUSTIFY-OFF*/
/**
 * @file ipc_contract_harness.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for timers, message queues and stream buffers
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef IPC_CONTRACT_HARNESS_H_
  #define IPC_CONTRACT_HARNESS_H_

  #include "config.h"
  #include "defines.h"
  #include "types.h"
  #include "port.h"
  #include "device.h"
  #include "mem.h"
  #include "queue.h"
  #include "streams.h"
  #include "sys.h"
  #include "task.h"
  #include "timer.h"

  #include "unit.h"

  #ifdef __cplusplus
    extern "C" {
  #endif /* ifdef __cplusplus */
  void ipc_contract_harness(void);

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */
#endif /* ifndef IPC_CONTRACT_HARNESS_H_ */
