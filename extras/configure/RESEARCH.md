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
- **STM32:** `STM32F429xx`, from the product line.

### 2. There are far too many boards to write out by hand

- **stm32duino:** 1,388 boards.
- **PlatformIO:** 681 boards across these four platforms, using about 360 distinct chips.

RAM is a property of the chip, so `helios.toml` should describe chips, and boards only where a board adds something: a display name, its Arduino FQBN and PlatformIO ID, and whether CI builds it. The tool could import chip data from PlatformIO's board files and the Arduino `boards.txt` files, rather than anyone typing in hundreds of RAM sizes.

### 3. The 0.5.0 memory default does not fit a third of the AVR boards

HeliOS 0.5.0 reserves two memory regions of 512 bytes each, 1 KB of static RAM. PlatformIO's boards by RAM:

| Platform | ≤ 1 KB | ≤ 2 KB | ≤ 4 KB | ≤ 8 KB | ≤ 32 KB | ≤ 128 KB | > 128 KB |
|---|---|---|---|---|---|---|---|
| atmelavr | 66 | 64 | 58 | 17 | 19 | 0 | 0 |
| atmelmegaavr | 29 | 10 | 11 | 19 | 10 | 0 | 0 |
| atmelsam | 0 | 0 | 0 | 0 | 57 | 5 | 19 |
| ststm32 | 0 | 1 | 2 | 16 | 74 | 125 | 79 |

- **At or under 1 KB:** 95 of the 303 AVR and megaAVR boards, including every ATmega168 Nano and Pro Mini, the ATmega8 and the 512-byte ATtiny85. The default leaves no room for anything else, so these can't run HeliOS's defaults at all.
- **Up to 2 KB:** another 74, Uno-class, where the default takes half the RAM.
- **SAM and SAMD:** every board has at least 32 KB.
- **STM32:** all but 19 have more than 8 KB.

The defaults should therefore come in a few tiers by RAM. There should also be a stated minimum below which HeliOS isn't supported. That minimum still has to be measured: the kernel's own static RAM plus the smallest useful regions.

### 4. A lot of AVR and SAMD boards come from third-party cores

| Platform | Boards outside Arduino's own cores |
|---|---|
| atmelavr | MegaCore 30, ATTinyCore 16, MightyCore 13, MiniCore 13, and others |
| atmelmegaavr | megaTinyCore 38, DxCore 28, MegaCoreX 11 |
| atmelsam | Adafruit 33, SparkFun 8, Seeed 5, SODAQ 5, and others |

People install these through the Arduino IDE's board manager. HeliOS detects Arduino builds by the architecture macro (`src/defines.h`), so these cores work only if they use the same names: `ARDUINO_ARCH_AVR`, `ARDUINO_ARCH_MEGAAVR`, `ARDUINO_ARCH_SAMD`. This still needs checking core by core.

### 5. STM32 without Arduino

These findings come from F4, G0 and H7, where all three families agree:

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

## What this changes in the design

The TOML in DESIGN.md needs four layers, not two:

```toml
[arch.avr]                       # how HeliOS runs: interrupts, ticks, detection
detect = ["ARDUINO_ARCH_AVR"]

[family.stm32f4]                 # STM32 only: umbrella header and CPU
header = "stm32f4xx.h"
cpu = "cortex-m4"

[chip.atmega328p]                # memory, and the macro that identifies the chip
arch = "avr"
macro = "__AVR_ATmega328P__"
ram = 2048
flash = 32768

[chip.stm32f429zi]
arch = "cmsis-cortexm"
family = "stm32f4"
macro = "STM32F429xx"
ram = 196608                     # PlatformIO's figure: main SRAM, without the 64 KB CCM

[board.nano]                     # only what a board adds
name = "Arduino Nano"
chips = ["atmega328p", "atmega168"]
arduino = "arduino:avr:nano"
platformio = ["nanoatmega328", "nanoatmega168"]
```

The generated `src/boards.h` would then choose defaults by chip macro, in RAM tiers. Boards stay in `helios.toml` for CI, for `configure.py config --board`, and for their names.

## Open questions

1. **How many chips and boards go in `helios.toml`?** It could hold every chip in PlatformIO's files, about 360, imported by the tool, with a short curated board list. Or it could hold only the chips HeliOS is tested on. I'd import all the chips and curate the boards: the 27 CI builds today plus the most popular ones.
2. **What is the minimum RAM** for HeliOS? It needs measuring, with the kernel's static RAM and the smallest useful memory regions.
3. **Do the third-party cores** (MegaCore, MiniCore, megaTinyCore, DxCore, Adafruit and the others) define the same `ARDUINO_ARCH_*` macros as Arduino's own?
4. **The STM32 tick source:** support both SysTick and `HAL_GetTick()` from the start, or SysTick first?
