/*UNCRUSTIFY-OFF*/
/**
 * @file port.c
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
#include "port.h"
#if defined(CMSIS_ARCH_CORTEXM)
  static volatile Ticks_t sysTicks = 0x0u;


  void SysTick_Handler(void) {
    sysTicks++;

    return;
  }


#endif /* if defined(CMSIS_ARCH_CORTEXM) */
#if defined(POSIX_ARCH_OTHER)
  static Base_t interruptsEnabled = true;


  Base_t __PortInterruptsEnabled__(void) {
    return(interruptsEnabled);
  }


  void __PortSetInterrupts__(const Base_t enabled_) {
    interruptsEnabled = enabled_;

    return;
  }


#endif /* if defined(POSIX_ARCH_OTHER) */


Ticks_t __PortGetSysTicks__(void) {
#if defined(PORT_ARCH_ARDUINO)

    return(millis());

#elif defined(ARDUINO_ARCH_ESP32) || defined(ESP32)

    return((Ticks_t) (esp_timer_get_time() / 0x3E8));

#elif defined(CMSIS_ARCH_CORTEXM)

    return(sysTicks);

#elif defined(POSIX_ARCH_OTHER)
    struct timeval t = {
      0x0u
    };

    gettimeofday(&t, null);

    return((Ticks_t) ((t.tv_sec) * MS_PER_SECOND + (t.tv_usec) / MS_PER_SECOND));

#endif /* if defined(PORT_ARCH_ARDUINO) */
}


Return_t __PortInit__(void) {
  FUNCTION_ENTER;
#if defined(PORT_ARCH_ARDUINO)
    __ReturnOk__();
#elif defined(ARDUINO_ARCH_ESP32) || defined(ESP32)
    __ReturnOk__();
#elif defined(CMSIS_ARCH_CORTEXM)
    SysTick_Config(SYSTEM_CORE_CLOCK_FREQUENCY / SYSTEM_CORE_CLOCK_PRESCALER);
    __ReturnOk__();
#elif defined(POSIX_ARCH_OTHER)
    __ReturnOk__();
#endif
  FUNCTION_EXIT;
}