# HeliOS Configuration Tool: Design

**Status:** draft for review. Nothing here is built yet. The open questions at the end need answers before work starts.

## Goals

1. **Install and go.** People who get HeliOS from the Arduino Library Manager or the PlatformIO Registry build their sketch with no extra steps and no tool to run.
2. **One TOML file, `helios.toml`, holds everything:** every architecture, every chip and development board, every setting, and the details the two registries need. People write the top of it, and the tool imports the chip and board data into the bottom.
3. **One Python script, `configure.py`, reads it.** CI runs it, and so can anyone from the command line. It:
   - configures HeliOS for the Arduino IDE and PlatformIO, by generating the files the registries ship;
   - configures HeliOS for other builds: bare-metal STM32, Make, CMake and new boards;
   - checks, before a release, that HeliOS is ready for the Arduino Library Manager and the PlatformIO Registry.
4. **Extensible through data.** Adding a board or an architecture means adding an entry to `helios.toml`, not changing the script.
5. **Designed for every chip and board,** even though only some are ever built or tested. A chip nobody has listed still gets sensible defaults or a clear error, never a mystery.

## Non-goals

- HeliOS won't be built or tested on every chip. The tool says plainly which ones are.
- The tool doesn't collect pin maps, clock trees or peripherals. HeliOS needs a chip's identity and its RAM, and little else.
- The script is not a build system. It writes configuration and runs tools that are already installed (PlatformIO, and optionally `arduino-cli` and `arduino-lint`).
- Nothing changes about how HeliOS itself is written: generated C is C89, like the rest of the kernel.

## What it replaces

| Today | Problem | With the tool |
|---|---|---|
| `src/port.h` includes `stm32f429xx.h` and sets a 16 MHz clock | Every other STM32 user edits library code | The device header comes from the chip's entry, and the clock from CMSIS |
| `src/defines.h` lists 17 board and architecture macros by hand to detect Arduino | Each new board means editing a long `#if`, and a board not listed fails to link with no explanation | One rule per framework, and a clear error when nothing matches |
| Settings in `src/config.h` can be changed with `-D` flags | The Arduino IDE cannot pass flags, so Arduino users edit `config.h` and updates overwrite it | Defaults chosen by the chip's RAM, plus an optional `HeliOS_config.h` kept outside the library |
| The drivers live in `drivers/`, outside `src/` | Neither the Arduino IDE nor PlatformIO compiles them, so the filesystem cannot be used from either | See open question 5 |
| `library.json` and `library.properties` are kept by hand, and the version is in five places | They drift. CI only notices at the end | Generated from `helios.toml`, and checked |
| CI's board list (27 boards in 10 groups) and its RAM check are written into the workflow | Adding a board means editing YAML | CI asks the script for the board list and the builds |

## Overview

```
PlatformIO and Arduino board lists
        │  configure.py import
        ▼
┌─ helios.toml ─────────────────────────┐
│ written by hand (always wins)         │
│ [catalog.*], imported                 │
└───────────────────┬───────────────────┘
                    ▼
              configure.py
  ┌─────────────────┼────────────────────────────┐
  ▼                 ▼                            ▼
generated files   HeliOS_config.h or flags     checks and builds
Arduino IDE and   command-line users           CI and the
PlatformIO users                               release check
```

The rule that keeps HeliOS install-and-go: **the registries publish the repository exactly as it is, and nothing runs when someone installs it.** So everything the Arduino IDE and PlatformIO need is generated ahead of time and committed. CI regenerates the files on develop and commits them, as it does for the PDF and formatting. The check on pull requests into master fails if a generated file is out of date.

## Designing for every chip and board

PlatformIO lists 1,685 boards using about 780 chips, and the Arduino STM32 core adds 1,388 board choices of its own. Multiply those by frameworks, settings and operating systems and nobody could write them down, let alone build them. Six rules keep the design the same size however many there are.

### 1. Describe the parts, not the combinations

A build is a CPU, a framework, a chip, maybe a board, and some settings. Each part is described once, and the tool puts them together:

| Part | What it knows | How many |
|---|---|---|
| **CPU** | How to disable, save and restore interrupts | About five: AVR, Cortex-M, ESP8266, a generic fallback and the host |
| **Framework** | Where ticks come from, and which headers to include | About five: Arduino, CMSIS, STM32Cube, POSIX and ESP32 |
| **Chip** | RAM, flash, and the macro or header that identifies it | Hundreds, imported |
| **Board** | Its name, its chip, and its ID in each tool | Thousands, imported |
| **Settings** | The options in `config.h` | 49 |

Today's `[arch.*]` idea mixed the first two. Kept apart, a new CPU works with every framework and a new framework works with every CPU, so ports add up instead of multiplying.

### 2. Rules first, tables second, a safe default last

HeliOS learns about a chip from the first of these that knows:

1. **The compiler and the chip's own header.** One line covers every AVR: `RAMEND - RAMSTART + 1`. It gave the RAM of all 120 AVR chips that the standard toolchain supports, and worked for two newer ones built with their own toolchains.
2. **A generated table.** STM32 headers don't reliably give the RAM size, so `src/boards.h` groups the 200 STM32 product lines by size. It takes under 80 lines, because lines with similar RAM share an entry.
3. **A safe default.** A chip nobody has listed gets today's 512-byte regions.

If no CPU or framework matches, the build stops with an error that says so. Today it fails to link, with `undefined reference to __DisableInterrupts__`.

### 3. Defaults follow RAM, not the board

A few steps by RAM size replace per-board settings:

| RAM | `CONFIG_MEMORY_REGION_SIZE` | Both regions together |
|---|---|---|
| Under 1 KB | Not supported: a clear `#error` | — |
| 1 KB | 256 bytes | 512 bytes |
| 2 KB (Uno) | 512 bytes, as today | 1 KB |
| 4 KB | 1 KB | 2 KB |
| 8 KB (Mega) | 2 KB | 4 KB |
| 32 KB (Zero) | 4 KB | 8 KB |
| 128 KB and up | 8 KB | 16 KB |

A prototype gave the expected size on eight boards from an ATmega168 Nano to a Nucleo-F429ZI, and refused an ATtiny85. On a simulated ATmega168, HeliOS 0.5.0 prints nothing at all, because it needs 126% of the RAM. With these defaults it runs, though only two tasks and a queue fit.

### 4. Import the data, and keep corrections by hand

`configure.py import` reads PlatformIO's board list and the Arduino cores' `boards.txt` files, and writes the `[catalog.*]` sections at the bottom of `helios.toml`. It records where each fact came from and at which version. A full import is 441 KB (50 KB compressed), 4,127 lines, and loads in 59 ms.

- **What people write always wins.** Imported data has mistakes: PlatformIO gives the AT90USB646 2 KB of RAM, and its header says 4 KB. The fix is a two-line `[chip.at90usb646]` entry at the top of the file, and it survives the next import.
- **When sources disagree, the smallest RAM figure is used,** and the import reports it. The same STM32 define can cover parts with different RAM: that's true of 30 of the 200 product lines. The cost is small, as only 80 of the 1,388 STM32 boards get a smaller default than they could have.
- **Only maintainers run it.** Building HeliOS never needs the network, and an import is reviewed as a diff like any other change.

### 5. Build one board of each kind

Two boards are the same kind when HeliOS can't tell them apart: the same framework, the same toolchain, the same CPU and the same RAM step.

HeliOS's existing ports could reach 683 of PlatformIO's Arduino boards. 629 of those have at least 1 KB of RAM, and they fall into just **45 kinds**:

| CI builds | Kinds covered | Boards those stand for |
|---|---|---|
| Today's 27 boards | 17 of 45 | 418 of 629 |
| 5 more | 22 | 523 |
| 10 more | 27 | 585 |
| 28 more | 45 | 629 |

Settings work the same way. Eleven settings with two or three values each make 5,184 valid combinations, but **14 builds** cover every pair of values, which catches the bugs that need two settings to interact. `ci-matrix` picks both lists, so nobody maintains them.

### 6. Say what is supported, and why

Every board gets a level, worked out from the data rather than typed in:

| Level | Meaning |
|---|---|
| **Tested** | HeliOS's tests run on it, or on an emulator of it |
| **Built** | CI builds this exact board |
| **Expected** | CI builds another board of the same kind |
| **Untried** | HeliOS has a port for it, but CI builds nothing of its kind |
| **Unsupported** | With the reason: too little RAM, no port, or it runs its own RTOS |

The last reason isn't only ESP32. Adafruit's nRF52 core also bundles FreeRTOS, and its names collide with HeliOS's. `[[conflict]]` entries record such cores, so users get an explanation instead of a page of errors.

### Boards that aren't in any list

Custom boards are normal, above all with STM32. Nobody should have to edit HeliOS for one:

- `configure.py config --chip stm32h743vi` needs no board at all.
- `configure.py config --with myboard.toml --board myboard` adds a private file on top of `helios.toml`, in the same format.

## `helios.toml`

It sits at the root of the repository, in two parts:

- **The top is written by hand:** a few hundred lines.
- **The bottom is imported:** about 4,000 lines between `BEGIN IMPORTED` and `END IMPORTED` comments, one line for each chip, product line and board, sorted so that an import changes only the lines that really changed.

Three things keep the two parts from getting in each other's way:

- **Different section names.** Imported data is under `[catalog.*]`, because TOML doesn't allow an entry to appear twice. A hand-written `[chip.<id>]` overrides `[catalog.chip]` one value at a time.
- **`import` rewrites only what is between the markers.** Everything above them, comments included, stays exactly as it was.
- **`check` catches edits in the wrong place.** The `END IMPORTED` line carries a checksum of the block. If someone edits an imported line by hand, `check` fails and says to put the correction in the top part, where the next import can't erase it.

The sections:

| Section | What it holds |
|---|---|
| `[helios]` | The name, version, descriptions, authors, license, URLs, the Arduino category and keywords. `library.json`, `library.properties`, `VERSION` and the version macros in `src/defines.h` come from here. |
| `[option.<NAME>]` | Every setting in `src/config.h`: its type, default, allowed range and the settings it needs. The tool refuses combinations that cannot work. |
| `[cpu.<id>]` | How to detect the CPU, handle its interrupts and, where the chip's header knows it, find its RAM size. |
| `[framework.<id>]` | How to detect the framework (the first match wins, so Arduino comes before STM32Cube, whose define the Arduino STM32 core also sets), where ticks come from, its headers, and what a chip must provide for it (such as a device header). |
| `[[conflict]]` | Cores that can't run HeliOS, how to detect them, and the reason to show. |
| `[[defaults]]` | The steps by RAM size. The first match wins. |
| `[chip.<id>]`, `[line.<id>]`, `[board.<id>]` | Corrections to the imported data, and anything it lacks. |
| `[source.<id>]` | Where `import` gets its data. |
| `[ci]` | Boards CI must always build whatever `ci-matrix` picks, and the ones to build on Windows and macOS. |
| `[registry.arduino]`, `[registry.platformio]` | Details only one registry needs: the `architectures` field for Arduino, and the export lists and build flags for PlatformIO. |
| `[catalog.chip]`, `[catalog.line]`, `[catalog.board]` | The imported part. Never edited by hand. |

`src/config.h` stays hand-written, because its comments are the settings chapter of the developer's guide. `configure.py check` fails if a setting is missing from either file, or if the two disagree on a default.

The examples list is not kept here: the tool reads the `examples/` folder.

A value is looked up in this order: board, chip, product line, RAM step, framework, CPU, then the setting's default. `configure.py show <board> --explain` prints every value with the place it came from, which matters once values come from several layers.

### Example

```toml
schema = 1

[helios]
name = "HeliOS"
version = "0.5.0"
sentence = "An open source, community delivered, embedded operating system project."
license = "GPL-2.0-or-later"
repository = "https://github.com/heliosproj/HeliOS"
category = "Timing"

[[helios.authors]]
name = "Manny Peterson"
email = "manny@heliosproj.org"
url = "https://github.com/0x4d616e6e79"
maintainer = true

[option.CONFIG_MEMORY_REGION_SIZE]
type = "int"
default = 0x200
summary = "Bytes in each of the two memory regions"

[option.CONFIG_ENABLE_CONSOLE]
type = "bool"
default = false
requires = ["CONFIG_ENABLE_IO_SUBSYSTEM"]

[cpu.avr]
detect = "defined(__AVR__)"
save = "(state_) = (Word_t) SREG; cli();"
restore = "SREG = (uint8_t) (state_);"
ram = { header = "avr/io.h", value = "RAMEND - RAMSTART + 1" }

[framework.arduino]
detect = "defined(ARDUINO)"
headers = ["Arduino.h"]
ticks = "millis()"

[framework.cmsis]                  # any Cortex-M, from any vendor
detect = "defined(CMSIS_ARCH_CORTEXM)"
ticks = "systick"                  # set from CMSIS's SystemCoreClock
chip_requires = ["device_header"]

[framework.stm32cube]              # SysTick belongs to ST's HAL
detect = "defined(USE_HAL_DRIVER)"
ticks = "HAL_GetTick()"
chip_requires = ["device_header"]

[[conflict]]
detect = "defined(ARDUINO_NRF52_ADAFRUIT)"
reason = "This Arduino core runs FreeRTOS, which cannot share a program with HeliOS."

[[defaults]]
ram_min = 0x2000
set = { CONFIG_MEMORY_REGION_SIZE = 0x800 }

[[defaults]]
ram_min = 0x800
set = { CONFIG_MEMORY_REGION_SIZE = 0x200 }

[chip.at90usb646]
ram = 4096                         # PlatformIO says 2048. The chip's header says 4096.

[ci]
always = ["uno", "megaatmega2560", "due", "nucleo_f411re"]
windows = ["uno"]
macos = ["uno"]
```

And the imported part, at the bottom of the same file:

```toml
# BEGIN IMPORTED by configure.py import. Do not edit: put corrections above.
[catalog.chip]
atmega328p = { from = "atmelavr", ram = 2048, flash = 32768 }

[catalog.line]
STM32F429xx = { ram = 196608, device_header = "stm32f4xx.h" }

[catalog.board]
uno = { name = "Arduino Uno", chip = "atmega328p", frameworks = ["arduino"] }
# END IMPORTED sha256=(checksum of the lines above)
```

### STM32 without Arduino

Each STM32 family has one umbrella header, such as `stm32f4xx.h`, that finds the chip's own header from a define every STM32 build already sets. CMSIS also provides the real clock speed in `SystemCoreClock`. With those two in place of the fixed header and 16 MHz, the port compiled for **all 200 STM32 product lines** in the Arduino STM32 core, across 25 families. Today it compiles for 20, all of them F4. The dual-core parts also need their core selected.

Because both are CMSIS features and not ST's, the same port should work for other vendors' Cortex-M chips.

## How settings reach the compiler

When HeliOS is built, a setting gets its value from the first of these that sets it:

1. **A `-D` flag**, from PlatformIO's `build_flags`, Make or CMake. This already works today.
2. **`HeliOS_config.h`, if there is one.** `src/config.h` looks for it in two places:
   - **On the include path,** for PlatformIO, Make and CMake projects.
   - **Next to the HeliOS folder** in the Arduino libraries folder, the way LVGL finds `lv_conf.h`. There, library updates do not touch it.

   The lookup uses `__has_include`, which GCC and Clang support but C89 lacks, so it is wrapped in `#if defined(__has_include)`. Other compilers use `-D` flags.

   Both places need trying in Arduino IDE 2, `arduino-cli` and PlatformIO before phase 2 starts.
3. **The defaults for the chip's RAM,** from the generated `src/boards.h`. It finds the RAM size as described in rule 2 above.
4. **The defaults in `src/config.h`.**

A file next to the HeliOS folder applies to every sketch on that computer, the same trade-off LVGL makes. `configure.py` says so when it writes one there.

## The script

`configure.py` sits at the root of the repository, next to `helios.toml`, and works with Python 3.11 or newer. It uses only the standard library. TOML is read with `tomllib`, which only reads, so the script changes `helios.toml` as plain text, and in only two places: the version line (`set-version`) and the imported part (`import`).

### Commands

| Command | Who runs it | What it does |
|---|---|---|
| `list [boards \| chips \| options] [--level LEVEL]` | anyone | What HeliOS supports, and at which level |
| `show <board \| chip> [--explain]` | anyone | Its settings and level. `--explain` adds where each value came from. |
| `config --board <id> \| --chip <id> [--with FILE] [--set NAME=VALUE] [--enable io,console] --format arduino \| platformio \| header \| make \| cmake [--output PATH]` | users | Writes `HeliOS_config.h`, or prints `platformio.ini` build flags or Make or CMake definitions. It checks values and refuses features that do not fit the chip's RAM, and says why. |
| `import [--source <id>]` | maintainers | Refreshes the imported part of `helios.toml`, and reports new chips, changed values, disagreements, and corrections that are no longer needed |
| `generate [--check]` | CI, maintainers | Regenerates the committed files. With `--check` it changes nothing and fails if any file is out of date. |
| `check` | CI on every push | `helios.toml` is valid and agrees with `config.h`, the generated files and the examples |
| `build [--board <id> \| --group <g> \| --all]` | CI, maintainers | Builds every example for those boards with PlatformIO, including the static RAM check CI runs today. `--arduino` also builds with `arduino-cli`. |
| `ci-matrix [--full]` | CI | Picks one board of each kind and the settings to build, and prints them as JSON for the workflow's matrix |
| `set-version <x.y.z>` | maintainers | Changes the version line in `helios.toml` and regenerates |
| `release-check [--tag <x.y.z>] [--offline]` | CI on tags, maintainers before tagging | Everything in the release check below |

Exit codes: 0 when everything passes, 1 when a check fails, 2 when the command line is wrong. Run in GitHub Actions, failures also show as annotations on the file and line. `--json` prints results for other tools.

### Generated files

All committed, each marked "Generated by configure.py from helios.toml. Do not edit.":

| File | From |
|---|---|
| `library.json` | `[helios]`, `[registry.platformio]` and the examples folder |
| `library.properties` | `[helios]` and `[registry.arduino]` |
| `VERSION`, and the version block in `src/defines.h` | `helios.version` |
| `src/port_arch.h` | `[cpu.*]`, `[framework.*]` and `[[conflict]]`: detection, interrupts, ticks and errors. `port.h` keeps what all ports share and includes it. |
| `src/boards.h` | `[[defaults]]`, and the RAM of every chip whose header doesn't give it |
| `keywords.txt` (later) | The functions and types in `HeliOS.h`, for syntax highlighting in the Arduino IDE |

In `src/defines.h`, only the part between `BEGIN GENERATED` and `END GENERATED` marker comments changes.

### Command-line examples

```bash
# A PlatformIO user who wants the filesystem on a Mega
python3 configure.py config --board mega --enable io --format platformio

# An Arduino IDE user who wants the same
python3 configure.py config --board mega --enable io --format arduino

# A bare-metal STM32 project built with Make, on a custom board
python3 configure.py config --chip stm32f429zi --format header --output ../myproject/HeliOS_config.h

# Before tagging a release
python3 configure.py set-version 0.5.1
python3 configure.py release-check
```

Users already have the script: it ships inside the installed library. That's the HeliOS folder in the Arduino libraries folder, or under `.pio/libdeps` in a PlatformIO project. To ship it to PlatformIO, `library.json` exports `configure.py` and `helios.toml`.

## The release check

`release-check` answers one question: if this commit is tagged, will both registries accept it, and will it work for the people who install it?

| Check | Arduino Library Manager | PlatformIO Registry |
|---|---|---|
| Generated files are up to date | yes | yes |
| Every version agrees, and the tag (if given) matches | `library.properties` | `library.json` |
| Metadata is complete and valid | `name`, `version`, `author`, `maintainer`, `sentence`, `paragraph`, a valid `category`, `url`, `architectures`, `includes` | `name`, `version`, `description`, `keywords`, `repository`, `authors`, `license`, `frameworks`, `platforms`, `headers` |
| The library's name has not changed | Renaming breaks the Library Manager index | The registry ties versions to the name |
| The layout is one the registry reads | Sources under `src/`, each example in a folder with a `.ino` of the same name | `pio pkg pack` succeeds. The package has `src/` and the examples, and leaves out `test/` and editor folders |
| The examples build | `arduino-cli`, if installed | `pio ci` for every board CI covers, with the RAM check |
| Arduino Lint passes | `arduino-lint --library-manager update`, if installed | — |
| The version is not published yet (needs the network, skipped with `--offline`) | Not in the Library Manager index | Not in the registry |
| The tag is on master (CI only) | yes | yes |
| The README's version history has an entry for this version | yes | yes |

The version, tag and master checks are what CI's `package` job does in shell today. They move into the script so the same checks run on your computer before you tag.

## CI

- **New `configure` job:**
  - runs `check` and `generate --check` on every push and pull request;
  - on a push to develop, commits regenerated files and starts the re-check run, like the format and docs jobs;
  - in a pull request into master, fails if anything is stale.
- **`platformio` job:** takes its matrix from `configure.py ci-matrix`, and each group runs `configure.py build --group <id>`. The board lists and the inline Python move out of the workflow. Pushes build the boards that stand for the most others. Pull requests into master and tags build every kind.
- **`package` job:** runs `release-check`, with `--tag` on version tags, instead of its shell checks. Publishing is unchanged.
- **`host` job:** also runs the tool's own unit tests.

## Layout

```
helios.toml                 everything: written by hand at the top, imported below
configure.py                the command line; loads the package below
extras/configure/
  DESIGN.md                 this file
  RESEARCH.md               where the board data comes from
  heliosconf/               the tool's code: loading and checking helios.toml,
                            generating files, builds and the release check
  templates/                templates for the generated C headers
  tests/                    unit tests for the tool, with small TOML fixtures
```

## Phases

The file format is in its final shape from phase 1, so later phases add data, not redesigns.

1. **Metadata, versions and CI boards.**
   - `helios.toml` with `[helios]`, `[registry.*]`, `[ci]`, the boards CI builds and every setting.
   - `generate` for `library.json`, `library.properties` and the versions, plus `check`, `ci-matrix`, `build`, `set-version` and `release-check`.
   - CI switches over.

   This replaces things maintained by hand today and changes nothing in the kernel.
2. **Settings.**
   - `import` and the `[catalog.*]` sections, starting with STM32, which is what `boards.h` needs.
   - The generated `boards.h` with defaults by RAM, and `HeliOS_config.h` support in `config.h`.
   - The `config` command, with `--chip` and `--with`.
   - The STM32 umbrella header and `SystemCoreClock`, in place of the fixed header and clock.
3. **Coverage.** Support levels, and `ci-matrix` choosing one board of each kind and the pairs of settings.
4. **Ports.**
   - `src/port_arch.h` generated from `[cpu.*]` and `[framework.*]`, including the STM32Cube tick source.
   - The drivers moved where the Arduino IDE and PlatformIO compile them (open question 5).
   - `keywords.txt`.
5. **Later.** A web page that builds `HeliOS_config.h` from the same data, and a check in `xSystemInit()` that the sketch and the library were built with the same settings.

Each phase is a release on its own, and phase 1 could be 0.5.1.

## Open questions

1. **Bigger defaults on bigger boards.** The steps by RAM leave the Uno as it is, but a Zero goes from 1 KB to 8 KB of HeliOS memory. A sketch that already fills most of the RAM would need to set a smaller size after upgrading. Proposed: accept that and say so in the release notes.
2. **The minimum RAM.** Proposed: support 1 KB chips, described as "about two tasks". The other choice is a 2 KB minimum. Separate sizes for the kernel and heap regions would make 1 KB more useful, because the kernel region is the one that runs out.
3. **Python version.** Requiring 3.11 or newer (for `tomllib`) leaves out the `python3` that comes with macOS and Ubuntu 22.04's default. The other choice is to fall back to the `tomli` package on older Pythons, which those users would install with `pip`. Proposed: require 3.11.
4. **Where the files live.** Proposed: `helios.toml` and `configure.py` at the root of the repository, where people will find them, and the rest under `extras/configure/`.
5. **The drivers.** To use the filesystem and console from the Arduino IDE and PlatformIO, the drivers have to be compiled, which means moving them under `src/` (for example `src/drivers/`). Whenever the I/O subsystem is on, everything under `src/` compiles. The RAM disk's 1 MB buffer is static, so it needs its own setting, or must come from HeliOS's memory, so it never lands on a board that only wants the console.
6. **Version source.** Proposed: the version lives in `helios.toml`, and `VERSION` becomes generated, kept because the Makefile and the docs job read it.
7. **`config.h`.** Proposed: keep it hand-written for its documentation and check it against `helios.toml`. The other choice is to generate it, moving the documentation into `helios.toml`.
8. **How far port generation goes.** Proposed: generate only the parts that differ by CPU and framework (`port_arch.h`), and keep the shared port code hand-written.

## How the numbers were measured

All on 2026-12-22, with throwaway prototypes that are not in the repository:

- **Board and chip counts:** PlatformIO's full board list (`pio boards --json-output`) and the `boards.txt` files listed in [RESEARCH.md](RESEARCH.md).
- **AVR RAM sizes:** the preprocessor's answer for each chip, compared with PlatformIO's.
- **Defaults by RAM:** PlatformIO builds for nine boards, and two of them run in simavr. Nothing was run on real hardware.
- **STM32:** `src/port.c` compiled for each product line. It was not linked or run.
