/*UNCRUSTIFY-OFF*/
/**
 * @file driver.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief A template for kernel mode device drivers
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef DRIVER_H_
  #define DRIVER_H_
  #include "config.h"
  #include "defines.h"
  #include "types.h"
  #if defined(CONFIG_ENABLE_IO_SUBSYSTEM)
    #include "console.h"
    #include "device.h"
    #include "fat.h"
    #include "fs.h"
  #endif
  #include "mem.h"
  #include "port.h"
  #include "posix.h"
  #include "queue.h"
  #include "streams.h"
  #include "sys.h"
  #include "task.h"
  #include "timer.h"
  #if defined(DEVICE_NAME)
    #undef DEVICE_NAME
  #endif
  #define DEVICE_NAME DEVICENA
  #if defined(DEVICE_UID)
    #undef DEVICE_UID
  #endif
  #define DEVICE_UID 0x0u
  #if defined(DEVICE_MODE)
    #undef DEVICE_MODE
  #endif
  #define DEVICE_MODE DeviceModeReadWrite
  #if defined(DEVICE_STATE)
    #undef DEVICE_STATE
  #endif
  #define DEVICE_STATE DeviceStateRunning
  #ifdef __cplusplus
    extern "C" {
  #endif
  Return_t TO_FUNCTION(DEVICE_NAME, _self_register)(void);
  Return_t TO_FUNCTION(DEVICE_NAME, _init)(Device_t *device_);
  Return_t TO_FUNCTION(DEVICE_NAME, _config)(Device_t *device_, Size_t *size_, Addr_t *config_);
  Return_t TO_FUNCTION(DEVICE_NAME, _read)(Device_t *device_, Size_t *size_, Addr_t **data_);
  Return_t TO_FUNCTION(DEVICE_NAME, _write)(Device_t *device_, Size_t *size_, Addr_t *data_);
  Return_t TO_FUNCTION(DEVICE_NAME, _simple_read)(Device_t *device_, Byte_t *data_);
  Return_t TO_FUNCTION(DEVICE_NAME, _simple_write)(Device_t *device_, Byte_t data_);
  #ifdef __cplusplus
    }
  #endif
#endif /* ifndef DRIVER_H_ */