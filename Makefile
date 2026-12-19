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

# Source files
SOURCES = $(wildcard $(BASE_DIR)/src/*.c) \
          $(wildcard $(BASE_DIR)/drivers/ramdisk/*.c) \
          $(wildcard $(BASE_DIR)/drivers/block/*.c) \
          $(wildcard $(BASE_DIR)/drivers/char/*.c) \
          $(wildcard test/src/*.c) \
          $(wildcard test/src/harness/*.c) \
          $(wildcard test/src/unit/*.c)

# Public header check: a minimal application compiled against HeliOS.h alone,
# once for each feature set below, as C and as C++
HEADER_CHECK_SOURCE = $(BASE_DIR)/test/header/header_check.c
HEADER_CHECK_CONFIGS = "" \
                       "-DCONFIG_ENABLE_SYSTEM_ASSERT" \
                       "-DCONFIG_ENABLE_IO_SUBSYSTEM" \
                       "-DCONFIG_ENABLE_IO_SUBSYSTEM -DCONFIG_ENABLE_CONSOLE"

# Default target
all: $(TARGET)

# Build the test binary
$(TARGET): $(SOURCES) | test/bin
	@$(CC) $(CFLAGS) $(INCLUDES) $(DEFINES) -o $@ $(SOURCES)

# Create bin directory if it doesn't exist
test/bin:
	@mkdir -p test/bin

# Run the tests
test: $(TARGET)
	@./$(TARGET) --json $(TEST_REPORT)

# Compile a minimal application against the public HeliOS.h header
check-header:
	@for config in $(HEADER_CHECK_CONFIGS); do \
		echo "HeliOS.h as C   $${config:-(defaults)}"; \
		$(CC) -fsyntax-only -ansi -pedantic -Wall -Wextra -Werror -I$(BASE_DIR)/src -DPOSIX_ARCH_OTHER $$config $(HEADER_CHECK_SOURCE) || exit 1; \
		echo "HeliOS.h as C++ $${config:-(defaults)}"; \
		$(CXX) -x c++ -fsyntax-only -pedantic -Wall -Wextra -Werror -I$(BASE_DIR)/src -DPOSIX_ARCH_OTHER $$config $(HEADER_CHECK_SOURCE) || exit 1; \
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
	sed -i "s/#define OS_MAJOR_VERSION_NO 0x[0-9a-fA-F]*u \/\* [0-9]* \*\//#define OS_MAJOR_VERSION_NO $$MAJOR_HEX \/\* $$MAJOR \*\//" src/defines.h && echo "✓ src/defines.h (MAJOR)"; \
	sed -i "s/#define OS_MINOR_VERSION_NO 0x[0-9a-fA-F]*u \/\* [0-9]* \*\//#define OS_MINOR_VERSION_NO $$MINOR_HEX \/\* $$MINOR \*\//" src/defines.h && echo "✓ src/defines.h (MINOR)"; \
	sed -i "s/#define OS_PATCH_VERSION_NO 0x[0-9a-fA-F]*u \/\* [0-9]* \*\//#define OS_PATCH_VERSION_NO $$PATCH_HEX \/\* $$PATCH \*\//" src/defines.h && echo "✓ src/defines.h (PATCH)"; \
	sed -i "s/\"version\":\"[^\"]*\"/\"version\":\"$$VERSION\"/" library.json && echo "✓ library.json"; \
	sed -i "s/^version=.*/version=$$VERSION/" library.properties && echo "✓ library.properties"; \
	sed -i "s/PROJECT_NUMBER = Kernel [0-9.]*'/PROJECT_NUMBER = Kernel $$VERSION'/" .github/workflows/HeliOS_CI_Workflow.yml && echo "✓ .github/workflows/HeliOS_CI_Workflow.yml"; \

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
.PHONY: all test check-header debug clean help version config uncrustify

# Help target
help:
	@echo "  all        - Build the unit test binary (default)"
	@echo "  test       - Run unit tests and generate test-report.json"
	@echo "  check-header - Compile a minimal application against HeliOS.h as C and C++"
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
