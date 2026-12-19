/*UNCRUSTIFY-OFF*/
/**
 * @file arduino_helpers.cpp
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source file
 * 
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *  
 *  SPDX-License-Identifier: GPL-2.0-or-later
 * 
 */
/*UNCRUSTIFY-ON*/
/*UNCRUSTIFY-OFF*/
/**
 * @file arduino_helpers.cpp
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Arduino helper function implementations
 *
 * @copyright
 * (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "arduino_helpers.h"

#ifdef __cplusplus

  #if defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_MEGAAVR) || defined(ARDUINO_ARCH_SAM) || defined(ARDUINO_ARCH_SAMD) || defined(ARDUINO_ARCH_RENESAS) || \
  defined(ARDUINO_ARCH_MBED) || defined(ARDUINO_ARCH_ESP8266) || defined(ARDUINO_ARCH_STM32) || defined(ARDUINO_TEENSY_MICROMOD) || defined(ARDUINO_TEENSY40) || \
  defined(ARDUINO_TEENSY41) || defined(ARDUINO_TEENSY36) || defined(ARDUINO_TEENSY35) || defined(ARDUINO_TEENSY31) || defined(ARDUINO_TEENSY32) || \
  defined(ARDUINO_TEENSY30) || defined(ARDUINO_TEENSYLC)


    /* The bytes are not null terminated. They are appended to the String one
     * char at a time, up to the first zero byte, rather than copied into a
     * stack buffer whose size the caller sets. */
    String xByte2String(Size_t size_, Byte_t *bytes_) {
      String str = "";
      Size_t len = 0;
      Size_t i = 0;


      if((bytes_ != nullptr) && ((Size_t)0 < size_)) {
        while((len < size_) && ((Byte_t)0 != bytes_[len])) {
          len++;
        }

        /* reserve() returns bool or unsigned char depending on the core, so it
         * is only tested for truth. If it fails, the String is returned empty
         * rather than partly filled. */
        if(str.reserve(len)) {
          for(i = 0; i < len; i++) {
            str += (char) bytes_[i];
          }
        }
      }

      return(str);
    }


  #endif /* Arduino cores */

#endif /* ifdef __cplusplus */