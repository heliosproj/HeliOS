/*UNCRUSTIFY-OFF*/
/**
 * @file defines.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source for macro definitions
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef DEFINES_H_
  #define DEFINES_H_
  #include "posix.h"
  #include <limits.h>
  #include <stdint.h>
  #include <stddef.h>
  #if defined(PORT_ARCH_ARDUINO)
    #undef PORT_ARCH_ARDUINO
  #endif
  #if defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_MEGAAVR) || defined(ARDUINO_ARCH_SAM) || defined(ARDUINO_ARCH_SAMD) || defined(ARDUINO_ARCH_RENESAS) || \
  defined(ARDUINO_ARCH_MBED) || defined(ARDUINO_ARCH_ESP8266) || defined(ARDUINO_ARCH_STM32) || defined(ARDUINO_TEENSY_MICROMOD) || defined(ARDUINO_TEENSY40) || \
  defined(ARDUINO_TEENSY41) || defined(ARDUINO_TEENSY36) || defined(ARDUINO_TEENSY35) || defined(ARDUINO_TEENSY31) || defined(ARDUINO_TEENSY32) || \
  defined(ARDUINO_TEENSY30) || defined(ARDUINO_TEENSYLC)
    #define PORT_ARCH_ARDUINO
  #endif
  #if defined(CHAR_BIT)
    #if CHAR_BIT != 0x8u
      #pragma message("WARNING: System may not have an 8-bit wide byte!")
    #endif
  #else
    #pragma message("WARNING: Unable to determine if system has an 8-bit wide byte. CHAR_BIT not defined?")
  #endif
  #if !defined(__cplusplus)
    #if !defined(true)
      #define true 0xFFu
    #endif
    #if !defined(false)
      #define false 0x00u
    #endif
  #endif
  #if !defined(null)
    #if defined(__cplusplus)
      #define null 0x0u
    #else
      #define null ((void *) 0x0)
    #endif
  #endif
  #if !defined(UINT8_TYPE)
    #define UINT8_TYPE uint8_t
  #endif
  #if !defined(UINT16_TYPE)
    #define UINT16_TYPE uint16_t
  #endif
  #if !defined(UINT32_TYPE)
    #define UINT32_TYPE uint32_t
  #endif
  #if !defined(SIZE_TYPE)
    #define SIZE_TYPE size_t
  #endif
  #if !defined(VOID_TYPE)
    #define VOID_TYPE void
  #endif
  #if !defined(OS_PRODUCT_NAME_SIZE)
    #define OS_PRODUCT_NAME_SIZE 0x6u
  #endif
  #if defined(OS_MAJOR_VERSION_NO)
    #undef OS_MAJOR_VERSION_NO
  #endif
  #define OS_MAJOR_VERSION_NO 0x0u
  #if defined(OS_MINOR_VERSION_NO)
    #undef OS_MINOR_VERSION_NO
  #endif
  #define OS_MINOR_VERSION_NO 0x5u
  #if defined(OS_PATCH_VERSION_NO)
    #undef OS_PATCH_VERSION_NO
  #endif
  #define OS_PATCH_VERSION_NO 0x0u
  #if defined(OS_VERSION_STRING)
    #undef OS_VERSION_STRING
  #endif
  #define OS_VERSION_STRING "0.5.0"
  #if !defined(MEMORY_REGION_SIZE)
    #define MEMORY_REGION_SIZE CONFIG_MEMORY_REGION_SIZE
  #endif
  #if !defined(OK)
    #define OK(expr_) (ReturnOK == (expr_))
  #endif
  #if !defined(ERROR)
    #define ERROR(expr_) (ReturnError == (expr_))
  #endif
  #if !defined(FUNCTION_ENTER)
    #define FUNCTION_ENTER Return_t ret = ReturnError
  #endif
  #if !defined(FUNCTION_EXIT)
    #define FUNCTION_EXIT return(ret)
  #endif
  #if !defined(__PointerIsNotNull__)
    #define __PointerIsNotNull__(addr_) (null != (addr_))
  #endif
  #if !defined(__PointerIsNull__)
    #define __PointerIsNull__(addr_) (null == (addr_))
  #endif
  #if !defined(__ReturnOk__)
    #define __ReturnOk__() ret = ReturnOK
  #endif
  #if defined(OBJECT_VALID)
    #undef OBJECT_VALID
  #endif
  #define OBJECT_VALID 0xAAu
  #if defined(OBJECT_INVALID)
    #undef OBJECT_INVALID
  #endif
  #define OBJECT_INVALID 0x55u
  #if !defined(__ObjectIsValid__)
    #define __ObjectIsValid__(obj_) (__PointerIsNotNull__(obj_) && (OBJECT_VALID == (obj_)->valid))
  #endif
  #if defined(OBJECT_VALID_TASK)
    #undef OBJECT_VALID_TASK
  #endif
  #define OBJECT_VALID_TASK 0xA1u
  #if defined(OBJECT_VALID_TASKLIST)
    #undef OBJECT_VALID_TASKLIST
  #endif
  #define OBJECT_VALID_TASKLIST 0xA2u
  #if defined(OBJECT_VALID_QUEUE)
    #undef OBJECT_VALID_QUEUE
  #endif
  #define OBJECT_VALID_QUEUE 0xA3u
  #if defined(OBJECT_VALID_MESSAGE)
    #undef OBJECT_VALID_MESSAGE
  #endif
  #define OBJECT_VALID_MESSAGE 0xA4u
  #if defined(OBJECT_VALID_TIMER)
    #undef OBJECT_VALID_TIMER
  #endif
  #define OBJECT_VALID_TIMER 0xA5u
  #if defined(OBJECT_VALID_STREAM)
    #undef OBJECT_VALID_STREAM
  #endif
  #define OBJECT_VALID_STREAM 0xA6u
  #if !defined(__KernelObjectIsValid__)
    #define __KernelObjectIsValid__(obj_, kind_) \
            (__PointerIsNotNull__(obj_) && OK(__KernelObjectCheck__((const volatile Addr_t *) (obj_))) && ((kind_) == (obj_)->valid))
  #endif
  #if !defined(__ObjectIsNotValid__)
    #define __ObjectIsNotValid__(obj_) (!__ObjectIsValid__(obj_))
  #endif
  #if !defined(__AssertOnElse__)
    #if defined(CONFIG_ENABLE_SYSTEM_ASSERT)
      #define __AssertOnElse__() xSystemAssert(__FILE__, __LINE__)
    #else
      #define __AssertOnElse__()
    #endif
  #endif

  /* File open modes for xFileOpen(), combined with bitwise OR, and seek origins for xFileSeek(). Defined here rather than in fs.h so that applications get them
   * from HeliOS.h. */
  #if defined(FS_MODE_READ)
    #undef FS_MODE_READ
  #endif
  #define FS_MODE_READ 0x01u
  #if defined(FS_MODE_WRITE)
    #undef FS_MODE_WRITE
  #endif
  #define FS_MODE_WRITE 0x02u
  #if defined(FS_MODE_APPEND)
    #undef FS_MODE_APPEND
  #endif
  #define FS_MODE_APPEND 0x04u
  #if defined(FS_MODE_CREATE)
    #undef FS_MODE_CREATE
  #endif
  #define FS_MODE_CREATE 0x08u
  #if defined(FS_SEEK_SET)
    #undef FS_SEEK_SET
  #endif
  #define FS_SEEK_SET 0x00u
  #if defined(FS_SEEK_CUR)
    #undef FS_SEEK_CUR
  #endif
  #define FS_SEEK_CUR 0x01u
  #if defined(FS_SEEK_END)
    #undef FS_SEEK_END
  #endif
  #define FS_SEEK_END 0x02u
#endif /* ifndef DEFINES_H_ */