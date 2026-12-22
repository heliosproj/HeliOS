# Board Research for `helios.toml`

What the configuration tool needs to know about each board, and where that information comes from. This covers the Arduino AVR, megaAVR, SAM and SAMD cores, the matching PlatformIO platforms, the Arduino STM32 core and ST's CMSIS and HAL repositories. It goes with [DESIGN.md](DESIGN.md).

## Sources

All read on 2026-12-22, at these commits:

| Repository | Commit | What it has |
|---|---|---|
| `arduino/ArduinoCore-avr` | 11b9130 (2026-07-01) | 27 boards, 38 counting each processor choice |
| `arduino/ArduinoCore-megaavr` | e8edb4e (2026-09-09) | 2 boards: Uno WiFi Rev2 and Nano Every |
| `arduino/ArduinoCore-sam` | 790ff2c (2020-09-17) | The Due. This core has had no commits since 2020. |
| `arduino/ArduinoCore-samd` | 6cecaad (2026-09-09) | 17 boards: Zero, the MKR family, Nano 33 IoT and others |
| `platformio/platform-atmelavr` | 5da4930 (2026-06-23) | 224 boards, 87 chips |
| `platformio/platform-atmelmegaavr` | 8d7678d (2026-04-28) | 79 boards, 71 chips |
| `platformio/platform-atmelsam` | 907502d (2026-11-30) | 81 boards, 12 chips |
| `platformio/platform-ststm32` | 7ea237a (2026-11-30) | 297 boards, 192 chips |
| `stm32duino/Arduino_Core_STM32` | be4b3d3 (2026-12-21) | 1,388 boards in 25 series |
| `STMicroelectronics/cmsis-device-f4`, `-g0`, `-h7` | 8c79dcf (2026-11-18), 7c77b7c (2026-10-09), 693f8f0 (2026-11-27) | Device headers and system files for those STM32 families |
| `STMicroelectronics/stm32f4xx-hal-driver` | fc6e7d8 (2026-12-16) | The STM32F4 HAL |

## Where each fact comes from

| Fact | Arduino `boards.txt` and `platform.txt` | PlatformIO board JSON | The chip's headers |
|---|---|---|---|
| Board macro | `ARDUINO_` + `build.board`, added by every core's compile recipe | `build.extra_flags`, e.g. `-DARDUINO_AVR_UNO` | — |
| Architecture macro | `ARDUINO_ARCH_` + the core's folder name: `AVR`, `MEGAAVR`, `SAM`, `SAMD`, `STM32` | Set by the platform's build scripts | — |
| Chip | AVR: `build.mcu` (`atmega328p`). SAM and SAMD: `build.mcu` is only the CPU (`cortex-m3`), and the chip is in `build.extra_flags` (`-D__SAM3X8E__`, `-D__SAMD21G18A__`). STM32: `build.product_line` (`STM32F429xx`) | `build.mcu` is always the chip (`atmega328p`, `samd21g18a`, `stm32f429zit6`). `build.cpu` is the CPU core | avr-gcc defines `__AVR_ATmega328P__` from `-mmcu` |
| RAM | `upload.maximum_data_size`. Missing for the Due, the Gemma and the Circuit Playground 32u4 | `upload.maximum_ram_size`, present for all 681 boards | SAM3X: `IRAM_SIZE`. SAMD21: `HMCRAMC0_SIZE`. STM32: none, only base addresses |
| Flash | `upload.maximum_size`, already less the bootloader | `upload.maximum_size` | STM32: `FLASH_END` |
| STM32 family and product line | `build.series` (`STM32F4xx`) and `build.product_line` (`STM32F429xx`), both passed as `-D` | `build.product_line`, and `-DSTM32F4 -DSTM32F429xx` in `build.extra_flags` | The family's umbrella header picks the device header from the product line |
| Clock | `build.f_cpu` | `build.f_cpu` | STM32: `SystemCoreClock` at run time |
| ID used to build | FQBN `vendor:arch:board`, plus `:cpu=<option>` for boards with a processor menu | The JSON file's name, e.g. `uno` | — |

## Findings

### 1. The board macro doesn't identify the chip

Several Arduino boards offer a choice of processor, and every choice gets the same board macro:

| Board | Processor choices | Board macro |
|---|---|---|
| Nano | ATmega328P, ATmega328P (old bootloader), ATmega168 | `ARDUINO_AVR_NANO` for all three |
| Pro or Pro Mini | ATmega328P or ATmega168, each at 8 or 16 MHz | `ARDUINO_AVR_PRO` for all four |
| Mini, BT, LilyPad, Duemilanove, NG | ATmega328P or ATmega168 (NG: ATmega168 or ATmega8) | One macro per board |
| Uno and Uno Mini | ATmega328P | Both `ARDUINO_AVR_UNO` |

An ATmega328P has 2 KB of RAM and an ATmega168 has 1 KB. So defaults chosen by board macro would be wrong for some of these boards, and HeliOS has to choose its memory defaults by **chip**. Every build already defines a macro for the chip:
- **AVR:** `__AVR_ATmega328P__`, from the compiler.
- **SAM and SAMD:** `__SAM3X8E__` and `__SAMD21G18A__`, from the board's flags.
- **STM32:** `STM32F429xx`, from the product line. This one names a group of parts, not a single chip, and the parts can differ in RAM: that's true of 30 of the 200 product lines in the Arduino STM32 core. The safe choice is the smallest.

### 2. There are far too many boards to write out by hand

- **stm32duino:** 1,388 boards.
- **PlatformIO:** 681 boards across these four platforms, using about 360 distinct chips.

RAM belongs to the chip and not the board, so the data should describe chips, and boards only where a board adds something: a display name, its Arduino FQBN and PlatformIO ID, and whether CI builds it. The tool could import chip data from PlatformIO's board files and the Arduino `boards.txt` files, rather than anyone typing in hundreds of RAM sizes.

### 3. The 0.5.0 memory default does not fit a third of the AVR boards

HeliOS 0.5.0 reserves two memory regions of 512 bytes each, 1 KB of static RAM. PlatformIO's boards by RAM:

| Platform | ≤ 1 KB | ≤ 2 KB | ≤ 4 KB | ≤ 8 KB | ≤ 32 KB | ≤ 128 KB | > 128 KB |
|---|---|---|---|---|---|---|---|
| atmelavr | 66 | 64 | 58 | 17 | 19 | 0 | 0 |
| atmelmegaavr | 29 | 10 | 11 | 19 | 10 | 0 | 0 |
| atmelsam | 0 | 0 | 0 | 0 | 57 | 5 | 19 |
| ststm32 | 0 | 1 | 2 | 16 | 74 | 125 | 79 |

- **At or under 1 KB:** 95 of the 303 AVR and megaAVR boards, including every ATmega168 Nano and Pro Mini, the ATmega8 and the 512-byte ATtiny85. The default leaves no room for anything else. PlatformIO still builds a sketch for the ATmega168 and reports success at 126% of its RAM, and on a simulated chip it prints nothing at all.
- **Up to 2 KB:** another 74, Uno-class, where the default takes half the RAM.
- **SAM and SAMD:** every board has at least 32 KB.
- **STM32:** all but 19 have more than 8 KB.

The defaults should therefore come in a few tiers by RAM. There should also be a stated minimum below which HeliOS isn't supported. On AVR the kernel needs 45 bytes of static RAM besides its two regions. With 256-byte regions, a simulated ATmega168 ran HeliOS with two tasks and a queue. The third task did not fit, and some messages failed to send.

### 4. A lot of AVR and SAMD boards come from third-party cores

| Platform | Boards outside Arduino's own cores |
|---|---|
| atmelavr | MegaCore 30, ATTinyCore 16, MightyCore 13, MiniCore 13, and others |
| atmelmegaavr | megaTinyCore 38, DxCore 28, MegaCoreX 11 |
| atmelsam | Adafruit 33, SparkFun 8, Seeed 5, SODAQ 5, and others |

People install these through the Arduino IDE's board manager. HeliOS detects Arduino builds by the architecture macro (`src/defines.h`), so these cores work only if they use the same names: `ARDUINO_ARCH_AVR`, `ARDUINO_ARCH_MEGAAVR`, `ARDUINO_ARCH_SAMD`. Test builds for megaTinyCore and DxCore boards worked. Adafruit's nRF52 core does not: it runs FreeRTOS, whose names collide with HeliOS's, so it can't be supported any more than ESP32 can. An Arduino core with a name HeliOS doesn't list (such as MSP430) fails to link. Arduino builds define `ARDUINO` whichever core they use, and testing for that instead got the MSP430 past the link errors.

### 5. STM32 without Arduino

These findings come from F4, G0 and H7. The umbrella header and `SystemCoreClock` were then checked in all 25 families in the Arduino STM32 core, and HeliOS's port compiled for all 200 of its product lines using them:

- **ST publishes two repositories per family.** `cmsis-device-<family>` has the device headers, the system file and startup templates. `stm32<family>xx-hal-driver` has the HAL.
- **Each family has an umbrella header** (`stm32f4xx.h`, `stm32g0xx.h`, `stm32h7xx.h`) that includes the right device header for the product-line define, such as `STM32F429xx`. Every STM32 build already sets that define: PlatformIO, STM32CubeIDE and stm32duino all do.
  - So HeliOS should include the family's umbrella header instead of `stm32f429xx.h`.
  - `helios.toml` then needs, per family, the umbrella header and the CPU core, and per chip, the product-line define. No board needs a device header of its own.
- **Every family declares `extern uint32_t SystemCoreClock`.** If `__PortInit__()` used `SysTick_Config(SystemCoreClock / 1000)`, the hardcoded 16 MHz in `port.h` would go away, along with the build guide's step to edit it.
  - Today the hardcoded value goes wrong whenever the clock isn't 16 MHz. PlatformIO's Nucleo-F429ZI runs at 180 MHz, so HeliOS's 1 ms tick would really be about 0.09 ms.
  - The one requirement is that the application sets up its clocks before `xSystemInit()`. `SystemInit()` and the HAL keep `SystemCoreClock` up to date.
- **The HAL needs SysTick too.** STM32Cube projects call `HAL_IncTick()` from a `SysTick_Handler` in the generated `stm32xx_it.c`, and HeliOS's Cortex-M port defines its own `SysTick_Handler`. The two collide when linked.
  - The HAL's `HAL_InitTick`, `HAL_IncTick` and `HAL_GetTick` are weak functions, so the port could offer two tick sources:
    - HeliOS owns SysTick (bare CMSIS, as today);
    - HeliOS reads `HAL_GetTick()` and leaves SysTick to the HAL.
  - That matters because PlatformIO offers STM32Cube on 277 of its 297 STM32 boards, more than any other framework.
- **Dual-core H7 parts** also have `SystemD2Clock` for their second core. Running on the second core can wait.
- **stm32duino boards already work through HeliOS's Arduino path** (`millis()`), so they need no Cortex-M port. Their builds define `STM32F4xx`, `STM32F429xx`, `ARDUINO_NUCLEO_F429ZI` and `ARDUINO_ARCH_STM32`.

### 6. Smaller notes

- **The Arduino AVR and megaAVR cores** compile C as `-std=gnu11` with link-time optimization. HeliOS's C89 code builds there, as CI shows.
- **PlatformIO's AVR board files name a simavr target** (`debug.simavr_target`). That's useful for to-do item 1, emulated testing.
- **Clock speeds** (`build.f_cpu`) don't matter to HeliOS on Arduino, which counts time with `millis()`.

### 7. The whole picture

PlatformIO's full board list, across every platform it supports, has 1,685 boards, 44 platforms and about 780 chips. The largest groups are ESP32 (343 boards), STM32 (297), Intel's 8051 family (264) and AVR (224).

- **HeliOS's existing ports could reach 683** of the 1,249 that work with Arduino. ESP32 is most of the rest.
- **For AVR, the chip's own header gives the RAM size.** `RAMEND - RAMSTART + 1` worked in the preprocessor for all 120 chips the standard toolchain supports, so no table is needed. It disagreed with PlatformIO on one, the AT90USB646, where PlatformIO is wrong.
- **For STM32 it doesn't.** 14 of the 25 families define some form of RAM size, under several different names, and the other 11 define none.

## What this changes in the design

[DESIGN.md](DESIGN.md) now covers this, under "Designing for every chip and board". In short: rules where the compiler or the chip's header already knows the answer, an imported catalog where it doesn't, defaults by RAM, and one CI build for each kind of board.

## Open questions

These have moved to DESIGN.md. Still to be researched here: which other Arduino cores run their own RTOS, and whether MegaCore, MiniCore and MightyCore behave like the two third-party cores tried so far.
