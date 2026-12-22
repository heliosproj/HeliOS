# HeliOS Configuration Tool: Design

**Status:** draft for review. Nothing here is built yet. The open questions at the end need answers before work starts.

## Goals

1. **Install and go.** People who get HeliOS from the Arduino Library Manager or the PlatformIO Registry build their sketch with no extra steps and no tool to run.
2. **One TOML file, `helios.toml`, holds everything:** every architecture, every development board, every setting, and the details the two registries need.
3. **One Python script, `configure.py`, reads it.** CI runs it, and so can anyone from the command line. It:
   - configures HeliOS for the Arduino IDE and PlatformIO, by generating the files the registries ship;
   - configures HeliOS for other builds: bare-metal STM32, Make, CMake and new boards;
   - checks, before a release, that HeliOS is ready for the Arduino Library Manager and the PlatformIO Registry.
4. **Extensible through data.** Adding a board or an architecture means adding an entry to `helios.toml`, not changing the script.

## Non-goals

- The script is not a build system. It writes configuration and runs tools that are already installed (PlatformIO, and optionally `arduino-cli` and `arduino-lint`).
- Nothing changes about how HeliOS itself is written: generated C is C89, like the rest of the kernel.

## What it replaces

| Today | Problem | With the tool |
|---|---|---|
| `src/port.h` includes `stm32f429xx.h` and sets a 16 MHz clock | Every other STM32 user edits library code | The device header and clock come from the board's entry |
| `src/defines.h` lists 17 board and architecture macros by hand to detect Arduino | Each new board means editing a long `#if` | Generated from the architectures and boards in `helios.toml` |
| Settings in `src/config.h` can be changed with `-D` flags | The Arduino IDE cannot pass flags, so Arduino users edit `config.h` and updates overwrite it | Per-board defaults, plus an optional `HeliOS_config.h` kept outside the library |
| The drivers live in `drivers/`, outside `src/` | Neither the Arduino IDE nor PlatformIO compiles them, so the filesystem cannot be used from either | See open question 3 |
| `library.json` and `library.properties` are kept by hand, and the version is in five places | They drift. CI only notices at the end | Generated from `helios.toml`, and checked |
| CI's board list (27 boards in 10 groups) and its RAM check are written into the workflow | Adding a board means editing YAML | CI asks the script for the board list and the builds |

## Overview

```
helios.toml ──► configure.py ──┬─► generated files, committed by CI ──► Arduino IDE and PlatformIO users
                               ├─► HeliOS_config.h or build flags   ──► command-line users
                               └─► checks and builds                ──► CI, and the release check
```

The rule that keeps HeliOS install-and-go: **the registries publish the repository exactly as it is, and nothing runs when someone installs it.** So everything the Arduino IDE and PlatformIO need is generated ahead of time and committed. CI regenerates the files on develop and commits them, as it does for the PDF and formatting. The check on pull requests into master fails if a generated file is out of date.

## `helios.toml`

There is one file, at the root of the repository. Its sections:

### `[helios]`: the project

The name, version, descriptions, authors, license, URLs, the Arduino category and keywords. This is where `library.json`, `library.properties`, `VERSION` and the version macros in `src/defines.h` come from.

### `[option.<NAME>]`: every setting in `src/config.h`

Each setting's type, default, allowed range, and the settings it needs. The tool uses these to check values and to refuse combinations that cannot work.

`src/config.h` stays hand-written, because its comments are the settings chapter of the developer's guide. `configure.py check` fails if:
- a setting in `config.h` is missing from `helios.toml`, or the reverse;
- the two disagree on a default.

### `[arch.<id>]`: how HeliOS runs on each architecture

- **Detection:** the macro the compiler defines for it.
- **Basics:** its framework (`arduino` or `none`), word size and byte order.
- **Port code:**
  - how to disable, enable, save and restore interrupts,
  - the tick source (`millis()`, SysTick, `esp_timer`, `gettimeofday`),
  - the headers it needs.
- **Requirements and caveats:** what every board on it must provide (for example, a device header and a clock for bare-metal Cortex-M), and any warning (such as ESP32's FreeRTOS conflict).

### `[board.<id>]`: each board, as the ways it differs from its architecture

- **Identity:** its name and architecture.
- **Board IDs for each tool:**
  - its Arduino FQBN and board macro,
  - its PlatformIO board ID.
- **Hardware:** RAM and flash.
- **Settings:** any defaults that differ from the architecture's.
- **Features:** which ones fit (no filesystem on an Uno).
- **CI:** the build group it belongs to, and which operating systems build it.

### `[registry.arduino]` and `[registry.platformio]`

The details only one registry needs:
- the `architectures` field for Arduino;
- the export lists and build flags for PlatformIO.

The examples list is not kept here: the tool reads the `examples/` folder.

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

[arch.avr]
name = "Arduino AVR"
framework = "arduino"
detect = ["ARDUINO_ARCH_AVR"]
word_bits = 8
byte_order = "little"
ticks = "millis()"
interrupts.save = '(state_) = (Word_t) SREG; cli();'
interrupts.restore = 'SREG = (uint8_t) (state_);'

[arch.cmsis-cortexm]
name = "Cortex-M with CMSIS (bare metal)"
framework = "none"
detect = ["CMSIS_ARCH_CORTEXM"]
ticks = "systick"
board_requires = ["device_header", "clock_hz"]

[board.uno]
name = "Arduino Uno"
arch = "avr"
arduino = { fqbn = "arduino:avr:uno", macro = "ARDUINO_AVR_UNO" }
platformio = "uno"
ram = 2048
features = { io = false }
ci = { group = "avr", hosts = ["linux", "windows", "macos"] }

[board.mega]
name = "Arduino Mega 2560"
arch = "avr"
arduino = { fqbn = "arduino:avr:mega", macro = "ARDUINO_AVR_MEGA2560" }
platformio = "megaatmega2560"
ram = 8192
defaults = { CONFIG_MEMORY_REGION_SIZE = 0x400 }
ci = { group = "avr" }

[board.nucleo_f429zi]
name = "ST Nucleo-F429ZI"
arch = "cmsis-cortexm"
device_header = "stm32f429xx.h"
clock_hz = 16_000_000
ram = 196608              # 192 KB main SRAM
```

The values above show the layout. The real numbers come from the boards CI already builds.

## How settings reach the compiler

When HeliOS is built, a setting gets its value from the first of these that sets it:

1. **A `-D` flag**, from PlatformIO's `build_flags`, Make or CMake. This already works today.
2. **`HeliOS_config.h`, if there is one.** `src/config.h` looks for it in two places:
   - **On the include path,** for PlatformIO, Make and CMake projects.
   - **Next to the HeliOS folder** in the Arduino libraries folder, the way LVGL finds `lv_conf.h`. There, library updates do not touch it.

   The lookup uses `__has_include`, which GCC and Clang support but C89 lacks, so it is wrapped in `#if defined(__has_include)`. Other compilers use `-D` flags.

   Both places need trying in Arduino IDE 2, `arduino-cli` and PlatformIO before phase 2 starts.
3. **The board's defaults:** a generated `src/boards.h`, chosen by the board macro the Arduino core defines, then by architecture.
4. **The defaults in `src/config.h`.**

A file next to the HeliOS folder applies to every sketch on that computer, the same trade-off LVGL makes. `configure.py` says so when it writes one there.

## The script

`configure.py` sits at the root of the repository, next to `helios.toml`, and works with Python 3.11 or newer. It uses only the standard library. TOML is read with `tomllib`, which only reads, so the script never rewrites `helios.toml` except for `set-version` (see below).

### Commands

| Command | Who runs it | What it does |
|---|---|---|
| `list [boards \| archs \| options]` | anyone | What HeliOS supports |
| `show <board>` | anyone | A board's settings after its architecture's are applied |
| `config --board <id> [--set NAME=VALUE] [--enable io,console] --format arduino \| platformio \| header \| make \| cmake [--output PATH]` | users | Writes `HeliOS_config.h`, or prints `platformio.ini` build flags or Make or CMake definitions. It checks values and refuses features that do not fit the board, and says why. |
| `generate [--check]` | CI, maintainers | Regenerates the committed files. With `--check` it changes nothing and fails if any file is out of date. |
| `check` | CI on every push | `helios.toml` is valid and agrees with `config.h`, the generated files and the examples |
| `build [--board <id> \| --group <g> \| --all]` | CI, maintainers | Builds every example for those boards with PlatformIO, including the static RAM check CI runs today. `--arduino` also builds with `arduino-cli`. |
| `ci-matrix` | CI | Prints the board groups as JSON for the workflow's matrix |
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
| `src/port_arch.h` | `[arch.*]`: detection, interrupts and ticks. `port.h` keeps what all ports share and includes it. |
| `src/boards.h` | `[board.*]` defaults and device details |
| `keywords.txt` (later) | The functions and types in `HeliOS.h`, for syntax highlighting in the Arduino IDE |

In `src/defines.h`, only the part between `BEGIN GENERATED` and `END GENERATED` marker comments changes.

### Command-line examples

```bash
# A PlatformIO user who wants the filesystem on a Mega
python3 configure.py config --board mega --enable io --format platformio

# An Arduino IDE user who wants the same
python3 configure.py config --board mega --enable io --format arduino

# A bare-metal STM32 project built with Make
python3 configure.py config --board nucleo_f429zi --format header --output ../myproject/HeliOS_config.h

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
- **`platformio` job:** takes its matrix from `configure.py ci-matrix`, and each group runs `configure.py build --group <id>`. The board lists and the inline Python move out of the workflow.
- **`package` job:** runs `release-check`, with `--tag` on version tags, instead of its shell checks. Publishing is unchanged.
- **`host` job:** also runs the tool's own unit tests.

## Layout

```
helios.toml                 every architecture, board and setting
configure.py                the command line; loads the package below
extras/configure/
  DESIGN.md                 this file
  heliosconf/               the tool's code: loading and checking helios.toml,
                            generating files, builds and the release check
  templates/                templates for the generated C headers
  tests/                    unit tests for the tool, with small TOML fixtures
```

## Phases

1. **Metadata, versions and CI boards.**
   - `helios.toml` with `[helios]`, `[registry.*]`, the boards CI builds and every setting.
   - `generate` for `library.json`, `library.properties` and the versions, plus `check`, `ci-matrix`, `build`, `set-version` and `release-check`.
   - CI switches over.

   This replaces things maintained by hand today and changes nothing in the kernel.
2. **Settings.**
   - `HeliOS_config.h` support in `config.h`, and the generated `boards.h` with per-board defaults.
   - The `config` command.
   - The STM32 device header and clock move out of `port.h`.
3. **Ports.**
   - `src/port_arch.h` generated from `[arch.*]`, so adding an architecture is a TOML entry.
   - The drivers moved where the Arduino IDE and PlatformIO compile them (open question 3).
   - `keywords.txt`.
4. **Later.** A web page that builds `HeliOS_config.h` from the same `helios.toml`, and a check in `xSystemInit()` that the sketch and the library were built with the same settings.

Each phase is a release on its own, and phase 1 could be 0.5.1.

## Open questions

1. **Python version.** Requiring 3.11 or newer (for `tomllib`) leaves out the `python3` that comes with macOS and Ubuntu 22.04's default. The other choice is to fall back to the `tomli` package on older Pythons, which those users would install with `pip`. Proposed: require 3.11.
2. **Where the files live.** Proposed: `helios.toml` and `configure.py` at the root of the repository, where people will find them, and the rest under `extras/configure/`.
3. **The drivers.** To use the filesystem and console from the Arduino IDE and PlatformIO, the drivers have to be compiled, which means moving them under `src/` (for example `src/drivers/`). Whenever the I/O subsystem is on, everything under `src/` compiles. The RAM disk's 1 MB buffer is static, so it needs its own setting, or must come from HeliOS's memory, so it never lands on a board that only wants the console.
4. **Version source.** Proposed: the version lives in `helios.toml`, and `VERSION` becomes generated, kept because the Makefile and the docs job read it.
5. **`config.h`.** Proposed: keep it hand-written for its documentation and check it against `helios.toml`. The other choice is to generate it, moving the documentation into `helios.toml`.
6. **How far port generation goes.** Proposed: generate only the per-architecture parts (`port_arch.h`), and keep the shared port code hand-written.
