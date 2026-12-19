/*UNCRUSTIFY-OFF*/
/**
 * @file console_internal_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Comprehensive unit test harness for console internal functions
 * @details
 * Tests internal console utility functions with heavy focus on:
 * - Edge cases (empty strings, maximum lengths, boundary conditions)
 * - Null pointer handling (all pointer parameters)
 * - Buffer overflow protection
 * - Path manipulation correctness
 * - String operation safety
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "console_internal_harness.h"
#include "../../src/console.h"


/* Test constants - String lengths */
#define TEST_BUFFER_SIZE_SMALL 16
#define TEST_BUFFER_SIZE_MEDIUM 64
#define TEST_BUFFER_SIZE_LARGE 256
#define TEST_PATH_BUFFER_SIZE 512
/* Test constants - String comparison */
#define STRCMP_EQUAL 0
#define STRCMP_LESS_THAN 255  /* -1 as unsigned byte (0xFF) */
#define STRCMP_GREATER_THAN 1
/* External function declarations */
extern Size_t __strnlen__(const Byte_t *str_, const Size_t size_);
extern Return_t __strcpy__(Byte_t *dest_, const Byte_t *src_, const Size_t size_);
extern Return_t __strncpy__(Byte_t *dest_, const Byte_t *src_, const Size_t size_);
extern Base_t __strncmp__(const Byte_t *s1_, const Byte_t *s2_, const Size_t size_);
extern Base_t __strncmp__(const Byte_t *s1_, const Byte_t *s2_, const Size_t size_);
extern Return_t __strcat__(Byte_t *dest_, const Byte_t *src_, const Size_t size_);
extern Byte_t * __strnchr__(const Byte_t *str_, const Byte_t ch_, const Size_t size_);
extern Byte_t * __strnrchr__(const Byte_t *str_, const Byte_t ch_, const Size_t size_);
extern Return_t __path_join__(Byte_t *dest_, const Byte_t *base_, const Byte_t *path_, const Size_t destSize, const Size_t baseSize, const Size_t pathSize);
extern Return_t __path_normalize__(Byte_t *path_, const Size_t size_);
extern Base_t __path_is_absolute__(const Byte_t *path_, const Size_t size_);
extern Return_t __path_dirname__(Byte_t *dest_, const Byte_t *path_, const Size_t destSize, const Size_t pathSize);
extern Return_t __path_basename__(Byte_t *dest_, const Byte_t *path_, const Size_t destSize, const Size_t pathSize);
extern void __ConsoleStateClear__(void);
/* Helper function prototypes */
static void test_strlen_basic(void);
static void test_strlen_edge_cases(void);
static void test_strlen_null_pointer(void);
static void test_strcpy_basic(void);
static void test_strcpy_edge_cases(void);
static void test_strcpy_null_pointers(void);
static void test_strncpy_basic(void);
static void test_strncpy_edge_cases(void);
static void test_strncpy_null_pointers(void);
static void test_strcmp_basic(void);
static void test_strcmp_edge_cases(void);
static void test_strcmp_null_pointers(void);
static void test_strncmp_basic(void);
static void test_strncmp_edge_cases(void);
static void test_strncmp_null_pointers(void);
static void test_strcat_basic(void);
static void test_strcat_edge_cases(void);
static void test_strcat_null_pointers(void);
static void test_strchr_basic(void);
static void test_strchr_edge_cases(void);
static void test_strchr_null_pointer(void);
static void test_strrchr_basic(void);
static void test_strrchr_edge_cases(void);
static void test_strrchr_null_pointer(void);
static void test_path_join_basic(void);
static void test_path_join_edge_cases(void);
static void test_path_join_null_pointers(void);
static void test_path_normalize_basic(void);
static void test_path_normalize_edge_cases(void);
static void test_path_normalize_null_pointer(void);
static void test_path_normalize_reference(void);
static void test_path_is_absolute_basic(void);
static void test_path_is_absolute_edge_cases(void);
static void test_path_is_absolute_null_pointer(void);
static void test_path_dirname_basic(void);
static void test_path_dirname_edge_cases(void);
static void test_path_dirname_null_pointers(void);
static void test_path_basename_basic(void);
static void test_path_basename_edge_cases(void);
static void test_path_basename_null_pointers(void);
static void test_non_null_terminated_strings(void);


void console_internal_harness(void) {
  unit_print("=== CONSOLE INTERNAL FUNCTIONS TEST SUITE ===");

  /* String length tests */
  test_strlen_basic();
  test_strlen_edge_cases();
  test_strlen_null_pointer();

  /* String copy tests */
  test_strcpy_basic();
  test_strcpy_edge_cases();
  test_strcpy_null_pointers();

  /* String n-copy tests */
  test_strncpy_basic();
  test_strncpy_edge_cases();
  test_strncpy_null_pointers();

  /* String comparison tests */
  test_strcmp_basic();
  test_strcmp_edge_cases();
  test_strcmp_null_pointers();

  /* String n-comparison tests */
  test_strncmp_basic();
  test_strncmp_edge_cases();
  test_strncmp_null_pointers();

  /* String concatenation tests */
  test_strcat_basic();
  test_strcat_edge_cases();
  test_strcat_null_pointers();

  /* String character search tests */
  test_strchr_basic();
  test_strchr_edge_cases();
  test_strchr_null_pointer();

  /* String reverse character search tests */
  test_strrchr_basic();
  test_strrchr_edge_cases();
  test_strrchr_null_pointer();

  /* Path join tests */
  test_path_join_basic();
  test_path_join_edge_cases();
  test_path_join_null_pointers();

  /* Path normalize tests */
  test_path_normalize_basic();
  test_path_normalize_edge_cases();
  test_path_normalize_null_pointer();
  test_path_normalize_reference();

  /* Path absolute check tests */
  test_path_is_absolute_basic();
  test_path_is_absolute_edge_cases();
  test_path_is_absolute_null_pointer();

  /* Path dirname tests */
  test_path_dirname_basic();
  test_path_dirname_edge_cases();
  test_path_dirname_null_pointers();

  /* Path basename tests */
  test_path_basename_basic();
  test_path_basename_edge_cases();
  test_path_basename_null_pointers();

  /* Non-null-terminated string tests */
  test_non_null_terminated_strings();

  unit_print("=== CONSOLE INTERNAL FUNCTIONS TEST COMPLETE ===");

  /* Cleanup */
  __ConsoleStateClear__();
}


/* ============================================================================
 * SECTION 1: STRING LENGTH (__strnlen__) TESTS
 * ============================================================================
 */
static void test_strlen_basic(void) {
  Size_t len;

  unit_print("--- Section 1.1: __strnlen__ Basic Tests ---");

  /* Test 1.1.1: Empty string */
  unit_begin("__strnlen__ - Empty string");
  len = __strnlen__((const Byte_t *) "", 1);
  unit_assert_equal(len, 0);
  unit_end();

  /* Test 1.1.2: Single character */
  unit_begin("__strnlen__ - Single character");
  len = __strnlen__((const Byte_t *) "a", 2);
  unit_assert_equal(len, 1);
  unit_end();

  /* Test 1.1.3: Short string */
  unit_begin("__strnlen__ - Short string 'hello'");
  len = __strnlen__((const Byte_t *) "hello", 6);
  unit_assert_equal(len, 5);
  unit_end();

  /* Test 1.1.4: Medium string */
  unit_begin("__strnlen__ - Medium string");
  len = __strnlen__((const Byte_t *) "The quick brown fox", 20);
  unit_assert_equal(len, 19);
  unit_end();

  /* Test 1.1.5: String with spaces */
  unit_begin("__strnlen__ - String with spaces");
  len = __strnlen__((const Byte_t *) "   spaces   ", 13);
  unit_assert_equal(len, 12);
  unit_end();
}


static void test_strlen_edge_cases(void) {
  Size_t len;
  Byte_t longString[256];
  Size_t i;
  Byte_t nullOnly[1] = {
    '\0'
  };

  unit_print("--- Section 1.2: __strnlen__ Edge Cases ---");

  /* Test 1.2.1: String with only null terminator */
  unit_begin("__strnlen__ - Only null terminator");
  len = __strnlen__(nullOnly, 1);
  unit_assert_equal(len, 0);
  unit_end();

  /* Test 1.2.2: Long string */
  unit_begin("__strnlen__ - Long string (255 chars)");
  for(i = 0; i < 255; i++) {
    longString[i] = 'x';
  }

  longString[255] = '\0';
  len = __strnlen__(longString, 256);
  unit_assert_equal(len, 255);
  unit_end();

  /* Test 1.2.3: String with special characters */
  unit_begin("__strnlen__ - String with special characters");
  len = __strnlen__((const Byte_t *) "!@#$%^&*()", 11);
  unit_assert_equal(len, 10);
  unit_end();

  /* Test 1.2.4: String with numbers */
  unit_begin("__strnlen__ - String with numbers");
  len = __strnlen__((const Byte_t *) "1234567890", 11);
  unit_assert_equal(len, 10);
  unit_end();
}


static void test_strlen_null_pointer(void) {
  Size_t len;

  unit_print("--- Section 1.3: __strnlen__ Null Pointer Tests ---");

  /* Test 1.3.1: Null pointer parameter */
  unit_begin("__strnlen__ - Null pointer parameter");
  len = __strnlen__(null, 1);
  unit_assert_equal(len, 0); /* Should return 0 for null */
  unit_end();
}


/* ============================================================================
 * SECTION 2: STRING COPY (__strcpy__) TESTS
 * ============================================================================
 */
static void test_strcpy_basic(void) {
  Byte_t dest[TEST_BUFFER_SIZE_MEDIUM];
  Return_t result;

  unit_print("--- Section 2.1: __strcpy__ Basic Tests ---");

  /* Test 2.1.1: Copy empty string */
  unit_begin("__strcpy__ - Copy empty string");
  result = __strcpy__(dest, (const Byte_t *) "", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_assert_equal(__strnlen__(dest, TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();

  /* Test 2.1.2: Copy single character */
  unit_begin("__strcpy__ - Copy single character");
  result = __strcpy__(dest, (const Byte_t *) "a", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "a", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();

  /* Test 2.1.3: Copy short string */
  unit_begin("__strcpy__ - Copy short string");
  result = __strcpy__(dest, (const Byte_t *) "hello", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "hello", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();

  /* Test 2.1.4: Copy medium string */
  unit_begin("__strcpy__ - Copy medium string");
  result = __strcpy__(dest, (const Byte_t *) "The quick brown fox", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "The quick brown fox", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();
}


static void test_strcpy_edge_cases(void) {
  Byte_t dest[TEST_BUFFER_SIZE_SMALL];
  Return_t result;

  unit_print("--- Section 2.2: __strcpy__ Edge Cases ---");

  /* Test 2.2.1: Buffer exactly fits string + null */
  unit_begin("__strcpy__ - Buffer exactly fits string");
  result = __strcpy__(dest, (const Byte_t *) "123456789012345", 16); /* 15 chars + null */
  unit_assert_ok(result);
  unit_assert_equal(__strnlen__(dest, TEST_BUFFER_SIZE_SMALL), 15);
  unit_end();

  /* Test 2.2.2: String too long for buffer - should truncate */
  unit_begin("__strcpy__ - String truncated to fit buffer");
  result = __strcpy__(dest, (const Byte_t *) "This string is too long for buffer", TEST_BUFFER_SIZE_SMALL);
  unit_assert_ok(result);
  unit_assert_equal(__strnlen__(dest, TEST_BUFFER_SIZE_SMALL), TEST_BUFFER_SIZE_SMALL - 1);
  unit_assert_equal(dest[TEST_BUFFER_SIZE_SMALL - 1], '\0'); /* Null terminated */
  unit_end();

  /* Test 2.2.3: Zero-size destination */
  unit_begin("__strcpy__ - Zero-size destination");
  result = __strcpy__(dest, (const Byte_t *) "test", 0);
  unit_assert_not_ok(result); /* Should fail */
  unit_end();

  /* Test 2.2.4: Size of 1 (only room for null) */
  unit_begin("__strcpy__ - Dest size 1 (only null terminator)");
  result = __strcpy__(dest, (const Byte_t *) "test", 1);
  unit_assert_ok(result);
  unit_assert_equal(dest[0], '\0');
  unit_assert_equal(__strnlen__(dest, TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();

  /* Test 2.2.5: Overwrite existing string */
  unit_begin("__strcpy__ - Overwrite existing string");
  __strcpy__(dest, (const Byte_t *) "original", TEST_BUFFER_SIZE_SMALL);
  result = __strcpy__(dest, (const Byte_t *) "new", TEST_BUFFER_SIZE_SMALL);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "new", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();
}


static void test_strcpy_null_pointers(void) {
  Byte_t dest[TEST_BUFFER_SIZE_MEDIUM];
  Return_t result;

  unit_print("--- Section 2.3: __strcpy__ Null Pointer Tests ---");

  /* Test 2.3.1: Null destination */
  unit_begin("__strcpy__ - Null destination pointer");
  result = __strcpy__(null, (const Byte_t *) "test", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 2.3.2: Null source */
  unit_begin("__strcpy__ - Null source pointer");
  result = __strcpy__(dest, null, TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 2.3.3: Both null */
  unit_begin("__strcpy__ - Both pointers null");
  result = __strcpy__(null, null, TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 2.3.4: Valid pointers (reference) */
  unit_begin("__strcpy__ - Valid pointers (reference test)");
  result = __strcpy__(dest, (const Byte_t *) "valid", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_end();
}


/* ============================================================================
 * SECTION 3: STRING N-COPY (__strncpy__) TESTS
 * ============================================================================
 */
static void test_strncpy_basic(void) {
  Byte_t dest[TEST_BUFFER_SIZE_MEDIUM];
  Return_t result;
  Size_t i;

  unit_print("--- Section 3.1: __strncpy__ Basic Tests ---");

  /* Test 3.1.1: Copy within limit */
  unit_begin("__strncpy__ - Copy within limit");
  __memset__(dest, 'X', TEST_BUFFER_SIZE_MEDIUM);
  result = __strncpy__(dest, (const Byte_t *) "hello", 10);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "hello", TEST_BUFFER_SIZE_SMALL), 0);
  /* Verify padding with nulls */
  for(i = 5; i < 10; i++) {
    unit_assert_equal(dest[i], '\0');
  }

  unit_end();

  /* Test 3.1.2: Copy exactly n characters */
  unit_begin("__strncpy__ - Copy exactly n characters");
  __memset__(dest, 'X', TEST_BUFFER_SIZE_MEDIUM);
  result = __strncpy__(dest, (const Byte_t *) "hello", 5);
  unit_assert_ok(result);
  /* Should copy "hello" with null padding */
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "hello", 5), 0);
  unit_end();

  /* Test 3.1.3: Copy more than string length */
  unit_begin("__strncpy__ - Copy more than string length (pads nulls)");
  __memset__(dest, 'X', TEST_BUFFER_SIZE_MEDIUM);
  result = __strncpy__(dest, (const Byte_t *) "hi", 10);
  unit_assert_ok(result);
  unit_assert_equal(dest[0], 'h');
  unit_assert_equal(dest[1], 'i');

  /* Verify padding */
  for(i = 2; i < 10; i++) {
    unit_assert_equal(dest[i], '\0');
  }

  unit_end();

  /* Test 3.1.4: Copy partial string */
  unit_begin("__strncpy__ - Copy partial string");
  __memset__(dest, 'X', TEST_BUFFER_SIZE_MEDIUM);
  result = __strncpy__(dest, (const Byte_t *) "hello world", 5);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "hello", 5), 0);
  unit_end();
}


static void test_strncpy_edge_cases(void) {
  Byte_t dest[TEST_BUFFER_SIZE_MEDIUM];
  Return_t result;

  unit_print("--- Section 3.2: __strncpy__ Edge Cases ---");

  /* Test 3.2.1: Copy zero characters */
  unit_begin("__strncpy__ - Copy zero characters");
  result = __strncpy__(dest, (const Byte_t *) "test", 0);
  unit_assert_not_ok(result); /* Should fail with n=0 */
  unit_end();

  /* Test 3.2.2: Copy one character */
  unit_begin("__strncpy__ - Copy one character");
  __memset__(dest, 'X', TEST_BUFFER_SIZE_MEDIUM);
  result = __strncpy__(dest, (const Byte_t *) "abc", 1);
  unit_assert_ok(result);
  unit_assert_equal(dest[0], 'a');
  unit_end();

  /* Test 3.2.3: Copy empty string */
  unit_begin("__strncpy__ - Copy empty string");
  __memset__(dest, 'X', TEST_BUFFER_SIZE_MEDIUM);
  result = __strncpy__(dest, (const Byte_t *) "", 5);
  unit_assert_ok(result);

  /* All should be null */
  unit_assert_equal(dest[0], '\0');
  unit_assert_equal(dest[1], '\0');
  unit_end();

  /* Test 3.2.4: Source exactly n characters (no null in source) */
  unit_begin("__strncpy__ - Source exactly n chars (no null terminator copied)");
  __memset__(dest, 'X', TEST_BUFFER_SIZE_MEDIUM);
  result = __strncpy__(dest, (const Byte_t *) "12345", 5);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "12345", 5), 0);
  unit_end();
}


static void test_strncpy_null_pointers(void) {
  Byte_t dest[TEST_BUFFER_SIZE_MEDIUM];
  Return_t result;

  unit_print("--- Section 3.3: __strncpy__ Null Pointer Tests ---");

  /* Test 3.3.1: Null destination */
  unit_begin("__strncpy__ - Null destination pointer");
  result = __strncpy__(null, (const Byte_t *) "test", 10);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 3.3.2: Null source */
  unit_begin("__strncpy__ - Null source pointer");
  result = __strncpy__(dest, null, 10);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 3.3.3: Both null */
  unit_begin("__strncpy__ - Both pointers null");
  result = __strncpy__(null, null, 10);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 3.3.4: Valid pointers (reference) */
  unit_begin("__strncpy__ - Valid pointers (reference test)");
  result = __strncpy__(dest, (const Byte_t *) "valid", 10);
  unit_assert_ok(result);
  unit_end();
}


/* ============================================================================
 * SECTION 4: STRING COMPARE (__strncmp__) TESTS
 * ============================================================================
 */
static void test_strcmp_basic(void) {
  Base_t cmp;

  unit_print("--- Section 4.1: __strncmp__ Basic Tests ---");

  /* Test 4.1.1: Equal strings */
  unit_begin("__strncmp__ - Equal strings");
  cmp = __strncmp__((const Byte_t *) "hello", (const Byte_t *) "hello", 6);
  unit_assert_equal(cmp, STRCMP_EQUAL);
  unit_end();

  /* Test 4.1.2: First less than second */
  unit_begin("__strncmp__ - First less than second");
  cmp = __strncmp__((const Byte_t *) "abc", (const Byte_t *) "xyz", 4);
  unit_assert_equal(cmp, STRCMP_LESS_THAN);
  unit_end();

  /* Test 4.1.3: First greater than second */
  unit_begin("__strncmp__ - First greater than second");
  cmp = __strncmp__((const Byte_t *) "xyz", (const Byte_t *) "abc", 4);
  unit_assert_equal(cmp, STRCMP_GREATER_THAN);
  unit_end();

  /* Test 4.1.4: Empty strings */
  unit_begin("__strncmp__ - Both empty strings");
  cmp = __strncmp__((const Byte_t *) "", (const Byte_t *) "", 1);
  unit_assert_equal(cmp, STRCMP_EQUAL);
  unit_end();

  /* Test 4.1.5: Empty vs non-empty */
  unit_begin("__strncmp__ - Empty vs non-empty");
  cmp = __strncmp__((const Byte_t *) "", (const Byte_t *) "a", 2);
  unit_assert_equal(cmp, STRCMP_LESS_THAN);
  unit_end();

  /* Test 4.1.6: Non-empty vs empty */
  unit_begin("__strncmp__ - Non-empty vs empty");
  cmp = __strncmp__((const Byte_t *) "a", (const Byte_t *) "", 2);
  unit_assert_equal(cmp, STRCMP_GREATER_THAN);
  unit_end();
}


static void test_strcmp_edge_cases(void) {
  Base_t cmp;
  Byte_t long1[128];
  Byte_t long2[128];
  Size_t i;

  unit_print("--- Section 4.2: __strncmp__ Edge Cases ---");

  /* Test 4.2.1: Same prefix, different length */
  unit_begin("__strncmp__ - Same prefix, different length");
  cmp = __strncmp__((const Byte_t *) "test", (const Byte_t *) "testing", 8);
  unit_assert_equal(cmp, STRCMP_LESS_THAN);
  unit_end();

  /* Test 4.2.2: Differ by one character */
  unit_begin("__strncmp__ - Differ by one character");
  cmp = __strncmp__((const Byte_t *) "test", (const Byte_t *) "text", 5);
  unit_assert_equal(cmp, STRCMP_LESS_THAN); /* 's' < 'x' */
  unit_end();

  /* Test 4.2.3: Case sensitivity */
  unit_begin("__strncmp__ - Case sensitivity");
  cmp = __strncmp__((const Byte_t *) "Test", (const Byte_t *) "test", 5);
  unit_assert_equal(cmp, STRCMP_LESS_THAN); /* 'T' < 't' in ASCII */
  unit_end();

  /* Test 4.2.4: Numbers in strings */
  unit_begin("__strncmp__ - Numbers in strings");
  cmp = __strncmp__((const Byte_t *) "file1", (const Byte_t *) "file2", 6);
  unit_assert_equal(cmp, STRCMP_LESS_THAN);
  unit_end();

  /* Test 4.2.5: Special characters */
  unit_begin("__strncmp__ - Special characters");
  cmp = __strncmp__((const Byte_t *) "file!", (const Byte_t *) "file@", 6);
  unit_assert_equal(cmp, STRCMP_LESS_THAN); /* '!' < '@' */
  unit_end();

  /* Test 4.2.6: Very long strings */
  unit_begin("__strncmp__ - Very long equal strings");
  for(i = 0; i < 127; i++) {
    long1[i] = 'x';
    long2[i] = 'x';
  }

  long1[127] = '\0';
  long2[127] = '\0';
  cmp = __strncmp__(long1, long2, 256);
  unit_assert_equal(cmp, STRCMP_EQUAL);
  unit_end();
}


static void test_strcmp_null_pointers(void) {
  Base_t cmp;

  unit_print("--- Section 4.3: __strncmp__ Null Pointer Tests ---");

  /* Test 4.3.1: First parameter null */
  unit_begin("__strncmp__ - First parameter null");
  cmp = __strncmp__(null, (const Byte_t *) "test", 5);
  unit_assert_equal(cmp, 0); /* Returns 0 for null */
  unit_end();

  /* Test 4.3.2: Second parameter null */
  unit_begin("__strncmp__ - Second parameter null");
  cmp = __strncmp__((const Byte_t *) "test", null, 5);
  unit_assert_equal(cmp, 0); /* Returns 0 for null */
  unit_end();

  /* Test 4.3.3: Both parameters null */
  unit_begin("__strncmp__ - Both parameters null");
  cmp = __strncmp__(null, null, 1);
  unit_assert_equal(cmp, 0);
  unit_end();

  /* Test 4.3.4: Valid parameters (reference) */
  unit_begin("__strncmp__ - Valid parameters (reference test)");
  cmp = __strncmp__((const Byte_t *) "valid", (const Byte_t *) "valid", 6);
  unit_assert_equal(cmp, 0);
  unit_end();
}


/* ============================================================================
 * SECTION 5: STRING N-COMPARE (__strncmp__) TESTS
 * ============================================================================
 */
static void test_strncmp_basic(void) {
  Base_t cmp;

  unit_print("--- Section 5.1: __strncmp__ Basic Tests ---");

  /* Test 5.1.1: Equal strings within n */
  unit_begin("__strncmp__ - Equal strings within n");
  cmp = __strncmp__((const Byte_t *) "hello", (const Byte_t *) "hello", 5);
  unit_assert_equal(cmp, STRCMP_EQUAL);
  unit_end();

  /* Test 5.1.2: Different strings, compare first 3 */
  unit_begin("__strncmp__ - Different strings, compare first 3");
  cmp = __strncmp__((const Byte_t *) "abc123", (const Byte_t *) "abc456", 3);
  unit_assert_equal(cmp, STRCMP_EQUAL); /* First 3 match */
  unit_end();

  /* Test 5.1.3: Different strings, full comparison */
  unit_begin("__strncmp__ - Different strings, full comparison");
  cmp = __strncmp__((const Byte_t *) "abc123", (const Byte_t *) "abc456", 6);
  unit_assert_equal(cmp, STRCMP_LESS_THAN); /* '1' < '4' */
  unit_end();

  /* Test 5.1.4: Empty strings */
  unit_begin("__strncmp__ - Both empty strings (bounded)");
  cmp = __strncmp__((const Byte_t *) "", (const Byte_t *) "", 5);
  unit_assert_equal(cmp, STRCMP_EQUAL);
  unit_end();

  /* Test 5.1.5: Compare zero characters */
  unit_begin("__strncmp__ - Compare zero characters");
  cmp = __strncmp__((const Byte_t *) "abc", (const Byte_t *) "xyz", 0);
  unit_assert_equal(cmp, 0); /* n=0 returns equal */
  unit_end();

  /* Test 5.1.6: Compare one character */
  unit_begin("__strncmp__ - Compare one character");
  cmp = __strncmp__((const Byte_t *) "abc", (const Byte_t *) "axyz", 1);
  unit_assert_equal(cmp, 0); /* First char matches */
  unit_end();
}


static void test_strncmp_edge_cases(void) {
  Base_t cmp;

  unit_print("--- Section 5.2: __strncmp__ Edge Cases ---");

  /* Test 5.2.1: n larger than both strings */
  unit_begin("__strncmp__ - n larger than both strings");
  cmp = __strncmp__((const Byte_t *) "hi", (const Byte_t *) "hi", 100);
  unit_assert_equal(cmp, STRCMP_EQUAL);
  unit_end();

  /* Test 5.2.2: First string ends before n */
  unit_begin("__strncmp__ - First string ends before n");
  cmp = __strncmp__((const Byte_t *) "hi", (const Byte_t *) "hello", 5);
  unit_assert_true(cmp != 0); /* Different */
  unit_end();

  /* Test 5.2.3: Strings differ at position n-1 */
  unit_begin("__strncmp__ - Strings differ at position n-1");
  cmp = __strncmp__((const Byte_t *) "test1", (const Byte_t *) "test2", 5);
  unit_assert_equal(cmp, STRCMP_LESS_THAN); /* '1' < '2' */
  unit_end();

  /* Test 5.2.4: Identical prefix, different after n */
  unit_begin("__strncmp__ - Identical prefix, different after n");
  cmp = __strncmp__((const Byte_t *) "prefix123", (const Byte_t *) "prefix456", 6);
  unit_assert_equal(cmp, 0); /* Only compare "prefix" */
  unit_end();

  /* Test 5.2.5: Empty vs non-empty, n > 0 */
  unit_begin("__strncmp__ - Empty vs non-empty with n > 0");
  cmp = __strncmp__((const Byte_t *) "", (const Byte_t *) "test", 4);
  unit_assert_equal(cmp, STRCMP_LESS_THAN);
  unit_end();
}


static void test_strncmp_null_pointers(void) {
  Base_t cmp;

  unit_print("--- Section 5.3: __strncmp__ Null Pointer Tests ---");

  /* Test 5.3.1: First parameter null */
  unit_begin("__strncmp__ - First parameter null (bounded)");
  cmp = __strncmp__(null, (const Byte_t *) "test", 5);
  unit_assert_equal(cmp, 0); /* Returns 0 for null */
  unit_end();

  /* Test 5.3.2: Second parameter null */
  unit_begin("__strncmp__ - Second parameter null (bounded)");
  cmp = __strncmp__((const Byte_t *) "test", null, 5);
  unit_assert_equal(cmp, 0); /* Returns 0 for null */
  unit_end();

  /* Test 5.3.3: Both parameters null */
  unit_begin("__strncmp__ - Both parameters null (bounded)");
  cmp = __strncmp__(null, null, 5);
  unit_assert_equal(cmp, 0);
  unit_end();

  /* Test 5.3.4: Valid parameters (reference) */
  unit_begin("__strncmp__ - Valid parameters (reference test) (bounded)");
  cmp = __strncmp__((const Byte_t *) "valid", (const Byte_t *) "valid", 5);
  unit_assert_equal(cmp, 0);
  unit_end();
}


/* ============================================================================
 * SECTION 6: STRING CONCATENATE (__strcat__) TESTS
 * ============================================================================
 */
static void test_strcat_basic(void) {
  Byte_t dest[TEST_BUFFER_SIZE_MEDIUM];
  Return_t result;

  unit_print("--- Section 6.1: __strcat__ Basic Tests ---");

  /* Test 6.1.1: Concatenate to empty string */
  unit_begin("__strcat__ - Concatenate to empty string");
  __strcpy__(dest, (const Byte_t *) "", TEST_BUFFER_SIZE_MEDIUM);
  result = __strcat__(dest, (const Byte_t *) "hello", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "hello", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();

  /* Test 6.1.2: Concatenate to existing string */
  unit_begin("__strcat__ - Concatenate to existing string");
  __strcpy__(dest, (const Byte_t *) "hello", TEST_BUFFER_SIZE_MEDIUM);
  result = __strcat__(dest, (const Byte_t *) " world", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "hello world", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();

  /* Test 6.1.3: Concatenate empty string */
  unit_begin("__strcat__ - Concatenate empty string");
  __strcpy__(dest, (const Byte_t *) "test", TEST_BUFFER_SIZE_MEDIUM);
  result = __strcat__(dest, (const Byte_t *) "", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "test", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();

  /* Test 6.1.4: Multiple concatenations */
  unit_begin("__strcat__ - Multiple concatenations");
  __strcpy__(dest, (const Byte_t *) "a", TEST_BUFFER_SIZE_MEDIUM);
  __strcat__(dest, (const Byte_t *) "b", TEST_BUFFER_SIZE_MEDIUM);
  __strcat__(dest, (const Byte_t *) "c", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "abc", TEST_BUFFER_SIZE_SMALL), 0);
  unit_end();
}


static void test_strcat_edge_cases(void) {
  Byte_t dest[TEST_BUFFER_SIZE_SMALL];
  Byte_t fullDest[5];
  Return_t result;

  unit_print("--- Section 6.2: __strcat__ Edge Cases ---");

  /* Test 6.2.1: Buffer nearly full */
  unit_begin("__strcat__ - Buffer nearly full");
  __strcpy__(dest, (const Byte_t *) "12345678901234", TEST_BUFFER_SIZE_SMALL); /* 14 chars */
  result = __strcat__(dest, (const Byte_t *) "5", TEST_BUFFER_SIZE_SMALL); /* Fits exactly */
  unit_assert_ok(result);
  unit_assert_equal(__strnlen__(dest, TEST_BUFFER_SIZE_SMALL), 15);
  unit_end();

  /* Test 6.2.2: Truncation when almost full */
  unit_begin("__strcat__ - Truncation when dest nearly full");
  __strcpy__(dest, (const Byte_t *) "123456789012345", TEST_BUFFER_SIZE_SMALL); /* 15 chars (max) */
  result = __strcat__(dest, (const Byte_t *) "x", TEST_BUFFER_SIZE_SMALL); /* No room to append */
  unit_assert_ok(result); /* Succeeds but truncates - appends nothing */
  unit_assert_equal(__strnlen__(dest, TEST_BUFFER_SIZE_SMALL), 15); /* Still 15 chars */
  unit_end();

  /* Test 6.2.3: Zero destination size */
  unit_begin("__strcat__ - Zero destination size");
  result = __strcat__(dest, (const Byte_t *) "test", 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 6.2.4: Destination already at max */
  unit_begin("__strcat__ - Destination already at max length");
  __strcpy__(fullDest, (const Byte_t *) "1234", 5); /* Exactly 4 chars + null */
  result = __strcat__(fullDest, (const Byte_t *) "x", 5);
  unit_assert_ok(result); /* Succeeds but appends nothing */
  unit_assert_equal(__strnlen__(fullDest, 5), 4); /* Still just "1234" */
  unit_end();
}


static void test_strcat_null_pointers(void) {
  Byte_t dest[TEST_BUFFER_SIZE_MEDIUM];
  Return_t result;

  unit_print("--- Section 6.3: __strcat__ Null Pointer Tests ---");

  /* Test 6.3.1: Null destination */
  unit_begin("__strcat__ - Null destination pointer");
  result = __strcat__(null, (const Byte_t *) "test", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 6.3.2: Null source */
  unit_begin("__strcat__ - Null source pointer");
  __strcpy__(dest, (const Byte_t *) "test", TEST_BUFFER_SIZE_MEDIUM);
  result = __strcat__(dest, null, TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 6.3.3: Both null */
  unit_begin("__strcat__ - Both pointers null");
  result = __strcat__(null, null, TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 6.3.4: Valid pointers (reference) */
  unit_begin("__strcat__ - Valid pointers (reference test)");
  __strcpy__(dest, (const Byte_t *) "hello", TEST_BUFFER_SIZE_MEDIUM);
  result = __strcat__(dest, (const Byte_t *) " world", TEST_BUFFER_SIZE_MEDIUM);
  unit_assert_ok(result);
  unit_end();
}


/* ============================================================================
 * SECTION 7: STRING CHARACTER SEARCH (__strnchr__) TESTS
 * ============================================================================
 */
static void test_strchr_basic(void) {
  Byte_t *result;
  const Byte_t *testStr = (const Byte_t *) "hello world";

  unit_print("--- Section 7.1: __strnchr__ Basic Tests ---");

  /* Test 7.1.1: Find character at beginning */
  unit_begin("__strnchr__ - Find character at beginning");
  result = __strnchr__(testStr, 'h', TEST_BUFFER_SIZE_LARGE);
  unit_assert_not_null(result);
  unit_assert_equal(*result, 'h');
  unit_assert_equal(result - testStr, 0);
  unit_end();

  /* Test 7.1.2: Find character in middle */
  unit_begin("__strnchr__ - Find character in middle");
  result = __strnchr__(testStr, ' ', TEST_BUFFER_SIZE_LARGE);
  unit_assert_not_null(result);
  unit_assert_equal(*result, ' ');
  unit_assert_equal(result - testStr, 5);
  unit_end();

  /* Test 7.1.3: Find character at end */
  unit_begin("__strnchr__ - Find character at end");
  result = __strnchr__(testStr, 'd', TEST_BUFFER_SIZE_LARGE);
  unit_assert_not_null(result);
  unit_assert_equal(*result, 'd');
  unit_assert_equal(result - testStr, 10);
  unit_end();

  /* Test 7.1.4: Find null terminator */
  unit_begin("__strnchr__ - Find null terminator");
  result = __strnchr__(testStr, '\0', TEST_BUFFER_SIZE_LARGE);
  unit_assert_not_null(result);
  unit_assert_equal(*result, '\0');
  unit_assert_equal(result - testStr, 11);
  unit_end();

  /* Test 7.1.5: Character not found */
  unit_begin("__strnchr__ - Character not found");
  result = __strnchr__(testStr, 'z', TEST_BUFFER_SIZE_LARGE);
  unit_assert_null(result);
  unit_end();

  /* Test 7.1.6: Empty string */
  unit_begin("__strnchr__ - Search in empty string");
  result = __strnchr__((const Byte_t *) "", 'a', 1);
  unit_assert_null(result);
  unit_end();
}


static void test_strchr_edge_cases(void) {
  Byte_t *result;

  unit_print("--- Section 7.2: __strnchr__ Edge Cases ---");

  /* Test 7.2.1: Find first occurrence (multiple matches) */
  unit_begin("__strnchr__ - Find first occurrence (multiple)");
  result = __strnchr__((const Byte_t *) "hello", 'l', 6);
  unit_assert_not_null(result);
  unit_assert_equal(result - (const Byte_t *) "hello", 2); /* First 'l' */
  unit_end();

  /* Test 7.2.2: Search for null in empty string */
  unit_begin("__strnchr__ - Search for null in empty string");
  result = __strnchr__((const Byte_t *) "", '\0', 1);
  unit_assert_not_null(result);
  unit_assert_equal(*result, '\0');
  unit_end();

  /* Test 7.2.3: Single character string - match */
  unit_begin("__strnchr__ - Single character string - match");
  result = __strnchr__((const Byte_t *) "a", 'a', 2);
  unit_assert_not_null(result);
  unit_assert_equal(*result, 'a');
  unit_end();

  /* Test 7.2.4: Single character string - no match */
  unit_begin("__strnchr__ - Single character string - no match");
  result = __strnchr__((const Byte_t *) "a", 'b', 2);
  unit_assert_null(result);
  unit_end();

  /* Test 7.2.5: Search for special characters */
  unit_begin("__strnchr__ - Search for special characters");
  result = __strnchr__((const Byte_t *) "test@example.com", '@', 17);
  unit_assert_not_null(result);
  unit_assert_equal(*result, '@');
  unit_end();
}


static void test_strchr_null_pointer(void) {
  Byte_t *result;

  unit_print("--- Section 7.3: __strnchr__ Null Pointer Tests ---");

  /* Test 7.3.1: Null string pointer */
  unit_begin("__strnchr__ - Null string pointer");
  result = __strnchr__(null, 'a', 1);
  unit_assert_null(result);
  unit_end();

  /* Test 7.3.2: Valid pointer (reference) */
  unit_begin("__strnchr__ - Valid pointer (reference test)");
  result = __strnchr__((const Byte_t *) "test", 't', 5);
  unit_assert_not_null(result);
  unit_end();
}


/* ============================================================================
 * SECTION 8: STRING REVERSE CHARACTER SEARCH (__strnrchr__) TESTS
 * ============================================================================
 */
static void test_strrchr_basic(void) {
  Byte_t *result;
  const Byte_t *testStr = (const Byte_t *) "hello world";

  unit_print("--- Section 8.1: __strnrchr__ Basic Tests ---");

  /* Test 8.1.1: Find last occurrence */
  unit_begin("__strnrchr__ - Find last occurrence");
  result = __strnrchr__((const Byte_t *) "hello", 'l', 6);
  unit_assert_not_null(result);
  unit_assert_equal(result - (const Byte_t *) "hello", 3); /* Last 'l' */
  unit_end();

  /* Test 8.1.2: Find character at end */
  unit_begin("__strnrchr__ - Find character at end");
  result = __strnrchr__(testStr, 'd', TEST_BUFFER_SIZE_LARGE);
  unit_assert_not_null(result);
  unit_assert_equal(*result, 'd');
  unit_end();

  /* Test 8.1.3: Find character at beginning (only occurrence) */
  unit_begin("__strnrchr__ - Find character at beginning");
  result = __strnrchr__(testStr, 'h', TEST_BUFFER_SIZE_LARGE);
  unit_assert_not_null(result);
  unit_assert_equal(result - testStr, 0);
  unit_end();

  /* Test 8.1.4: Find null terminator */
  unit_begin("__strnrchr__ - Find null terminator");
  result = __strnrchr__(testStr, '\0', TEST_BUFFER_SIZE_LARGE);
  unit_assert_not_null(result);
  unit_assert_equal(*result, '\0');
  unit_end();

  /* Test 8.1.5: Character not found */
  unit_begin("__strnrchr__ - Character not found");
  result = __strnrchr__(testStr, 'z', TEST_BUFFER_SIZE_LARGE);
  unit_assert_null(result);
  unit_end();

  /* Test 8.1.6: Empty string */
  unit_begin("__strnrchr__ - Search in empty string");
  result = __strnrchr__((const Byte_t *) "", 'a', 1);
  unit_assert_null(result);
  unit_end();
}


static void test_strrchr_edge_cases(void) {
  Byte_t *result;

  unit_print("--- Section 8.2: __strnrchr__ Edge Cases ---");

  /* Test 8.2.1: Multiple occurrences */
  unit_begin("__strnrchr__ - Multiple occurrences returns last");
  result = __strnrchr__((const Byte_t *) "ababab", 'a', 7);
  unit_assert_not_null(result);
  unit_assert_equal(result - (const Byte_t *) "ababab", 4); /* Last 'a' */
  unit_end();

  /* Test 8.2.2: All same character */
  unit_begin("__strnrchr__ - All same character");
  result = __strnrchr__((const Byte_t *) "aaaa", 'a', 5);
  unit_assert_not_null(result);
  unit_assert_equal(result - (const Byte_t *) "aaaa", 3); /* Last position */
  unit_end();

  /* Test 8.2.3: Single character string - match */
  unit_begin("__strnrchr__ - Single character string - match");
  result = __strnrchr__((const Byte_t *) "x", 'x', 2);
  unit_assert_not_null(result);
  unit_assert_equal(*result, 'x');
  unit_end();

  /* Test 8.2.4: Single character string - no match */
  unit_begin("__strnrchr__ - Single character string - no match");
  result = __strnrchr__((const Byte_t *) "x", 'y', 2);
  unit_assert_null(result);
  unit_end();

  /* Test 8.2.5: Search for null in empty string */
  unit_begin("__strnrchr__ - Search for null in empty string");
  result = __strnrchr__((const Byte_t *) "", '\0', 1);
  unit_assert_not_null(result); /* Should find the null terminator at position 0 */
  unit_assert_equal(*result, '\0');
  unit_end();
}


static void test_strrchr_null_pointer(void) {
  Byte_t *result;

  unit_print("--- Section 8.3: __strnrchr__ Null Pointer Tests ---");

  /* Test 8.3.1: Null string pointer */
  unit_begin("__strnrchr__ - Null string pointer");
  result = __strnrchr__(null, 'a', 1);
  unit_assert_null(result);
  unit_end();

  /* Test 8.3.2: Valid pointer (reference) */
  unit_begin("__strnrchr__ - Valid pointer (reference test)");
  result = __strnrchr__((const Byte_t *) "test", 't', 5);
  unit_assert_not_null(result);
  unit_end();
}


/* ============================================================================
 * SECTION 9: PATH JOIN (__path_join__) TESTS
 * ============================================================================
 */
static void test_path_join_basic(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 9.1: __path_join__ Basic Tests ---");

  /* Test 9.1.1: Join simple paths */
  unit_begin("__path_join__ - Join simple paths");
  result = __path_join__(dest, (const Byte_t *) "/home", (const Byte_t *) "user", TEST_PATH_BUFFER_SIZE, 6, 5);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/home/user", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 9.1.2: Base with trailing slash */
  unit_begin("__path_join__ - Base with trailing slash");
  result = __path_join__(dest, (const Byte_t *) "/home/", (const Byte_t *) "user", TEST_PATH_BUFFER_SIZE, 7, 5);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/home/user", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 9.1.3: Path with leading slash (absolute path) */
  unit_begin("__path_join__ - Path with leading slash (absolute)");
  result = __path_join__(dest, (const Byte_t *) "/home/user", (const Byte_t *) "/etc/config", TEST_PATH_BUFFER_SIZE, 11, 12);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/etc/config", TEST_BUFFER_SIZE_LARGE), 0); /* Absolute path replaces base */
  unit_end();

  /* Test 9.1.4: Join multiple levels */
  unit_begin("__path_join__ - Join multiple directory levels");
  result = __path_join__(dest, (const Byte_t *) "/a", (const Byte_t *) "b/c/d", TEST_PATH_BUFFER_SIZE, 3, 6);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/a/b/c/d", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();
}


static void test_path_join_edge_cases(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Byte_t smallDest[10];
  Return_t result;

  unit_print("--- Section 9.2: __path_join__ Edge Cases ---");

  /* Test 9.2.1: Both base and path with slashes */
  unit_begin("__path_join__ - Both with slashes");
  result = __path_join__(dest, (const Byte_t *) "/home/", (const Byte_t *) "/path", TEST_PATH_BUFFER_SIZE, 7, 6);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/path", TEST_BUFFER_SIZE_LARGE), 0); /* Absolute path */
  unit_end();

  /* Test 9.2.2: Root base path */
  unit_begin("__path_join__ - Root base path");
  result = __path_join__(dest, (const Byte_t *) "/", (const Byte_t *) "file.txt", TEST_PATH_BUFFER_SIZE, 2, 9);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/file.txt", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 9.2.3: Empty base - should fail */
  unit_begin("__path_join__ - Empty base path (should fail)");
  result = __path_join__(dest, (const Byte_t *) "", (const Byte_t *) "file", TEST_PATH_BUFFER_SIZE, 1, 5);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 9.2.4: Empty path - should fail */
  unit_begin("__path_join__ - Empty path component (should fail)");
  result = __path_join__(dest, (const Byte_t *) "/home", (const Byte_t *) "", TEST_PATH_BUFFER_SIZE, 6, 1);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 9.2.5: Result too long for buffer */
  unit_begin("__path_join__ - Result too long for buffer");
  result = __path_join__(smallDest, (const Byte_t *) "/very/long/base/path", (const Byte_t *) "and/more/path", 10, 21, 14);
  unit_assert_not_ok(result);
  unit_end();
}


static void test_path_join_null_pointers(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 9.3: __path_join__ Null Pointer Tests ---");

  /* Test 9.3.1: Null destination */
  unit_begin("__path_join__ - Null destination pointer");
  result = __path_join__(null, (const Byte_t *) "/home", (const Byte_t *) "user", TEST_PATH_BUFFER_SIZE, 6, 5);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 9.3.2: Null base */
  unit_begin("__path_join__ - Null base pointer");
  result = __path_join__(dest, null, (const Byte_t *) "user", TEST_PATH_BUFFER_SIZE, 0, 5);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 9.3.3: Null path */
  unit_begin("__path_join__ - Null path pointer");
  result = __path_join__(dest, (const Byte_t *) "/home", null, TEST_PATH_BUFFER_SIZE, 6, 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 9.3.4: All null */
  unit_begin("__path_join__ - All pointers null");
  result = __path_join__(null, null, null, TEST_PATH_BUFFER_SIZE, 0, 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 9.3.5: Zero buffer size */
  unit_begin("__path_join__ - Zero buffer size");
  result = __path_join__(dest, (const Byte_t *) "/home", (const Byte_t *) "user", 0, 6, 5);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 9.3.6: Valid parameters (reference) */
  unit_begin("__path_join__ - Valid parameters (reference test)");
  result = __path_join__(dest, (const Byte_t *) "/home", (const Byte_t *) "user", TEST_PATH_BUFFER_SIZE, 6, 5);
  unit_assert_ok(result);
  unit_end();
}


/* ============================================================================
 * SECTION 10: PATH NORMALIZE (__path_normalize__) TESTS
 * ============================================================================
 */
static void test_path_normalize_basic(void) {
  Byte_t path[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 10.1: __path_normalize__ Basic Tests ---");

  /* Test 10.1.1: Remove single dot */
  unit_begin("__path_normalize__ - Remove single dot");
  __strcpy__(path, (const Byte_t *) "/home/./user", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/home/user", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();

  /* Test 10.1.2: Remove double dot */
  unit_begin("__path_normalize__ - Remove double dot (parent dir)");
  __strcpy__(path, (const Byte_t *) "/home/user/../data", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/home/data", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();

  /* Test 10.1.3: Already normalized */
  unit_begin("__path_normalize__ - Already normalized path");
  __strcpy__(path, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();

  /* Test 10.1.4: Root path */
  unit_begin("__path_normalize__ - Root path");
  __strcpy__(path, (const Byte_t *) "/", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();
}


static void test_path_normalize_edge_cases(void) {
  Byte_t path[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 10.2: __path_normalize__ Edge Cases ---");

  /* Test 10.2.1: Multiple parent references */
  unit_begin("__path_normalize__ - Multiple parent references");
  __strcpy__(path, (const Byte_t *) "/a/b/c/../../d", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/a/d", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();

  /* Test 10.2.2: Parent at root */
  unit_begin("__path_normalize__ - Parent reference at root");
  __strcpy__(path, (const Byte_t *) "/../home", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/home", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();

  /* Test 10.2.3: Multiple consecutive dots */
  unit_begin("__path_normalize__ - Multiple consecutive single dots");
  __strcpy__(path, (const Byte_t *) "/./././home", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/home", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();

  /* Test 10.2.4: Dot and parent dot mixed */
  unit_begin("__path_normalize__ - Mixed dots and parent dots");
  __strcpy__(path, (const Byte_t *) "/home/./user/../data/./file", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/home/data/file", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();

  /* Test 10.2.5: All parent references */
  unit_begin("__path_normalize__ - All parent references from deep path");
  __strcpy__(path, (const Byte_t *) "/a/b/c/../../../", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "/", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();
}


static void test_path_normalize_null_pointer(void) {
  Byte_t path[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 10.3: __path_normalize__ Null Pointer Tests ---");

  /* Test 10.3.1: Null path pointer */
  unit_begin("__path_normalize__ - Null path pointer");
  result = __path_normalize__(null, TEST_PATH_BUFFER_SIZE);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 10.3.2: Zero buffer size */
  unit_begin("__path_normalize__ - Zero buffer size");
  __strcpy__(path, (const Byte_t *) "/test", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 10.3.3: Valid parameters (reference) */
  unit_begin("__path_normalize__ - Valid parameters (reference test)");
  __strcpy__(path, (const Byte_t *) "/home/./user", TEST_PATH_BUFFER_SIZE);
  result = __path_normalize__(path, TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(result);
  unit_end();
}


/* A simple model of the normalisation rules: split on '/', drop empty and "."
 * components, let ".." remove the previous component (or nothing at the top),
 * keep a leading '/', and give "/" when nothing is left. */
static void ref_normalize(const char *in_, char *out_) {
  char segs[CONFIG_FS_MAX_PATH_LENGTH][CONFIG_FS_MAX_PATH_LENGTH + 1];
  size_t count = 0;
  size_t i = 0;
  size_t len = strlen(in_);
  size_t start = 0;
  size_t n = 0;


  i = ('/' == in_[0]) ? 1 : 0;

  while(i <= len) {
    start = i;

    while((i < len) && ('/' != in_[i])) {
      i++;
    }

    n = i - start;

    if((2 == n) && ('.' == in_[start]) && ('.' == in_[start + 1])) {
      if(0 < count) {
        count--;
      }
    } else if((0 < n) && !((1 == n) && ('.' == in_[start]))) {
      memcpy(segs[count], in_ + start, n);
      segs[count][n] = '\0';
      count++;
    }

    i++;
  }

  out_[0] = '\0';

  if('/' == in_[0]) {
    strcat(out_, "/");
  }

  for(i = 0; i < count; i++) {
    if(0 < i) {
      strcat(out_, "/");
    }

    strcat(out_, segs[i]);
  }

  if(('\0' == out_[0])) {
    strcpy(out_, "/");
  }
}


static void test_path_normalize_reference(void) {
  static const char alphabet[] = "ab./";
  char in[CONFIG_FS_MAX_PATH_LENGTH + 1];
  char want[CONFIG_FS_MAX_PATH_LENGTH + 2];
  Byte_t path[TEST_PATH_BUFFER_SIZE];
  unsigned long seed = 0x2545F491ul;
  unsigned long mismatches = 0;
  unsigned long errors = 0;
  size_t len = 0;
  size_t i = 0;
  int round = 0;


  unit_print("--- Section 10.4: __path_normalize__ Against a Reference ---");

  /* Random paths made of 'a', 'b', '.' and '/', of every length up to the
   * longest path accepted, compared with the model above */
  unit_begin("__path_normalize__ - matches a reference on random paths");

  for(round = 0; round < 4000; round++) {
    seed = (seed * 1103515245ul + 12345ul) & 0x7FFFFFFFul;
    len = 1 + (size_t) (seed % (CONFIG_FS_MAX_PATH_LENGTH - 1));

    for(i = 0; i < len; i++) {
      seed = (seed * 1103515245ul + 12345ul) & 0x7FFFFFFFul;
      in[i] = alphabet[(seed >> 8) % 4];
    }

    in[len] = '\0';
    ref_normalize(in, want);
    memset(path, 0, sizeof(path));
    memcpy(path, in, len + 1);

    if(ERROR(__path_normalize__(path, TEST_PATH_BUFFER_SIZE))) {
      errors++;
    } else if(0 != strcmp((const char *) path, want)) {
      mismatches++;
    }
  }

  unit_assert_equal(errors, 0);
  unit_assert_equal(mismatches, 0);
  unit_end();

  /* The longest accepted path, with as many components as it can hold */
  unit_begin("__path_normalize__ - longest path with the most components");

  for(i = 0; i < (CONFIG_FS_MAX_PATH_LENGTH - 1); i++) {
    in[i] = (0 == (i % 2)) ? '/' : 'a';
  }

  in[CONFIG_FS_MAX_PATH_LENGTH - 1] = '\0';
  ref_normalize(in, want);
  memset(path, 0, sizeof(path));
  memcpy(path, in, CONFIG_FS_MAX_PATH_LENGTH);
  unit_assert_ok(__path_normalize__(path, TEST_PATH_BUFFER_SIZE));
  unit_assert_equal(strcmp((const char *) path, want), 0);
  unit_end();

  /* A path of CONFIG_FS_MAX_PATH_LENGTH characters is too long */
  unit_begin("__path_normalize__ - refuses a path of CONFIG_FS_MAX_PATH_LENGTH characters");
  memset(path, 0, sizeof(path));
  memset(path, 'a', CONFIG_FS_MAX_PATH_LENGTH);
  path[0] = '/';
  unit_assert_not_ok(__path_normalize__(path, TEST_PATH_BUFFER_SIZE));
  unit_end();

  /* A relative path that climbs above its start resolves to the top */
  unit_begin("__path_normalize__ - relative path climbing past the top");
  __strcpy__(path, (const Byte_t *) "a/../../b/./c/..", TEST_PATH_BUFFER_SIZE);
  unit_assert_ok(__path_normalize__(path, TEST_PATH_BUFFER_SIZE));
  unit_assert_equal(__strncmp__(path, (const Byte_t *) "b", TEST_PATH_BUFFER_SIZE), 0);
  unit_end();
}


/* ============================================================================
 * SECTION 11: PATH IS ABSOLUTE (__path_is_absolute__) TESTS
 * ============================================================================
 */
static void test_path_is_absolute_basic(void) {
  Base_t isAbs;

  unit_print("--- Section 11.1: __path_is_absolute__ Basic Tests ---");

  /* Test 11.1.1: Absolute path */
  unit_begin("__path_is_absolute__ - Absolute path");
  isAbs = __path_is_absolute__((const Byte_t *) "/home/user", 11);
  unit_assert_true(isAbs);
  unit_end();

  /* Test 11.1.2: Relative path */
  unit_begin("__path_is_absolute__ - Relative path");
  isAbs = __path_is_absolute__((const Byte_t *) "home/user", 10);
  unit_assert_false(isAbs);
  unit_end();

  /* Test 11.1.3: Root path */
  unit_begin("__path_is_absolute__ - Root path");
  isAbs = __path_is_absolute__((const Byte_t *) "/", 2);
  unit_assert_true(isAbs);
  unit_end();

  /* Test 11.1.4: Relative with dot */
  unit_begin("__path_is_absolute__ - Relative with dot");
  isAbs = __path_is_absolute__((const Byte_t *) "./file.txt", 11);
  unit_assert_false(isAbs);
  unit_end();

  /* Test 11.1.5: Relative with parent */
  unit_begin("__path_is_absolute__ - Relative with parent");
  isAbs = __path_is_absolute__((const Byte_t *) "../file.txt", 12);
  unit_assert_false(isAbs);
  unit_end();
}


static void test_path_is_absolute_edge_cases(void) {
  Base_t isAbs;

  unit_print("--- Section 11.2: __path_is_absolute__ Edge Cases ---");

  /* Test 11.2.1: Empty string */
  unit_begin("__path_is_absolute__ - Empty string");
  isAbs = __path_is_absolute__((const Byte_t *) "", 1);
  unit_assert_false(isAbs);
  unit_end();

  /* Test 11.2.2: Single slash only */
  unit_begin("__path_is_absolute__ - Single slash only");
  isAbs = __path_is_absolute__((const Byte_t *) "/", 2);
  unit_assert_true(isAbs);
  unit_end();

  /* Test 11.2.3: Just a filename */
  unit_begin("__path_is_absolute__ - Just a filename");
  isAbs = __path_is_absolute__((const Byte_t *) "file.txt", 9);
  unit_assert_false(isAbs);
  unit_end();

  /* Test 11.2.4: Path starting with space */
  unit_begin("__path_is_absolute__ - Path starting with space");
  isAbs = __path_is_absolute__((const Byte_t *) " /home", 7);
  unit_assert_false(isAbs); /* Space before slash */
  unit_end();
}


static void test_path_is_absolute_null_pointer(void) {
  Base_t isAbs;

  unit_print("--- Section 11.3: __path_is_absolute__ Null Pointer Tests ---");

  /* Test 11.3.1: Null path pointer */
  unit_begin("__path_is_absolute__ - Null path pointer");
  isAbs = __path_is_absolute__(null, 0);
  unit_assert_false(isAbs); /* Should return false for null */
  unit_end();

  /* Test 11.3.2: Valid pointer (reference) */
  unit_begin("__path_is_absolute__ - Valid pointer (reference test)");
  isAbs = __path_is_absolute__((const Byte_t *) "/home", 6);
  unit_assert_true(isAbs);
  unit_end();
}


/* ============================================================================
 * SECTION 12: PATH DIRNAME (__path_dirname__) TESTS
 * ============================================================================
 */
static void test_path_dirname_basic(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 12.1: __path_dirname__ Basic Tests ---");

  /* Test 12.1.1: Simple path */
  unit_begin("__path_dirname__ - Simple path");
  result = __path_dirname__(dest, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE, 20);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/home/user", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 12.1.2: Root level file. The directory holding "/file.txt" is the
   * root, "/" (what "cd .." from a first-level directory relies on). */
  unit_begin("__path_dirname__ - Root level file");
  result = __path_dirname__(dest, (const Byte_t *) "/file.txt", TEST_PATH_BUFFER_SIZE, 10);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 12.1.3: Deep nested path */
  unit_begin("__path_dirname__ - Deep nested path");
  result = __path_dirname__(dest, (const Byte_t *) "/a/b/c/d/e/f.txt", TEST_PATH_BUFFER_SIZE, 17);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/a/b/c/d/e", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 12.1.4: Directory path (with trailing slash) */
  unit_begin("__path_dirname__ - Directory path");
  result = __path_dirname__(dest, (const Byte_t *) "/home/user/", TEST_PATH_BUFFER_SIZE, 12);
  unit_assert_ok(result);
  /* Either reading is defensible: the POSIX answer "/home", or the path with
   * its trailing slash dropped, "/home/user". Anything else is wrong. */
  unit_assert_true((0 == __strncmp__(dest, (const Byte_t *) "/home", TEST_BUFFER_SIZE_LARGE)) || (0 == __strncmp__(dest,
    (const Byte_t *) "/home/user", TEST_BUFFER_SIZE_LARGE)));
  unit_end();
}


static void test_path_dirname_edge_cases(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Byte_t smallDest[5];
  Return_t result;

  unit_print("--- Section 12.2: __path_dirname__ Edge Cases ---");

  /* Test 12.2.1: Root path */
  unit_begin("__path_dirname__ - Root path");
  result = __path_dirname__(dest, (const Byte_t *) "/", TEST_PATH_BUFFER_SIZE, 2);
  unit_assert_ok(result); /* The root is its own parent */
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "/", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 12.2.2: No slashes (relative file) */
  unit_begin("__path_dirname__ - No slashes (relative file)");
  result = __path_dirname__(dest, (const Byte_t *) "file.txt", TEST_PATH_BUFFER_SIZE, 9);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) ".", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 12.2.3: Empty path */
  unit_begin("__path_dirname__ - Empty path");
  result = __path_dirname__(dest, (const Byte_t *) "", TEST_PATH_BUFFER_SIZE, 1);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) ".", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 12.2.4: Buffer too small */
  unit_begin("__path_dirname__ - Buffer too small");
  result = __path_dirname__(smallDest, (const Byte_t *) "/home/user/very/long/path", 5, 26);
  unit_assert_not_ok(result); /* Should fail */
  unit_end();
}


static void test_path_dirname_null_pointers(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 12.3: __path_dirname__ Null Pointer Tests ---");

  /* Test 12.3.1: Null destination */
  unit_begin("__path_dirname__ - Null destination pointer");
  result = __path_dirname__(null, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE, 20);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 12.3.2: Null path */
  unit_begin("__path_dirname__ - Null path pointer");
  result = __path_dirname__(dest, null, TEST_PATH_BUFFER_SIZE, 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 12.3.3: Both null */
  unit_begin("__path_dirname__ - Both pointers null");
  result = __path_dirname__(null, null, TEST_PATH_BUFFER_SIZE, 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 12.3.4: Zero buffer size */
  unit_begin("__path_dirname__ - Zero buffer size");
  result = __path_dirname__(dest, (const Byte_t *) "/home/user", 0, 11);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 12.3.5: Valid parameters (reference) */
  unit_begin("__path_dirname__ - Valid parameters (reference test)");
  result = __path_dirname__(dest, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE, 20);
  unit_assert_ok(result);
  unit_end();
}


/* ============================================================================
 * SECTION 13: PATH BASENAME (__path_basename__) TESTS
 * ============================================================================
 */
static void test_path_basename_basic(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 13.1: __path_basename__ Basic Tests ---");

  /* Test 13.1.1: Simple path */
  unit_begin("__path_basename__ - Simple path");
  result = __path_basename__(dest, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE, 20);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "file.txt", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 13.1.2: Root level file */
  unit_begin("__path_basename__ - Root level file");
  result = __path_basename__(dest, (const Byte_t *) "/file.txt", TEST_PATH_BUFFER_SIZE, 10);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "file.txt", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 13.1.3: Just filename */
  unit_begin("__path_basename__ - Just filename (no path)");
  result = __path_basename__(dest, (const Byte_t *) "file.txt", TEST_PATH_BUFFER_SIZE, 9);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "file.txt", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 13.1.4: Deep nested path */
  unit_begin("__path_basename__ - Deep nested path");
  result = __path_basename__(dest, (const Byte_t *) "/a/b/c/d/e/file.txt", TEST_PATH_BUFFER_SIZE, 20);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "file.txt", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();
}


static void test_path_basename_edge_cases(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Byte_t smallDest[5];
  Return_t result;

  unit_print("--- Section 13.2: __path_basename__ Edge Cases ---");

  /* Test 13.2.1: Path with trailing slash */
  unit_begin("__path_basename__ - Path with trailing slash");
  result = __path_basename__(dest, (const Byte_t *) "/home/user/", TEST_PATH_BUFFER_SIZE, 12);
  unit_assert_ok(result);
  /* Behavior may vary - could be empty or "user" - but nothing else */
  unit_assert_true((0 == __strncmp__(dest, (const Byte_t *) "", TEST_BUFFER_SIZE_LARGE)) || (0 == __strncmp__(dest,
    (const Byte_t *) "user", TEST_BUFFER_SIZE_LARGE)));
  unit_end();

  /* Test 13.2.2: Root path. The root has a name to report: "/" (POSIX) or
   * "." (this file's original expectation). An empty name is neither. */
  unit_begin("__path_basename__ - Root path");
  result = __path_basename__(dest, (const Byte_t *) "/", TEST_PATH_BUFFER_SIZE, 2);
  unit_assert_ok(result);
  unit_assert_true((0 == __strncmp__(dest, (const Byte_t *) "/", TEST_BUFFER_SIZE_LARGE)) || (0 == __strncmp__(dest,
    (const Byte_t *) ".", TEST_BUFFER_SIZE_LARGE)));
  unit_end();

  /* Test 13.2.3: Empty path */
  unit_begin("__path_basename__ - Empty path");
  result = __path_basename__(dest, (const Byte_t *) "", TEST_PATH_BUFFER_SIZE, 1);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) ".", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 13.2.4: Filename with no extension */
  unit_begin("__path_basename__ - Filename with no extension");
  result = __path_basename__(dest, (const Byte_t *) "/home/user/readme", TEST_PATH_BUFFER_SIZE, 18);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest, (const Byte_t *) "readme", TEST_BUFFER_SIZE_LARGE), 0);
  unit_end();

  /* Test 13.2.5: Buffer too small */
  unit_begin("__path_basename__ - Buffer too small");
  result = __path_basename__(smallDest, (const Byte_t *) "/very_long_filename.txt", 5, 24);
  unit_assert_not_ok(result); /* Should fail */
  unit_end();
}


static void test_path_basename_null_pointers(void) {
  Byte_t dest[TEST_PATH_BUFFER_SIZE];
  Return_t result;

  unit_print("--- Section 13.3: __path_basename__ Null Pointer Tests ---");

  /* Test 13.3.1: Null destination */
  unit_begin("__path_basename__ - Null destination pointer");
  result = __path_basename__(null, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE, 20);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 13.3.2: Null path */
  unit_begin("__path_basename__ - Null path pointer");
  result = __path_basename__(dest, null, TEST_PATH_BUFFER_SIZE, 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 13.3.3: Both null */
  unit_begin("__path_basename__ - Both pointers null");
  result = __path_basename__(null, null, TEST_PATH_BUFFER_SIZE, 0);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 13.3.4: Zero buffer size */
  unit_begin("__path_basename__ - Zero buffer size");
  result = __path_basename__(dest, (const Byte_t *) "/home/user/file.txt", 0, 20);
  unit_assert_not_ok(result);
  unit_end();

  /* Test 13.3.5: Valid parameters (reference) */
  unit_begin("__path_basename__ - Valid parameters (reference test)");
  result = __path_basename__(dest, (const Byte_t *) "/home/user/file.txt", TEST_PATH_BUFFER_SIZE, 20);
  unit_assert_ok(result);
  unit_end();
}


/* ============================================================================
 * SECTION 14: NON-NULL-TERMINATED STRING TESTS
 * ============================================================================
 * Every string and path helper takes an explicit size for each string it
 * reads. The contract these tests hold the helpers to is the one those size
 * parameters exist for: a string may fill its whole buffer without a null
 * terminator, and a helper must never read a byte at or beyond the size it was
 * given.
 *
 * TEST METHODOLOGY:
 * Each test places an 8-byte string with no terminator in a larger buffer and
 * puts a different, non-null byte ('Z' or '/') straight after it, followed by
 * the terminator. A helper that honours its size parameter never sees that
 * byte; a helper that reads past the size picks it up and its result changes,
 * so the over-read shows up as a wrong answer rather than going unnoticed.
 *
 * Helpers that have no size for a given string (the source of __strcat__())
 * are tested with a terminated string and with a destination size that
 * truncates, to check they never write past the size they were given.
 * ============================================================================
 */


static void test_non_null_terminated_strings(void) {
  /* An 8-byte string with no terminator, followed by a byte a bounded reader
   * must never see. */
  static const Byte_t text8Z[] = {
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'Z', '\0'
  };
  static const Byte_t text8Y[] = {
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'Y', '\0'
  };
  static const Byte_t text8Slash[] = {
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', '/', 'Z', '\0'
  };
  static const Byte_t base8Z[] = {
    'A', 'B', 'C', 'D', 'E', 'F', 'G', '/', 'Z', '\0'
  };
  static const Byte_t absolute8Z[] = {
    '/', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'Z', '\0'
  };
  Byte_t dest_buffer[32];
  Size_t len;
  Base_t cmp;
  Return_t result;
  Byte_t *ptr;
  Size_t i;


  unit_print("=== SECTION 14: NON-NULL-TERMINATED STRING TESTS ===");
  unit_print("--- A helper must never read at or beyond the size it is given ---");

  /* ========================================================================
   * TEST 14.1: __strnlen__() stops at the size it is given
   * ======================================================================== */
  unit_begin("__strnlen__() should handle (NOW SAFE) non-null-terminated buffer");
  len = __strnlen__(text8Z, 8);
  unit_assert_equal(len, 8);
  len = __strnlen__(text8Z, 3);
  unit_assert_equal(len, 3);
  unit_end();

  /* ========================================================================
   * TEST 14.2: __strncmp__() ignores bytes beyond the size
   * The strings differ only in the byte after the first eight.
   * ======================================================================== */
  unit_begin("__strncmp__() should handle non-null-terminated strings");
  cmp = __strncmp__(text8Z, text8Y, 8);
  unit_assert_equal(cmp, STRCMP_EQUAL);
  unit_end();

  /* ========================================================================
   * TEST 14.3: __strncmp__() sees the difference once it is inside the size
   * ======================================================================== */
  unit_begin("__strncmp__() should handle non-null-terminated strings (SAFE)");
  cmp = __strncmp__(text8Z, text8Y, 9);
  unit_assert_not_equal(cmp, STRCMP_EQUAL);
  unit_end();

  /* ========================================================================
   * TEST 14.4: __strcpy__() copies a terminated source and never writes past
   * the destination size, terminating what it copied.
   * ======================================================================== */
  unit_begin("__strcpy__() should handle non-null-terminated source");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __strcpy__(dest_buffer, text8Z, 32);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "ABCDEFGHZ", 32), STRCMP_EQUAL);

  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __strcpy__(dest_buffer, text8Z, 5);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "ABCD", 32), STRCMP_EQUAL);
  unit_assert_equal(dest_buffer[5], 0xCCu);
  unit_end();

  /* ========================================================================
   * TEST 14.5: __strncpy__() copies exactly size bytes from an unterminated
   * source and touches nothing after them.
   * ======================================================================== */
  unit_begin("__strncpy__() should handle non-null-terminated source (SAFE)");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __strncpy__(dest_buffer, text8Z, 8);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, text8Z, 8), STRCMP_EQUAL);
  unit_assert_equal(dest_buffer[8], 0xCCu);
  unit_end();

  /* ========================================================================
   * TEST 14.6: __strcat__() refuses a destination that already fills its
   * size (no room for even the terminator) and leaves it untouched.
   * ======================================================================== */
  unit_begin("__strcat__() should handle non-null-terminated destination");
  for(i = 0; i < 8; i++) {
    dest_buffer[i] = (Byte_t) ('X' + i);
  }
  dest_buffer[8] = 'Q';
  dest_buffer[9] = '\0';
  result = __strcat__(dest_buffer, (const Byte_t *) "Y", 8);
  unit_assert_not_ok(result);

  for(i = 0; i < 8; i++) {
    unit_assert_equal(dest_buffer[i], (Byte_t) ('X' + i));
  }

  unit_assert_equal(dest_buffer[8], 'Q');
  unit_end();

  /* ========================================================================
   * TEST 14.7: __strcat__() appends a terminated source and truncates at the
   * destination size without writing past it.
   * ======================================================================== */
  unit_begin("__strcat__() should handle non-null-terminated source");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  dest_buffer[0] = 'X';
  dest_buffer[1] = '\0';
  result = __strcat__(dest_buffer, text8Z, 32);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "XABCDEFGHZ", 32), STRCMP_EQUAL);

  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  dest_buffer[0] = 'X';
  dest_buffer[1] = '\0';
  result = __strcat__(dest_buffer, text8Z, 5);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "XABC", 32), STRCMP_EQUAL);
  unit_assert_equal(dest_buffer[5], 0xCCu);
  unit_end();

  /* ========================================================================
   * TEST 14.8: __strnchr__() does not find a character that lies just past
   * the size it was given.
   * ======================================================================== */
  unit_begin("__strnchr__() should handle non-null-terminated string");
  ptr = __strnchr__(text8Z, 'Z', 8);
  unit_assert_null(ptr);
  ptr = __strnchr__(text8Z, 'H', 8);
  unit_assert_true(ptr == &text8Z[7]);
  unit_end();

  /* ========================================================================
   * TEST 14.9: __strnrchr__() does not find a character that lies just past
   * the size it was given.
   * ======================================================================== */
  unit_begin("__strnrchr__() should handle non-null-terminated string");
  ptr = __strnrchr__(text8Z, 'Z', 8);
  unit_assert_null(ptr);
  ptr = __strnrchr__(text8Z, 'A', 8);
  unit_assert_true(ptr == &text8Z[0]);
  unit_end();

  /* ========================================================================
   * TEST 14.10: __path_join__() with an unterminated 8-byte base "ABCDEFG/"
   * followed by 'Z'. Only baseSize bytes belong to the base, so the result is
   * "ABCDEFG/file".
   * ======================================================================== */
  unit_begin("__path_join__() should handle non-null-terminated base");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __path_join__(dest_buffer, base8Z, (const Byte_t *) "file", 32, 8, 5);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "ABCDEFG/file", 32), STRCMP_EQUAL);
  unit_end();

  /* ========================================================================
   * TEST 14.11: __path_join__() with an unterminated 8-byte path component
   * followed by 'Z', both relative and absolute. Only pathSize bytes belong to
   * the path.
   * ======================================================================== */
  unit_begin("__path_join__() should handle non-null-terminated path");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __path_join__(dest_buffer, (const Byte_t *) "/home", text8Z, 32, 6, 8);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "/home/ABCDEFGH", 32), STRCMP_EQUAL);

  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __path_join__(dest_buffer, (const Byte_t *) "/home", absolute8Z, 32, 6, 8);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "/BCDEFGH", 32), STRCMP_EQUAL);
  unit_end();

  /* ========================================================================
   * TEST 14.12: __path_normalize__() given an 8-byte buffer that the path
   * fills completely. The byte after the buffer is not part of the path and
   * must be neither read into the result nor overwritten; the path itself is
   * already normal, so it must not change either (an error is acceptable,
   * turning it into something else is not).
   * ======================================================================== */
  unit_begin("__path_normalize__() should handle non-null-terminated path");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }

  for(i = 0; i < 8; i++) {
    dest_buffer[i] = text8Z[i];
  }
  dest_buffer[8] = 'Z';
  dest_buffer[9] = '\0';
  (void) __path_normalize__(dest_buffer, 8);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "ABCDEFGH", 8), STRCMP_EQUAL);
  unit_assert_equal(dest_buffer[8], 'Z');
  unit_end();

  /* ========================================================================
   * TEST 14.13: __path_is_absolute__() looks only inside the size it is given
   * ======================================================================== */
  unit_begin("__path_is_absolute__() should handle non-null-terminated path");
  unit_assert_false(__path_is_absolute__(text8Z, 8));
  unit_assert_true(__path_is_absolute__(absolute8Z, 8));
  unit_assert_false(__path_is_absolute__(absolute8Z, 0));
  unit_end();

  /* ========================================================================
   * TEST 14.14: __path_dirname__() of the unterminated "ABCDEFGH" followed by
   * a slash. The slash lies outside the path, so the path has no directory
   * part and the result is ".".
   * ======================================================================== */
  unit_begin("__path_dirname__() should handle non-null-terminated path");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __path_dirname__(dest_buffer, text8Slash, 32, 8);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) ".", 32), STRCMP_EQUAL);
  unit_end();

  /* ========================================================================
   * TEST 14.15: __path_basename__() of the unterminated "ABCDEFGH" followed by
   * 'Z'. The whole path is the base name: "ABCDEFGH".
   * ======================================================================== */
  unit_begin("__path_basename__() should handle non-null-terminated path");
  for(i = 0; i < 32; i++) {
    dest_buffer[i] = 0xCCu;
  }
  result = __path_basename__(dest_buffer, text8Z, 32, 8);
  unit_assert_ok(result);
  unit_assert_equal(__strncmp__(dest_buffer, (const Byte_t *) "ABCDEFGH", 32), STRCMP_EQUAL);
  unit_end();

  unit_print("=== SECTION 14 COMPLETE: NON-NULL-TERMINATED TESTS ===");
}
