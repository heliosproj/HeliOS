/*UNCRUSTIFY-OFF*/
/**
 * @file port.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source for portability layer
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef PORT_H_
  #define PORT_H_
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
  #include "posix.h"
  #include "queue.h"
  #include "streams.h"
  #include "sys.h"
  #include "task.h"
  #include "timer.h"
  #if defined(PORT_ARCH_ARDUINO)
    #include <Arduino.h>
    #define __DisableInterrupts__() noInterrupts()
    #define __EnableInterrupts__() interrupts()
    #if defined(__AVR__)
      #define __SaveInterrupts__(state_) \
              do { \
                (state_) = (Word_t) SREG; \
                cli(); \
              } while (0x0u)
      #define __RestoreInterrupts__(state_) \
              do { \
                SREG = (uint8_t) (state_); \
              } while (0x0u)
    #elif defined(__arm__)
      #define __SaveInterrupts__(state_) \
              do { \
                __asm__ volatile ("MRS %0, primask\n\tCPSID i" : "=r" (state_) : : "memory"); \
              } while (0x0u)
      #define __RestoreInterrupts__(state_) \
              do { \
                __asm__ volatile ("MSR primask, %0" : : "r" (state_) : "memory"); \
              } while (0x0u)
    #elif defined(ARDUINO_ARCH_ESP8266)
      #define __SaveInterrupts__(state_) \
              do { \
                (state_) = (Word_t) xt_rsil(15); \
              } while (0x0u)
      #define __RestoreInterrupts__(state_) \
              do { \
                xt_wsr_ps((state_)); \
              } while (0x0u)
    #else  /* if defined(__AVR__) */
      #define __SaveInterrupts__(state_) \
              do { \
                (state_) = 0x1u; \
                noInterrupts(); \
              } while (0x0u)
      #define __RestoreInterrupts__(state_) \
              do { \
                if(0x0u != (state_)) { \
                  interrupts(); \
                } \
              } while (0x0u)
    #endif /* if defined(__AVR__) */
  #elif defined(ARDUINO_ARCH_ESP32) || defined(ESP32)
    #pragma message("WARNING: The ESP32 Arduino core uses FreeRTOS. HeliOS and FreeRTOS cannot coexist in the same application.")
    #include "esp_timer.h"
    #define __DisableInterrupts__()
    #define __EnableInterrupts__()
    #define __SaveInterrupts__(state_) \
            do { \
              (state_) = 0x0u; \
            } while (0x0u)
    #define __RestoreInterrupts__(state_) \
            do { \
              (void) (state_); \
            } while (0x0u)
  #elif defined(CMSIS_ARCH_CORTEXM)
    #include "stm32f429xx.h"
    #define __DisableInterrupts__() __disable_irq()
    #define __EnableInterrupts__() __enable_irq()
    #define __SaveInterrupts__(state_) \
            do { \
              (state_) = (Word_t) __get_PRIMASK(); \
              __disable_irq(); \
            } while (0x0u)
    #define __RestoreInterrupts__(state_) \
            do { \
              __set_PRIMASK((state_)); \
            } while (0x0u)
    #define SYSTEM_CORE_CLOCK_FREQUENCY 0xF42400u
    #define SYSTEM_CORE_CLOCK_PRESCALER 0x3E8u
  #elif defined(POSIX_ARCH_OTHER)
    #include "posix.h"
    #include <stdio.h>
    #include <sys/time.h>
    #define __DisableInterrupts__() __PortSetInterrupts__(false)
    #define __EnableInterrupts__() __PortSetInterrupts__(true)
    #define __SaveInterrupts__(state_) \
            do { \
              (state_) = (Word_t) __PortInterruptsEnabled__(); \
              __PortSetInterrupts__(false); \
            } while (0x0u)
    #define __RestoreInterrupts__(state_) \
            do { \
              __PortSetInterrupts__((Base_t) (state_)); \
            } while (0x0u)
    #if defined(UNIT_TEST_COLORIZE)
      #define CONFIG_SYSTEM_ASSERT_BEHAVIOR(f, l) printf("\033[95mkernel:\033[93m assert at %s:%d\n\033[39m", f, l)
    #else
      #define CONFIG_SYSTEM_ASSERT_BEHAVIOR(f, l) printf("kernel: assert at %s:%d\n", f, l)
    #endif
    #define MS_PER_SECOND 0x3E8
  #endif /* if defined(PORT_ARCH_ARDUINO) */
  #ifdef __cplusplus
    extern "C" {
  #endif
  Ticks_t __PortGetSysTicks__(void);
  Return_t __PortInit__(void);
  #if defined(POSIX_ARCH_OTHER)
    Base_t __PortInterruptsEnabled__(void);
    void __PortSetInterrupts__(const Base_t enabled_);
  #endif
  #ifdef __cplusplus
    }
  #endif
#endif /* ifndef PORT_H_ */