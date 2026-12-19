/*UNCRUSTIFY-OFF*/
/**
 * @file fs_internal_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Comprehensive unit test harness for filesystem internal functions
 * @details
 * Tests internal FAT filesystem utility functions with focus on:
 * - Edge cases (boundary values, zero, maximum values)
 * - Null pointer handling
 * - Data integrity (round-trip conversions)
 * - Endianness correctness
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "fs_internal_harness.h"
#include "../../src/fat.h"
#include "../../src/fs.h"
#include "block_driver.h"


/* Test constants - Byte Order Conversion */
#define TEST_LE16_ZERO 0x0000u
#define TEST_LE16_ONE 0x0001u
#define TEST_LE16_MAX 0xFFFFu
#define TEST_LE16_PATTERN1 0x1234u
#define TEST_LE16_PATTERN2 0xABCDu
#define TEST_LE16_LOW_BYTE 0x00FFu
#define TEST_LE16_HIGH_BYTE 0xFF00u
#define TEST_LE32_ZERO 0x00000000u
#define TEST_LE32_ONE 0x00000001u
#define TEST_LE32_MAX 0xFFFFFFFFu
#define TEST_LE32_PATTERN1 0x12345678u
#define TEST_LE32_PATTERN2 0xABCDEF01u
#define TEST_LE32_LOW_WORD 0x0000FFFFu
#define TEST_LE32_HIGH_WORD 0xFFFF0000u
/* Test constants - Byte Comparison */
#define BYTE_CMP_LEN_ZERO 0x0u
#define BYTE_CMP_LEN_ONE 0x1u
#define BYTE_CMP_LEN_SMALL 0x5u
#define BYTE_CMP_LEN_PATTERN 0x8u /* strlen("TESTDATA") */
#define BYTE_CMP_LEN_LARGE 0x100u
/* Test constants - FAT 8.3 Conversion */
#define FAT83_NAME_LENGTH 11
#define FAT83_BASENAME_LENGTH 8
#define FAT83_EXT_LENGTH 3
/* Test constants - Cluster/Sector Conversion */
#define TEST_BYTES_PER_SECTOR 512
#define TEST_SECTORS_PER_CLUSTER_1 1
#define TEST_SECTORS_PER_CLUSTER_4 4
#define TEST_SECTORS_PER_CLUSTER_8 8
#define TEST_SECTORS_PER_CLUSTER_64 64
#define TEST_RESERVED_SECTORS 32
#define TEST_NUM_FATS 2
#define TEST_SECTORS_PER_FAT 256
#define TEST_CLUSTER_FIRST_DATA 2
#define TEST_CLUSTER_THIRD 3
#define TEST_CLUSTER_TENTH 10
#define TEST_CLUSTER_HUNDREDTH 100
/* Test constants - Mount State Management */
#define TEST_DEVICE_UID_1 0x1000u
#define TEST_DEVICE_UID_2 0x2000u
#define TEST_DEVICE_UID_3 0x3000u
#define TEST_DEVICE_UID_4 0x4000u
#define TEST_DEVICE_UID_5 0x5000u
#define TEST_DEVICE_UID_6 0x6000u
#define TEST_DEVICE_UID_7 0x7000u
#define TEST_DEVICE_UID_8 0x8000u
#define TEST_DEVICE_UID_INVALID 0xFFFFu
/* Test constants - Format, volume info and handle checks */
#define TEST_RAMDISK_UID 0x0100u
#define TEST_SECTOR_BYTES 512u
#define TEST_DEVICE_BLOCKS (CONFIG_RAMDISK_SIZE_BYTES / TEST_SECTOR_BYTES)
#define TEST_LABEL ((const Byte_t *) "INTERNAL   ")
#define TEST_PATH(p_) ((const Byte_t *) (p_))
#define TEST_WORD_MAX 0xFFFFFFFFu
#define TEST_ACCEPT 1
#define TEST_REFUSE 0
/* Driver registration functions and the suite's state reset (test.c) */
extern Return_t RAMDISK0_self_register(void);
extern Return_t BLOCKDEV_self_register(void);
extern void reset(void);
/* Cleanup function declaration */
extern void __FSStateClear__(void);
/* Helper function prototypes */
static void test_read_le16(void);
static void test_read_le32(void);
static void test_write_le16(void);
static void test_write_le32(void);
static void test_byte_order_round_trip(void);
static void test_byte_compare_basic(void);
static void test_byte_compare_edge_cases(void);
static void test_byte_compare_null_pointers(void);
static void test_convert_to_fat83_basic(void);
static void test_convert_to_fat83_edge_cases(void);
static void test_convert_to_fat83_null_pointers(void);
static void test_cluster_to_sector_basic(void);
static void test_cluster_to_sector_configurations(void);
static void test_cluster_to_sector_null_pointer(void);
static void test_mount_state_basic(void);
static void test_mount_state_multiple_devices(void);
static void test_mount_state_edge_cases(void);
static void test_format_check(void);
static void test_format_volume(void);
static void test_fill_volume_info(void);
static void test_device_info_layout(void);
static void test_handle_checks(void);


void fs_internal_harness(void) {
  unit_print("=== FILESYSTEM INTERNAL FUNCTIONS TEST SUITE ===");

  /* Byte order conversion tests */
  test_read_le16();
  test_read_le32();
  test_write_le16();
  test_write_le32();
  test_byte_order_round_trip();

  /* Byte comparison tests */
  test_byte_compare_basic();
  test_byte_compare_edge_cases();
  test_byte_compare_null_pointers();

  /* FAT 8.3 filename conversion tests */
  test_convert_to_fat83_basic();
  test_convert_to_fat83_edge_cases();
  test_convert_to_fat83_null_pointers();

  /* Cluster to sector conversion tests */
  test_cluster_to_sector_basic();
  test_cluster_to_sector_configurations();
  test_cluster_to_sector_null_pointer();

  /* Mount state management tests */
  test_mount_state_basic();
  test_mount_state_multiple_devices();
  test_mount_state_edge_cases();

  /* Format, volume info and handle check tests */
  test_format_check();
  test_format_volume();
  test_fill_volume_info();
  test_device_info_layout();
  test_handle_checks();

  unit_print("=== FILESYSTEM INTERNAL FUNCTIONS TEST COMPLETE ===");

  /* Cleanup */
  __FSStateClear__();
}


/* ============================================================================
 * SECTION 1: BYTE ORDER CONVERSION - READ OPERATIONS
 * ============================================================================
 */
static void test_read_le16(void) {
  Byte_t buffer[2];
  HalfWord_t result;

  unit_print("--- Section 1.1: __ReadLE16__ Tests ---");

  /* Test 1.1.1: Read zero value */
  unit_begin("__ReadLE16__ - Read zero value");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  result = __ReadLE16__(buffer);
  unit_assert_equal(result, TEST_LE16_ZERO);
  unit_end();

  /* Test 1.1.2: Read one */
  unit_begin("__ReadLE16__ - Read value 0x0001");
  buffer[0] = 0x01u;
  buffer[1] = 0x00u;
  result = __ReadLE16__(buffer);
  unit_assert_equal(result, TEST_LE16_ONE);
  unit_end();

  /* Test 1.1.3: Read maximum value */
  unit_begin("__ReadLE16__ - Read maximum value 0xFFFF");
  buffer[0] = 0xFFu;
  buffer[1] = 0xFFu;
  result = __ReadLE16__(buffer);
  unit_assert_equal(result, TEST_LE16_MAX);
  unit_end();

  /* Test 1.1.4: Read pattern 0x1234 */
  unit_begin("__ReadLE16__ - Read pattern 0x1234 (little-endian)");
  buffer[0] = 0x34u; /* Low byte */
  buffer[1] = 0x12u; /* High byte */
  result = __ReadLE16__(buffer);
  unit_assert_equal(result, TEST_LE16_PATTERN1);
  unit_end();

  /* Test 1.1.5: Read pattern 0xABCD */
  unit_begin("__ReadLE16__ - Read pattern 0xABCD (little-endian)");
  buffer[0] = 0xCDu; /* Low byte */
  buffer[1] = 0xABu; /* High byte */
  result = __ReadLE16__(buffer);
  unit_assert_equal(result, TEST_LE16_PATTERN2);
  unit_end();

  /* Test 1.1.6: Read low byte only */
  unit_begin("__ReadLE16__ - Read value with only low byte set");
  buffer[0] = 0xFFu;
  buffer[1] = 0x00u;
  result = __ReadLE16__(buffer);
  unit_assert_equal(result, TEST_LE16_LOW_BYTE);
  unit_end();

  /* Test 1.1.7: Read high byte only */
  unit_begin("__ReadLE16__ - Read value with only high byte set");
  buffer[0] = 0x00u;
  buffer[1] = 0xFFu;
  result = __ReadLE16__(buffer);
  unit_assert_equal(result, TEST_LE16_HIGH_BYTE);
  unit_end();

}


static void test_read_le32(void) {
  Byte_t buffer[4];
  Word_t result;

  unit_print("--- Section 1.2: __ReadLE32__ Tests ---");

  /* Test 1.2.1: Read zero value */
  unit_begin("__ReadLE32__ - Read zero value");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  result = __ReadLE32__(buffer);
  unit_assert_equal(result, TEST_LE32_ZERO);
  unit_end();

  /* Test 1.2.2: Read one */
  unit_begin("__ReadLE32__ - Read value 0x00000001");
  buffer[0] = 0x01u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  result = __ReadLE32__(buffer);
  unit_assert_equal(result, TEST_LE32_ONE);
  unit_end();

  /* Test 1.2.3: Read maximum value */
  unit_begin("__ReadLE32__ - Read maximum value 0xFFFFFFFF");
  buffer[0] = 0xFFu;
  buffer[1] = 0xFFu;
  buffer[2] = 0xFFu;
  buffer[3] = 0xFFu;
  result = __ReadLE32__(buffer);
  unit_assert_equal(result, TEST_LE32_MAX);
  unit_end();

  /* Test 1.2.4: Read pattern 0x12345678 */
  unit_begin("__ReadLE32__ - Read pattern 0x12345678 (little-endian)");
  buffer[0] = 0x78u; /* Byte 0 - lowest */
  buffer[1] = 0x56u; /* Byte 1 */
  buffer[2] = 0x34u; /* Byte 2 */
  buffer[3] = 0x12u; /* Byte 3 - highest */
  result = __ReadLE32__(buffer);
  unit_assert_equal(result, TEST_LE32_PATTERN1);
  unit_end();

  /* Test 1.2.5: Read pattern 0xABCDEF01 */
  unit_begin("__ReadLE32__ - Read pattern 0xABCDEF01 (little-endian)");
  buffer[0] = 0x01u; /* Byte 0 - lowest */
  buffer[1] = 0xEFu; /* Byte 1 */
  buffer[2] = 0xCDu; /* Byte 2 */
  buffer[3] = 0xABu; /* Byte 3 - highest */
  result = __ReadLE32__(buffer);
  unit_assert_equal(result, TEST_LE32_PATTERN2);
  unit_end();

  /* Test 1.2.6: Read low word only */
  unit_begin("__ReadLE32__ - Read value with only low word set");
  buffer[0] = 0xFFu;
  buffer[1] = 0xFFu;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  result = __ReadLE32__(buffer);
  unit_assert_equal(result, TEST_LE32_LOW_WORD);
  unit_end();

  /* Test 1.2.7: Read high word only */
  unit_begin("__ReadLE32__ - Read value with only high word set");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0xFFu;
  buffer[3] = 0xFFu;
  result = __ReadLE32__(buffer);
  unit_assert_equal(result, TEST_LE32_HIGH_WORD);
  unit_end();

}


/* ============================================================================
 * SECTION 2: BYTE ORDER CONVERSION - WRITE OPERATIONS
 * ============================================================================
 */
static void test_write_le16(void) {
  Byte_t buffer[2];

  unit_print("--- Section 2.1: __WriteLE16__ Tests ---");

  /* Test 2.1.1: Write zero value */
  unit_begin("__WriteLE16__ - Write zero value");
  buffer[0] = 0xFFu;
  buffer[1] = 0xFFu;
  __WriteLE16__(buffer, TEST_LE16_ZERO);
  unit_assert_equal(buffer[0], 0x00u);
  unit_assert_equal(buffer[1], 0x00u);
  unit_end();

  /* Test 2.1.2: Write one */
  unit_begin("__WriteLE16__ - Write value 0x0001");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  __WriteLE16__(buffer, TEST_LE16_ONE);
  unit_assert_equal(buffer[0], 0x01u);
  unit_assert_equal(buffer[1], 0x00u);
  unit_end();

  /* Test 2.1.3: Write maximum value */
  unit_begin("__WriteLE16__ - Write maximum value 0xFFFF");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  __WriteLE16__(buffer, TEST_LE16_MAX);
  unit_assert_equal(buffer[0], 0xFFu);
  unit_assert_equal(buffer[1], 0xFFu);
  unit_end();

  /* Test 2.1.4: Write pattern 0x1234 */
  unit_begin("__WriteLE16__ - Write pattern 0x1234 (little-endian)");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  __WriteLE16__(buffer, TEST_LE16_PATTERN1);
  unit_assert_equal(buffer[0], 0x34u); /* Low byte */
  unit_assert_equal(buffer[1], 0x12u); /* High byte */
  unit_end();

  /* Test 2.1.5: Write pattern 0xABCD */
  unit_begin("__WriteLE16__ - Write pattern 0xABCD (little-endian)");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  __WriteLE16__(buffer, TEST_LE16_PATTERN2);
  unit_assert_equal(buffer[0], 0xCDu); /* Low byte */
  unit_assert_equal(buffer[1], 0xABu); /* High byte */
  unit_end();

  /* Test 2.1.6: Write low byte only */
  unit_begin("__WriteLE16__ - Write value with only low byte set");
  buffer[0] = 0xFFu;
  buffer[1] = 0xFFu;
  __WriteLE16__(buffer, TEST_LE16_LOW_BYTE);
  unit_assert_equal(buffer[0], 0xFFu);
  unit_assert_equal(buffer[1], 0x00u);
  unit_end();

  /* Test 2.1.7: Write high byte only */
  unit_begin("__WriteLE16__ - Write value with only high byte set");
  buffer[0] = 0xFFu;
  buffer[1] = 0xFFu;
  __WriteLE16__(buffer, TEST_LE16_HIGH_BYTE);
  unit_assert_equal(buffer[0], 0x00u);
  unit_assert_equal(buffer[1], 0xFFu);
  unit_end();

}


static void test_write_le32(void) {
  Byte_t buffer[4];

  unit_print("--- Section 2.2: __WriteLE32__ Tests ---");

  /* Test 2.2.1: Write zero value */
  unit_begin("__WriteLE32__ - Write zero value");
  buffer[0] = 0xFFu;
  buffer[1] = 0xFFu;
  buffer[2] = 0xFFu;
  buffer[3] = 0xFFu;
  __WriteLE32__(buffer, TEST_LE32_ZERO);
  unit_assert_equal(buffer[0], 0x00u);
  unit_assert_equal(buffer[1], 0x00u);
  unit_assert_equal(buffer[2], 0x00u);
  unit_assert_equal(buffer[3], 0x00u);
  unit_end();

  /* Test 2.2.2: Write one */
  unit_begin("__WriteLE32__ - Write value 0x00000001");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  __WriteLE32__(buffer, TEST_LE32_ONE);
  unit_assert_equal(buffer[0], 0x01u);
  unit_assert_equal(buffer[1], 0x00u);
  unit_assert_equal(buffer[2], 0x00u);
  unit_assert_equal(buffer[3], 0x00u);
  unit_end();

  /* Test 2.2.3: Write maximum value */
  unit_begin("__WriteLE32__ - Write maximum value 0xFFFFFFFF");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  __WriteLE32__(buffer, TEST_LE32_MAX);
  unit_assert_equal(buffer[0], 0xFFu);
  unit_assert_equal(buffer[1], 0xFFu);
  unit_assert_equal(buffer[2], 0xFFu);
  unit_assert_equal(buffer[3], 0xFFu);
  unit_end();

  /* Test 2.2.4: Write pattern 0x12345678 */
  unit_begin("__WriteLE32__ - Write pattern 0x12345678 (little-endian)");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  __WriteLE32__(buffer, TEST_LE32_PATTERN1);
  unit_assert_equal(buffer[0], 0x78u); /* Byte 0 - lowest */
  unit_assert_equal(buffer[1], 0x56u); /* Byte 1 */
  unit_assert_equal(buffer[2], 0x34u); /* Byte 2 */
  unit_assert_equal(buffer[3], 0x12u); /* Byte 3 - highest */
  unit_end();

  /* Test 2.2.5: Write pattern 0xABCDEF01 */
  unit_begin("__WriteLE32__ - Write pattern 0xABCDEF01 (little-endian)");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  __WriteLE32__(buffer, TEST_LE32_PATTERN2);
  unit_assert_equal(buffer[0], 0x01u); /* Byte 0 - lowest */
  unit_assert_equal(buffer[1], 0xEFu); /* Byte 1 */
  unit_assert_equal(buffer[2], 0xCDu); /* Byte 2 */
  unit_assert_equal(buffer[3], 0xABu); /* Byte 3 - highest */
  unit_end();

  /* Test 2.2.6: Write low word only */
  unit_begin("__WriteLE32__ - Write value with only low word set");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  __WriteLE32__(buffer, TEST_LE32_LOW_WORD);
  unit_assert_equal(buffer[0], 0xFFu);
  unit_assert_equal(buffer[1], 0xFFu);
  unit_assert_equal(buffer[2], 0x00u);
  unit_assert_equal(buffer[3], 0x00u);
  unit_end();

  /* Test 2.2.7: Write high word only */
  unit_begin("__WriteLE32__ - Write value with only high word set");
  buffer[0] = 0x00u;
  buffer[1] = 0x00u;
  buffer[2] = 0x00u;
  buffer[3] = 0x00u;
  __WriteLE32__(buffer, TEST_LE32_HIGH_WORD);
  unit_assert_equal(buffer[0], 0x00u);
  unit_assert_equal(buffer[1], 0x00u);
  unit_assert_equal(buffer[2], 0xFFu);
  unit_assert_equal(buffer[3], 0xFFu);
  unit_end();

}


/* ============================================================================
 * SECTION 3: BYTE ORDER CONVERSION - ROUND TRIP TESTS
 * ============================================================================
 */
static void test_byte_order_round_trip(void) {
  Byte_t buffer16[2];
  Byte_t buffer32[4];
  HalfWord_t value16;
  Word_t value32;

  unit_print("--- Section 3: Byte Order Round-Trip Tests ---");

  /* Test 3.1: 16-bit round trip - zero */
  unit_begin("Round-trip 16-bit - Zero value");
  __WriteLE16__(buffer16, TEST_LE16_ZERO);
  value16 = __ReadLE16__(buffer16);
  unit_assert_equal(value16, TEST_LE16_ZERO);
  unit_end();

  /* Test 3.2: 16-bit round trip - maximum */
  unit_begin("Round-trip 16-bit - Maximum value");
  __WriteLE16__(buffer16, TEST_LE16_MAX);
  value16 = __ReadLE16__(buffer16);
  unit_assert_equal(value16, TEST_LE16_MAX);
  unit_end();

  /* Test 3.3: 16-bit round trip - pattern */
  unit_begin("Round-trip 16-bit - Pattern 0x1234");
  __WriteLE16__(buffer16, TEST_LE16_PATTERN1);
  value16 = __ReadLE16__(buffer16);
  unit_assert_equal(value16, TEST_LE16_PATTERN1);
  unit_end();

  /* Test 3.4: 32-bit round trip - zero */
  unit_begin("Round-trip 32-bit - Zero value");
  __WriteLE32__(buffer32, TEST_LE32_ZERO);
  value32 = __ReadLE32__(buffer32);
  unit_assert_equal(value32, TEST_LE32_ZERO);
  unit_end();

  /* Test 3.5: 32-bit round trip - maximum */
  unit_begin("Round-trip 32-bit - Maximum value");
  __WriteLE32__(buffer32, TEST_LE32_MAX);
  value32 = __ReadLE32__(buffer32);
  unit_assert_equal(value32, TEST_LE32_MAX);
  unit_end();

  /* Test 3.6: 32-bit round trip - pattern */
  unit_begin("Round-trip 32-bit - Pattern 0x12345678");
  __WriteLE32__(buffer32, TEST_LE32_PATTERN1);
  value32 = __ReadLE32__(buffer32);
  unit_assert_equal(value32, TEST_LE32_PATTERN1);
  unit_end();
}


/* ============================================================================
 * SECTION 4: BYTE COMPARISON TESTS
 * ============================================================================
 */
static void test_byte_compare_basic(void) {
  const Byte_t pattern1[] = "TESTDATA";
  const Byte_t pattern2[] = "TESTDATA";
  const Byte_t pattern3[] = "TESTDATX";
  const Byte_t pattern4[] = "XESTDATA";

  unit_print("--- Section 4.1: __ByteCompare__ Basic Tests ---");

  /* Test 4.1.1: Identical strings */
  unit_begin("__ByteCompare__ - Identical byte sequences");
  unit_assert_true(__ByteCompare__(pattern1, pattern2, BYTE_CMP_LEN_PATTERN));
  unit_end();

  /* Test 4.1.2: Different at end - the patterns differ only in their last
   * character (index 7), which is the last byte compared */
  unit_begin("__ByteCompare__ - Different byte at end");
  unit_assert_false(__ByteCompare__(pattern1, pattern3, BYTE_CMP_LEN_PATTERN));
  unit_end();

  /* Test 4.1.3: Different at start (index 0) */
  unit_begin("__ByteCompare__ - Different byte at start");
  unit_assert_false(__ByteCompare__(pattern1, pattern4, BYTE_CMP_LEN_PATTERN));
  unit_end();

  /* Test 4.1.4: Partial match - compare only matching portion */
  unit_begin("__ByteCompare__ - Partial match within longer strings");
  /* pattern1 = "TESTDATA", pattern3 = "TESTDATX" - first 7 chars match */
  unit_assert_true(__ByteCompare__(pattern1, pattern3, 7));
  unit_end();

  /* Test 4.1.5: Single byte comparison - equal */
  unit_begin("__ByteCompare__ - Single byte comparison (equal)");
  unit_assert_true(__ByteCompare__(pattern1, pattern2, BYTE_CMP_LEN_ONE));
  unit_end();

  /* Test 4.1.6: Single byte comparison - not equal */
  unit_begin("__ByteCompare__ - Single byte comparison (not equal)");
  unit_assert_false(__ByteCompare__(pattern1, pattern4, BYTE_CMP_LEN_ONE));
  unit_end();
}


static void test_byte_compare_edge_cases(void) {
  const Byte_t zeros[16] = {
    0
  };
  const Byte_t ones[16] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1
  };
  const Byte_t ffs[16] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
  };
  const Byte_t mixed1[16] = {
    0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55,
    0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55
  };
  const Byte_t mixed2[16] = {
    0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55,
    0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55
  };
  Byte_t large1[256];
  Byte_t large2[256];
  Word_t i;

  unit_print("--- Section 4.2: __ByteCompare__ Edge Cases ---");

  /* Test 4.2.1: Zero length comparison */
  unit_begin("__ByteCompare__ - Zero length comparison");
  unit_assert_true(__ByteCompare__(zeros, ones, BYTE_CMP_LEN_ZERO));
  unit_end();

  /* Test 4.2.2: All zeros */
  unit_begin("__ByteCompare__ - All zero bytes");
  unit_assert_true(__ByteCompare__(zeros, zeros, sizeof(zeros)));
  unit_end();

  /* Test 4.2.3: All 0xFF */
  unit_begin("__ByteCompare__ - All 0xFF bytes");
  unit_assert_true(__ByteCompare__(ffs, ffs, sizeof(ffs)));
  unit_end();

  /* Test 4.2.4: Zeros vs 0xFF */
  unit_begin("__ByteCompare__ - All zeros vs all 0xFF");
  unit_assert_false(__ByteCompare__(zeros, ffs, sizeof(zeros)));
  unit_end();

  /* Test 4.2.5: Pattern match */
  unit_begin("__ByteCompare__ - Alternating pattern match");
  unit_assert_true(__ByteCompare__(mixed1, mixed2, sizeof(mixed1)));
  unit_end();

  /* Test 4.2.6: Large comparison */
  unit_begin("__ByteCompare__ - Large byte sequence");
  for(i = 0x0u; i < BYTE_CMP_LEN_LARGE; i++) {
    large1[i] = (Byte_t) (i & 0xFFu);
    large2[i] = (Byte_t) (i & 0xFFu);
  }

  unit_assert_true(__ByteCompare__(large1, large2, BYTE_CMP_LEN_LARGE));
  unit_end();

  /* Test 4.2.7: Large comparison with one difference */
  unit_begin("__ByteCompare__ - Large sequence with one byte different");
  large2[128] ^= 0x01u; /* Flip one bit in middle */
  unit_assert_false(__ByteCompare__(large1, large2, BYTE_CMP_LEN_LARGE));
  unit_end();
}


static void test_byte_compare_null_pointers(void) {
  const Byte_t pattern[] = "TEST";

  unit_print("--- Section 4.3: __ByteCompare__ Reference Test ---");


  /* Test 4.3.4: Valid comparison for reference */
  unit_begin("__ByteCompare__ - Valid parameters (reference test)");
  unit_assert_true(__ByteCompare__(pattern, pattern, sizeof(pattern)));
  unit_end();
}


/* ============================================================================
 * SECTION 5: FAT 8.3 FILENAME CONVERSION TESTS
 * ============================================================================
 */
static void test_convert_to_fat83_basic(void) {
  Byte_t fat83[FAT83_NAME_LENGTH];
  Return_t result;

  unit_print("--- Section 5.1: __ConvertToFAT83__ Basic Tests ---");

  /* Test 5.1.1: Simple filename with extension */
  unit_begin("__ConvertToFAT83__ - Simple filename 'test.txt'");
  result = __ConvertToFAT83__((const Byte_t *) "test.txt", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "TEST    TXT", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.1.2: Filename without extension */
  unit_begin("__ConvertToFAT83__ - Filename without extension 'readme'");
  result = __ConvertToFAT83__((const Byte_t *) "readme", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "README     ", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.1.3: Already uppercase */
  unit_begin("__ConvertToFAT83__ - Already uppercase 'FILE.DAT'");
  result = __ConvertToFAT83__((const Byte_t *) "FILE.DAT", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "FILE    DAT", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.1.4: Lowercase to uppercase conversion */
  unit_begin("__ConvertToFAT83__ - Lowercase 'data.bin'");
  result = __ConvertToFAT83__((const Byte_t *) "data.bin", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "DATA    BIN", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.1.5: Mixed case */
  unit_begin("__ConvertToFAT83__ - Mixed case 'MyFile.Txt'");
  result = __ConvertToFAT83__((const Byte_t *) "MyFile.Txt", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "MYFILE  TXT", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.1.6: Short extension */
  unit_begin("__ConvertToFAT83__ - Short extension 'file.c'");
  result = __ConvertToFAT83__((const Byte_t *) "file.c", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "FILE    C  ", FAT83_NAME_LENGTH));
  unit_end();
}


static void test_convert_to_fat83_edge_cases(void) {
  Byte_t fat83[FAT83_NAME_LENGTH];
  Return_t result;

  unit_print("--- Section 5.2: __ConvertToFAT83__ Edge Cases ---");

  /* Test 5.2.1: Maximum length basename (8 chars) */
  unit_begin("__ConvertToFAT83__ - Maximum basename length 'abcdefgh.txt'");
  result = __ConvertToFAT83__((const Byte_t *) "abcdefgh.txt", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "ABCDEFGHTXT", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.2.2: Maximum length extension (3 chars) */
  unit_begin("__ConvertToFAT83__ - Maximum extension length 'file.abc'");
  result = __ConvertToFAT83__((const Byte_t *) "file.abc", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "FILE    ABC", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.2.3: Basename truncation (more than 8 chars) */
  /* HeliOS has no long file name support, so a name that does not fit 8.3
   * must be refused. Truncating it silently makes "verylongname.txt" and
   * "verylongnameX.txt" the same file. */
  unit_begin("__ConvertToFAT83__ - Basename over 8 chars is refused");
  result = __ConvertToFAT83__((const Byte_t *) "verylongname.txt", fat83);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 5.2.4: Extension over 3 chars ("file.longext" and "file.lonely"
   * would otherwise be the same file) */
  unit_begin("__ConvertToFAT83__ - Extension over 3 chars is refused");
  result = __ConvertToFAT83__((const Byte_t *) "file.longext", fat83);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 5.2.5: Single character filename */
  unit_begin("__ConvertToFAT83__ - Single character 'a.b'");
  result = __ConvertToFAT83__((const Byte_t *) "a.b", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "A       B  ", FAT83_NAME_LENGTH));
  unit_end();

  /* Test 5.2.6: Multiple dots (use last one) */
  /* Test 5.2.6: An 8.3 name has at most one dot. "MY      TXT" would drop
   * "file" (so "my.file.txt" and "my.other.txt" collide) and "MY.FILE TXT"
   * holds a '.', which FAT does not allow in a short name. */
  unit_begin("__ConvertToFAT83__ - Multiple dots 'my.file.txt' refused");
  result = __ConvertToFAT83__((const Byte_t *) "my.file.txt", fat83);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 5.2.7: Dot at start. The base name is empty, which would make
   * DIR_Name[0] a space - not allowed by the FAT specification. */
  unit_begin("__ConvertToFAT83__ - Dot at start '.hidden' refused");
  result = __ConvertToFAT83__((const Byte_t *) ".hidden", fat83);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 5.2.8: Numbers and special chars */
  unit_begin("__ConvertToFAT83__ - Numbers 'file123.456'");
  result = __ConvertToFAT83__((const Byte_t *) "file123.456", fat83);
  unit_assert_ok(result);
  unit_assert_true(__ByteCompare__(fat83, (const Byte_t *) "FILE123 456", FAT83_NAME_LENGTH));
  unit_end();
}


static void test_convert_to_fat83_null_pointers(void) {
  Byte_t fat83[FAT83_NAME_LENGTH];
  Return_t result;

  unit_print("--- Section 5.3: __ConvertToFAT83__ Null Pointer Tests ---");

  /* Test 5.3.1: Null input path */
  unit_begin("__ConvertToFAT83__ - Null input path parameter");
  result = __ConvertToFAT83__(null, fat83);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 5.3.2: Null output buffer */
  unit_begin("__ConvertToFAT83__ - Null output buffer parameter");
  result = __ConvertToFAT83__((const Byte_t *) "test.txt", null);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 5.3.3: Both parameters null */
  unit_begin("__ConvertToFAT83__ - Both parameters null");
  result = __ConvertToFAT83__(null, null);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 5.3.4: Valid parameters for reference */
  unit_begin("__ConvertToFAT83__ - Valid parameters (reference test)");
  result = __ConvertToFAT83__((const Byte_t *) "valid.txt", fat83);
  unit_assert_ok(result);
  unit_end();
}


/* ============================================================================
 * SECTION 6: CLUSTER TO SECTOR CONVERSION TESTS
 * ============================================================================
 */
static void test_cluster_to_sector_basic(void) {
  Volume_t vol;
  Word_t sector;
  Word_t testCluster;
  Word_t expectedSector;

  unit_print("--- Section 6.1: __ClusterToSector__ Basic Tests ---");

  /* Setup test volume configuration */
  vol.bytesPerSector = TEST_BYTES_PER_SECTOR;
  vol.sectorsPerCluster = TEST_SECTORS_PER_CLUSTER_8;
  vol.reservedSectors = TEST_RESERVED_SECTORS;
  vol.numFATs = TEST_NUM_FATS;
  vol.sectorsPerFAT = TEST_SECTORS_PER_FAT;
  vol.dataStartSector = vol.reservedSectors + (vol.numFATs * vol.sectorsPerFAT);

  /* Test 6.1.1: First data cluster (cluster 2) */
  unit_begin("__ClusterToSector__ - First data cluster (2)");
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_FIRST_DATA);
  unit_assert_equal(sector, vol.dataStartSector);
  unit_end();

  /* Test 6.1.2: Cluster 3 */
  unit_begin("__ClusterToSector__ - Cluster 3");
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_THIRD);
  unit_assert_equal(sector, vol.dataStartSector + TEST_SECTORS_PER_CLUSTER_8);
  unit_end();

  /* Test 6.1.3: Cluster 10 */
  unit_begin("__ClusterToSector__ - Cluster 10");
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_TENTH);
  unit_assert_equal(sector, vol.dataStartSector + (8 * TEST_SECTORS_PER_CLUSTER_8));
  unit_end();

  /* Test 6.1.4: Cluster 100 */
  unit_begin("__ClusterToSector__ - Cluster 100");
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_HUNDREDTH);
  unit_assert_equal(sector, vol.dataStartSector + (98 * TEST_SECTORS_PER_CLUSTER_8));
  unit_end();

  /* Test 6.1.5: Verify formula - dataStartSector + ((cluster - 2) * sectorsPerCluster) */
  unit_begin("__ClusterToSector__ - Verify calculation formula");
  testCluster = 50;
  expectedSector = vol.dataStartSector + ((testCluster - 2) * vol.sectorsPerCluster);
  sector = __ClusterToSector__(&vol, testCluster);
  unit_assert_equal(sector, expectedSector);
  unit_end();
}


static void test_cluster_to_sector_configurations(void) {
  Volume_t vol;
  Word_t sector;

  unit_print("--- Section 6.2: __ClusterToSector__ Different Configurations ---");

  /* Base setup */
  vol.bytesPerSector = TEST_BYTES_PER_SECTOR;
  vol.reservedSectors = TEST_RESERVED_SECTORS;
  vol.numFATs = TEST_NUM_FATS;
  vol.sectorsPerFAT = TEST_SECTORS_PER_FAT;

  /* Test 6.2.1: Configuration with 1 sector per cluster */
  unit_begin("__ClusterToSector__ - 1 sector per cluster");
  vol.sectorsPerCluster = TEST_SECTORS_PER_CLUSTER_1;
  vol.dataStartSector = vol.reservedSectors + (vol.numFATs * vol.sectorsPerFAT);
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_TENTH);
  unit_assert_equal(sector, vol.dataStartSector + 8); /* (10 - 2) * 1 */
  unit_end();

  /* Test 6.2.2: Configuration with 4 sectors per cluster */
  unit_begin("__ClusterToSector__ - 4 sectors per cluster");
  vol.sectorsPerCluster = TEST_SECTORS_PER_CLUSTER_4;
  vol.dataStartSector = vol.reservedSectors + (vol.numFATs * vol.sectorsPerFAT);
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_TENTH);
  unit_assert_equal(sector, vol.dataStartSector + 32); /* (10 - 2) * 4 */
  unit_end();

  /* Test 6.2.3: Configuration with 8 sectors per cluster */
  unit_begin("__ClusterToSector__ - 8 sectors per cluster");
  vol.sectorsPerCluster = TEST_SECTORS_PER_CLUSTER_8;
  vol.dataStartSector = vol.reservedSectors + (vol.numFATs * vol.sectorsPerFAT);
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_TENTH);
  unit_assert_equal(sector, vol.dataStartSector + 64); /* (10 - 2) * 8 */
  unit_end();

  /* Test 6.2.4: Configuration with 64 sectors per cluster */
  unit_begin("__ClusterToSector__ - 64 sectors per cluster");
  vol.sectorsPerCluster = TEST_SECTORS_PER_CLUSTER_64;
  vol.dataStartSector = vol.reservedSectors + (vol.numFATs * vol.sectorsPerFAT);
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_TENTH);
  unit_assert_equal(sector, vol.dataStartSector + 512); /* (10 - 2) * 64 */
  unit_end();

  /* Test 6.2.5: Different data start sector */
  unit_begin("__ClusterToSector__ - Different data start sector");
  vol.sectorsPerCluster = TEST_SECTORS_PER_CLUSTER_8;
  vol.reservedSectors = 64; /* Different reserved sectors */
  vol.dataStartSector = vol.reservedSectors + (vol.numFATs * vol.sectorsPerFAT);
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_FIRST_DATA);
  unit_assert_equal(sector, vol.dataStartSector);
  unit_end();
}


static void test_cluster_to_sector_null_pointer(void) {
  Volume_t vol;
  Word_t sector;

  unit_print("--- Section 6.3: __ClusterToSector__ Reference Test ---");


  /* Test 6.3.2: Valid volume for reference */
  unit_begin("__ClusterToSector__ - Valid volume pointer (reference test)");
  vol.sectorsPerCluster = TEST_SECTORS_PER_CLUSTER_8;
  vol.dataStartSector = 544; /* 32 + (2 * 256) */
  sector = __ClusterToSector__(&vol, TEST_CLUSTER_FIRST_DATA);
  unit_assert_equal(sector, 544);
  unit_end();
}


/* ============================================================================
 * SECTION 7: MOUNT STATE MANAGEMENT TESTS
 * ============================================================================
 */
static void test_mount_state_basic(void) {
  Base_t isMounted;
  Return_t result;

  unit_print("--- Section 7.1: Mount State Management Basic Tests ---");

  /* Clear state before tests */
  __FSStateClear__();

  /* Test 7.1.1: Check unmounted device */
  unit_begin("Mount State - Check unmounted device");
  isMounted = __IsDeviceMounted__(TEST_DEVICE_UID_1);
  unit_assert_false(isMounted);
  unit_end();

  /* Test 7.1.2: Add device to mounted list */
  unit_begin("Mount State - Add device to mounted list");
  result = __AddMountedDevice__(TEST_DEVICE_UID_1);
  unit_assert_ok(result);
  unit_end();

  /* Test 7.1.3: Verify device is now mounted */
  unit_begin("Mount State - Verify device is mounted after add");
  isMounted = __IsDeviceMounted__(TEST_DEVICE_UID_1);
  unit_assert_true(isMounted);
  unit_end();

  /* Test 7.1.4: Check different device still unmounted */
  unit_begin("Mount State - Check different device still unmounted");
  isMounted = __IsDeviceMounted__(TEST_DEVICE_UID_2);
  unit_assert_false(isMounted);
  unit_end();

  /* Test 7.1.5: Remove mounted device */
  unit_begin("Mount State - Remove mounted device");
  result = __RemoveMountedDevice__(TEST_DEVICE_UID_1);
  unit_assert_ok(result);
  unit_end();

  /* Test 7.1.6: Verify device is no longer mounted */
  unit_begin("Mount State - Verify device unmounted after remove");
  isMounted = __IsDeviceMounted__(TEST_DEVICE_UID_1);
  unit_assert_false(isMounted);
  unit_end();

  /* Test 7.1.7: Remove non-existent device */
  unit_begin("Mount State - Remove non-existent device returns error");
  result = __RemoveMountedDevice__(TEST_DEVICE_UID_INVALID);
  unit_assert_not_ok(result);
  unit_end();

  /* Cleanup */
  __FSStateClear__();
}


static void test_mount_state_multiple_devices(void) {
  Return_t result;

  unit_print("--- Section 7.2: Mount State Multiple Devices ---");

  /* Clear state before tests */
  __FSStateClear__();

  /* Test 7.2.1: Add multiple devices */
  unit_begin("Mount State - Add three devices");
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_1));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_2));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_3));
  unit_end();

  /* Test 7.2.2: Verify all three are mounted */
  unit_begin("Mount State - Verify all three devices mounted");
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_2));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_3));
  unit_end();

  /* Test 7.2.3: Remove middle device */
  unit_begin("Mount State - Remove middle device from list");
  result = __RemoveMountedDevice__(TEST_DEVICE_UID_2);
  unit_assert_ok(result);
  unit_end();

  /* Test 7.2.4: Verify only middle device removed */
  unit_begin("Mount State - Verify only removed device is unmounted");
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_2));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_3));
  unit_end();

  /* Test 7.2.5: Remove first device */
  unit_begin("Mount State - Remove first device");
  result = __RemoveMountedDevice__(TEST_DEVICE_UID_1);
  unit_assert_ok(result);
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_3));
  unit_end();

  /* Test 7.2.6: Remove last remaining device */
  unit_begin("Mount State - Remove last device");
  result = __RemoveMountedDevice__(TEST_DEVICE_UID_3);
  unit_assert_ok(result);
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_3));
  unit_end();

  /* Cleanup */
  __FSStateClear__();
}


static void test_mount_state_edge_cases(void) {
  Return_t result;

  unit_print("--- Section 7.3: Mount State Edge Cases ---");

  /* Clear state before tests */
  __FSStateClear__();

  /* Test 7.3.1: Add same device twice */
  unit_begin("Mount State - Add same device twice");
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_1));
  /* A device is either mounted or not: the second add may be refused or be a
   * no-op, but one removal must leave the device unmounted. */
  result = __AddMountedDevice__(TEST_DEVICE_UID_1);
  (void) result;
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_assert_ok(__RemoveMountedDevice__(TEST_DEVICE_UID_1));
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_end();

  /* Cleanup and restart */
  __FSStateClear__();

  /* Test 7.3.2: Fill to maximum capacity (MAX_MOUNTED_VOLUMES = 8) */
  unit_begin("Mount State - Fill to maximum capacity");
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_1));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_2));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_3));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_4));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_5));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_6));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_7));
  unit_assert_ok(__AddMountedDevice__(TEST_DEVICE_UID_8));
  unit_end();

  /* Test 7.3.3: Try to add beyond maximum */
  unit_begin("Mount State - Attempt to exceed maximum capacity");
  result = __AddMountedDevice__(0x9000u); /* 9th device */
  unit_assert_not_ok(result); /* Should fail - array full */
  unit_end();

  /* Test 7.3.4: Verify all 8 devices still mounted */
  unit_begin("Mount State - Verify all 8 devices still mounted");
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_2));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_3));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_4));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_5));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_6));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_7));
  unit_assert_true(__IsDeviceMounted__(TEST_DEVICE_UID_8));
  unit_end();

  /* Test 7.3.5: Remove all and verify cleanup */
  unit_begin("Mount State - Remove all devices and verify cleanup");
  __RemoveMountedDevice__(TEST_DEVICE_UID_1);
  __RemoveMountedDevice__(TEST_DEVICE_UID_2);
  __RemoveMountedDevice__(TEST_DEVICE_UID_3);
  __RemoveMountedDevice__(TEST_DEVICE_UID_4);
  __RemoveMountedDevice__(TEST_DEVICE_UID_5);
  __RemoveMountedDevice__(TEST_DEVICE_UID_6);
  __RemoveMountedDevice__(TEST_DEVICE_UID_7);
  __RemoveMountedDevice__(TEST_DEVICE_UID_8);
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_8));
  unit_end();

  /* Test 7.3.6: State clear functionality */
  unit_begin("Mount State - State clear resets all mounts");
  __AddMountedDevice__(TEST_DEVICE_UID_1);
  __AddMountedDevice__(TEST_DEVICE_UID_2);
  __FSStateClear__();
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_1));
  unit_assert_false(__IsDeviceMounted__(TEST_DEVICE_UID_2));
  unit_end();

  /* Final cleanup */
  __FSStateClear__();
}


/* ============================================================================
 * SECTION 8: HELPERS FOR THE FORMAT, VOLUME INFO AND HANDLE TESTS
 * ============================================================================
 */
/* Clean kernel, RAM disk and BLOCKDEV registered, BLOCKDEV pointed at the RAM
 * disk with a block size and a block count */
static Base_t test_devices(Word_t blockSize_, Word_t blocks_) {
  BlockDeviceConfig_t *cfg = null;
  Size_t size = sizeof(BlockDeviceConfig_t);
  Base_t ok = false;


  reset();

  if(OK(xDeviceRegisterDevice(RAMDISK0_self_register)) && OK(xDeviceInitDevice(TEST_RAMDISK_UID)) && OK(xDeviceRegisterDevice(BLOCKDEV_self_register)) &&
    OK(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID)) && OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(BlockDeviceConfig_t)))) {
    cfg->command = BLOCK_CMD_CONFIG;
    cfg->ioDriverUID = TEST_RAMDISK_UID;
    cfg->protocol = BLOCK_PROTOCOL_RAW;
    cfg->blockSize = (HalfWord_t) blockSize_;
    cfg->totalBlocks = blocks_;

    if(OK(xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) cfg))) {
      ok = true;
    }

    (void) xMemFree((Addr_t *) cfg);
  }

  return(ok);
}


/* FNV-1a over every block of the RAM disk, read through BLOCKDEV with
 * 512-byte blocks */
static Word_t test_disk_hash(void) {
  BlockDeviceCommand_t cmd;
  Size_t size = 0u;
  Byte_t *data = null;
  Word_t h = 2166136261u;
  Word_t b = 0u;
  Word_t i = 0u;


  for(b = 0u; b < TEST_DEVICE_BLOCKS; b++) {
    memset(&cmd, 0, sizeof(cmd));
    cmd.command = BLOCK_CMD_SET_ADDRESS;
    cmd.blockNumber = b;
    cmd.blockCount = 0x1u;
    cmd.transferMode = BLOCK_IO_MODE_BLOCKING;
    size = sizeof(BlockDeviceCommand_t);

    if(ERROR(xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) &cmd))) {
      return(0u);
    }

    size = TEST_SECTOR_BYTES;
    data = null;

    if(ERROR(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data)) || (null == data)) {
      return(0u);
    }

    for(i = 0u; i < size; i++) {
      h ^= data[i];
      h *= 16777619u;
    }

    (void) xMemFree((Addr_t *) data);
  }

  return(h);
}


static Word_t test_kernel_free(void) {
  MemoryRegionStats_t *stats = null;
  Word_t v = 0u;


  if(OK(xMemGetKernelStats(&stats)) && (null != stats)) {
    v = stats->availableSpaceInBytes;
    (void) xMemFree((Addr_t *) stats);
  }

  return(v);
}


/* The geometry xFSFormat() lays out from config.h */
static void test_format_defaults(FATFormat_t *format_) {
  format_->totalSectors = CONFIG_FAT_DEFAULT_TOTAL_SECTORS;
  format_->bytesPerSector = CONFIG_FS_FORMAT_BYTES_PER_SECTOR;
  format_->sectorsPerCluster = CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER;
  format_->reservedSectors = CONFIG_FS_FORMAT_RESERVED_SECTORS;
  format_->numFATs = CONFIG_FS_FORMAT_NUM_FATS;
  format_->sectorsPerFAT = CONFIG_FS_FORMAT_SECTORS_PER_FAT;
  format_->rootCluster = CONFIG_FS_FORMAT_ROOT_CLUSTER;
  format_->volumeID = CONFIG_FAT_DEFAULT_VOLUME_ID;
}


/* ============================================================================
 * SECTION 9: __FormatCheck__ - THE CONFIG_FS_FORMAT_* SETTINGS xFSFormat()
 * ACCEPTS
 * ============================================================================
 */
static void test_format_check_case(const char *name_, Word_t bytesPerSector_, Word_t sectorsPerCluster_, Word_t reservedSectors_, Word_t numFATs_,
  int expect_) {
  FATFormat_t format;


  test_format_defaults(&format);
  format.bytesPerSector = bytesPerSector_;
  format.sectorsPerCluster = sectorsPerCluster_;
  format.reservedSectors = reservedSectors_;
  format.numFATs = numFATs_;
  unit_begin(name_);

  if(TEST_ACCEPT == expect_) {
    unit_assert_ok(__FormatCheck__(&format));
  } else {
    unit_assert_not_ok(__FormatCheck__(&format));
  }

  unit_end();
}


static void test_format_check(void) {
  unit_print("--- Section 9: __FormatCheck__ Tests ---");

  unit_begin("__FormatCheck__ - Rejects null");
  unit_assert_not_ok(__FormatCheck__(null));
  unit_end();

  test_format_check_case("__FormatCheck__ - Accepts the config.h defaults", CONFIG_FS_FORMAT_BYTES_PER_SECTOR, CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER,
    CONFIG_FS_FORMAT_RESERVED_SECTORS, CONFIG_FS_FORMAT_NUM_FATS, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Rejects a 0-byte sector", 0u, 8u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects a 256-byte sector", 256u, 8u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects a 768-byte sector", 768u, 8u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects an 8192-byte sector", 8192u, 1u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects a 512-byte sector plus 65536", 0x10200u, 1u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Accepts a 4096-byte sector", 4096u, 8u, 32u, 2u, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Rejects 0 sectors per cluster", 512u, 0u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 3 sectors per cluster", 512u, 3u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 256 sectors per cluster", 512u, 0x100u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 257 sectors per cluster", 512u, 0x101u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Accepts 1 sector per cluster", 512u, 1u, 32u, 2u, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Accepts 32 KiB clusters of 512-byte sectors", 512u, 64u, 32u, 2u, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Accepts 32 KiB clusters of 4096-byte sectors", 4096u, 8u, 32u, 2u, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Rejects 64 KiB clusters of 512-byte sectors", 512u, 128u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 64 KiB clusters of 4096-byte sectors", 4096u, 16u, 32u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 0 reserved sectors", 512u, 8u, 0u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 1 reserved sector", 512u, 8u, 1u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 7 reserved sectors", 512u, 8u, 7u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Accepts 8 reserved sectors", 512u, 8u, 8u, 2u, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Accepts 65535 reserved sectors", 512u, 8u, 0xFFFFu, 2u, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Rejects 65536 reserved sectors", 512u, 8u, 0x10000u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 32 reserved sectors plus 65536", 512u, 8u, 0x10020u, 2u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 0 FATs", 512u, 8u, 32u, 0u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Accepts 1 FAT", 512u, 8u, 32u, 1u, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Accepts 255 FATs", 512u, 8u, 32u, 0xFFu, TEST_ACCEPT);
  test_format_check_case("__FormatCheck__ - Rejects 256 FATs", 512u, 8u, 32u, 0x100u, TEST_REFUSE);
  test_format_check_case("__FormatCheck__ - Rejects 2 FATs plus 256", 512u, 8u, 32u, 0x102u, TEST_REFUSE);
}


/* ============================================================================
 * SECTION 10: __FormatVolume__ - REFUSALS WRITE NOTHING
 * ============================================================================
 */
#define TEST_FMT_NULL_LABEL 0
#define TEST_FMT_SPC_ZERO 1
#define TEST_FMT_SPC_THREE 2
#define TEST_FMT_CLUSTER_64K 3
#define TEST_FMT_RESERVED_SEVEN 4
#define TEST_FMT_FATS_ZERO 5
#define TEST_FMT_FATS_WRAP 6
#define TEST_FMT_SPF_ZERO 7
#define TEST_FMT_SPF_SMALL 8
#define TEST_FMT_SPF_LARGE 9
#define TEST_FMT_ROOT_ZERO 10
#define TEST_FMT_ROOT_ONE 11
#define TEST_FMT_ROOT_PAST_END 12
#define TEST_FMT_TOTAL_RESERVED 13
#define TEST_FMT_DEVICE_SHORT 14
#define TEST_FMT_DEVICE_BLOCK_SIZE 15


static void test_format_refused(int which_, const char *name_) {
  FATFormat_t format;
  const Byte_t *label = TEST_LABEL;
  Word_t h0 = 0u;
  Word_t k0 = 0u;


  test_format_defaults(&format);

  switch(which_) {
    case TEST_FMT_NULL_LABEL:
      label = null;
      break;

    case TEST_FMT_SPC_ZERO:
      format.sectorsPerCluster = 0u;
      break;

    case TEST_FMT_SPC_THREE:
      format.sectorsPerCluster = 3u;
      break;

    case TEST_FMT_CLUSTER_64K:
      format.sectorsPerCluster = 128u;
      format.sectorsPerFAT = 2u;
      break;

    case TEST_FMT_RESERVED_SEVEN:
      format.reservedSectors = 7u;
      break;

    case TEST_FMT_FATS_ZERO:
      format.numFATs = 0u;
      break;

    case TEST_FMT_FATS_WRAP:
      format.numFATs = 0x102u;
      break;

    case TEST_FMT_SPF_ZERO:
      format.sectorsPerFAT = 0u;
      break;

    case TEST_FMT_SPF_SMALL:
      /* (2048 - 32 - 2) / 8 = 251 clusters need two FAT sectors */
      format.sectorsPerFAT = 1u;
      break;

    case TEST_FMT_SPF_LARGE:
      /* Two FATs would not leave room for one cluster */
      format.sectorsPerFAT = 1100u;
      break;

    case TEST_FMT_ROOT_ZERO:
      format.rootCluster = 0u;
      break;

    case TEST_FMT_ROOT_ONE:
      format.rootCluster = 1u;
      break;

    case TEST_FMT_ROOT_PAST_END:
      /* Clusters are numbered 2 to clusterCount + 1 */
      format.rootCluster = ((CONFIG_FAT_DEFAULT_TOTAL_SECTORS - CONFIG_FS_FORMAT_RESERVED_SECTORS - (CONFIG_FS_FORMAT_NUM_FATS *
        CONFIG_FS_FORMAT_SECTORS_PER_FAT)) / CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER) + 2u;
      break;

    case TEST_FMT_TOTAL_RESERVED:
      format.totalSectors = CONFIG_FS_FORMAT_RESERVED_SECTORS;
      break;

    case TEST_FMT_DEVICE_SHORT:
      format.totalSectors = TEST_DEVICE_BLOCKS + 1u;
      break;

    default:
      /* 1024-byte sectors on a device of 512-byte blocks */
      format.bytesPerSector = 1024u;
      format.totalSectors = TEST_DEVICE_BLOCKS / 2u;
      break;
  }

  unit_begin(name_);
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  h0 = test_disk_hash();
  k0 = test_kernel_free();
  unit_assert_not_ok(__FormatVolume__(&format, label));
  unit_assert_equal(test_kernel_free(), k0);
  unit_assert_equal(test_disk_hash(), h0);
  unit_end();
}


static void test_format_volume(void) {
  FATFormat_t format;
  Volume_t *vol = null;
  VolumeInfo_t *info = null;
  Word_t h0 = 0u;
  Word_t k0 = 0u;


  unit_print("--- Section 10: __FormatVolume__ Tests ---");

  unit_begin("__FormatVolume__ - Rejects a null format");
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  h0 = test_disk_hash();
  unit_assert_not_ok(__FormatVolume__(null, TEST_LABEL));
  unit_assert_equal(test_disk_hash(), h0);
  unit_end();

  test_format_refused(TEST_FMT_NULL_LABEL, "__FormatVolume__ - Rejects a null label, writes nothing");
  test_format_refused(TEST_FMT_SPC_ZERO, "__FormatVolume__ - Rejects 0 sectors per cluster, writes nothing");
  test_format_refused(TEST_FMT_SPC_THREE, "__FormatVolume__ - Rejects 3 sectors per cluster, writes nothing");
  test_format_refused(TEST_FMT_CLUSTER_64K, "__FormatVolume__ - Rejects 64 KiB clusters, writes nothing");
  test_format_refused(TEST_FMT_RESERVED_SEVEN, "__FormatVolume__ - Rejects 7 reserved sectors, writes nothing");
  test_format_refused(TEST_FMT_FATS_ZERO, "__FormatVolume__ - Rejects 0 FATs, writes nothing");
  test_format_refused(TEST_FMT_FATS_WRAP, "__FormatVolume__ - Rejects a FAT count that wraps a byte, writes nothing");
  test_format_refused(TEST_FMT_SPF_ZERO, "__FormatVolume__ - Rejects 0 sectors per FAT, writes nothing");
  test_format_refused(TEST_FMT_SPF_SMALL, "__FormatVolume__ - Rejects a FAT too small for the clusters, writes nothing");
  test_format_refused(TEST_FMT_SPF_LARGE, "__FormatVolume__ - Rejects FATs that fill the volume, writes nothing");
  test_format_refused(TEST_FMT_ROOT_ZERO, "__FormatVolume__ - Rejects root cluster 0, writes nothing");
  test_format_refused(TEST_FMT_ROOT_ONE, "__FormatVolume__ - Rejects root cluster 1, writes nothing");
  test_format_refused(TEST_FMT_ROOT_PAST_END, "__FormatVolume__ - Rejects a root cluster past the end, writes nothing");
  test_format_refused(TEST_FMT_TOTAL_RESERVED, "__FormatVolume__ - Rejects a volume of only reserved sectors, writes nothing");
  test_format_refused(TEST_FMT_DEVICE_SHORT, "__FormatVolume__ - Rejects a volume larger than the device, writes nothing");
  test_format_refused(TEST_FMT_DEVICE_BLOCK_SIZE, "__FormatVolume__ - Rejects sectors that are not the device's blocks, writes nothing");

  unit_begin("__FormatVolume__ - Rejects a mounted device, writes nothing");
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  test_format_defaults(&format);
  unit_assert_ok(__FormatVolume__(&format, TEST_LABEL));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  h0 = test_disk_hash();
  k0 = test_kernel_free();
  unit_assert_not_ok(__FormatVolume__(&format, TEST_LABEL));
  unit_assert_equal(test_kernel_free(), k0);
  unit_assert_equal(test_disk_hash(), h0);
  unit_assert_ok(xFSUnmount(vol));
  unit_end();

  /* (2048 - 32 - 2 * 8) / 2 = 1000 clusters, which need 8 FAT sectors */
  unit_begin("__FormatVolume__ - Formats a geometry other than the defaults");
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  test_format_defaults(&format);
  format.sectorsPerCluster = 2u;
  format.sectorsPerFAT = 8u;
  k0 = test_kernel_free();
  unit_assert_ok(__FormatVolume__(&format, TEST_LABEL));
  unit_assert_equal(test_kernel_free(), k0);
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  info = null;
  unit_assert_ok(xFSGetVolumeInfo(vol, &info));
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->sectorsPerCluster, 2u);
    unit_assert_equal(info->totalClusters, 1000u);
    unit_assert_equal(info->freeClusters, 999u);
    (void) xMemFree((Addr_t *) info);
  }

  unit_assert_ok(xFSUnmount(vol));
  unit_end();

  unit_begin("__FormatVolume__ - Formats a volume exactly the size of the device");
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  test_format_defaults(&format);
  format.totalSectors = TEST_DEVICE_BLOCKS;
  unit_assert_ok(__FormatVolume__(&format, TEST_LABEL));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_ok(xFSUnmount(vol));
  unit_end();
}


/* ============================================================================
 * SECTION 11: __FillVolumeInfo__ - BYTE COUNTS OF ANY FAT32 VOLUME
 * ============================================================================
 */
static void test_fill_volume_info(void) {
  Volume_t vol;
  VolumeInfo_t info;
  Byte_t sector[TEST_SECTOR_BYTES];


  unit_print("--- Section 11: __FillVolumeInfo__ Tests ---");

  memset(&vol, 0, sizeof(vol));
  vol.valid = OBJECT_VALID;
  vol.bytesPerSector = 512u;
  vol.sectorsPerCluster = 64u;

  unit_begin("__FillVolumeInfo__ - Rejects null and invalid arguments");
  unit_assert_not_ok(__FillVolumeInfo__(null, 0u, &info));
  unit_assert_not_ok(__FillVolumeInfo__(&vol, 0u, null));
  vol.valid = OBJECT_INVALID;
  unit_assert_not_ok(__FillVolumeInfo__(&vol, 0u, &info));
  vol.valid = OBJECT_VALID;
  vol.sectorsPerCluster = 0u;
  unit_assert_not_ok(__FillVolumeInfo__(&vol, 0u, &info));
  vol.sectorsPerCluster = 64u;
  vol.bytesPerSector = 0u;
  unit_assert_not_ok(__FillVolumeInfo__(&vol, 0u, &info));
  vol.bytesPerSector = 512u;
  unit_end();

  /* 131071 clusters of 32 KiB are 0xFFFF8000 bytes: the largest exact count */
  unit_begin("__FillVolumeInfo__ - Exact byte counts just under 4 GiB");
  vol.clusterCount = 131071u;
  memset(&info, 0, sizeof(info));
  unit_assert_ok(__FillVolumeInfo__(&vol, 131071u, &info));
  unit_assert_equal(info.bytesPerCluster, 32768u);
  unit_assert_equal(info.totalClusters, 131071u);
  unit_assert_equal(info.freeClusters, 131071u);
  unit_assert_equal(info.totalBytes, 0xFFFF8000u);
  unit_assert_equal(info.freeBytes, 0xFFFF8000u);
  unit_end();

  /* 131072 clusters of 32 KiB are exactly 4 GiB, one more than a Word_t */
  unit_begin("__FillVolumeInfo__ - Byte counts of 4 GiB saturate");
  vol.clusterCount = 131072u;
  memset(&info, 0, sizeof(info));
  unit_assert_ok(__FillVolumeInfo__(&vol, 131072u, &info));
  unit_assert_equal(info.totalClusters, 131072u);
  unit_assert_equal(info.freeClusters, 131072u);
  unit_assert_equal(info.totalBytes, TEST_WORD_MAX);
  unit_assert_equal(info.freeBytes, TEST_WORD_MAX);
  unit_end();

  unit_begin("__FillVolumeInfo__ - Free bytes stay exact on a saturated volume");
  vol.clusterCount = 200000u;
  memset(&info, 0, sizeof(info));
  unit_assert_ok(__FillVolumeInfo__(&vol, 100u, &info));
  unit_assert_equal(info.totalBytes, TEST_WORD_MAX);
  unit_assert_equal(info.freeBytes, 100u * 32768u);
  unit_assert_ok(__FillVolumeInfo__(&vol, 0u, &info));
  unit_assert_equal(info.freeBytes, 0u);
  unit_end();

  /* A 2 TiB volume: 512-byte sectors, 32 KiB clusters, TotSec32 0xFFFFFFFF,
   * 32 reserved sectors, two FATs of 524288 sectors */
  unit_begin("__FillVolumeInfo__ - Exact cluster counts of a 2 TiB volume");
  memset(sector, 0, sizeof(sector));
  __WriteLE16__(&sector[11], 512u);
  sector[13] = 64u;
  __WriteLE16__(&sector[14], 32u);
  sector[16] = 2u;
  __WriteLE32__(&sector[32], TEST_WORD_MAX);
  __WriteLE32__(&sector[36], 524288u);
  __WriteLE32__(&sector[44], 2u);
  sector[510] = 0x55u;
  sector[511] = 0xAAu;
  memset(&vol, 0, sizeof(vol));
  vol.valid = OBJECT_VALID;
  unit_assert_ok(__ParseBootSector__(&vol, sector));
  unit_assert_equal(vol.clusterCount, (TEST_WORD_MAX - 32u - (2u * 524288u)) / 64u);
  memset(&info, 0, sizeof(info));
  unit_assert_ok(__FillVolumeInfo__(&vol, vol.clusterCount - 1u, &info));
  unit_assert_equal(info.totalClusters, 67092479u);
  unit_assert_equal(info.freeClusters, 67092478u);
  unit_assert_equal(info.bytesPerCluster, 32768u);
  unit_assert_equal(info.totalBytes, TEST_WORD_MAX);
  unit_assert_equal(info.freeBytes, TEST_WORD_MAX);
  unit_assert_equal(info.totalClusters * (info.bytesPerCluster / 1024u), 2146959328u);
  unit_end();
}


/* ============================================================================
 * SECTION 12: FATDeviceInfo_t MATCHES BLOCKDEV's BlockDeviceInfo_t
 * ============================================================================
 */
static void test_device_info_layout(void) {
  unit_print("--- Section 12: FATDeviceInfo_t Layout Tests ---");

  unit_begin("FATDeviceInfo_t - Same size and offsets as BlockDeviceInfo_t");
  unit_assert_equal(sizeof(FATDeviceInfo_t), sizeof(BlockDeviceInfo_t));
  unit_assert_equal(offsetof(FATDeviceInfo_t, command), offsetof(BlockDeviceInfo_t, command));
  unit_assert_equal(offsetof(FATDeviceInfo_t, blockSize), offsetof(BlockDeviceInfo_t, blockSize));
  unit_assert_equal(offsetof(FATDeviceInfo_t, totalBlocks), offsetof(BlockDeviceInfo_t, totalBlocks));
  unit_assert_equal(offsetof(FATDeviceInfo_t, totalBytes), offsetof(BlockDeviceInfo_t, totalBytes));
  unit_assert_equal(offsetof(FATDeviceInfo_t, protocol), offsetof(BlockDeviceInfo_t, protocol));
  unit_assert_equal(offsetof(FATDeviceInfo_t, isWriteProtected), offsetof(BlockDeviceInfo_t, isWriteProtected));
  unit_assert_equal(offsetof(FATDeviceInfo_t, isInitialized), offsetof(BlockDeviceInfo_t, isInitialized));
  unit_end();

  unit_begin("__DeviceHoldsVolume__ - Compares with the device's blocks");
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  unit_assert_ok(__DeviceHoldsVolume__(CONFIG_FS_BLOCK_DEVICE_UID, TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  unit_assert_ok(__DeviceHoldsVolume__(CONFIG_FS_BLOCK_DEVICE_UID, TEST_SECTOR_BYTES, 1u));
  unit_assert_not_ok(__DeviceHoldsVolume__(CONFIG_FS_BLOCK_DEVICE_UID, TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS + 1u));
  unit_assert_not_ok(__DeviceHoldsVolume__(CONFIG_FS_BLOCK_DEVICE_UID, 2u * TEST_SECTOR_BYTES, 1u));
  unit_assert_not_ok(__DeviceHoldsVolume__(CONFIG_FS_BLOCK_DEVICE_UID, TEST_SECTOR_BYTES / 2u, 1u));
  unit_assert_not_ok(__DeviceHoldsVolume__(TEST_DEVICE_UID_INVALID, TEST_SECTOR_BYTES, 1u));
  unit_end();
}


/* ============================================================================
 * SECTION 13: HANDLE CHECKS - A STALE HANDLE WHOSE MEMORY NOW HOLDS ANOTHER
 * OBJECT
 * ============================================================================
 */
#define TEST_STALE_EXISTS 0
#define TEST_STALE_DIROPEN 1
#define TEST_STALE_UNMOUNT 2


/* The memory of an unmounted Volume_t now holds an open File_t. A block
 * holds the volume's old place while the second volume is mounted, so that
 * the file opened next is allocated there; the address check makes sure it
 * was. The file's position, 100, lies where a Volume_t keeps its mounted
 * flag. */
static void test_stale_volume_reused(int which_, const char *name_) {
  Volume_t *v1 = null;
  Volume_t *v2 = null;
  File_t *f = null;
  Dir_t *d = null;
  Addr_t *plug = null;
  Byte_t data[100];
  Base_t exists = false;
  Word_t pos = 0u;
  Word_t h0 = 0u;
  Word_t k0 = 0u;
  Return_t r = ReturnOK;


  unit_begin(name_);
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  unit_assert_ok(xFSFormat(TEST_LABEL));
  unit_assert_ok(xFSMount(&v1));
  unit_assert_ok(xFSUnmount(v1));
  unit_assert_ok(__KernelAllocateMemory__((volatile Addr_t **) &plug, sizeof(File_t)));
  unit_assert_ok(xFSMount(&v2));
  unit_assert_ok(__KernelFreeMemory__(plug));
  unit_assert_ok(xFileOpen(&f, v2, TEST_PATH("/a.txt"), FS_MODE_CREATE | FS_MODE_WRITE));
  memset(data, 0x5A, sizeof(data));
  unit_assert_ok(xFileWrite(f, 100u, data));
  unit_assert_true((void *) f == (void *) v1);
  h0 = test_disk_hash();
  k0 = test_kernel_free();

  switch(which_) {
    case TEST_STALE_EXISTS:
      r = xFileExists(v1, TEST_PATH("/a.txt"), &exists);
      break;

    case TEST_STALE_DIROPEN:
      r = xDirOpen(&d, v1, TEST_PATH("/"));
      break;

    default:
      r = xFSUnmount(v1);
      break;
  }

  unit_assert_not_ok(r);
  unit_assert_null(d);
  unit_assert_false(exists);
  unit_assert_equal(test_kernel_free(), k0);
  unit_assert_equal(test_disk_hash(), h0);
  unit_assert_ok(xFileTell(f, &pos));
  unit_assert_equal(pos, 100u);
  unit_assert_ok(xFileClose(f));
  unit_assert_ok(xFileExists(v2, TEST_PATH("/a.txt"), &exists));
  unit_assert_true(exists);
  unit_assert_ok(xFSUnmount(v2));
  unit_end();
}



#define TEST_STALE_DREAD 0
#define TEST_STALE_DREWIND 1
#define TEST_STALE_DCLOSE 2


/* The memory of a closed Dir_t now holds the Volume_t of a new mount. A block
 * holds the first volume's old place, so the second volume is allocated where
 * the directory handle was; the address check makes sure it was. */
static void test_stale_dir_reused(int which_, const char *name_) {
  Volume_t *v1 = null;
  Volume_t *v2 = null;
  Dir_t *d = null;
  Dir_t *d2 = null;
  DirEntry_t *e = null;
  VolumeInfo_t *info = null;
  Addr_t *plug = null;
  Word_t h0 = 0u;
  Word_t k0 = 0u;
  Return_t r = ReturnOK;


  unit_begin(name_);
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  unit_assert_ok(xFSFormat(TEST_LABEL));
  unit_assert_ok(xFSMount(&v1));
  unit_assert_ok(xDirOpen(&d, v1, TEST_PATH("/")));
  unit_assert_ok(xDirClose(d));
  unit_assert_ok(xFSUnmount(v1));
  unit_assert_ok(__KernelAllocateMemory__((volatile Addr_t **) &plug, sizeof(Volume_t)));
  unit_assert_ok(xFSMount(&v2));
  unit_assert_ok(__KernelFreeMemory__(plug));
  unit_assert_true((void *) v2 == (void *) d);
  h0 = test_disk_hash();
  k0 = test_kernel_free();

  switch(which_) {
    case TEST_STALE_DREAD:
      r = xDirRead(d, &e);
      break;

    case TEST_STALE_DREWIND:
      r = xDirRewind(d);
      break;

    default:
      r = xDirClose(d);
      break;
  }

  unit_assert_not_ok(r);
  unit_assert_null(e);
  unit_assert_equal(test_kernel_free(), k0);
  unit_assert_equal(test_disk_hash(), h0);
  unit_assert_ok(xFSGetVolumeInfo(v2, &info));
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->sectorsPerCluster, CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER);
    (void) xMemFree((Addr_t *) info);
  }

  unit_assert_ok(xDirOpen(&d2, v2, TEST_PATH("/")));
  unit_assert_ok(xDirClose(d2));
  unit_assert_ok(xFSUnmount(v2));
  unit_end();
}


static void test_handle_checks(void) {
  Volume_t *vol = null;
  Volume_t *copy = null;
  File_t *f = null;
  Queue_t *q = null;
  VolumeInfo_t *info = null;
  Byte_t *out = null;
  Byte_t value = 0x7u;
  Word_t k0 = 0u;


  unit_print("--- Section 13: Handle Check Tests ---");

  test_stale_volume_reused(TEST_STALE_EXISTS, "xFileExists - Rejects an unmounted Volume_t whose memory holds a File_t");
  test_stale_volume_reused(TEST_STALE_DIROPEN, "xDirOpen - Rejects an unmounted Volume_t whose memory holds a File_t");
  test_stale_volume_reused(TEST_STALE_UNMOUNT, "xFSUnmount - Rejects an unmounted Volume_t whose memory holds a File_t");
  test_stale_dir_reused(TEST_STALE_DREAD, "xDirRead - Rejects a closed Dir_t whose memory holds a Volume_t");
  test_stale_dir_reused(TEST_STALE_DREWIND, "xDirRewind - Rejects a closed Dir_t whose memory holds a Volume_t");
  test_stale_dir_reused(TEST_STALE_DCLOSE, "xDirClose - Rejects a closed Dir_t whose memory holds a Volume_t");

  /* The memory of a closed File_t now holds a queue. File_t handles were
   * already checked against the list of open files before they carried a
   * type, so this case held before as well. */
  unit_begin("xFileRead - Rejects a closed File_t whose memory holds a Queue_t");
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  unit_assert_ok(xFSFormat(TEST_LABEL));
  unit_assert_ok(xFSMount(&vol));
  unit_assert_ok(xFileOpen(&f, vol, TEST_PATH("/q.txt"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_ok(xFileClose(f));
  unit_assert_ok(xQueueCreate(&q, 0x5));
  unit_assert_true((void *) q == (void *) f);
  k0 = test_kernel_free();
  unit_assert_not_ok(xFileRead(f, 10u, &out));
  unit_assert_null(out);
  unit_assert_not_ok(xFileWrite(f, 1u, &value));
  unit_assert_not_ok(xFileClose(f));
  unit_assert_equal(test_kernel_free(), k0);
  unit_assert_ok(xQueueSend(q, 0x1, &value));
  unit_assert_ok(xQueueDelete(q));
  unit_assert_ok(xFSUnmount(vol));
  unit_end();

  /* A copy of a mounted Volume_t outside kernel memory is not a handle */
  unit_begin("xFSGetVolumeInfo - Rejects a copy of a mounted Volume_t in the heap");
  unit_assert_true(test_devices(TEST_SECTOR_BYTES, TEST_DEVICE_BLOCKS));
  unit_assert_ok(xFSFormat(TEST_LABEL));
  unit_assert_ok(xFSMount(&vol));
  unit_assert_ok(xMemAlloc((volatile Addr_t **) &copy, sizeof(Volume_t)));
  unit_assert_not_null(copy);

  if(null != copy) {
    memcpy(copy, vol, sizeof(Volume_t));
    unit_assert_not_ok(xFSGetVolumeInfo(copy, &info));
    unit_assert_null(info);
    unit_assert_not_ok(xFSUnmount(copy));
    (void) xMemFree((Addr_t *) copy);
  }

  unit_assert_ok(xFSUnmount(vol));
  unit_end();
}
