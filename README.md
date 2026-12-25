<picture>
  <source media="(prefers-color-scheme: dark)" srcset="/extras/HeliOS_OG_Logo_Dark.png">
  <source media="(prefers-color-scheme: light)" srcset="/extras/HeliOS_OG_Logo_Light.png">
  <img alt="HeliOS Logo" src="/extras/HeliOS_OG_Logo_Light.png">
</picture>

[![License: GPL Version 2](https://img.shields.io/badge/License-GPLv2-blue.svg)](https://github.com/heliosproj/HeliOS/blob/master/LICENSE.md) ![GitHub last commit](https://img.shields.io/github/last-commit/heliosproj/HeliOS) ![GitHub release (latest by date)](https://img.shields.io/github/v/release/heliosproj/HeliOS) [![PlatformIO Registry](https://badges.registry.platformio.org/packages/heliosproj/library/HeliOS.svg)](https://registry.platformio.org/libraries/heliosproj/HeliOS) [![arduino-library-badge](https://www.ardu-badge.com/badge/HeliOS.svg?)](https://www.ardu-badge.com/HeliOS) ![GitHub stars](https://img.shields.io/github/stars/heliosproj/HeliOS?style=social) ![GitHub watchers](https://img.shields.io/github/watchers/heliosproj/HeliOS?style=social)

***

# :speech_balloon: Join the HeliOS Community

**Connect with fellow HeliOS developers and enthusiasts!**

Join the [HeliOS Project Discord Community](https://discord.gg/3TZP6SKrW7) to discuss all things related to HeliOS — from embedded system design and real-time scheduling to driver development, filesystem features, and project showcases. While the Discord server is open for any HeliOS-related discussion, please consult [SUPPORT.md](/SUPPORT.md) for formal support requests and [CONTRIBUTING.md](/CONTRIBUTING.md) if you're interested in contributing code to the project.

**We'd** :heart: **to see you there!**

***

# :rocket: Overview

HeliOS is a portable embedded operating system for resource‑constrained microcontrollers. It combines a deterministic, zero‑context‑switch scheduler with event‑driven and cooperative tasks, robust IPC, a private heap with defragmentation, a unified driver architecture, and a full FAT32 filesystem — all in clean and portable, C90‑compliant code.

## Why HeliOS

- Simple mental model: cooperative + event‑driven tasking without preemption
- Predictable and efficient: no context switch overhead, minimal footprint
- Portable by design: Arduino (AVR, megaAVR, SAM, SAMD, Uno R4, Mbed), STM32duino, Teensy, ESP8266, CMSIS/ARM Cortex‑M
- Batteries included: FAT32 filesystem, console/shell, drivers, utilities
- Quality first: strict coding standard, extensive tests, CI, and docs

## Core Features

### Scheduling and Tasks
- Event‑driven tasks wake on notifications or timers and run first
- Cooperative tasks share CPU via a runtime‑balanced algorithm
- No context switching; responsive behavior with explicit yields

### Inter‑Process Communication
- Direct‑to‑task notifications with optional payloads
- Message queues for FIFO delivery between tasks
- Stream buffers for byte‑oriented data and protocol parsing

### Memory Management
- Private, statically‑backed heap — no `malloc()`/`free()` dependency
- Variable‑sized allocations with automatic defragmentation
- Separate kernel region for critical objects and metadata
- Integrity checks and detailed heap/kernel statistics

### Filesystem (FAT32)
- Full FAT32 implementation: files, directories, timestamps, attributes
- Block device abstraction for RAM disk, SD cards, and flash
- Mount/unmount/format, seek/tell/truncate/sync, directory enumeration

### Drivers and I/O
- Unified Block I/O interface and Character I/O interface
- RAM Disk driver for fast testing and simulations
- STM32 USART driver with HAL integration: interrupt-driven receive, queued interrupt or DMA transmit, and blocking mode

### Console and Shell
- Interactive shell with command buffer, echo control, and device readiness
- Current working directory support and path utilities
- Configurable command length and I/O subsystem enablement

## Design Principles

- No preemption or context switching; cooperative by default
- Event‑driven first: timers and notifications drive responsiveness
- Separation of concerns: kernel, drivers, filesystem, and I/O layers
- Configurable via `src/config.h` with documented trade‑offs

***

# :loudspeaker: What’s New in 0.5.0

HeliOS 0.5.0 focuses on capability, portability, and developer experience.

- FAT32 filesystem: full stack with block device abstraction and RAM disk
- Console subsystem: interactive shell with command buffer and utilities
- Unified driver architecture: standard Block/Char I/O interfaces
- STM32 USART driver: HAL‑based, with interrupt-driven receive and queued interrupt or DMA transmit
- Memory revamp: variable‑sized allocator, better alignment, richer stats
- Object validity flags across kernel types for runtime safety
- More Arduino cores: megaAVR (Nano Every), Renesas (Uno R4) and Mbed (Nano 33 BLE, Nano RP2040 Connect, Portenta H7)
- One CI pipeline: unit tests, static analysis, and example builds on Arduino, STM32, Teensy and ESP8266 boards
- Documentation and templates refreshed across the project

## Upgrading from 0.4.x

Applications written for 0.4.x need a few source changes. Every syscall from 0.4.1 is still there with the same name and parameters; what changed is how some of them are spelled and configured.

**Type names.** The ``x``-prefixed types were removed. Use the underlying types instead, adding ``*`` where the old type was a pointer:

| 0.4.x | 0.5.0 |
|---|---|
| ``xTask``, ``xTimer``, ``xQueue``, ``xStreamBuffer`` | ``Task_t *``, ``Timer_t *``, ``Queue_t *``, ``StreamBuffer_t *`` |
| ``xTaskParm``, ``xAddr`` | ``TaskParm_t *``, ``Addr_t *`` |
| ``xTaskInfo``, ``xTaskRunTimeStats``, ``xTaskNotification`` | ``TaskInfo_t *``, ``TaskRunTimeStats_t *``, ``TaskNotification_t *`` |
| ``xQueueMessage``, ``xSystemInfo``, ``xMemoryRegionStats`` | ``QueueMessage_t *``, ``SystemInfo_t *``, ``MemoryRegionStats_t *`` |
| ``xReturn``, ``xBase``, ``xByte``, ``xSize`` | ``Return_t``, ``Base_t``, ``Byte_t``, ``Size_t`` |
| ``xHalfWord``, ``xWord``, ``xTicks`` | ``HalfWord_t``, ``Word_t``, ``Ticks_t`` |
| ``xTaskState``, ``xSchedulerState`` | ``TaskState_t``, ``SchedulerState_t`` |

For example, ``void blinkTask_main(xTask task_, xTaskParm parm_)`` becomes ``void blinkTask_main(Task_t *task_, TaskParm_t *parm_)``.

**Memory size.** ``CONFIG_MEMORY_REGION_SIZE_IN_BLOCKS`` and ``CONFIG_MEMORY_REGION_BLOCK_SIZE`` were replaced by ``CONFIG_MEMORY_REGION_SIZE``, the size in bytes of each of the two memory regions (heap and kernel). The default is ``0x200u`` (512 bytes), the same amount as the 0.4.x default of 16 blocks of 32 bytes.

**``xByte2String()``.** This Arduino-only helper moved out of ``HeliOS.h``. Sketches that use it also need ``#include <arduino_helpers.h>``.

**Source files.** ``src/stream.c`` and ``src/stream.h`` were renamed ``src/streams.c`` and ``src/streams.h``, and ``src/`` gained ``arduino_helpers.cpp``, ``console.c``, ``fat.c`` and ``fs.c``. The Arduino IDE and PlatformIO pick these up on their own; if your build lists HeliOS's sources by name, update the list.

## Using the Filesystem

The FAT32 filesystem is part of the I/O subsystem, which is off by default. Its RAM disk and block device drivers are in ``/drivers`` rather than ``/src``, so neither the Arduino IDE nor PlatformIO compiles them for you.

1. Define ``CONFIG_ENABLE_IO_SUBSYSTEM`` for the whole build.
2. Add the drivers in ``drivers/block`` and ``drivers/ramdisk`` to your build, keeping the two folders side by side (``ramdisk_driver.h`` includes ``../block/block_io_interface.h``).
3. Register the drivers, point the block device at the RAM disk, then format and mount it:

```C
#include <HeliOS.h>
#include "ramdisk_driver.h"
#include "block_driver.h"

#define RAMDISK_UID 0x0100u  /* RAMDISK0 */
#define BLOCKDEV_UID 0x1000u /* BLOCKDEV, the default CONFIG_FS_BLOCK_DEVICE_UID */


/* Back the block device with the RAM disk, then format and mount it. */
Return_t startFilesystem(Volume_t **volume_) {
  Return_t ret = ReturnError;
  BlockDeviceConfig_t *config = null;
  Size_t size = sizeof(BlockDeviceConfig_t);

  if(OK(xDeviceRegisterDevice(RAMDISK0_self_register)) && OK(xDeviceInitDevice(RAMDISK_UID)) &&
    OK(xDeviceRegisterDevice(BLOCKDEV_self_register)) && OK(xDeviceInitDevice(BLOCKDEV_UID)) &&
    OK(xMemAlloc((volatile Addr_t **) &config, sizeof(BlockDeviceConfig_t)))) {
    config->command = BLOCK_CMD_CONFIG;
    config->ioDriverUID = RAMDISK_UID;
    config->protocol = BLOCK_PROTOCOL_RAW;
    config->blockSize = 512;
    config->totalBlocks = CONFIG_RAMDISK_SIZE_BYTES / 512;

    if(OK(xDeviceConfigDevice(BLOCKDEV_UID, &size, (Addr_t *) config)) &&
      OK(xFSFormat((const Byte_t *) "HELIOS     ")) && OK(xFSMount(volume_))) {
      ret = ReturnOK;
    }

    (void) xMemFree((Addr_t *) config);
  }

  return ret;
}
```

After ``xSystemInit()``, files can then be used like this:

```C
Volume_t *volume = null;
File_t *file = null;

if(OK(startFilesystem(&volume))) {
  if(OK(xFileOpen(&file, volume, (const Byte_t *) "/hello.txt", FS_MODE_CREATE | FS_MODE_WRITE))) {
    (void) xFileWrite(file, 5, (const Byte_t *) "hello");
    (void) xFileClose(file);
  }
}
```

Two things to size for your target:

- **Memory.** The filesystem allocates its buffers and objects from the HeliOS memory regions and does not fit in the default 512-byte regions. Set ``CONFIG_MEMORY_REGION_SIZE`` to at least ``0x800u`` (2 KB per region), plus room for your application's own tasks and objects. Built for a 64-bit host, the example above runs with ``0x800u`` and more than 500 bytes of kernel memory to spare.
- **RAM disk.** The RAM disk is a static array of ``CONFIG_RAMDISK_SIZE_BYTES`` (1 MB by default), and ``xFSFormat()`` lays out the volume with fixed settings in ``/src/config.h`` (``CONFIG_FAT_DEFAULT_TOTAL_SECTORS`` and the ``CONFIG_FS_FORMAT_*`` options) that match the 1 MB disk. A smaller disk needs smaller settings: for example, a 64 KB RAM disk works with ``CONFIG_RAMDISK_SIZE_BYTES=0x10000u``, ``CONFIG_FAT_DEFAULT_TOTAL_SECTORS=0x80u``, ``CONFIG_FS_FORMAT_SECTORS_PER_FAT=0x1u`` and ``CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER=0x1u``.

The unit tests in ``/test/src/harness/fs_harness.c`` exercise the rest of the file and directory API.

***

# :computer_mouse: HeliOS Around The Web

* **[HeliOS is a Tiny Embedded OS Designed for Arduino Boards](https://www.cnx-software.com/2020/08/14/helios-is-a-tiny-embedded-os-designed-for-arduino-boards/)**
* **[HeliOS for Arduino](https://linuxhint.com/linux_on_arduino/)**
* **[Newly-Launched "Embedded OS" HeliOS Brings Simple Multitasking to Arduino Microcontrollers](https://www.hackster.io/news/newly-launched-embedded-os-helios-brings-simple-multitasking-to-arduino-microcontrollers-11f6b137b75c)**
* **[New HeliOS, an embedded OS for Arduino Boards](https://iot-industrial-devices.com/new-helios-an-embedded-os-for-arduino-boards/)**
* **[HeliOS is a small and simple embedded operating system for Arduino](https://twitter.com/arduino/status/1293910675312357376)**
* **[Arduino Operating System: Best Options of 2021](https://all3dp.com/2/best-arduino-operating-system/)**

***

# :dart: Getting Started

## Documentation

The complete HeliOS syscall API is documented in the [HeliOS Developer's Guide](/doc/HeliOS_Developers_Guide.pdf). All API functions are also documented with detailed Doxygen comments in **`/src/HeliOS.h`**.

For support and help, see [SUPPORT.md](/SUPPORT.md).

## Quick Start: Arduino IDE

1. Open the Arduino IDE
2. Navigate to **Tools → Manage Libraries...**
3. Search for "HeliOS"
4. Click **Install**
5. Explore examples under **File → Examples → HeliOS**

Complete installation instructions are available in the [Arduino Library documentation](https://docs.arduino.cc/software/ide-v1/tutorials/installing-libraries).

## Quick Start: PlatformIO

Add HeliOS to your **`platformio.ini`**:
```ini
[env:myboard]
platform = ...
board = ...
framework = arduino
lib_deps = heliosproj/HeliOS
```

Or install via PlatformIO CLI:
```bash
pio pkg install --library "heliosproj/HeliOS"
```

See the [PlatformIO installation guide](https://registry.platformio.org/libraries/heliosproj/HeliOS/installation) for more details.

## Advanced: ARM Cortex-M with CMSIS

For advanced use cases where you want to build HeliOS on top of CMSIS **without the Arduino Core**, see the [ST Build Guide](/BUILD_GUIDE_ST.md) for a complete example.

The build guide demonstrates building and deploying HeliOS 0.5.0 on an **ST NUCLEO-H723ZG** development board using STM32CubeIDE. While this example is specific to ST hardware, the same process applies to other ST microcontrollers and development boards. For microcontrollers and development boards from other vendors (e.g., NXP, Microchip, Nordic, etc.), the steps will differ, but the build guide still provides valuable background on the general process of integrating HeliOS with CMSIS-based toolchains.

**Quick reference for other ARM Cortex-M platforms:**

1. Download the [latest release](https://github.com/heliosproj/HeliOS/releases)
2. Extract into your project's source directory
3. Download CMSIS headers and your vendor's HAL/BSP headers
4. In **`/src/port.h`**, find the ``CMSIS_ARCH_CORTEXM`` section (search for **`stm32f429xx.h`**) and change the include to your vendor's HAL header:
   ```c
   #elif defined(CMSIS_ARCH_CORTEXM)
   #include "stm32f4xx_hal.h"  // Example for STM32F4
   ```
5. In the same section, search for **`SYSTEM_CORE_CLOCK_FREQUENCY`** and **`SYSTEM_CORE_CLOCK_PRESCALER`**:
   - Set **`SYSTEM_CORE_CLOCK_FREQUENCY`** to your core clock frequency
   - Set **`SYSTEM_CORE_CLOCK_PRESCALER`** to your desired prescaler value
6. Add **`-DCMSIS_ARCH_CORTEXM`** to your compiler flags

## ESP32
**Important:** HeliOS is **not compatible** with the ESP32 Arduino core because it is built on FreeRTOS. HeliOS and FreeRTOS cannot coexist in the same application.

To use HeliOS on ESP32, you must:
- Use Espressif's ESP-IDF directly (without Arduino core)
- Update **`/src/port.h`** with ESP32-specific interrupt code (the ESP32 tick source in **`/src/port.c`** already reads `esp_timer`)
- Use the [ESP-IDF toolchain](https://idf.espressif.com/)

***

# :man_teacher: Examples

The sketches in [`examples/`](/examples) are small, practical Arduino projects, each built around one part of HeliOS. In the Arduino IDE they are under **File → Examples → HeliOS**. Each sketch explains at the top what it does, the parts it needs and what to look for. Start with Blink, then take the others in any order.

| Example | What it does | What it shows |
|---|---|---|
| [Blink](/examples/Blink/Blink.ino) | Blinks the built‑in LED | Creating a task and running it on a period |
| [MultiBlink](/examples/MultiBlink/MultiBlink.ino) | Blinks three LEDs at three rates | Several tasks sharing one task function, task parameters |
| [ButtonToggle](/examples/ButtonToggle/ButtonToggle.ino) | A debounced button switches an LED on and off, or makes it blink | Task notifications, tasks that run only when notified |
| [SensorAverage](/examples/SensorAverage/SensorAverage.ino) | Samples an analog sensor and prints the minimum, average and maximum each second | Message queues between two tasks |
| [SerialCommands](/examples/SerialCommands/SerialCommands.ino) | Controls an LED with commands typed in the serial monitor | Stream buffers, one task controlling another |
| [AutoOffLight](/examples/AutoOffLight/AutoOffLight.ino) | A button turns a light on; it turns itself off ten seconds after the last press | Timers |
| [TrafficLight](/examples/TrafficLight/TrafficLight.ino) | A traffic light with a pedestrian crossing button | A task that changes its own period, waking a task early |
| [BackgroundWork](/examples/BackgroundWork/BackgroundWork.ino) | Counts primes in the background while an LED blinks on time | Cooperative tasks, splitting long work into short steps |
| [TaskMonitor](/examples/TaskMonitor/TaskMonitor.ino) | Prints a table of tasks and free memory every five seconds | Task information, run‑time statistics, memory statistics |

Every example builds for the Arduino AVR, megaAVR, SAM, SAMD, Uno R4 and Mbed cores, STM32duino, Teensy and ESP8266, including the Arduino Uno with its 2 KB of RAM. The pins they use are defined at the top of each sketch; change them to suit your board.

***

# :package: Releases

Download the latest release from the [GitHub releases page](https://github.com/heliosproj/HeliOS/releases).

## Version History

* **0.5.1** - In development
* **0.5.0** - FAT32 filesystem with block device layer and RAM disk driver, console subsystem, unified block and character driver architecture, STM32 USART driver, revamped memory allocator, object validity flags, more Arduino cores (megaAVR, Renesas, Mbed), a single CI pipeline, and refreshed documentation
* **0.4.1** - Fixed PlatformIO library.json and updated documentation
* **0.4.0** - Consistent return types for all syscalls, enhanced memory consistency checking, comprehensive developer's guide, improved documentation
* **0.3.5** - Device drivers, stream buffers, task watchdog timer, improved memory defragmentation, enhanced documentation
* **0.3.4** - Fixed "blink" example, ESP8266 support, queue locking, various improvements
* **0.3.3** - Multi-region memory support, memory defragmentation, CMSIS support, new portability layer
* **0.3.2** - Memory management syscall fixes
* **0.3.1** - Extensive refactoring and code cleanup from 0.3.0
* **0.3.0** - Major rewrite with many new features and updated documentation
* **0.2.7** - Community examples, scheduler improvements, Teensy 3/4 support
* **0.2.6** - Built-in ESP8266 support
* **0.2.5** - Improved time precision, scheduler overflow handling
* **0.2.4** - Additional examples and code improvements
* **0.2.3** - Enhanced system state protection, new examples, better documentation
* **0.2.2** - Additional API functions and documentation
* **0.2.1** - First official release

***

# :raising_hand: Getting Support

Need help using HeliOS? Start with the [HeliOS Developer's Guide](/doc/HeliOS_Developers_Guide.pdf), then see [SUPPORT.md](/SUPPORT.md) for details on requesting support.

***

# :construction: Contributing

Ready to contribute code? See [CONTRIBUTING.md](/CONTRIBUTING.md) for complete details on the pull request process, code quality standards, and contribution workflow.

***

# :scroll: Copyright & License

HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>

HeliOS is licensed under the **GNU General Public License (GPL) Version 2** as published by the Free Software Foundation.

This program is free software; you can redistribute it and/or modify it under the terms of the GPL v2. This program is distributed in the hope that it will be useful, but **WITHOUT ANY WARRANTY**; without even the implied warranty of **MERCHANTABILITY** or **FITNESS FOR A PARTICULAR PURPOSE**.

See the [full license text](/LICENSE.md) for complete details.

***

# :skull_and_crossbones: Safety-Critical Notice

**HeliOS is NOT certified for safety-critical applications.**

Do **NOT** use HeliOS (in whole or in part) in any application where:
- Human life or safety could be at risk
- Failure could result in injury, death, or property damage
- Regulatory certification is required (medical, automotive, aerospace, etc.)

HeliOS provides **soft real-time** scheduling only. While robust and well-tested, it has not undergone the rigorous certification processes required for safety-critical systems.

**When in doubt, don't use HeliOS in safety-critical applications.**

***

# :speech_balloon: Disclaimer

This project is not affiliated with:
- The discontinued Unix-like operating system "Helios" developed by Dr. Tim King of Perihelion Software Ltd.
- Axel Muhr's [Helios-NG](https://github.com/axelmuhr/Helios-NG) project

Any similarities are purely coincidental.

***

**Built with** :heart: **for the embedded systems community**
