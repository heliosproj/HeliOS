/*UNCRUSTIFY-OFF*/
/**
 * @file sys_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Comprehensive unit test harness for system (sys)
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "sys_harness.h"
#include "../../src/sys.h"
#include "../../src/console.h"
#include "test.h"


/* Test constants */
#define ASSERT_TEST_VALUE_256 0x100
#define ASSERT_TEST_VALUE_512 0x200
#define INIT_CALL_COUNT 5 /* Number of times to call xSystemInit */
#define STRESS_INIT_COUNT 100 /* Stress test initialization count */
#define TEST_POINTER_ADDR 0x12345678u /* Arbitrary test address */
#define MAX_CONCURRENT_CALLS 50 /* Maximum concurrent system calls */
/* Helper function prototypes */
static void test_system_initialization(void);
static void test_system_information(void);
static void test_system_critical_functions(void);
static void test_enhanced_assertions(void);
static void test_null_pointer_validation(void);
static void test_system_info_stress(void);
static void test_system_info_content_validation(void);
static void test_concurrent_system_operations(void);
static void test_assertion_boundary_conditions(void);
static void test_scheduler_state_integration(void);
static void sys_test_task(Task_t *task_, TaskParm_t *parm_);
static Base_t sys_fresh_with_task(Task_t **task_);
static Base_t sys_host_is_little_endian(void);


/* A task that does nothing, so that the scheduler has a task list */
static void sys_test_task(Task_t *task_, TaskParm_t *parm_) {
  (void) task_;
  (void) parm_;
}


/* Resets the kernel, initializes it once and creates one task */
static Base_t sys_fresh_with_task(Task_t **task_) {
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  Base_t i;


  for(i = 0x0u; i < CONFIG_TASK_NAME_BYTES; i++) {
    name[i] = 0x0u;
  }

  name[0] = 'S';
  name[1] = 'Y';
  name[2] = 'S';
  reset();

  if(OK(xSystemInit()) && OK(xTaskCreate(task_, name, sys_test_task, null))) {
    return(true);
  }

  return(false);
}


static Base_t sys_host_is_little_endian(void) {
  union {
    HalfWord_t word;
    Byte_t bytes[2];
  } probe;


  probe.word = 0x0102u;

  return((0x02u == probe.bytes[0]) ? true : false);
}


void sys_harness(void) {
  unit_print("=== COMPREHENSIVE SYSTEM TEST SUITE ===");
  test_system_initialization();
  test_system_information();
  test_null_pointer_validation();
  test_system_info_stress();
  test_system_info_content_validation();
  test_system_critical_functions();
  test_enhanced_assertions();
  test_assertion_boundary_conditions();
  test_concurrent_system_operations();
  test_scheduler_state_integration();
  unit_print("=== SYSTEM TEST SUITE COMPLETE ===");
}


/* ============================================================================
 * SECTION 1: SYSTEM INITIALIZATION
 * ============================================================================
 */
static void test_system_initialization(void) {
  Base_t i;


  unit_print("--- Section 1: System Initialization ---");


  /* Test 1.1: Single initialization call succeeds */
  unit_begin("System initialization succeeds on first call");
  unit_assert_ok(xSystemInit());
  unit_end();


  /* Test 1.2: HeliOS.h, xSystemInit(): "This function can only be called
   * ONCE. Subsequent calls will return ReturnError" */
  unit_begin("System initialization rejects repeated calls");

  for(i = 0x0u; i < INIT_CALL_COUNT; i++) {
    unit_assert_not_ok(xSystemInit());
  }

  unit_end();


  /* Test 1.3: Stress test - initialize a freshly reset kernel many times */
  unit_begin("System initializes again after every reset");

  for(i = 0x0u; i < STRESS_INIT_COUNT; i++) {
    reset();
    unit_assert_ok(xSystemInit());
  }

  unit_end();


  /* Test 1.4: Only the first of several consecutive calls succeeds */
  unit_begin("Only the first of consecutive initializations succeeds");
  reset();
  unit_assert_ok(xSystemInit());
  unit_assert_not_ok(xSystemInit());
  unit_assert_not_ok(xSystemInit());
  unit_end();


  /* Test 1.5: A rejected call leaves the running system alone */
  unit_begin("System maintains initialization state across calls");
  {
    volatile Addr_t *ptr = null;
    Size_t size = 0x0u;


    reset();
    unit_assert_ok(xSystemInit());
    unit_assert_ok(xMemAlloc(&ptr, 0x40u));
    unit_assert_not_ok(xSystemInit());
    unit_assert_ok(xMemGetSize(ptr, &size));
    unit_assert_ok(xMemFree(ptr));
  } unit_end();
}


/* ============================================================================
 * SECTION 2: SYSTEM INFORMATION
 * ============================================================================
 */
static void test_system_information(void) {
  SystemInfo_t *info = null;


  unit_print("--- Section 2: System Information ---");


  /* Test 2.1: System information retrieval */
  unit_begin("System information retrieval returns valid product data");
  unit_assert_ok(xSystemGetSystemInfo(&info));
  unit_assert_not_null(info);


  /* Verify system info contains valid data: the product name is always
   * "HeliOS" */
  unit_assert_equal(memcmp((const void *) info->productName, "HeliOS", OS_PRODUCT_NAME_SIZE), 0x0u);


  /* Free allocated memory */
  unit_assert_ok(xMemFree(info));
  unit_end();


  /* Test 2.2: System info structure validity */
  unit_begin("System info structure contains valid fields");
  unit_assert_ok(xSystemGetSystemInfo(&info));
  unit_assert_not_null(info);


  /* Check product name fills its field */
  unit_assert_equal(__strnlen__(info->productName, OS_PRODUCT_NAME_SIZE), OS_PRODUCT_NAME_SIZE);


  /* Check version components match the version macros */
  unit_assert_equal(info->majorVersion, OS_MAJOR_VERSION_NO);
  unit_assert_equal(info->minorVersion, OS_MINOR_VERSION_NO);
  unit_assert_equal(info->patchVersion, OS_PATCH_VERSION_NO);
  unit_assert_ok(xMemFree(info));
  unit_end();


  /* Test 2.3: Multiple consecutive info retrievals */
  unit_begin("Multiple system info retrievals work correctly");
  {
    SystemInfo_t *info1 = null;
    SystemInfo_t *info2 = null;
    SystemInfo_t *info3 = null;


    unit_assert_ok(xSystemGetSystemInfo(&info1));
    unit_assert_ok(xSystemGetSystemInfo(&info2));
    unit_assert_ok(xSystemGetSystemInfo(&info3));
    unit_assert_not_null(info1);
    unit_assert_not_null(info2);
    unit_assert_not_null(info3);


    /* Verify all return same product name */
    unit_assert_equal(__strncmp__(info1->productName, info2->productName, OS_PRODUCT_NAME_SIZE), 0x0u);
    unit_assert_equal(__strncmp__(info2->productName, info3->productName, OS_PRODUCT_NAME_SIZE), 0x0u);


    /* Verify version numbers match */
    unit_assert_equal(info1->majorVersion, info2->majorVersion);
    unit_assert_equal(info2->majorVersion, info3->majorVersion);
    unit_assert_ok(xMemFree(info1));
    unit_assert_ok(xMemFree(info2));
    unit_assert_ok(xMemFree(info3));
  } unit_end();


  /* Test 2.4: System info after initialization */
  unit_begin("System info retrieval works after reinitialization");
  reset();
  unit_assert_ok(xSystemInit());
  unit_assert_ok(xSystemGetSystemInfo(&info));
  unit_assert_not_null(info);
  unit_assert_true(info->productName[0] != '\0');
  unit_assert_ok(xMemFree(info));
  unit_end();
}


/* ============================================================================
 * SECTION 3: null POINTER VALIDATION
 * ============================================================================
 */
static void test_null_pointer_validation(void) {
  unit_print("--- Section 3: null Pointer Validation ---");


  /* Test 3.1: null pointer in xSystemGetSystemInfo */
  unit_begin("xSystemGetSystemInfo rejects null pointer");
  unit_assert_not_ok(xSystemGetSystemInfo(null));
  unit_end();


  /* Test 3.2: Multiple null pointer calls */
  unit_begin("Multiple null pointer calls handled consistently");
  unit_assert_not_ok(xSystemGetSystemInfo(null));
  unit_assert_not_ok(xSystemGetSystemInfo(null));
  unit_assert_not_ok(xSystemGetSystemInfo(null));
  unit_end();


  /* Test 3.3: null pointer alternating with valid calls */
  unit_begin("null pointer validation doesn't affect valid calls");
  {
    SystemInfo_t *info = null;


    unit_assert_not_ok(xSystemGetSystemInfo(null));
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree(info));
    info = null;
    unit_assert_not_ok(xSystemGetSystemInfo(null));
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree(info));
  } unit_end();
}


/* ============================================================================
 * SECTION 4: SYSTEM INFO STRESS TESTING
 * ============================================================================
 */
static void test_system_info_stress(void) {
  Base_t i;
  SystemInfo_t *infoArray[50];


  unit_print("--- Section 4: System Info Stress Testing ---");


  /* Test 4.1: Rapid sequential info retrievals */
  unit_begin("Rapid sequential system info retrievals work correctly");

  for(i = 0x0u; i < 50; i++) {
    infoArray[i] = null;
    unit_assert_ok(xSystemGetSystemInfo(&infoArray[i]));
    unit_assert_not_null(infoArray[i]);
  }


  /* Verify all have valid data */
  for(i = 0x0u; i < 50; i++) {
    unit_assert_true(infoArray[i]->productName[0] != '\0');
  }


  /* Free all */
  for(i = 0x0u; i < 50; i++) {
    unit_assert_ok(xMemFree(infoArray[i]));
  }

  unit_end();


  /* Test 4.2: Interleaved allocate and free */
  unit_begin("Interleaved system info allocate and free operations");

  for(i = 0x0u; i < 25; i++) {
    SystemInfo_t *info1 = null;
    SystemInfo_t *info2 = null;


    unit_assert_ok(xSystemGetSystemInfo(&info1));
    unit_assert_ok(xSystemGetSystemInfo(&info2));
    unit_assert_not_null(info1);
    unit_assert_not_null(info2);
    unit_assert_ok(xMemFree(info1));
    unit_assert_ok(xMemFree(info2));
  }

  unit_end();


  /* Test 4.3: System info with memory pressure */
  unit_begin("System info retrieval under memory pressure");
  {
    volatile Addr_t *memBlocks[20];
    SystemInfo_t *info = null;


    /* Allocate some memory to create pressure */
    for(i = 0x0u; i < 20; i++) {
      memBlocks[i] = null;
      unit_assert_ok(xMemAlloc(&memBlocks[i], 512));
    }


    /* Try to get system info */
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree(info));


    /* Free memory blocks */
    for(i = 0x0u; i < 20; i++) {
      if(null != memBlocks[i]) {
        unit_assert_ok(xMemFree(memBlocks[i]));
      }
    }
  } unit_end();
}


/* ============================================================================
 * SECTION 5: SYSTEM INFO CONTENT VALIDATION
 * ============================================================================
 */
static void test_system_info_content_validation(void) {
  SystemInfo_t *info = null;


  unit_print("--- Section 5: System Info Content Validation ---");


  /* Test 5.1: Product name format validation */
  unit_begin("Product name has valid format");
  unit_assert_ok(xSystemGetSystemInfo(&info));
  unit_assert_not_null(info);


  /* Check product name is valid: every byte is printable */
  {
    Base_t k;


    for(k = 0x0u; k < OS_PRODUCT_NAME_SIZE; k++) {
      unit_assert_true((info->productName[k] >= 0x20u) && (info->productName[k] <= 0x7Eu));
    }
  }
  unit_assert_ok(xMemFree(info));
  unit_end();


  /* Test 5.2: Version number consistency */
  unit_begin("Version numbers are consistent across calls");
  {
    SystemInfo_t *info1 = null;
    SystemInfo_t *info2 = null;


    unit_assert_ok(xSystemGetSystemInfo(&info1));
    unit_assert_ok(xSystemGetSystemInfo(&info2));
    unit_assert_equal(info1->majorVersion, info2->majorVersion);
    unit_assert_equal(info1->minorVersion, info2->minorVersion);
    unit_assert_equal(info1->patchVersion, info2->patchVersion);
    unit_assert_ok(xMemFree(info1));
    unit_assert_ok(xMemFree(info2));
  } unit_end();


  /* Test 5.3: Little endian flag consistency */
  unit_begin("Little endian flag remains consistent");
  {
    SystemInfo_t *info1 = null;
    SystemInfo_t *info2 = null;


    unit_assert_ok(xSystemGetSystemInfo(&info1));
    unit_assert_ok(xSystemGetSystemInfo(&info2));


    /* Little endian flag should be consistent and match the host */
    unit_assert_equal(info1->littleEndian, info2->littleEndian);
    unit_assert_equal(info1->littleEndian, sys_host_is_little_endian());
    unit_assert_ok(xMemFree(info1));
    unit_assert_ok(xMemFree(info2));
  } unit_end();


  /* Test 5.4: Number of tasks field exists */
  unit_begin("Number of tasks field is accessible");
  {
    Base_t tasks = 0xFFu;


    unit_assert_ok(xTaskGetNumberOfTasks(&tasks));
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);


    /* Check numberOfTasks matches the task list */
    unit_assert_equal(info->numberOfTasks, tasks);
  }
  unit_assert_ok(xMemFree(info));
  unit_end();
}


/* ============================================================================
 * SECTION 6: SYSTEM CRITICAL FUNCTIONS
 * ============================================================================
 */
static void test_system_critical_functions(void) {
  unit_print("--- Section 6: System Critical Functions ---");


  /* Test 6.1: System initialization continues normal operation */
  unit_begin("System initialization allows continued operation");


  /* Initialize system */
  reset();
  unit_assert_ok(xSystemInit());


  /* Verify operations work after init */
  {
    SystemInfo_t *info = null;


    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree(info));
  } unit_end();


  /* Test 6.2: System functions available after initialization */
  unit_begin("All system functions available after initialization");
  reset();
  unit_assert_ok(xSystemInit());


  /* Test that we can call various system functions */
  {
    SystemInfo_t *info = null;


    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree(info));
  } unit_end();


  /* Test 6.3: System state maintained across operations */
  unit_begin("System state maintained across various operations");
  reset();
  unit_assert_ok(xSystemInit());


  /* Do some operations */
  {
    volatile Addr_t *ptr = null;
    SystemInfo_t *info = null;


    unit_assert_ok(xMemAlloc(&ptr, 100));
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(ptr);
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree(ptr));
    unit_assert_ok(xMemFree(info));
  } unit_end();
}


/* ============================================================================
 * SECTION 7: ENHANCED ASSERTION MACROS
 * ============================================================================
 */
static void test_enhanced_assertions(void) {
  Size_t size1 = ASSERT_TEST_VALUE_256;
  Size_t size2 = ASSERT_TEST_VALUE_256;
  Size_t size3 = ASSERT_TEST_VALUE_512;
  Base_t *ptr1 = null;
  Base_t *ptr2 = (Base_t *) TEST_POINTER_ADDR;
  Base_t zero = 0x0u;
  Base_t one = 0x1u;


  unit_print("--- Section 7: Enhanced Assertion Macros ---");


  /* Test 7.1: Equality checks */
  unit_begin("Assertion equality checks work correctly");


  /* These should pass */
  unit_assert_equal(size1, size2);
  unit_assert_equal(ASSERT_TEST_VALUE_256, size1);
  unit_assert_equal(0x100, ASSERT_TEST_VALUE_256);
  unit_end();


  /* Test 7.2: Inequality checks */
  unit_begin("Assertion inequality checks work correctly");


  /* These should pass */
  unit_assert_not_equal(size1, size3);
  unit_assert_not_equal(ASSERT_TEST_VALUE_256, ASSERT_TEST_VALUE_512);
  unit_assert_not_equal(0x100, 0x200);
  unit_end();


  /* Test 7.3: Pointer checks */
  unit_begin("Assertion pointer checks work correctly");


  /* These should pass */
  unit_assert_null(ptr1);
  unit_assert_not_null(ptr2);
  unit_end();


  /* Test 7.4: Boolean checks */
  unit_begin("Assertion boolean checks work correctly");


  /* These should pass */
  unit_assert_true(size1 == size2);
  unit_assert_false(size1 == size3);
  unit_assert_true(one);
  unit_assert_false(zero);
  unit_assert_true(1);
  unit_assert_false(0);
  unit_end();


  /* Test 7.5: Complex expressions */
  unit_begin("Assertion macros handle complex expressions");
  unit_assert_true((size1 + size2) == (ASSERT_TEST_VALUE_256 * 2));
  unit_assert_false((size1 + size3) == size1);
  unit_assert_equal((size1 + size2), (ASSERT_TEST_VALUE_256 + ASSERT_TEST_VALUE_256));
  unit_end();
}


/* ============================================================================
 * SECTION 8: ASSERTION BOUNDARY CONDITIONS
 * ============================================================================
 */
static void test_assertion_boundary_conditions(void) {
  Size_t maxSize = 0xFFFFFFFF;
  Size_t minSize = 0x0u;
  Base_t *nullPtr = null;


  unit_print("--- Section 8: Assertion Boundary Conditions ---");


  /* Test 8.1: Maximum value comparisons */
  unit_begin("Assertions handle maximum value comparisons");
  unit_assert_equal(maxSize, 0xFFFFFFFF);
  unit_assert_not_equal(maxSize, minSize);
  unit_assert_true(maxSize > minSize);
  unit_end();


  /* Test 8.2: Minimum value comparisons */
  unit_begin("Assertions handle minimum value comparisons");
  unit_assert_equal(minSize, 0x0u);
  unit_assert_not_equal(minSize, maxSize);
  unit_assert_false(minSize > maxSize);
  unit_end();


  /* Test 8.3: null pointer edge cases */
  unit_begin("Assertions handle null pointer edge cases");
  unit_assert_null(nullPtr);
  unit_assert_null(null);
  unit_assert_true(nullPtr == null);
  unit_end();


  /* Test 8.4: Boundary value comparisons */
  unit_begin("Assertions handle boundary value comparisons");
  {
    Size_t a = 0xFFFFFFFF;
    Size_t b = 0x1u;


    /* Test max value comparisons */
    unit_assert_equal(a, maxSize);
    unit_assert_not_equal(b, maxSize);
    unit_assert_true(maxSize > b);
  } unit_end();


  /* Test 8.5: Zero comparisons */
  unit_begin("Assertions handle zero comparisons");
  unit_assert_equal(minSize, 0x0u);
  unit_assert_true(minSize == 0x0u);
  unit_assert_false(minSize != 0x0u);
  unit_assert_true(maxSize > minSize);
  unit_end();
}


/* ============================================================================
 * SECTION 9: CONCURRENT SYSTEM OPERATIONS
 * ============================================================================
 */
static void test_concurrent_system_operations(void) {
  Base_t i;


  unit_print("--- Section 9: Concurrent System Operations ---");


  /* Test 9.1: Repeated initialization calls on a running system */
  unit_begin("Repeated initialization calls are all rejected");
  reset();
  unit_assert_ok(xSystemInit());

  for(i = 0x0u; i < MAX_CONCURRENT_CALLS; i++) {
    unit_assert_not_ok(xSystemInit());
  }

  unit_end();


  /* Test 9.2: Concurrent system info retrievals */
  unit_begin("Concurrent system info retrievals work correctly");
  {
    SystemInfo_t *infoArray[25];
    Base_t j;


    /* Allocate multiple info structures */
    for(i = 0x0u; i < 25; i++) {
      infoArray[i] = null;
      unit_assert_ok(xSystemGetSystemInfo(&infoArray[i]));
      unit_assert_not_null(infoArray[i]);
    }


    /* Verify all have consistent data */
    for(i = 0x0u; i < 24; i++) {
      unit_assert_equal(__strncmp__(infoArray[i]->productName, infoArray[i + 1]->productName, OS_PRODUCT_NAME_SIZE), 0x0u);
    }


    /* Free all */
    for(j = 0x0u; j < 25; j++) {
      unit_assert_ok(xMemFree(infoArray[j]));
    }
  } unit_end();


  /* Test 9.3: Interleaved init and info calls */
  unit_begin("Interleaved init and info calls work correctly");

  for(i = 0x0u; i < 10; i++) {
    SystemInfo_t *info = null;


    reset();
    unit_assert_ok(xSystemInit());
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree(info));
  }

  unit_end();


  /* Test 9.4: Rapid system operations */
  unit_begin("System info keeps working across rejected reinitializations");
  reset();
  unit_assert_ok(xSystemInit());

  for(i = 0x0u; i < 20; i++) {
    SystemInfo_t *info = null;


    unit_assert_not_ok(xSystemInit());
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);
    unit_assert_ok(xMemFree((Addr_t *) info));
  }

  unit_end();
}


/* ============================================================================
 * SECTION 10: SCHEDULER STATE INTEGRATION
 * ============================================================================
 */
static void test_scheduler_state_integration(void) {
  unit_print("--- Section 10: Scheduler State Integration ---");


  /* Test 10.1: System info retrieval with scheduler operations */
  unit_begin("System info works with scheduler state checks");
  {
    SystemInfo_t *info = null;
    SchedulerState_t schedState;
    Task_t *task = null;


    unit_assert_true(sys_fresh_with_task(&task));
    unit_assert_ok(xSystemGetSystemInfo(&info));
    unit_assert_not_null(info);


    /* Get the scheduler state and verify it's valid */
    unit_assert_ok(xTaskGetSchedulerState(&schedState));
    unit_assert_true((schedState == SchedulerStateRunning) || (schedState == SchedulerStateSuspended));

    unit_assert_ok(xMemFree((Addr_t *) info));
  } unit_end();


  /* Test 10.2: System operations across scheduler state changes */
  unit_begin("System operations work across scheduler state changes");
  {
    SystemInfo_t *info1 = null;
    SystemInfo_t *info2 = null;


    /* Get info in initial state */
    unit_assert_ok(xSystemGetSystemInfo(&info1));
    unit_assert_not_null(info1);


    /* Suspend the scheduler (the task list exists, so this must work) */
    unit_assert_ok(xTaskSuspendAll());


    /* Get info while suspended */
    unit_assert_ok(xSystemGetSystemInfo(&info2));
    unit_assert_not_null(info2);


    /* Verify info is consistent */
    unit_assert_equal(__strncmp__(info1->productName, info2->productName, OS_PRODUCT_NAME_SIZE), 0x0u);


    /* Resume scheduler */
    unit_assert_ok(xTaskResumeAll());
    unit_assert_ok(xMemFree((Addr_t *) info2));

    unit_assert_ok(xMemFree((Addr_t *) info1));
  } unit_end();


  /* Test 10.3: System initialization with scheduler state */
  unit_begin("Repeated initialization rejected in any scheduler state");
  {
    Task_t *task = null;


    /* Initialized once, with the scheduler running */
    unit_assert_true(sys_fresh_with_task(&task));
    unit_assert_not_ok(xSystemInit());


    /* Suspended */
    unit_assert_ok(xTaskSuspendAll());
    unit_assert_not_ok(xSystemInit());
    unit_assert_ok(xTaskResumeAll());


    /* Running again */
    unit_assert_not_ok(xSystemInit());
  } unit_end();


  /* Test 10.4: Rapid system calls with scheduler toggling */
  unit_begin("Rapid system calls work with scheduler state toggling");
  {
    Base_t i;


    Task_t *task = null;


    unit_assert_true(sys_fresh_with_task(&task));

    for(i = 0x0u; i < 10; i++) {
      SystemInfo_t *info = null;


      /* Toggle the scheduler between suspended and running */
      if(0x0u == (i & 0x1u)) {
        unit_assert_ok(xTaskSuspendAll());
      } else {
        unit_assert_ok(xTaskResumeAll());
      }

      unit_assert_not_ok(xSystemInit());
      unit_assert_ok(xSystemGetSystemInfo(&info));
      unit_assert_not_null(info);
      unit_assert_ok(xMemFree((Addr_t *) info));
    }
  } unit_end();
}