#
# @file Makefile
# @author Manny Peterson <manny@heliosproj.org>
# @brief Makefile for HeliOS unit tests
#
# @copyright
# HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
#
# SPDX-License-Identifier: GPL-2.0-or-later
#


# Compiler
CC = /usr/bin/gcc

# Base directory (now the current directory)
BASE_DIR = .

# Compiler flags
CFLAGS = -fdiagnostics-color=always \
         -O0 \
         -ggdb \
         -ansi \
         -pedantic \
         -Wall \
         -Wextra

# Include paths
INCLUDES = -I$(BASE_DIR)/src \
           -I$(BASE_DIR)/drivers/ramdisk \
           -I$(BASE_DIR)/drivers/block \
           -I$(BASE_DIR)/drivers/char \
           -I$(BASE_DIR)/drivers/usart_stm32 \
           -I$(BASE_DIR)/test/src \
           -I$(BASE_DIR)/test/src/harness \
           -I$(BASE_DIR)/test/src/unit

# Preprocessor definitions
DEFINES = -DPOSIX_ARCH_OTHER \
          -DCONFIG_ENABLE_SYSTEM_ASSERT \
          -DCONFIG_MEMORY_REGION_SIZE=0x10000u \
          -DCONFIG_ENABLE_IO_SUBSYSTEM

# Output binary
TARGET = test/bin/test

# Report output file
TEST_REPORT = test/test-report.json

# The same tests built with AddressSanitizer and UndefinedBehaviorSanitizer.
# Any report from either stops the run with an error.
SANITIZE_TARGET = test/bin/test-sanitize
SANITIZE_REPORT = test/bin/test-report-sanitize.json
SANITIZE_FLAGS = -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer

# Source files
SOURCES = $(wildcard $(BASE_DIR)/src/*.c) \
          $(wildcard $(BASE_DIR)/drivers/ramdisk/*.c) \
          $(wildcard $(BASE_DIR)/drivers/block/*.c) \
          $(wildcard $(BASE_DIR)/drivers/char/*.c) \
          $(wildcard $(BASE_DIR)/drivers/usart_stm32/*.c) \
          $(wildcard test/src/*.c) \
          $(wildcard test/src/harness/*.c) \
          $(wildcard test/src/unit/*.c)

# Header files: a change to any of them rebuilds the tests
HEADERS = $(wildcard $(BASE_DIR)/src/*.h) \
          $(wildcard $(BASE_DIR)/drivers/ramdisk/*.h) \
          $(wildcard $(BASE_DIR)/drivers/block/*.h) \
          $(wildcard $(BASE_DIR)/drivers/char/*.h) \
          $(wildcard $(BASE_DIR)/drivers/usart_stm32/*.h) \
          $(wildcard test/src/*.h) \
          $(wildcard test/src/harness/*.h) \
          $(wildcard test/src/unit/*.h)

# Public header check: a minimal application compiled against HeliOS.h alone,
# once for each feature set below, as C and as C++
HEADER_CHECK_SOURCE = $(BASE_DIR)/test/header/header_check.c
HEADER_CHECK_CONFIGS = "" \
                       "-DCONFIG_ENABLE_SYSTEM_ASSERT" \
                       "-DCONFIG_ENABLE_IO_SUBSYSTEM" \
                       "-DCONFIG_ENABLE_IO_SUBSYSTEM -DCONFIG_ENABLE_CONSOLE"

# Kernel check: the kernel sources compiled with warnings as errors, once for
# each feature set below. The unit tests build only one feature set, so code
# behind the other options is otherwise never compiled.
KERNEL_CHECK_CORE = $(addprefix $(BASE_DIR)/src/,mem.c port.c queue.c streams.c sys.c task.c timer.c)
KERNEL_CHECK_IO = $(addprefix $(BASE_DIR)/src/,console.c device.c fat.c fs.c) \
                  $(BASE_DIR)/drivers/ramdisk/ramdisk_driver.c \
                  $(BASE_DIR)/drivers/block/block_driver.c \
                  $(BASE_DIR)/drivers/char/char_driver.c \
                  $(BASE_DIR)/drivers/usart_stm32/usart_stm32_driver.c
KERNEL_CHECK_CORE_CONFIGS = "" \
                            "-DCONFIG_ENABLE_SYSTEM_ASSERT" \
                            "-DCONFIG_TASK_WD_TIMER_ENABLE" \
                            "-DCONFIG_ENABLE_IDLE_HOOK"
KERNEL_CHECK_IO_CONFIGS = "-DCONFIG_ENABLE_IO_SUBSYSTEM" \
                          "-DCONFIG_ENABLE_IO_SUBSYSTEM -DCONFIG_ENABLE_CONSOLE -DCONFIG_CONSOLE_ECHO_ENABLED"
KERNEL_CHECK_FLAGS = -fsyntax-only -ansi -pedantic -Wall -Wextra -Werror -DPOSIX_ARCH_OTHER $(INCLUDES)

# Default target
all: $(TARGET)

# Build the test binary
$(TARGET): $(SOURCES) $(HEADERS) | test/bin
	@$(CC) $(CFLAGS) $(INCLUDES) $(DEFINES) -o $@ $(SOURCES)

# Create bin directory if it doesn't exist
test/bin:
	@mkdir -p test/bin

# Run the tests
test: $(TARGET)
	@./$(TARGET) --json $(TEST_REPORT)

# Build and run the tests with the sanitizers
$(SANITIZE_TARGET): $(SOURCES) $(HEADERS) | test/bin
	@$(CC) $(filter-out -O0,$(CFLAGS)) $(SANITIZE_FLAGS) $(INCLUDES) $(DEFINES) -o $@ $(SOURCES)

test-sanitize: $(SANITIZE_TARGET)
	@ASAN_OPTIONS=detect_leaks=1:abort_on_error=0 UBSAN_OPTIONS=print_stacktrace=1 ./$(SANITIZE_TARGET) --json $(SANITIZE_REPORT)

# Compile a minimal application against the public HeliOS.h header
check-header:
	@for config in $(HEADER_CHECK_CONFIGS); do \
		echo "HeliOS.h as C   $${config:-(defaults)}"; \
		$(CC) -fsyntax-only -ansi -pedantic -Wall -Wextra -Werror -I$(BASE_DIR)/src -DPOSIX_ARCH_OTHER $$config $(HEADER_CHECK_SOURCE) || exit 1; \
		echo "HeliOS.h as C++ $${config:-(defaults)}"; \
		$(CXX) -x c++ -fsyntax-only -pedantic -Wall -Wextra -Werror -I$(BASE_DIR)/src -DPOSIX_ARCH_OTHER $$config $(HEADER_CHECK_SOURCE) || exit 1; \
	done

# Compile the kernel with each set of optional features
check-kernel:
	@for config in $(KERNEL_CHECK_CORE_CONFIGS); do \
		echo "Kernel $${config:-(defaults)}"; \
		for f in $(KERNEL_CHECK_CORE); do $(CC) $(KERNEL_CHECK_FLAGS) $$config $$f || exit 1; done; \
	done
	@for config in $(KERNEL_CHECK_IO_CONFIGS); do \
		echo "Kernel $$config"; \
		for f in $(KERNEL_CHECK_CORE) $(KERNEL_CHECK_IO); do $(CC) $(KERNEL_CHECK_FLAGS) $$config $$f || exit 1; done; \
	done

# Run tests with gdb for debugging
debug: $(TARGET)
	@gdb ./$(TARGET)

# Clean build artifacts
clean:
	@rm -f $(TARGET)
	@rm -f $(TEST_REPORT)
	@rm -rf test/bin

# Sync version from VERSION file to all project files
version:
	@if [ ! -f VERSION ]; then \
		echo "ERROR: VERSION file not found at VERSION"; \
		exit 1; \
	fi
	@VERSION=$$(cat VERSION | tr -d '[:space:]'); \
	if ! echo "$$VERSION" | grep -qE '^[0-9]+\.[0-9]+\.[0-9]+$$'; then \
		echo "ERROR: Invalid version format in VERSION file: $$VERSION"; \
		echo "Expected format: X.Y.Z (e.g., 0.5.0)"; \
		exit 1; \
	fi; \
	MAJOR=$$(echo $$VERSION | cut -d'.' -f1); \
	MINOR=$$(echo $$VERSION | cut -d'.' -f2); \
	PATCH=$$(echo $$VERSION | cut -d'.' -f3); \
	MAJOR_HEX=$$(printf "0x%xu" $$MAJOR); \
	MINOR_HEX=$$(printf "0x%xu" $$MINOR); \
	PATCH_HEX=$$(printf "0x%xu" $$PATCH); \
	echo "Version: $$VERSION"; \
	echo "Components: Major=$$MAJOR, Minor=$$MINOR, Patch=$$PATCH"; \
	echo "Hex format: $$MAJOR_HEX, $$MINOR_HEX, $$PATCH_HEX"; \
	echo ""; \
	echo "Updating files..."; \
	echo ""; \
	sed -i "s/#define OS_MAJOR_VERSION_NO 0x[0-9a-fA-F]*u$$/#define OS_MAJOR_VERSION_NO $$MAJOR_HEX/" src/defines.h && echo "✓ src/defines.h (MAJOR)"; \
	sed -i "s/#define OS_MINOR_VERSION_NO 0x[0-9a-fA-F]*u$$/#define OS_MINOR_VERSION_NO $$MINOR_HEX/" src/defines.h && echo "✓ src/defines.h (MINOR)"; \
	sed -i "s/#define OS_PATCH_VERSION_NO 0x[0-9a-fA-F]*u$$/#define OS_PATCH_VERSION_NO $$PATCH_HEX/" src/defines.h && echo "✓ src/defines.h (PATCH)"; \
	sed -i "s/#define OS_VERSION_STRING \"[^\"]*\"/#define OS_VERSION_STRING \"$$VERSION\"/" src/defines.h && echo "✓ src/defines.h (STRING)"; \
	sed -i "s/\"version\":\"[^\"]*\"/\"version\":\"$$VERSION\"/" library.json && echo "✓ library.json"; \
	sed -i "s/^version=.*/version=$$VERSION/" library.properties && echo "✓ library.properties"; \

# Uncrustify configuration target
config:
	@cd $(BASE_DIR)/extras/uncrustify && bash config.sh

# Uncrustify format target. HeliOS.h and config.h are skipped because comment reflow merges the lines of their doxygen code examples.
uncrustify: config
	@find $(BASE_DIR)/src -name "*.c" ! -name "HeliOS.h" ! -name "config.h" -exec uncrustify -c $(BASE_DIR)/extras/uncrustify/helios.cfg --no-backup {} \;
	@find $(BASE_DIR)/src -name "*.h" ! -name "HeliOS.h" ! -name "config.h" -exec uncrustify -c $(BASE_DIR)/extras/uncrustify/helios.cfg --no-backup {} \;
	@find $(BASE_DIR)/drivers -name "*.c" -exec uncrustify -c $(BASE_DIR)/extras/uncrustify/helios.cfg --no-backup {} \;
	@find $(BASE_DIR)/drivers -name "*.h" -exec uncrustify -c $(BASE_DIR)/extras/uncrustify/helios.cfg --no-backup {} \;

# Phony targets
.PHONY: all test test-sanitize check-header check-kernel debug clean help version config uncrustify

# Help target
help:
	@echo "  all        - Build the unit test binary (default)"
	@echo "  test       - Run unit tests and generate test-report.json"
	@echo "  test-sanitize - Run the unit tests with AddressSanitizer and UndefinedBehaviorSanitizer"
	@echo "  check-header - Compile a minimal application against HeliOS.h as C and C++"
	@echo "  check-kernel - Compile the kernel with each set of optional features"
	@echo "  version   - Sync version from VERSION file to all project files"
	@echo "  config     - Generate uncrustify helios.cfg from defaults.cfg"
	@echo "  uncrustify - Format all source and driver files with uncrustify"
	@echo "  debug      - Run tests in gdb debugger"
	@echo "  clean      - Remove all build artifacts"
	@echo "  help       - Show this help message"
	@echo ""
	@echo "Usage examples:"
	@echo "  make              # Build tests"
	@echo "  make test         # Run tests"
	@echo "  make version      # Update all files with version from VERSION file"
	@echo "  make config       # Generate uncrustify configuration"
	@echo "  make uncrustify   # Format all code with uncrustify"
	@echo "  make clean all    # Clean rebuild"
