/*UNCRUSTIFY-OFF*/
/**
 * @file test.h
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
#ifndef TEST_H_
  #define TEST_H_

  #include "unit.h"
  #include "sys_harness.h"
  #include "memory_harness.h"
  #include "queue_harness.h"
  #include "task_harness.h"
  #include "task_contract_harness.h"
  #include "timer_harness.h"
  #include "stream_harness.h"
  #include "device_harness.h"
  #include "fs_harness.h"
  #include "fs_internal_harness.h"
  #include "fs_contract_harness.h"
  #include "console_harness.h"
  #include "console_internal_harness.h"
  #include "memory_contract_harness.h"
  #include "ipc_contract_harness.h"
  #include "device_contract_harness.h"
  #include "usart_harness.h"
  #include "layout_harness.h"

  #ifdef __cplusplus
    extern "C" {
  #endif /* ifdef __cplusplus */
  int main(int argc, char **argv);
  void reset(void);

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */
#endif /* ifndef TEST_H_ */