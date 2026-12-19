/*UNCRUSTIFY-OFF*/
/**
 * @file task_contract_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for tasks, the scheduler and direct-to-task notifications
 *
 * Every expected result in this file comes from the documented contract of a
 * syscall (its comment in HeliOS.h, config.h and README.md) or from the evident
 * design intent of the kernel, never from what the kernel happens to do. A
 * test that fails here points at a place where the kernel and its contract
 * disagree.
 *
 * Tests that would crash or hang the whole test binary when the kernel is
 * wrong run their scenario in a child process with a time limit, so a broken
 * kernel fails the test instead of stopping the suite.
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "task_contract_harness.h"
#include "test.h"

#include <signal.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/mman.h>


/* Limits and sizes used by the tests */
#define CT_BASE_MAX ((Base_t) ~((Base_t) 0x0u)) /* Largest Base_t value */
#define CT_TICKS_MAX ((Ticks_t) ~((Ticks_t) 0x0u)) /* Largest Ticks_t value */
#define CT_TIMES_MAX 32 /* Invocation times recorded per task */
#define CT_ORDER_MAX 512 /* Invocations recorded in the order log */
#define CT_CAP 400 /* Invocations after which any test task stops the scheduler */
#define CT_LONG_CAP 4000000ul /* Invocation cap for scenarios bounded by time */
#define CT_MANY 40 /* Tasks used by the list iteration tests */
#define CT_CYCLES 300 /* More task creations than an 8-bit id or count can tell apart */
#define CT_BIG 300 /* Live tasks created by the task count test */
#define CT_HFILL_MAX 64 /* Heap blocks used to fill the heap */
#define CT_KFILL_MAX 8192 /* Queues used to fill kernel memory */
#define CT_ISOLATED_SECONDS 3 /* Time limit for a scenario run in a child process */
#define CT_ISOLATED_CRASHED 0x100 /* Child process ended by a signal (crash or time limit) */
#define CT_ISOLATED_NOFORK 0x200 /* Child process could not be started */
#define CT_COUNT_ERROR 0xFFFFul /* ct_count() result when xTaskGetNumberOfTasks() fails */
#define CT_SENTINEL_BYTE 0x5Au /* Value an output must keep when a syscall fails */
#define CT_SENTINEL_TICKS 0x5A5Au /* Ticks value an output must keep when a syscall fails */
#define CT_LONG_PERIOD 0x2710u /* 10000 ticks, a period that never elapses during a test */
#define CT_STOP_TICKS 0x32u /* 50 ticks, how long "no run" scenarios let the scheduler run */
#define CT_LIMIT_TICKS 0x7D0u /* 2000 ticks, upper bound on a scenario that waits for an event */


/* What a test task records every time the scheduler runs it */
typedef struct CtRec_s CtRec_t;
struct CtRec_s {
  Base_t tag; /* Identifies the task in the order log */
  unsigned long runs; /* Number of times the task ran */
  Task_t *self; /* The task_ argument of the last run */
  TaskParm_t *parm; /* The parm_ argument of the last run */
  TaskState_t lastEntryState; /* The task's own state at the start of the last run */
  unsigned long ranSuspended; /* Runs that started while the task's own state was suspended */
  unsigned long stopAfterRuns; /* Call xTaskSuspendAll() on this run (0 = never) */
  Ticks_t stopAfterTicks; /* Call xTaskSuspendAll() once this many ticks have passed since the scheduler was started (0 = never) */
  Ticks_t busyTicks; /* Busy-wait this many ticks on every run */
  Base_t take; /* Take a pending notification on every run */
  unsigned long taken; /* Notifications taken */
  Base_t takenBytes; /* Byte count of the last notification taken */
  Byte_t takenValue[CONFIG_NOTIFICATION_VALUE_BYTES]; /* Value of the last notification taken */
  Ticks_t when[CT_TIMES_MAX]; /* Tick count at the start of each of the first CT_TIMES_MAX runs */
  void (*hook)(CtRec_t *rec_, Task_t *task_); /* Scenario-specific work done on every run */
};


/* Kernel memory statistics */
typedef struct CtKStat_s {
  Base_t ok;
  Word_t avail;
  Word_t allocs;
  Word_t frees;
} CtKStat_t;


/* Everything a syscall can observably change about one task */
typedef struct CtSnap_s {
  Base_t ok;
  Base_t id;
  TaskState_t state;
  Ticks_t period;
  Ticks_t wd;
  Base_t pending;
  Byte_t name[CONFIG_TASK_NAME_BYTES];
} CtSnap_t;


/* A witness task, the number of tasks and the memory statistics, taken before and after a syscall that must be rejected to prove it changed nothing */
typedef struct CtWorld_s {
  CtSnap_t snap;
  CtKStat_t kernel;
  unsigned long count;
  Size_t heap;
} CtWorld_t;


/* Scheduler session state */
static unsigned long ctTotal = 0x0u;
static unsigned long ctCap = CT_CAP;
static Base_t ctCapHit = false;
static Ticks_t ctStart = 0x0u;
static Base_t ctOrder[CT_ORDER_MAX];
static unsigned long ctOrderLen = 0x0u;
static unsigned long ctNullParmRuns = 0x0u;

/* Values set by scenario hooks */
static Task_t *ctTarget = null;
static CtRec_t *ctTargetRec = null;
static Return_t ctResult = ReturnOK;
static Return_t ctResult2 = ReturnOK;
static Ticks_t ctMark = 0x0u;
static Ticks_t ctMark2 = 0x0u;
static unsigned long ctMarkRuns = 0x0u;
static Base_t ctFlag = false;
static SchedulerState_t ctSched1 = SchedulerStateRunning;
static SchedulerState_t ctSched2 = SchedulerStateRunning;
static unsigned long ctCount1 = 0x0u;
static CtKStat_t ctK1;
static CtKStat_t ctK2;
static Task_t *ctHandle = null;

/* Records for the tasks of a scenario */
static CtRec_t ctA;
static CtRec_t ctB;
static CtRec_t ctC;
static CtRec_t ctG;
static CtRec_t ctW;
static CtRec_t ctMany[CT_MANY];

/* Handles for the larger tests */
static Task_t *ctHandles[CT_BIG];
static Base_t ctSeen[0x100];

/* Memory used to fill the heap and kernel memory */
static volatile Addr_t *ctHFill[CT_HFILL_MAX];
static unsigned long ctHFillCount = 0x0u;
static Queue_t *ctKFill[CT_KFILL_MAX];
static unsigned long ctKFillCount = 0x0u;

/* Objects whose addresses serve as output sentinels; the kernel must never write through them or return them */
static Task_t ctTaskSentinel;
static TaskInfo_t ctInfoSentinel;
static TaskRunTimeStats_t ctStatsSentinel;
static TaskNotification_t ctNoteSentinel;
static Byte_t ctNameSentinel[CONFIG_TASK_NAME_BYTES];

/* Section prototypes */
static void ct_section_create(void);
static void ct_section_delete(void);
static void ct_section_by_name(void);
static void ct_section_by_id(void);
static void ct_section_get_id(void);
static void ct_section_get_name(void);
static void ct_section_state(void);
static void ct_section_transitions(void);
static void ct_section_period(void);
static void ct_section_watchdog_api(void);
static void ct_section_notify(void);
static void ct_section_info(void);
static void ct_section_runtime_api(void);
static void ct_section_count(void);
static void ct_section_list(void);
static void ct_section_id_exhaustion(void);
static void ct_section_scheduler_state(void);
static void ct_section_scheduler(void);
static void ct_section_task_timers(void);
static void ct_section_runtime_run(void);
static void ct_section_watchdog_run(void);

/* Helper prototypes */
static void ct_fresh(void);
static void ct_name(Byte_t *name_, const char *text_);
static void ct_name_num(Byte_t *name_, const char prefix_, const unsigned long number_);
static Task_t *ct_make(const char *text_);
static Task_t *ct_spawn(const char *text_, CtRec_t *rec_, const TaskState_t state_);
static void ct_rec(CtRec_t *rec_, const Base_t tag_);
static void ct_task(Task_t *task_, TaskParm_t *parm_);
static void ct_busy(const Ticks_t ticks_);
static Return_t ct_run(const unsigned long cap_);
static long ct_order_index(const Base_t tag_, const unsigned long nth_);
static unsigned long ct_order_count_after(const Base_t tag_, const long index_);
static unsigned long ct_count(void);
static void ct_kstat(CtKStat_t *stat_);
static Size_t ct_heap_used(void);
static int ct_pending(const Task_t *task_);
static Return_t ct_give(Task_t *task_, const char *text_);
static Return_t ct_take(Task_t *task_, Base_t *bytes_, Byte_t *value_);
static Base_t ct_name_is(const Task_t *task_, const char *text_);
static Base_t ct_name_bytes_are(const Task_t *task_, const Byte_t *expected_);
static void ct_snap(const Task_t *task_, CtSnap_t *snap_);
static Base_t ct_snap_same(const CtSnap_t *a_, const CtSnap_t *b_);
static void ct_world(const Task_t *witness_, CtWorld_t *world_);
static void ct_assert_world(const CtWorld_t *before_, const CtWorld_t *after_);
static Task_t *ct_witness(void);
static Task_t *ct_stale(void);
static Byte_t *ct_forge(void);
static void ct_heap_fill(void);
static void ct_heap_release(void);
static void ct_kernel_fill(void);
static void ct_kernel_release(void);
static unsigned long ct_check_all_info(Task_t **tasks_, const unsigned long count_);
static unsigned long ct_check_all_stats(Task_t **tasks_, const unsigned long count_);
static Byte_t *ct_guarded(const Size_t bytes_);
static int ct_isolated(int (*scenario_)(void));
static int ct_scenario_start_with_all_deleted(void);
static int ct_scenario_give_reads_only_bytes(void);
static int ct_scenario_create_short_name(void);
static int ct_scenario_find_short_name(void);
static int ct_scenario_all_info_many(void);
static int ct_probe_all_many(void);
static int ct_heap_is_sound(void);


void task_contract_harness(void) {
  unit_print("=== TASK, SCHEDULER AND NOTIFICATION CONTRACT TESTS ===");
  ct_section_create();
  ct_section_delete();
  ct_section_by_name();
  ct_section_by_id();
  ct_section_get_id();
  ct_section_get_name();
  ct_section_state();
  ct_section_transitions();
  ct_section_period();
  ct_section_watchdog_api();
  ct_section_notify();
  ct_section_info();
  ct_section_runtime_api();
  ct_section_count();
  ct_section_list();
  ct_section_id_exhaustion();
  ct_section_scheduler_state();
  ct_section_scheduler();
  ct_section_task_timers();
  ct_section_runtime_run();
  ct_section_watchdog_run();

  /* Leave the scheduler in its default running state and the kernel empty for whatever runs next */
  ct_fresh();

  if(null != ct_make("RESTORE")) {
    (void) xTaskResumeAll();
  }

  ct_fresh();
  unit_print("=== TASK, SCHEDULER AND NOTIFICATION CONTRACT TESTS COMPLETE ===");

  return;
}


/* ============================================================================
 * HELPERS
 * ============================================================================
 */


/* Start from an empty kernel */
static void ct_fresh(void) {
  reset();
  (void) xSystemInit();

  return;
}


/* Build a task name of exactly CONFIG_TASK_NAME_BYTES bytes, padded with zeros, as xTaskCreate() and xTaskGetHandleByName() require */
static void ct_name(Byte_t *name_, const char *text_) {
  Size_t i = 0x0u;

  memset(name_, 0x0, CONFIG_TASK_NAME_BYTES);

  for(i = 0x0u; (i < CONFIG_TASK_NAME_BYTES) && ('\0' != text_[i]); i++) {
    name_[i] = (Byte_t) text_[i];
  }

  return;
}


/* Build a name such as "T042" from a prefix and a number */
static void ct_name_num(Byte_t *name_, const char prefix_, const unsigned long number_) {
  char text[0x6];

  text[0x0] = prefix_;
  text[0x1] = (char) ('0' + ((number_ / 0x64u) % 0xAu));
  text[0x2] = (char) ('0' + ((number_ / 0xAu) % 0xAu));
  text[0x3] = (char) ('0' + (number_ % 0xAu));
  text[0x4] = '\0';
  ct_name(name_, text);

  return;
}


/* Create a suspended task that records nothing */
static Task_t *ct_make(const char *text_) {
  return(ct_spawn(text_, null, TaskStateSuspended));
}


/* Create a task that records its runs in rec_ and put it in state_ */
static Task_t *ct_spawn(const char *text_, CtRec_t *rec_, const TaskState_t state_) {
  Task_t *task = null;
  Byte_t name[CONFIG_TASK_NAME_BYTES];

  ct_name(name, text_);

  if(OK(xTaskCreate(&task, name, ct_task, (TaskParm_t *) rec_))) {
    if(TaskStateRunning == state_) {
      (void) xTaskResume(task);
    } else if(TaskStateWaiting == state_) {
      (void) xTaskWait(task);
    }
  } else {
    task = null;
  }

  return(task);
}


static void ct_rec(CtRec_t *rec_, const Base_t tag_) {
  memset(rec_, 0x0, sizeof(CtRec_t));
  rec_->tag = tag_;

  return;
}


/* The task body every test task runs. It records the run, does what its record asks and always stops the scheduler once the invocation cap of the session is
 * reached, so no scenario can run forever. */
static void ct_task(Task_t *task_, TaskParm_t *parm_) {
  CtRec_t *rec = (CtRec_t *) parm_;
  Ticks_t now = __PortGetSysTicks__();
  TaskState_t state = TaskStateSuspended;
  TaskNotification_t *note = null;

  ctTotal++;

  if(null == rec) {
    ctNullParmRuns++;
    (void) xTaskSuspendAll();

    return;
  }

  if(rec->runs < CT_TIMES_MAX) {
    rec->when[rec->runs] = now;
  }

  rec->runs++;
  rec->self = task_;
  rec->parm = parm_;

  if(OK(xTaskGetTaskState(task_, &state))) {
    rec->lastEntryState = state;

    if(TaskStateSuspended == state) {
      rec->ranSuspended++;
    }
  }

  if(ctOrderLen < CT_ORDER_MAX) {
    ctOrder[ctOrderLen] = rec->tag;
    ctOrderLen++;
  }

  if(null != rec->hook) {
    (*rec->hook)(rec, task_);
  }

  if(rec->take) {
    if(OK(xTaskNotifyTake(task_, &note)) && (null != note)) {
      rec->taken++;
      rec->takenBytes = note->notificationBytes;
      memcpy(rec->takenValue, note->notificationValue, CONFIG_NOTIFICATION_VALUE_BYTES);
      (void) xMemFree(note);
    }
  }

  if(0x0u < rec->busyTicks) {
    ct_busy(rec->busyTicks);
  }

  if((0x0u < rec->stopAfterRuns) && (rec->runs >= rec->stopAfterRuns)) {
    (void) xTaskSuspendAll();
  }

  if((0x0u < rec->stopAfterTicks) && ((__PortGetSysTicks__() - ctStart) >= rec->stopAfterTicks)) {
    (void) xTaskSuspendAll();
  }

  if(ctTotal >= ctCap) {
    ctCapHit = true;
    (void) xTaskSuspendAll();
  }

  return;
}


/* Busy-wait until at least ticks_ ticks have passed */
static void ct_busy(const Ticks_t ticks_) {
  Ticks_t begin = __PortGetSysTicks__();

  while((__PortGetSysTicks__() - begin) < ticks_) {
    /* Spin */
  }

  return;
}


/* Run the scheduler until a task stops it; at most cap_ task runs */
static Return_t ct_run(const unsigned long cap_) {
  ctTotal = 0x0u;
  ctCap = cap_;
  ctCapHit = false;
  ctOrderLen = 0x0u;
  ctNullParmRuns = 0x0u;
  ctStart = __PortGetSysTicks__();
  (void) xTaskResumeAll();

  return(xTaskStartScheduler());
}


/* Index in the order log of the nth_ (1-based) run of the task tagged tag_, or -1 */
static long ct_order_index(const Base_t tag_, const unsigned long nth_) {
  unsigned long i = 0x0u;
  unsigned long seen = 0x0u;

  for(i = 0x0u; i < ctOrderLen; i++) {
    if(tag_ == ctOrder[i]) {
      seen++;

      if(seen == nth_) {
        return((long) i);
      }
    }
  }

  return(-0x1);
}


/* Runs of the task tagged tag_ logged after position index_ */
static unsigned long ct_order_count_after(const Base_t tag_, const long index_) {
  unsigned long i = 0x0u;
  unsigned long count = 0x0u;

  for(i = 0x0u; i < ctOrderLen; i++) {
    if(((long) i > index_) && (tag_ == ctOrder[i])) {
      count++;
    }
  }

  return(count);
}


static unsigned long ct_count(void) {
  Base_t tasks = CT_SENTINEL_BYTE;

  if(OK(xTaskGetNumberOfTasks(&tasks))) {
    return((unsigned long) tasks);
  }

  return(CT_COUNT_ERROR);
}


static void ct_kstat(CtKStat_t *stat_) {
  MemoryRegionStats_t *stats = null;

  memset(stat_, 0x0, sizeof(CtKStat_t));

  if(OK(xMemGetKernelStats(&stats)) && (null != stats)) {
    stat_->ok = true;
    stat_->avail = stats->availableSpaceInBytes;
    stat_->allocs = stats->successfulAllocations;
    stat_->frees = stats->successfulFrees;
    (void) xMemFree(stats);
  }

  return;
}


static Size_t ct_heap_used(void) {
  Size_t used = 0x0u;

  if(ERROR(xMemGetUsed(&used))) {
    used = (Size_t) ~((Size_t) 0x0u);
  }

  return(used);
}


/* 1 if a notification is pending, 0 if not, -1 if the query failed */
static int ct_pending(const Task_t *task_) {
  Base_t res = CT_SENTINEL_BYTE;

  if(ERROR(xTaskNotificationIsWaiting(task_, &res))) {
    return(-0x1);
  }

  return((0x0u != res) ? 0x1 : 0x0);
}


/* Give a notification whose value is the text; the value is passed in a full CONFIG_NOTIFICATION_VALUE_BYTES buffer so no kernel reads past it */
static Return_t ct_give(Task_t *task_, const char *text_) {
  Byte_t value[CONFIG_NOTIFICATION_VALUE_BYTES];
  Size_t length = strlen(text_);

  memset(value, 0x0, CONFIG_NOTIFICATION_VALUE_BYTES);

  if(length > CONFIG_NOTIFICATION_VALUE_BYTES) {
    length = CONFIG_NOTIFICATION_VALUE_BYTES;
  }

  memcpy(value, text_, length);

  return(xTaskNotifyGive(task_, (Base_t) length, value));
}


/* Take a notification, copy it out and free it */
static Return_t ct_take(Task_t *task_, Base_t *bytes_, Byte_t *value_) {
  TaskNotification_t *note = null;
  Return_t ret = xTaskNotifyTake(task_, &note);

  if(OK(ret) && (null != note)) {
    *bytes_ = note->notificationBytes;
    memcpy(value_, note->notificationValue, CONFIG_NOTIFICATION_VALUE_BYTES);
    (void) xMemFree(note);
  }

  return(ret);
}


/* True if the task's name is exactly the given CONFIG_TASK_NAME_BYTES bytes */
static Base_t ct_name_bytes_are(const Task_t *task_, const Byte_t *expected_) {
  Byte_t *name = null;
  Base_t res = false;

  if(OK(xTaskGetName(task_, &name)) && (null != name)) {
    res = (0x0 == memcmp(name, expected_, CONFIG_TASK_NAME_BYTES)) ? true : false;
    (void) xMemFree(name);
  }

  return(res);
}


/* True if the task's name is exactly the zero-padded text */
static Base_t ct_name_is(const Task_t *task_, const char *text_) {
  Byte_t expected[CONFIG_TASK_NAME_BYTES];

  ct_name(expected, text_);

  return(ct_name_bytes_are(task_, expected));
}


static void ct_snap(const Task_t *task_, CtSnap_t *snap_) {
  Byte_t *name = null;

  memset(snap_, 0x0, sizeof(CtSnap_t));
  snap_->ok = true;

  if(ERROR(xTaskGetId(task_, &snap_->id))) {
    snap_->ok = false;
  }

  if(ERROR(xTaskGetTaskState(task_, &snap_->state))) {
    snap_->ok = false;
  }

  if(ERROR(xTaskGetPeriod(task_, &snap_->period))) {
    snap_->ok = false;
  }

#if defined(CONFIG_TASK_WD_TIMER_ENABLE)

    if(ERROR(xTaskGetWDPeriod(task_, &snap_->wd))) {
      snap_->ok = false;
    }

#endif /* if defined(CONFIG_TASK_WD_TIMER_ENABLE) */

  if(ERROR(xTaskNotificationIsWaiting(task_, &snap_->pending))) {
    snap_->ok = false;
  }

  if(OK(xTaskGetName(task_, &name)) && (null != name)) {
    memcpy(snap_->name, name, CONFIG_TASK_NAME_BYTES);
    (void) xMemFree(name);
  } else {
    snap_->ok = false;
  }

  return;
}


static Base_t ct_snap_same(const CtSnap_t *a_, const CtSnap_t *b_) {
  if(a_->ok && b_->ok && (a_->id == b_->id) && (a_->state == b_->state) && (a_->period == b_->period) && (a_->wd == b_->wd) && (a_->pending ==
    b_->pending) && (0x0 == memcmp(a_->name, b_->name, CONFIG_TASK_NAME_BYTES))) {
    return(true);
  }

  return(false);
}


static void ct_world(const Task_t *witness_, CtWorld_t *world_) {
  ct_snap(witness_, &world_->snap);
  ct_kstat(&world_->kernel);
  world_->count = ct_count();
  world_->heap = ct_heap_used();

  return;
}


/* Assert that a rejected syscall changed nothing that can be observed */
static void ct_assert_world(const CtWorld_t *before_, const CtWorld_t *after_) {
  unit_assert_true(before_->snap.ok);
  unit_assert_true(ct_snap_same(&before_->snap, &after_->snap));
  unit_assert_equal(after_->count, before_->count);
  unit_assert_true(after_->kernel.ok);
  unit_assert_equal(after_->kernel.avail, before_->kernel.avail);
  unit_assert_equal(after_->kernel.allocs, before_->kernel.allocs);
  unit_assert_equal(after_->kernel.frees, before_->kernel.frees);
  unit_assert_equal(after_->heap, before_->heap);

  return;
}


/* A task with a distinctive state, period, watchdog period and pending notification, so that any change made to the wrong task shows up */
static Task_t *ct_witness(void) {
  Task_t *task = ct_make("WITNESS");

  if(null != task) {
    (void) xTaskWait(task);
    (void) xTaskChangePeriod(task, CT_LONG_PERIOD);
#if defined(CONFIG_TASK_WD_TIMER_ENABLE)
      (void) xTaskChangeWDPeriod(task, CT_LONG_PERIOD);
#endif /* if defined(CONFIG_TASK_WD_TIMER_ENABLE) */
    (void) ct_give(task, "W");
  }

  return(task);
}


/* The handle of a task that has been deleted. Nothing is allocated from kernel memory afterwards in the tests that use it, so the handle cannot come to point
 * at a new task. */
static Task_t *ct_stale(void) {
  Task_t *task = ct_make("STALE");

  if(null != task) {
    if(ERROR(xTaskDelete(task))) {
      task = null;
    }
  }

  return(task);
}


/* A heap block the size of a task whose first byte (the kernel's validity marker) says "valid object". It is not a task. */
static Byte_t *ct_forge(void) {
  volatile Addr_t *block = null;

  if(OK(xMemAlloc(&block, sizeof(Task_t))) && (null != block)) {
    ((Byte_t *) block)[0x0] = OBJECT_VALID;
    ((Byte_t *) block)[0x1] = 0x1u;

    return((Byte_t *) block);
  }

  return(null);
}


/* Allocate heap memory until not even one byte can be allocated */
static void ct_heap_fill(void) {
  Size_t size = CONFIG_MEMORY_REGION_SIZE;

  ctHFillCount = 0x0u;

  while((0x0u < size) && (ctHFillCount < CT_HFILL_MAX)) {
    if(OK(xMemAlloc(&ctHFill[ctHFillCount], size))) {
      ctHFillCount++;
    } else {
      size /= 0x2u;
    }
  }

  return;
}


static void ct_heap_release(void) {
  while(0x0u < ctHFillCount) {
    ctHFillCount--;
    (void) xMemFree(ctHFill[ctHFillCount]);
  }

  return;
}


/* Fill kernel memory with queues until no more fit */
static void ct_kernel_fill(void) {
  ctKFillCount = 0x0u;

  while((ctKFillCount < CT_KFILL_MAX) && OK(xQueueCreate(&ctKFill[ctKFillCount], CONFIG_QUEUE_MINIMUM_LIMIT))) {
    ctKFillCount++;
  }

  return;
}


static void ct_kernel_release(void) {
  while(0x0u < ctKFillCount) {
    ctKFillCount--;
    (void) xQueueDelete(ctKFill[ctKFillCount]);
  }

  return;
}


/* Check xTaskGetAllTaskInfo() against the given tasks: one entry per task, each id exactly once, and the name and state of each entry matching the task with
 * that id. Returns the number of problems found. */
static unsigned long ct_check_all_info(Task_t **tasks_, const unsigned long count_) {
  TaskInfo_t *info = null;
  Base_t tasks = 0x0u;
  Base_t id = 0x0u;
  Byte_t *name = null;
  TaskState_t state = TaskStateSuspended;
  unsigned long problems = 0x0u;
  unsigned long i = 0x0u;
  unsigned long j = 0x0u;
  unsigned long matches = 0x0u;

  if(ERROR(xTaskGetAllTaskInfo(&info, &tasks)) || (null == info)) {
    return(0x1u + count_);
  }

  if((unsigned long) tasks != count_) {
    problems++;
  }

  for(i = 0x0u; i < count_; i++) {
    if(ERROR(xTaskGetId(tasks_[i], &id)) || ERROR(xTaskGetTaskState(tasks_[i], &state)) || ERROR(xTaskGetName(tasks_[i], &name)) || (null == name)) {
      problems++;
      continue;
    }

    matches = 0x0u;

    for(j = 0x0u; j < (unsigned long) tasks; j++) {
      if(info[j].id == id) {
        matches++;

        if((0x0 != memcmp(info[j].name, name, CONFIG_TASK_NAME_BYTES)) || (info[j].state != state)) {
          problems++;
        }
      }
    }

    if(0x1u != matches) {
      problems++;
    }

    (void) xMemFree(name);
    name = null;
  }

  (void) xMemFree(info);

  return(problems);
}


/* Check xTaskGetAllRunTimeStats() against the given tasks and against xTaskGetTaskRunTimeStats(). Returns the number of problems found. */
static unsigned long ct_check_all_stats(Task_t **tasks_, const unsigned long count_) {
  TaskRunTimeStats_t *all = null;
  TaskRunTimeStats_t *one = null;
  Base_t tasks = 0x0u;
  Base_t id = 0x0u;
  unsigned long problems = 0x0u;
  unsigned long i = 0x0u;
  unsigned long j = 0x0u;
  unsigned long matches = 0x0u;

  if(ERROR(xTaskGetAllRunTimeStats(&all, &tasks)) || (null == all)) {
    return(0x1u + count_);
  }

  if((unsigned long) tasks != count_) {
    problems++;
  }

  for(i = 0x0u; i < count_; i++) {
    one = null;

    if(ERROR(xTaskGetId(tasks_[i], &id)) || ERROR(xTaskGetTaskRunTimeStats(tasks_[i], &one)) || (null == one)) {
      problems++;
      continue;
    }

    matches = 0x0u;

    for(j = 0x0u; j < (unsigned long) tasks; j++) {
      if(all[j].id == id) {
        matches++;

        if((all[j].lastRunTime != one->lastRunTime) || (all[j].totalRunTime != one->totalRunTime) || (one->id != id)) {
          problems++;
        }
      }
    }

    if(0x1u != matches) {
      problems++;
    }

    (void) xMemFree(one);
  }

  (void) xMemFree(all);

  return(problems);
}


/* Memory for bytes_ bytes that ends exactly where an inaccessible page begins, so reading even one byte past it crashes the process. Only used in child
 * processes; the memory is never released. */
static Byte_t *ct_guarded(const Size_t bytes_) {
  long page = sysconf(_SC_PAGESIZE);
  void *mem = null;

  if((0x0 >= page) || ((long) bytes_ > page)) {
    return(null);
  }

  if(0x0 != posix_memalign(&mem, (size_t) page, (size_t) page * 0x2u)) {
    return(null);
  }

  if(0x0 != mprotect((Byte_t *) mem + page, (size_t) page, PROT_NONE)) {
    return(null);
  }

  return((Byte_t *) mem + page - (long) bytes_);
}


/* Run a scenario in a child process with a time limit. Returns the scenario's result (0 = contract held), CT_ISOLATED_CRASHED if the child crashed or ran out
 * of time, or CT_ISOLATED_NOFORK. */
static int ct_isolated(int (*scenario_)(void)) {
  FILE *sink = null;
  pid_t pid = 0x0;
  int status = 0x0;

  (void) fflush(stdout);
  (void) fflush(stderr);
  pid = fork();

  if(0x0 == pid) {
    /* The child's own output is of no use and a damaged kernel can assert without end, so send it nowhere */
    sink = freopen("/dev/null", "w", stdout);
    (void) sink;
    (void) alarm(CT_ISOLATED_SECONDS);
    _exit(scenario_());
  }

  if((0x0 > pid) || (pid != waitpid(pid, &status, 0x0))) {
    return(CT_ISOLATED_NOFORK);
  }

  if(WIFEXITED(status)) {
    return(WEXITSTATUS(status));
  }

  return(CT_ISOLATED_CRASHED);
}


/* ============================================================================
 * xTaskCreate()
 * ============================================================================
 */
static void ct_section_create(void) {
  Task_t *task = null;
  Task_t *task2 = null;
  Task_t *found = null;
  TaskInfo_t *info = null;
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  Byte_t longName[CONFIG_TASK_NAME_BYTES * 0x2u];
  TaskState_t state = TaskStateRunning;
  Ticks_t period = CT_TICKS_MAX;
  Base_t id1 = 0x0u;
  Base_t id2 = 0x0u;
  CtKStat_t k1;
  CtKStat_t k2;
  CtWorld_t before;
  CtWorld_t after;
  Size_t heap1 = 0x0u;
  unsigned long i = 0x0u;
  unsigned long ids = 0x0u;

  unit_print("--- xTaskCreate() ---");

  /* HeliOS.h: "When created, tasks begin in TaskStateSuspended"; "Tasks created with xTaskCreate() default to period 0" */
  unit_begin("xTaskCreate - new task is suspended with period 0");
  ct_fresh();
  ct_name(name, "NEWTASK");
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_assert_not_null(task);
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateSuspended);
  unit_assert_ok(xTaskGetPeriod(task, &period));
  unit_assert_equal(period, 0x0u);
  unit_assert_equal(ct_count(), 0x1u);
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();

  /* A rejected create must not allocate anything, not even the task list */
  unit_begin("xTaskCreate - rejects a null handle pointer");
  ct_fresh();
  ct_name(name, "NULLPTR");
  ct_kstat(&k1);
  unit_assert_not_ok(xTaskCreate(null, name, ct_task, null));
  ct_kstat(&k2);
  unit_assert_equal(ct_count(), 0x0u);
  unit_assert_equal(k2.avail, k1.avail);
  unit_assert_equal(k2.allocs, k1.allocs);
  unit_end();
  unit_begin("xTaskCreate - rejects a null name, handle untouched");
  ct_fresh();
  task = &ctTaskSentinel;
  ct_kstat(&k1);
  unit_assert_not_ok(xTaskCreate(&task, null, ct_task, null));
  ct_kstat(&k2);
  unit_assert_equal(task, &ctTaskSentinel);
  unit_assert_equal(ct_count(), 0x0u);
  unit_assert_equal(k2.allocs, k1.allocs);
  unit_end();
  unit_begin("xTaskCreate - rejects a null callback, handle untouched");
  ct_fresh();
  ct_name(name, "NULLCB");
  task = &ctTaskSentinel;
  ct_kstat(&k1);
  unit_assert_not_ok(xTaskCreate(&task, name, null, null));
  ct_kstat(&k2);
  unit_assert_equal(task, &ctTaskSentinel);
  unit_assert_equal(ct_count(), 0x0u);
  unit_assert_equal(k2.allocs, k1.allocs);
  unit_end();
  unit_begin("xTaskCreate - rejected calls next to tasks change nothing");
  ct_fresh();
  task2 = ct_witness();
  unit_assert_not_null(task2);
  ct_world(task2, &before);
  ct_name(name, "WITNESS");
  task = &ctTaskSentinel;
  unit_assert_not_ok(xTaskCreate(null, name, ct_task, null));
  unit_assert_not_ok(xTaskCreate(&task, null, ct_task, null));
  unit_assert_not_ok(xTaskCreate(&task, name, null, null));
  ct_world(task2, &after);
  unit_assert_equal(task, &ctTaskSentinel);
  ct_assert_world(&before, &after);
  unit_end();

  /* HeliOS.h: the name is "exactly CONFIG_TASK_NAME_BYTES bytes"; xTaskGetName()
   * "may NOT be null-terminated if the original name was exactly that length" */
  unit_begin("xTaskCreate - keeps a full CONFIG_TASK_NAME_BYTES name");
  ct_fresh();

  for(i = 0x0u; i < CONFIG_TASK_NAME_BYTES; i++) {
    name[i] = (Byte_t) ('A' + (i % 0x1Au));
  }

  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_assert_true(ct_name_bytes_are(task, name));
  found = null;
  unit_assert_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, task);
  unit_end();

  /* A short name passed in a buffer of exactly CONFIG_TASK_NAME_BYTES bytes, the remainder zero: the name, the lookup and the task information must all carry
   * exactly those bytes */
  unit_begin("xTaskCreate - short zero-padded name is kept and found");
  ct_fresh();
  ct_name(name, "TASK1");
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_assert_true(ct_name_bytes_are(task, name));
  found = null;
  unit_assert_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, task);
  info = null;
  unit_assert_ok(xTaskGetTaskInfo(task, &info));

  if(null != info) {
    unit_assert_equal(memcmp(info->name, name, CONFIG_TASK_NAME_BYTES), 0x0);
    (void) xMemFree(info);
  } else {
    unit_assert_not_null(info);
  }

  unit_end();

  /* HeliOS.h: "Shorter names should be space-padded" */
  unit_begin("xTaskCreate - short space-padded name is kept and found");
  ct_fresh();
  memset(name, ' ', CONFIG_TASK_NAME_BYTES);
  memcpy(name, "LED", 0x3u);
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_assert_true(ct_name_bytes_are(task, name));
  found = null;
  unit_assert_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, task);
  ct_name(name, "LED");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();

  /* HeliOS.h: "longer names will be truncated" */
  unit_begin("xTaskCreate - truncates a longer name");
  ct_fresh();

  for(i = 0x0u; i < (CONFIG_TASK_NAME_BYTES * 0x2u); i++) {
    longName[i] = (Byte_t) ('a' + (i % 0x1Au));
  }

  unit_assert_ok(xTaskCreate(&task, longName, ct_task, null));
  unit_assert_true(ct_name_bytes_are(task, longName));
  memcpy(name, longName, CONFIG_TASK_NAME_BYTES);
  found = null;
  unit_assert_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, task);
  unit_end();

  /* HeliOS.h examples pass names shorter than CONFIG_TASK_NAME_BYTES as C strings ("LED ", "Task1"); the kernel must not read past their end */
  unit_begin("xTaskCreate - reads a short C-string name only to its end");
  unit_assert_equal(ct_isolated(ct_scenario_create_short_name), 0x0);
  unit_end();

  /* Nothing forbids an empty name; if it is accepted it must be stored and found like any other */
  unit_begin("xTaskCreate - an accepted all-zero name can be found");
  ct_fresh();
  memset(name, 0x0, CONFIG_TASK_NAME_BYTES);
  task = null;

  if(OK(xTaskCreate(&task, name, ct_task, null))) {
    found = null;
    unit_assert_ok(xTaskGetHandleByName(&found, name));
    unit_assert_equal(found, task);
    unit_assert_true(ct_name_is(task, ""));
  } else {
    unit_assert_equal(ct_count(), 0x0u);
  }

  unit_end();

  /* The kernel keeps its own copy of the name */
  unit_begin("xTaskCreate - copies the name, not the pointer");
  ct_fresh();
  ct_name(name, "ORIGINAL");
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  ct_name(name, "CHANGED");
  unit_assert_true(ct_name_is(task, "ORIGINAL"));
  found = null;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_null(found);
  unit_end();

  /* HeliOS.h: "Each task in HeliOS has a unique numeric identifier" */
  unit_begin("xTaskCreate - gives every task a different id");
  ct_fresh();
  memset(ctSeen, 0x0, sizeof(ctSeen));
  ids = 0x0u;

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_name_num(name, 'U', i);
    task = null;

    if(OK(xTaskCreate(&task, name, ct_task, null)) && OK(xTaskGetId(task, &id1))) {
      if(0x0u == ctSeen[id1]) {
        ids++;
      }

      ctSeen[id1] = 0x1u;
    }
  }

  unit_assert_equal(ids, CT_MANY);
  unit_assert_equal(ct_count(), CT_MANY);
  unit_end();

  /* HeliOS.h (xTaskGetHandleByName): "If multiple tasks have identical names (which shouldn't happen but is technically possible)" */
  unit_begin("xTaskCreate - accepts duplicate names as separate tasks");
  ct_fresh();
  ct_name(name, "TWIN");
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_assert_ok(xTaskCreate(&task2, name, ct_task, null));
  unit_assert_true(task != task2);
  unit_assert_equal(ct_count(), 0x2u);
  unit_assert_ok(xTaskGetId(task, &id1));
  unit_assert_ok(xTaskGetId(task2, &id2));
  unit_assert_not_equal(id1, id2);
  unit_end();

  /* README: "Separate kernel region for critical objects and metadata" */
  unit_begin("xTaskCreate - uses kernel memory, not the heap");
  ct_fresh();
  task = ct_make("FIRST");
  unit_assert_not_null(task);
  heap1 = ct_heap_used();
  ct_kstat(&k1);
  task2 = ct_make("SECOND");
  unit_assert_not_null(task2);
  ct_kstat(&k2);
  unit_assert_equal(ct_heap_used(), heap1);
  unit_assert_true(k2.avail < k1.avail);
  unit_assert_equal(k2.allocs, k1.allocs + 0x1u);
  unit_end();

  /* A failed create must not change the handle, the task count or kernel memory */
  unit_begin("xTaskCreate - fails cleanly when kernel memory is full");
  ct_fresh();
  task2 = ct_witness();
  unit_assert_not_null(task2);
  ct_kernel_fill();
  unit_assert_true(0x0u < ctKFillCount);
  unit_assert_true(ctKFillCount < CT_KFILL_MAX);
  ct_world(task2, &before);
  ct_name(name, "NOROOM");
  task = &ctTaskSentinel;
  unit_assert_not_ok(xTaskCreate(&task, name, ct_task, null));
  ct_world(task2, &after);
  unit_assert_equal(task, &ctTaskSentinel);
  ct_assert_world(&before, &after);
  found = null;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  ct_kernel_release();
  unit_end();

  /* The memory of a deleted task must be available to new tasks */
  unit_begin("xTaskCreate - reuses the memory of a deleted task");
  ct_fresh();
  task = ct_make("OLDTASK");
  unit_assert_not_null(task);
  ct_kernel_fill();
  ct_name(name, "NEWTASK");
  task2 = null;
  unit_assert_not_ok(xTaskCreate(&task2, name, ct_task, null));
  unit_assert_ok(xTaskDelete(task));
  task2 = null;
  unit_assert_ok(xTaskCreate(&task2, name, ct_task, null));
  unit_assert_not_null(task2);
  unit_assert_equal(ct_count(), 0x1u);
  ct_kernel_release();
  unit_end();

  /* Creating and deleting tasks must return kernel memory exactly */
  unit_begin("xTaskCreate - create/delete cycles leak no kernel memory");
  ct_fresh();
  task = ct_make("KEEPER");
  unit_assert_not_null(task);
  ct_kstat(&k1);

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_name_num(name, 'L', i);
    ctHandles[i] = null;
    (void) xTaskCreate(&ctHandles[i], name, ct_task, null);
  }

  for(i = 0x0u; i < CT_MANY; i++) {
    (void) xTaskDelete(ctHandles[(i * 0x7u) % CT_MANY]);
  }

  ct_kstat(&k2);
  unit_assert_equal(ct_count(), 0x1u);
  unit_assert_true(k1.ok && k2.ok);
  unit_assert_equal(k2.avail, k1.avail);
  unit_assert_equal(k2.allocs - k1.allocs, CT_MANY);
  unit_assert_equal(k2.frees - k1.frees, CT_MANY);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskDelete()
 * ============================================================================
 */
static void ct_section_delete(void) {
  Task_t *task = null;
  Task_t *found = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Task_t *list[0x5];
  Queue_t *queue = null;
  Timer_t *timer = null;
  TaskInfo_t *info = null;
  Byte_t *forged = null;
  Byte_t copy[sizeof(Task_t)];
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  Byte_t message[CONFIG_MESSAGE_VALUE_BYTES];
  volatile Addr_t *block = null;
  volatile Addr_t *owned = null;
  Base_t id = 0x0u;
  Base_t length = 0x0u;
  Size_t size = 0x0u;
  CtKStat_t k1;
  CtKStat_t k2;
  CtWorld_t before;
  CtWorld_t after;
  CtSnap_t snap;
  unsigned long i = 0x0u;

  unit_print("--- xTaskDelete() ---");

  /* HeliOS.h: "Removes a task from the HeliOS scheduler ... its task handle becomes invalid" */
  unit_begin("xTaskDelete - removes the task from every lookup");
  ct_fresh();
  witness = ct_make("OTHER");
  task = ct_make("VICTIM");
  unit_assert_ok(xTaskGetId(task, &id));
  unit_assert_ok(xTaskDelete(task));
  unit_assert_equal(ct_count(), 0x1u);
  ct_name(name, "VICTIM");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_assert_not_ok(xTaskGetHandleById(&found, id));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_assert_true(ct_name_is(witness, "OTHER"));
  unit_end();
  unit_begin("xTaskDelete - rejects a null task");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskDelete(null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskDelete - rejects a task deleted twice");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  unit_assert_not_null(stale);
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskDelete(stale));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskDelete - rejects a queue handle, queue intact");
  ct_fresh();
  witness = ct_witness();
  unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
  memset(message, 0x51, CONFIG_MESSAGE_VALUE_BYTES);
  unit_assert_ok(xQueueSend(queue, 0x1u, message));
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskDelete((Task_t *) queue));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_ok(xQueueGetLength(queue, &length));
  unit_assert_equal(length, 0x1u);
  unit_assert_ok(xQueueDelete(queue));
  unit_end();
  unit_begin("xTaskDelete - rejects a timer handle, timer intact");
  ct_fresh();
  witness = ct_witness();
  unit_assert_ok(xTimerCreate(&timer, CT_LONG_PERIOD));
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskDelete((Task_t *) timer));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_ok(xTimerDelete(timer));
  unit_end();
  unit_begin("xTaskDelete - rejects a zeroed heap block");
  ct_fresh();
  witness = ct_witness();
  unit_assert_ok(xMemAlloc(&block, sizeof(Task_t)));
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskDelete((Task_t *) block));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_ok(xMemGetSize(block, &size));
  unit_assert_ok(xMemFree(block));
  unit_end();

  /* The validity marker alone must not make a block a task */
  unit_begin("xTaskDelete - rejects a forged block marked valid");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  unit_assert_not_null(forged);

  if(null != forged) {
    memcpy(copy, forged, sizeof(Task_t));
    ct_world(witness, &before);
    unit_assert_not_ok(xTaskDelete((Task_t *) forged));
    ct_world(witness, &after);
    ct_assert_world(&before, &after);
    unit_assert_equal(memcmp(copy, forged, sizeof(Task_t)), 0x0);
    unit_assert_ok(xMemFree(forged));
  }

  unit_end();
  unit_begin("xTaskDelete - rejects a TaskInfo_t passed as a handle");
  ct_fresh();
  witness = ct_witness();
  unit_assert_ok(xTaskGetTaskInfo(witness, &info));
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskDelete((Task_t *) info));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_ok(xMemFree(info));
  unit_end();
  unit_begin("xTaskDelete - fails before any task exists");
  ct_fresh();
  forged = ct_forge();
  ct_kstat(&k1);
  unit_assert_not_ok(xTaskDelete((Task_t *) forged));
  ct_kstat(&k2);
  unit_assert_equal(k2.allocs, k1.allocs);
  unit_assert_equal(ct_count(), 0x0u);
  (void) xMemFree(forged);
  unit_end();

  /* Deleting the first, a middle and the last task of the list */
  unit_begin("xTaskDelete - head, middle and tail deletes keep the rest");
  ct_fresh();

  for(i = 0x0u; i < 0x5u; i++) {
    ct_name_num(name, 'D', i);
    list[i] = null;
    (void) xTaskCreate(&list[i], name, ct_task, null);
  }

  unit_assert_ok(xTaskDelete(list[0x0]));
  unit_assert_ok(xTaskDelete(list[0x4]));
  unit_assert_ok(xTaskDelete(list[0x2]));
  unit_assert_equal(ct_count(), 0x2u);
  unit_assert_true(ct_name_is(list[0x1], "D001"));
  unit_assert_true(ct_name_is(list[0x3], "D003"));
  list[0x0] = list[0x1];
  list[0x1] = list[0x3];
  unit_assert_equal(ct_check_all_info(list, 0x2u), 0x0u);
  unit_assert_ok(xTaskDelete(list[0x0]));
  unit_assert_ok(xTaskDelete(list[0x1]));
  unit_assert_equal(ct_count(), 0x0u);
  unit_end();
  unit_begin("xTaskDelete - returns the task's kernel memory");
  ct_fresh();
  witness = ct_make("KEEPER");
  ct_kstat(&k1);
  task = ct_make("BRIEF");
  unit_assert_ok(xTaskDelete(task));
  ct_kstat(&k2);
  unit_assert_equal(k2.avail, k1.avail);
  unit_assert_equal(k2.frees, k1.frees + 0x1u);
  unit_end();

  /* HeliOS.h: "Memory allocated by the task (via xMemAlloc()) is NOT automatically freed when the task is deleted" */
  unit_begin("xTaskDelete - leaves heap memory used by the task");
  ct_fresh();
  unit_assert_ok(xMemAlloc(&owned, 0x40u));
  ct_name(name, "OWNER");
  unit_assert_ok(xTaskCreate(&task, name, ct_task, (TaskParm_t *) owned));
  unit_assert_ok(xTaskDelete(task));
  size = 0x0u;
  unit_assert_ok(xMemGetSize(owned, &size));
  unit_assert_true(0x40u <= size);
  unit_assert_ok(xMemFree(owned));
  unit_end();

  /* A task created after another was deleted must not inherit anything */
  unit_begin("xTaskDelete - a new task does not inherit old state");
  ct_fresh();
  task = ct_make("REUSED");
  (void) xTaskResume(task);
  (void) xTaskChangePeriod(task, CT_LONG_PERIOD);
  (void) ct_give(task, "OLD");
  unit_assert_ok(xTaskDelete(task));
  task = ct_make("REUSED");
  unit_assert_not_null(task);
  ct_snap(task, &snap);
  unit_assert_true(snap.ok);
  unit_assert_equal(snap.state, TaskStateSuspended);
  unit_assert_equal(snap.period, 0x0u);
  unit_assert_equal(snap.pending, false);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetHandleByName()
 * ============================================================================
 */
static void ct_section_by_name(void) {
  Task_t *task = null;
  Task_t *task2 = null;
  Task_t *found = null;
  Task_t *first = null;
  Task_t *witness = null;
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  CtWorld_t before;
  CtWorld_t after;
  unsigned long i = 0x0u;
  unsigned long misses = 0x0u;

  unit_print("--- xTaskGetHandleByName() ---");
  unit_begin("xTaskGetHandleByName - finds each task by its name");
  ct_fresh();

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_name_num(name, 'N', i);
    ctHandles[i] = null;
    (void) xTaskCreate(&ctHandles[i], name, ct_task, null);
  }

  misses = 0x0u;

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_name_num(name, 'N', i);
    found = null;

    if(ERROR(xTaskGetHandleByName(&found, name)) || (found != ctHandles[i])) {
      misses++;
    }
  }

  unit_assert_equal(misses, 0x0u);
  unit_end();
  unit_begin("xTaskGetHandleByName - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_name(name, "WITNESS");
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetHandleByName(null, name));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskGetHandleByName - rejects a null name, output kept");
  ct_fresh();
  witness = ct_witness();
  found = &ctTaskSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetHandleByName(&found, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();
  unit_begin("xTaskGetHandleByName - unknown name fails, output kept");
  ct_fresh();
  witness = ct_witness();
  ct_name(name, "NOBODY");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();
  unit_begin("xTaskGetHandleByName - deleted task's name fails");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("GONE");
  unit_assert_ok(xTaskDelete(task));
  ct_name(name, "GONE");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();

  /* HeliOS.h: "The search is case-sensitive and performs an exact byte-for-byte comparison" */
  unit_begin("xTaskGetHandleByName - is case sensitive");
  ct_fresh();
  task = ct_make("MyTask");
  ct_name(name, "mytask");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  ct_name(name, "MYTASK");
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  ct_name(name, "MyTask");
  unit_assert_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, task);
  unit_end();
  unit_begin("xTaskGetHandleByName - compares every name byte");
  ct_fresh();

  for(i = 0x0u; i < CONFIG_TASK_NAME_BYTES; i++) {
    name[i] = (Byte_t) ('A' + i);
  }

  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  found = &ctTaskSentinel;
  name[CONFIG_TASK_NAME_BYTES - 0x1u] = (Byte_t) 'z';
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  name[CONFIG_TASK_NAME_BYTES - 0x1u] = 0x0u;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  name[0x0] = (Byte_t) 'z';
  name[CONFIG_TASK_NAME_BYTES - 0x1u] = (Byte_t) ('A' + CONFIG_TASK_NAME_BYTES - 0x1u);
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();
  unit_begin("xTaskGetHandleByName - a prefix of a name does not match");
  ct_fresh();
  task = ct_make("SENSOR");
  ct_name(name, "SENS");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  ct_name(name, "SENSORS");
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();

  /* HeliOS.h examples look tasks up by short C-string names; the kernel must not read past their end */
  unit_begin("xTaskGetHandleByName - reads a short name only to its end");
  unit_assert_equal(ct_isolated(ct_scenario_find_short_name), 0x0);
  unit_end();

  /* HeliOS.h: with identical names "this function returns the first match found" */
  unit_begin("xTaskGetHandleByName - duplicate names resolve in turn");
  ct_fresh();
  ct_name(name, "TWIN");
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_assert_ok(xTaskCreate(&task2, name, ct_task, null));
  first = null;
  unit_assert_ok(xTaskGetHandleByName(&first, name));
  unit_assert_true((first == task) || (first == task2));
  unit_assert_ok(xTaskDelete(first));
  found = null;
  unit_assert_ok(xTaskGetHandleByName(&found, name));
  unit_assert_true(((first == task) && (found == task2)) || ((first == task2) && (found == task)));
  unit_end();
  unit_begin("xTaskGetHandleByName - fails before any task exists");
  ct_fresh();
  ct_name(name, "NOBODY");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();
  unit_begin("xTaskGetHandleByName - fails once every task is deleted");
  ct_fresh();
  task = ct_make("LAST");
  unit_assert_ok(xTaskDelete(task));
  ct_name(name, "LAST");
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetHandleById()
 * ============================================================================
 */
static void ct_section_by_id(void) {
  Task_t *task = null;
  Task_t *found = null;
  Task_t *witness = null;
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  Base_t id = 0x0u;
  Base_t id2 = 0x0u;
  Base_t unused = 0x0u;
  CtWorld_t before;
  CtWorld_t after;
  unsigned long i = 0x0u;
  unsigned long misses = 0x0u;

  unit_print("--- xTaskGetHandleById() ---");

  /* HeliOS.h (xTaskGetId): "The ID can be used with xTaskGetHandleById() to perform reverse lookup" */
  unit_begin("xTaskGetHandleById - resolves every task's own id");
  ct_fresh();

  for(i = 0x0u; i < CT_MANY; i++) {
    ctHandles[i] = null;
    ct_name_num(name, 'B', i);
    (void) xTaskCreate(&ctHandles[i], name, ct_task, null);
  }

  misses = 0x0u;

  for(i = 0x0u; i < CT_MANY; i++) {
    found = null;

    if(ERROR(xTaskGetId(ctHandles[i], &id)) || ERROR(xTaskGetHandleById(&found, id)) || (found != ctHandles[i])) {
      misses++;
    }
  }

  unit_assert_equal(misses, 0x0u);
  unit_end();
  unit_begin("xTaskGetHandleById - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  unit_assert_ok(xTaskGetId(witness, &id));
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetHandleById(null, id));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();

  /* An id that no task has must not resolve */
  unit_begin("xTaskGetHandleById - rejects an unused id, output kept");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("SECOND");
  unit_assert_ok(xTaskGetId(witness, &id));
  unit_assert_ok(xTaskGetId(task, &id2));
  unused = 0x0u;

  while((unused == id) || (unused == id2)) {
    unused++;
  }

  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleById(&found, unused));
  unit_assert_equal(found, &ctTaskSentinel);
  unused = CT_BASE_MAX;
  unit_assert_true((unused != id) && (unused != id2));
  unit_assert_not_ok(xTaskGetHandleById(&found, unused));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();

  /* HeliOS.h: "ReturnError if task ID invalid, task deleted" */
  unit_begin("xTaskGetHandleById - rejects a deleted task's id");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("GONE");
  unit_assert_ok(xTaskGetId(task, &id));
  unit_assert_ok(xTaskDelete(task));
  found = &ctTaskSentinel;
  unit_assert_not_ok(xTaskGetHandleById(&found, id));
  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();
  unit_begin("xTaskGetHandleById - fails before any task exists");
  ct_fresh();
  found = &ctTaskSentinel;

  for(i = 0x0u; i < 0x3u; i++) {
    unit_assert_not_ok(xTaskGetHandleById(&found, (Base_t) i));
  }

  unit_assert_equal(found, &ctTaskSentinel);
  unit_end();

  /* HeliOS.h: "IDs are never reused even after a task is deleted" */
  unit_begin("xTaskGetHandleById - a new task never gets a deleted id");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("FIRST");
  unit_assert_ok(xTaskGetId(task, &id));
  unit_assert_ok(xTaskDelete(task));
  task = ct_make("SECOND");
  unit_assert_ok(xTaskGetId(task, &id2));
  unit_assert_not_equal(id2, id);
  found = null;
  unit_assert_ok(xTaskGetHandleById(&found, id2));
  unit_assert_equal(found, task);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetId()
 * ============================================================================
 */
static void ct_section_get_id(void) {
  Task_t *task = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Queue_t *queue = null;
  Byte_t *forged = null;
  Base_t id = 0x0u;
  Base_t id2 = 0x0u;
  CtWorld_t before;
  CtWorld_t after;

  unit_print("--- xTaskGetId() ---");

  /* HeliOS.h: the id "remains constant throughout the task's lifetime" */
  unit_begin("xTaskGetId - is stable across calls and state changes");
  ct_fresh();
  task = ct_make("STABLE");
  unit_assert_ok(xTaskGetId(task, &id));
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskChangePeriod(task, 0x10u));
  unit_assert_ok(ct_give(task, "N"));
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskGetId(task, &id2));
  unit_assert_equal(id2, id);
  unit_end();
  unit_begin("xTaskGetId - rejects a null task, output kept");
  ct_fresh();
  witness = ct_witness();
  id = CT_SENTINEL_BYTE;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetId(null, &id));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(id, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskGetId - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetId(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskGetId - rejects a deleted task, output kept");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  id = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskGetId(stale, &id));
  unit_assert_equal(id, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskGetId - rejects a queue handle, output kept");
  ct_fresh();
  witness = ct_witness();
  unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
  id = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskGetId((Task_t *) queue, &id));
  unit_assert_equal(id, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskGetId - rejects a forged handle, output kept");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  id = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskGetId((Task_t *) forged, &id));
  unit_assert_equal(id, CT_SENTINEL_BYTE);
  (void) xMemFree(forged);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetName()
 * ============================================================================
 */
static void ct_section_get_name(void) {
  Task_t *task = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Byte_t *name = null;
  Byte_t *name2 = null;
  Byte_t *forged = null;
  Byte_t expected[CONFIG_TASK_NAME_BYTES];
  Size_t size = 0x0u;
  Size_t heap = 0x0u;
  CtWorld_t before;
  CtWorld_t after;
  Return_t ret = ReturnOK;

  unit_print("--- xTaskGetName() ---");
  unit_begin("xTaskGetName - returns an exact copy of the name");
  ct_fresh();
  expected[0x0] = 0x1u;
  expected[0x1] = 0xFFu;
  expected[0x2] = 0x80u;
  expected[0x3] = (Byte_t) '\t';
  expected[0x4] = (Byte_t) ' ';
  memset(&expected[0x5], 0x7F, CONFIG_TASK_NAME_BYTES - 0x5u);
  unit_assert_ok(xTaskCreate(&task, expected, ct_task, null));
  unit_assert_true(ct_name_bytes_are(task, expected));
  unit_end();

  /* HeliOS.h: "On success, points to allocated buffer of exactly CONFIG_TASK_NAME_BYTES size that must be freed with xMemFree()" */
  unit_begin("xTaskGetName - buffer is a heap block of the name size");
  ct_fresh();
  task = ct_make("SIZED");
  heap = ct_heap_used();
  name = null;
  unit_assert_ok(xTaskGetName(task, &name));
  unit_assert_ok(xMemGetSize(name, &size));
  unit_assert_true(CONFIG_TASK_NAME_BYTES <= size);
  unit_assert_ok(xMemFree(name));
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();
  unit_begin("xTaskGetName - editing the copy leaves the task's name");
  ct_fresh();
  task = ct_make("PRISTINE");
  name = null;
  unit_assert_ok(xTaskGetName(task, &name));

  if(null != name) {
    memset(name, 'X', CONFIG_TASK_NAME_BYTES);
    (void) xMemFree(name);
  }

  unit_assert_true(ct_name_is(task, "PRISTINE"));
  unit_end();
  unit_begin("xTaskGetName - each call returns a separate buffer");
  ct_fresh();
  task = ct_make("TWICE");
  name = null;
  name2 = null;
  unit_assert_ok(xTaskGetName(task, &name));
  unit_assert_ok(xTaskGetName(task, &name2));
  unit_assert_not_null(name);
  unit_assert_not_null(name2);
  unit_assert_true(name != name2);
  (void) xMemFree(name);
  (void) xMemFree(name2);
  unit_end();

  /* HeliOS.h: "On failure, remains unchanged" */
  unit_begin("xTaskGetName - rejects a null task, output kept");
  ct_fresh();
  witness = ct_witness();
  name = ctNameSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetName(null, &name));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(name, ctNameSentinel);
  unit_end();
  unit_begin("xTaskGetName - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetName(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskGetName - rejects a deleted task, no heap used");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  name = ctNameSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetName(stale, &name));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(name, ctNameSentinel);
  unit_end();
  unit_begin("xTaskGetName - rejects a forged handle, output kept");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  name = ctNameSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetName((Task_t *) forged, &name));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(name, ctNameSentinel);
  (void) xMemFree(forged);
  unit_end();

  /* HeliOS.h: "ReturnError if ... memory allocation failed" */
  unit_begin("xTaskGetName - fails cleanly when the heap is full");
  ct_fresh();
  task = ct_make("HUNGRY");
  name = ctNameSentinel;
  ct_heap_fill();
  ret = xTaskGetName(task, &name);
  ct_heap_release();
  unit_assert_not_ok(ret);
  unit_assert_equal(name, ctNameSentinel);
  unit_assert_true(ct_name_is(task, "HUNGRY"));
  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetTaskState()
 * ============================================================================
 */
static void ct_section_state(void) {
  Task_t *task = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Byte_t *forged = null;
  TaskState_t state = TaskStateSuspended;
  CtWorld_t before;
  CtWorld_t after;

  unit_print("--- xTaskGetTaskState() ---");
  unit_begin("xTaskGetTaskState - reports each state that was set");
  ct_fresh();
  task = ct_make("STATES");
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateWaiting);
  unit_assert_ok(xTaskSuspend(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateSuspended);
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_end();

  /* HeliOS.h: "This function does not affect the task's state" */
  unit_begin("xTaskGetTaskState - querying changes nothing");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_ok(xTaskGetTaskState(witness, &state));
  unit_assert_ok(xTaskGetTaskState(witness, &state));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(state, TaskStateWaiting);
  unit_end();

  /* HeliOS.h: "On failure, remains unchanged" */
  unit_begin("xTaskGetTaskState - rejects a null task, output kept");
  ct_fresh();
  witness = ct_witness();
  state = TaskStateRunning;
  unit_assert_not_ok(xTaskGetTaskState(null, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_end();
  unit_begin("xTaskGetTaskState - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskState(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskGetTaskState - rejects a deleted task, output kept");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  state = TaskStateRunning;
  unit_assert_not_ok(xTaskGetTaskState(stale, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_end();
  unit_begin("xTaskGetTaskState - rejects a forged handle, output kept");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  state = TaskStateRunning;
  unit_assert_not_ok(xTaskGetTaskState((Task_t *) forged, &state));
  unit_assert_equal(state, TaskStateRunning);
  (void) xMemFree(forged);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskResume(), xTaskSuspend() and xTaskWait()
 * ============================================================================
 */
static void ct_section_transitions(void) {
  Task_t *task = null;
  Task_t *other = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Queue_t *queue = null;
  Byte_t *forged = null;
  Byte_t copy[sizeof(Task_t)];
  TaskState_t state = TaskStateSuspended;
  CtSnap_t s1;
  CtSnap_t s2;
  CtWorld_t before;
  CtWorld_t after;
  Base_t bytes = 0x0u;
  Byte_t value[CONFIG_NOTIFICATION_VALUE_BYTES];
  int which = 0x0;

  Return_t (*change[0x3])(Task_t *task_);
  const char *names[0x3];
  char title[UNIT_NAME_LENGTH];

  unit_print("--- xTaskResume(), xTaskSuspend() and xTaskWait() ---");
  change[0x0] = xTaskResume;
  change[0x1] = xTaskSuspend;
  change[0x2] = xTaskWait;
  names[0x0] = "xTaskResume";
  names[0x1] = "xTaskSuspend";
  names[0x2] = "xTaskWait";

  /* TaskState_t: xTaskResume() sets running, xTaskSuspend() suspended and xTaskWait() waiting, from any state */
  unit_begin("xTaskResume - sets running from suspended and waiting");
  ct_fresh();
  task = ct_make("RESUME");
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_end();
  unit_begin("xTaskSuspend - sets suspended from running and waiting");
  ct_fresh();
  task = ct_make("SUSPEND");
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskSuspend(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateSuspended);
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskSuspend(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateSuspended);
  unit_end();
  unit_begin("xTaskWait - sets waiting from running and suspended");
  ct_fresh();
  task = ct_make("WAIT");
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateWaiting);
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateWaiting);
  unit_end();

  /* "TaskStateRunning -> TaskStateRunning: No effect (already running)" and likewise for the other two */
  unit_begin("State changes - repeating one is harmless");
  ct_fresh();
  task = ct_make("REPEAT");
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateWaiting);
  unit_assert_ok(xTaskSuspend(task));
  unit_assert_ok(xTaskSuspend(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateSuspended);
  unit_end();

  /* xTaskSuspend(): the task "retains all its configuration (period, parameters, etc.)" */
  unit_begin("State changes - keep name, id, period and notification");
  ct_fresh();
  task = ct_make("KEEPALL");
  unit_assert_ok(xTaskChangePeriod(task, 0x1234u));
  unit_assert_ok(ct_give(task, "KEPT"));
  ct_snap(task, &s1);
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskSuspend(task));
  ct_snap(task, &s2);
  unit_assert_true(ct_snap_same(&s1, &s2));
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, value));
  unit_assert_equal(bytes, 0x4u);
  unit_assert_equal(memcmp(value, "KEPT", 0x4u), 0x0);
  unit_end();
  unit_begin("State changes - affect only the given task");
  ct_fresh();
  witness = ct_witness();
  other = ct_make("OTHER");
  ct_world(witness, &before);
  unit_assert_ok(xTaskResume(other));
  unit_assert_ok(xTaskSuspend(other));
  unit_assert_ok(xTaskWait(other));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();

  for(which = 0x0; which < 0x3; which++) {
    sprintf(title, "%s - rejects a null task", names[which]);
    unit_begin(title);
    ct_fresh();
    witness = ct_witness();
    ct_world(witness, &before);
    unit_assert_not_ok((*change[which])(null));
    ct_world(witness, &after);
    ct_assert_world(&before, &after);
    unit_end();
    sprintf(title, "%s - rejects a deleted task", names[which]);
    unit_begin(title);
    ct_fresh();
    witness = ct_witness();
    stale = ct_stale();
    ct_world(witness, &before);
    unit_assert_not_ok((*change[which])(stale));
    ct_world(witness, &after);
    ct_assert_world(&before, &after);
    unit_end();
    sprintf(title, "%s - rejects a forged handle, writes nothing", names[which]);
    unit_begin(title);
    ct_fresh();
    witness = ct_witness();
    forged = ct_forge();
    unit_assert_not_null(forged);

    if(null != forged) {
      memcpy(copy, forged, sizeof(Task_t));
      ct_world(witness, &before);
      unit_assert_not_ok((*change[which])((Task_t *) forged));
      ct_world(witness, &after);
      ct_assert_world(&before, &after);
      unit_assert_equal(memcmp(copy, forged, sizeof(Task_t)), 0x0);
      (void) xMemFree(forged);
    }

    unit_end();
    sprintf(title, "%s - rejects a queue handle", names[which]);
    unit_begin(title);
    ct_fresh();
    witness = ct_witness();
    queue = null;
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    ct_world(witness, &before);
    unit_assert_not_ok((*change[which])((Task_t *) queue));
    ct_world(witness, &after);
    ct_assert_world(&before, &after);
    unit_assert_ok(xQueueDelete(queue));
    unit_end();
  }

  return;
}


/* ============================================================================
 * xTaskChangePeriod(), xTaskGetPeriod() and xTaskResetTimer()
 * ============================================================================
 */
static void ct_section_period(void) {
  Task_t *task = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Byte_t *forged = null;
  Byte_t copy[sizeof(Task_t)];
  Ticks_t period = 0x0u;
  TaskState_t state = TaskStateSuspended;
  CtWorld_t before;
  CtWorld_t after;
  CtSnap_t s1;
  CtSnap_t s2;

  unit_print("--- xTaskChangePeriod(), xTaskGetPeriod() and xTaskResetTimer() ---");

  /* HeliOS.h: "Returns the value previously set with xTaskChangePeriod() or the default value (0) if never explicitly set" */
  unit_begin("xTaskChangePeriod - stores exact values incl. 0 and max");
  ct_fresh();
  task = ct_make("PERIOD");
  unit_assert_ok(xTaskChangePeriod(task, 0x1u));
  unit_assert_ok(xTaskGetPeriod(task, &period));
  unit_assert_equal(period, 0x1u);
  unit_assert_ok(xTaskChangePeriod(task, CT_TICKS_MAX));
  unit_assert_ok(xTaskGetPeriod(task, &period));
  unit_assert_equal(period, CT_TICKS_MAX);
  unit_assert_ok(xTaskChangePeriod(task, 0x12345678u));
  unit_assert_ok(xTaskGetPeriod(task, &period));
  unit_assert_equal(period, 0x12345678u);
  unit_assert_ok(xTaskChangePeriod(task, 0x0u));
  unit_assert_ok(xTaskGetPeriod(task, &period));
  unit_assert_equal(period, 0x0u);
  unit_end();
  unit_begin("xTaskChangePeriod - affects only the given task");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("PERIOD");
  ct_world(witness, &before);
  unit_assert_ok(xTaskChangePeriod(task, 0x77u));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskChangePeriod - does not change the task's state");
  ct_fresh();
  task = ct_make("PERIOD");
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskChangePeriod(task, 0x10u));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateWaiting);
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskChangePeriod(task, 0x20u));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_end();
  unit_begin("xTaskChangePeriod - rejects a null task");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskChangePeriod(null, 0x10u));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskChangePeriod - rejects a deleted task");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskChangePeriod(stale, 0x10u));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskChangePeriod - rejects a forged handle untouched");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();

  if(null != forged) {
    memcpy(copy, forged, sizeof(Task_t));
    unit_assert_not_ok(xTaskChangePeriod((Task_t *) forged, 0x10u));
    unit_assert_equal(memcmp(copy, forged, sizeof(Task_t)), 0x0);
    (void) xMemFree(forged);
  } else {
    unit_assert_not_null(forged);
  }

  unit_end();
  unit_begin("xTaskGetPeriod - rejects a null task, output kept");
  ct_fresh();
  witness = ct_witness();
  period = CT_SENTINEL_TICKS;
  unit_assert_not_ok(xTaskGetPeriod(null, &period));
  unit_assert_equal(period, CT_SENTINEL_TICKS);
  unit_end();
  unit_begin("xTaskGetPeriod - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetPeriod(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskGetPeriod - rejects a deleted task, output kept");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  period = CT_SENTINEL_TICKS;
  unit_assert_not_ok(xTaskGetPeriod(stale, &period));
  unit_assert_equal(period, CT_SENTINEL_TICKS);
  unit_end();

  /* HeliOS.h: "This does not change the task's period, only resets the elapsed time counter to zero" */
  unit_begin("xTaskResetTimer - keeps the period, state and the rest");
  ct_fresh();
  task = ct_witness();
  ct_snap(task, &s1);
  unit_assert_ok(xTaskResetTimer(task));
  ct_snap(task, &s2);
  unit_assert_true(ct_snap_same(&s1, &s2));
  unit_end();
  unit_begin("xTaskResetTimer - rejects a null task");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskResetTimer(null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskResetTimer - rejects a deleted task");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskResetTimer(stale));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskResetTimer - rejects a forged handle untouched");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();

  if(null != forged) {
    memcpy(copy, forged, sizeof(Task_t));
    unit_assert_not_ok(xTaskResetTimer((Task_t *) forged));
    unit_assert_equal(memcmp(copy, forged, sizeof(Task_t)), 0x0);
    (void) xMemFree(forged);
  } else {
    unit_assert_not_null(forged);
  }

  unit_end();

  return;
}


/* ============================================================================
 * xTaskChangeWDPeriod() and xTaskGetWDPeriod()
 * ============================================================================
 */
static void ct_section_watchdog_api(void) {
  Task_t *task = null;
  Task_t *witness = null;
  Ticks_t period = 0x0u;

  unit_print("--- xTaskChangeWDPeriod() and xTaskGetWDPeriod() ---");
#if defined(CONFIG_TASK_WD_TIMER_ENABLE)
    {
      Task_t *stale = null;
      Byte_t *forged = null;
      Byte_t copy[sizeof(Task_t)];
      CtWorld_t before;
      CtWorld_t after;

      /* HeliOS.h: "Returns the value previously set with xTaskChangeWDPeriod()" */
      unit_begin("xTaskChangeWDPeriod - stores exact values incl. 0 and max");
      ct_fresh();
      task = ct_make("WDOG");
      unit_assert_ok(xTaskChangeWDPeriod(task, 0x1u));
      unit_assert_ok(xTaskGetWDPeriod(task, &period));
      unit_assert_equal(period, 0x1u);
      unit_assert_ok(xTaskChangeWDPeriod(task, CT_TICKS_MAX));
      unit_assert_ok(xTaskGetWDPeriod(task, &period));
      unit_assert_equal(period, CT_TICKS_MAX);
      unit_assert_ok(xTaskChangeWDPeriod(task, 0x0u));
      unit_assert_ok(xTaskGetWDPeriod(task, &period));
      unit_assert_equal(period, 0x0u);
      unit_end();

      /* "Per-task configuration (each task has independent watchdog)" */
      unit_begin("xTaskChangeWDPeriod - affects only the given task");
      ct_fresh();
      witness = ct_witness();
      task = ct_make("WDOG");
      ct_world(witness, &before);
      unit_assert_ok(xTaskChangeWDPeriod(task, 0x99u));
      ct_world(witness, &after);
      ct_assert_world(&before, &after);
      unit_end();
      unit_begin("xTaskChangeWDPeriod - leaves the task's run period alone");
      ct_fresh();
      task = ct_make("WDOG");
      unit_assert_ok(xTaskChangePeriod(task, 0x31u));
      unit_assert_ok(xTaskChangeWDPeriod(task, 0x62u));
      unit_assert_ok(xTaskGetPeriod(task, &period));
      unit_assert_equal(period, 0x31u);
      unit_assert_ok(xTaskChangePeriod(task, 0x13u));
      unit_assert_ok(xTaskGetWDPeriod(task, &period));
      unit_assert_equal(period, 0x62u);
      unit_end();
      unit_begin("xTaskChangeWDPeriod - rejects a null task");
      ct_fresh();
      witness = ct_witness();
      ct_world(witness, &before);
      unit_assert_not_ok(xTaskChangeWDPeriod(null, 0x10u));
      ct_world(witness, &after);
      ct_assert_world(&before, &after);
      unit_end();
      unit_begin("xTaskChangeWDPeriod - rejects a deleted task");
      ct_fresh();
      witness = ct_witness();
      stale = ct_stale();
      ct_world(witness, &before);
      unit_assert_not_ok(xTaskChangeWDPeriod(stale, 0x10u));
      ct_world(witness, &after);
      ct_assert_world(&before, &after);
      unit_end();
      unit_begin("xTaskChangeWDPeriod - rejects a forged handle untouched");
      ct_fresh();
      witness = ct_witness();
      forged = ct_forge();

      if(null != forged) {
        memcpy(copy, forged, sizeof(Task_t));
        unit_assert_not_ok(xTaskChangeWDPeriod((Task_t *) forged, 0x10u));
        unit_assert_equal(memcmp(copy, forged, sizeof(Task_t)), 0x0);
        (void) xMemFree(forged);
      } else {
        unit_assert_not_null(forged);
      }

      unit_end();
      unit_begin("xTaskGetWDPeriod - rejects a null task, output kept");
      ct_fresh();
      witness = ct_witness();
      period = CT_SENTINEL_TICKS;
      unit_assert_not_ok(xTaskGetWDPeriod(null, &period));
      unit_assert_equal(period, CT_SENTINEL_TICKS);
      unit_end();
      unit_begin("xTaskGetWDPeriod - rejects a null output");
      ct_fresh();
      witness = ct_witness();
      ct_world(witness, &before);
      unit_assert_not_ok(xTaskGetWDPeriod(witness, null));
      ct_world(witness, &after);
      ct_assert_world(&before, &after);
      unit_end();
      unit_begin("xTaskGetWDPeriod - rejects a deleted task, output kept");
      ct_fresh();
      witness = ct_witness();
      stale = ct_stale();
      period = CT_SENTINEL_TICKS;
      unit_assert_not_ok(xTaskGetWDPeriod(stale, &period));
      unit_assert_equal(period, CT_SENTINEL_TICKS);
      unit_end();
    }
#else  /* if defined(CONFIG_TASK_WD_TIMER_ENABLE) */

    /* HeliOS.h: "ReturnError if ... CONFIG_TASK_WD_TIMER_ENABLE not defined" */
    unit_begin("xTaskChangeWDPeriod - fails when the watchdog is left out");
    ct_fresh();
    task = ct_make("WDOG");
    witness = task;
    unit_assert_not_ok(xTaskChangeWDPeriod(witness, 0x10u));
    unit_assert_not_ok(xTaskGetWDPeriod(witness, &period));
    unit_end();
#endif /* if defined(CONFIG_TASK_WD_TIMER_ENABLE) */

  return;
}


/* ============================================================================
 * Direct-to-task notifications
 * ============================================================================
 */
static void ct_section_notify(void) {
  Task_t *task = null;
  Task_t *other = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Queue_t *queue = null;
  Byte_t *forged = null;
  Byte_t copy[sizeof(Task_t)];
  Byte_t value[CONFIG_NOTIFICATION_VALUE_BYTES];
  Byte_t got[CONFIG_NOTIFICATION_VALUE_BYTES];
  Byte_t big[0x100];
  Base_t bytes = 0x0u;
  Base_t res = 0x0u;
  TaskNotification_t *note = null;
  TaskState_t state = TaskStateSuspended;
  CtWorld_t before;
  CtWorld_t after;
  Size_t heap = 0x0u;
  Return_t ret = ReturnOK;
  unsigned long i = 0x0u;

  unit_print("--- Direct-to-task notifications ---");

  /* HeliOS.h: the notification "is copied into the task's notification slot" and xTaskNotifyTake() returns "the notification value and byte count" */
  unit_begin("xTaskNotifyGive - pending value is taken back exactly");
  ct_fresh();
  task = ct_make("NOTE");
  memset(value, 0x0, CONFIG_NOTIFICATION_VALUE_BYTES);
  value[0x0] = 0x1u;
  value[0x1] = 0xFFu;
  value[0x2] = 0x0u;
  value[0x3] = 0x80u;
  value[0x4] = 0x7Fu;
  unit_assert_ok(xTaskNotifyGive(task, 0x5u, value));
  unit_assert_equal(ct_pending(task), 0x1);
  bytes = 0x0u;
  memset(got, 0xEE, CONFIG_NOTIFICATION_VALUE_BYTES);
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x5u);
  unit_assert_equal(memcmp(got, value, 0x5u), 0x0);
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();
  unit_begin("xTaskNotifyGive - accepts the full value size");
  ct_fresh();
  task = ct_make("NOTE");

  for(i = 0x0u; i < CONFIG_NOTIFICATION_VALUE_BYTES; i++) {
    value[i] = (Byte_t) ((i * 0x25u) + 0x1u);
  }

  unit_assert_ok(xTaskNotifyGive(task, CONFIG_NOTIFICATION_VALUE_BYTES, value));
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, CONFIG_NOTIFICATION_VALUE_BYTES);
  unit_assert_equal(memcmp(got, value, CONFIG_NOTIFICATION_VALUE_BYTES), 0x0);
  unit_end();
  unit_begin("xTaskNotifyGive - accepts a one-byte value");
  ct_fresh();
  task = ct_make("NOTE");
  memset(value, 0x0, CONFIG_NOTIFICATION_VALUE_BYTES);
  value[0x0] = 0xA5u;
  unit_assert_ok(xTaskNotifyGive(task, 0x1u, value));
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x1u);
  unit_assert_equal(got[0x0], 0xA5u);
  unit_end();

  /* A short value passed in a full-size buffer whose remaining bytes hold something else: the notification is bytes_ bytes long and its value is exactly those
   * bytes */
  unit_begin("xTaskNotifyGive - short value in a full buffer comes back");
  ct_fresh();
  task = ct_make("NOTE");
  memset(value, 0xEE, CONFIG_NOTIFICATION_VALUE_BYTES);
  value[0x0] = (Byte_t) 'A';
  value[0x1] = (Byte_t) 'B';
  unit_assert_ok(xTaskNotifyGive(task, 0x2u, value));
  bytes = 0x0u;
  memset(got, 0x0, CONFIG_NOTIFICATION_VALUE_BYTES);
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x2u);
  unit_assert_equal(got[0x0], 'A');
  unit_assert_equal(got[0x1], 'B');
  unit_end();

  /* HeliOS.h: "The bytes_ parameter must not exceed CONFIG_NOTIFICATION_VALUE_BYTES. Exceeding this limit results in ReturnError." */
  unit_begin("xTaskNotifyGive - rejects one byte over the limit");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("NOTE");
  memset(big, 0x42, sizeof(big));
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyGive(task, CONFIG_NOTIFICATION_VALUE_BYTES + 0x1u, big));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();
  unit_begin("xTaskNotifyGive - rejects the largest byte count");
  ct_fresh();
  task = ct_make("NOTE");
  memset(big, 0x42, sizeof(big));
  unit_assert_not_ok(xTaskNotifyGive(task, CT_BASE_MAX, big));
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();

  /* HeliOS.h: "bytes_ ... Must be 0 to CONFIG_NOTIFICATION_VALUE_BYTES ... Use 0 for simple event notifications without data"; value_ may be "null if
   * bytes_=0"; xTaskNotifyTake(): "Zero-length notifications (bytes=0) are valid"; README: notifications "with optional payloads" */
  unit_begin("xTaskNotifyGive - accepts a zero-length notification");
  ct_fresh();
  task = ct_make("SIGNAL");
  unit_assert_ok(xTaskNotifyGive(task, 0x0u, null));
  unit_assert_equal(ct_pending(task), 0x1);
  bytes = CT_SENTINEL_BYTE;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x0u);
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();
  unit_begin("xTaskNotifyGive - rejects a null value with a byte count");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("NOTE");
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyGive(task, 0x3u, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();

  /* HeliOS.h: "If a notification is sent while one is already pending, the old notification is overwritten with the new one - there is no queuing" */
  unit_begin("xTaskNotifyGive - overwrites a pending notification");
  ct_fresh();
  task = ct_make("NOTE");
  unit_assert_ok(ct_give(task, "FIRST"));
  unit_assert_ok(ct_give(task, "2ND"));
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x3u);
  unit_assert_equal(memcmp(got, "2ND", 0x3u), 0x0);
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();
  unit_begin("xTaskNotifyGive - a rejected give keeps the pending one");
  ct_fresh();
  task = ct_make("NOTE");
  unit_assert_ok(ct_give(task, "KEEP"));
  memset(big, 0x42, sizeof(big));
  unit_assert_not_ok(xTaskNotifyGive(task, CONFIG_NOTIFICATION_VALUE_BYTES + 0x1u, big));
  unit_assert_not_ok(xTaskNotifyGive(task, 0x2u, null));
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x4u);
  unit_assert_equal(memcmp(got, "KEEP", 0x4u), 0x0);
  unit_end();

  /* HeliOS.h: "Changes to the source buffer after this call do not affect the notification" */
  unit_begin("xTaskNotifyGive - copies the value at the time of the call");
  ct_fresh();
  task = ct_make("NOTE");
  memset(value, 0x0, CONFIG_NOTIFICATION_VALUE_BYTES);
  memcpy(value, "ABCD", 0x4u);
  unit_assert_ok(xTaskNotifyGive(task, 0x4u, value));
  memcpy(value, "WXYZ", 0x4u);
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x4u);
  unit_assert_equal(memcmp(got, "ABCD", 0x4u), 0x0);
  unit_end();

  /* HeliOS.h: "If non-null, must point to valid memory of at least bytes_ length" - so the kernel may read only bytes_ bytes of it */
  unit_begin("xTaskNotifyGive - reads no more than bytes_ of the value");
  unit_assert_equal(ct_isolated(ct_scenario_give_reads_only_bytes), 0x0);
  unit_end();
  unit_begin("xTaskNotifyGive - notifications are per task");
  ct_fresh();
  task = ct_make("ONE");
  other = ct_make("TWO");
  unit_assert_ok(ct_give(task, "A"));
  unit_assert_equal(ct_pending(other), 0x0);
  unit_assert_not_ok(ct_take(other, &bytes, got));
  unit_assert_ok(ct_give(other, "BB"));
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x1u);
  unit_assert_equal(got[0x0], 'A');
  bytes = 0x0u;
  unit_assert_ok(ct_take(other, &bytes, got));
  unit_assert_equal(bytes, 0x2u);
  unit_end();

  /* Only xTaskResume() makes a task running (TaskState_t) */
  unit_begin("xTaskNotifyGive - a suspended task stays suspended");
  ct_fresh();
  task = ct_make("ASLEEP");
  unit_assert_ok(ct_give(task, "WAKE"));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateSuspended);
  unit_end();
  unit_begin("xTaskNotifyGive - a running task stays running");
  ct_fresh();
  task = ct_make("AWAKE");
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(ct_give(task, "HI"));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateRunning);
  unit_end();
  unit_begin("xTaskNotifyGive - pending value survives state changes");
  ct_fresh();
  task = ct_make("NOTE");
  unit_assert_ok(ct_give(task, "STAY"));
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(xTaskSuspend(task));
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x4u);
  unit_assert_equal(memcmp(got, "STAY", 0x4u), 0x0);
  unit_end();
  unit_begin("xTaskNotifyGive - rejects a null task");
  ct_fresh();
  witness = ct_witness();
  memset(value, 0x1, CONFIG_NOTIFICATION_VALUE_BYTES);
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyGive(null, 0x1u, value));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskNotifyGive - rejects a deleted task");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  memset(value, 0x1, CONFIG_NOTIFICATION_VALUE_BYTES);
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyGive(stale, 0x1u, value));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskNotifyGive - rejects a forged handle, writes nothing");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  memset(value, 0x1, CONFIG_NOTIFICATION_VALUE_BYTES);

  if(null != forged) {
    memcpy(copy, forged, sizeof(Task_t));
    unit_assert_not_ok(xTaskNotifyGive((Task_t *) forged, 0x1u, value));
    unit_assert_equal(memcmp(copy, forged, sizeof(Task_t)), 0x0);
    (void) xMemFree(forged);
  } else {
    unit_assert_not_null(forged);
  }

  unit_end();
  unit_begin("xTaskNotifyGive - rejects a queue handle");
  ct_fresh();
  witness = ct_witness();
  unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
  memset(value, 0x1, CONFIG_NOTIFICATION_VALUE_BYTES);
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyGive((Task_t *) queue, 0x1u, value));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();

  /* xTaskNotifyTake(): "On failure, remains unchanged" */
  unit_begin("xTaskNotifyTake - rejects a null task, output kept");
  ct_fresh();
  witness = ct_witness();
  note = &ctNoteSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyTake(null, &note));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(note, &ctNoteSentinel);
  unit_end();
  unit_begin("xTaskNotifyTake - rejects a null output, keeps the value");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyTake(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  bytes = 0x0u;
  unit_assert_ok(ct_take(witness, &bytes, got));
  unit_assert_equal(bytes, 0x1u);
  unit_assert_equal(got[0x0], 'W');
  unit_end();

  /* HeliOS.h: "If no notification is pending, the function returns ReturnError immediately" */
  unit_begin("xTaskNotifyTake - fails with nothing pending, output kept");
  ct_fresh();
  task = ct_make("EMPTY");
  note = &ctNoteSentinel;
  heap = ct_heap_used();
  unit_assert_not_ok(xTaskNotifyTake(task, &note));
  unit_assert_equal(note, &ctNoteSentinel);
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();

  /* HeliOS.h: "You cannot retrieve the same notification twice" */
  unit_begin("xTaskNotifyTake - a second take of one value fails");
  ct_fresh();
  task = ct_make("ONCE");
  unit_assert_ok(ct_give(task, "1"));
  unit_assert_ok(ct_take(task, &bytes, got));
  note = &ctNoteSentinel;
  unit_assert_not_ok(xTaskNotifyTake(task, &note));
  unit_assert_equal(note, &ctNoteSentinel);
  unit_end();

  /* Taking must not consume the notification when the result cannot be allocated */
  unit_begin("xTaskNotifyTake - keeps the value when the heap is full");
  ct_fresh();
  task = ct_make("HUNGRY");
  unit_assert_ok(ct_give(task, "SAVED"));
  note = &ctNoteSentinel;
  ct_heap_fill();
  ret = xTaskNotifyTake(task, &note);
  ct_heap_release();
  unit_assert_not_ok(ret);
  unit_assert_equal(note, &ctNoteSentinel);
  unit_assert_equal(ct_pending(task), 0x1);
  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x5u);
  unit_assert_equal(memcmp(got, "SAVED", 0x5u), 0x0);
  unit_end();

  /* HeliOS.h: "a TaskNotification_t that this function allocates from the heap. Free it with xMemFree() when done." */
  unit_begin("xTaskNotifyTake - result is freed back to the heap");
  ct_fresh();
  task = ct_make("TIDY");
  heap = ct_heap_used();
  unit_assert_ok(ct_give(task, "T"));
  note = null;
  unit_assert_ok(xTaskNotifyTake(task, &note));
  unit_assert_not_null(note);
  unit_assert_true(ct_heap_used() > heap);
  unit_assert_ok(xMemFree(note));
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();
  unit_begin("xTaskNotifyTake - rejects a deleted task, output kept");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  note = &ctNoteSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyTake(stale, &note));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(note, &ctNoteSentinel);
  unit_end();
  unit_begin("xTaskNotifyTake - rejects a forged handle, output kept");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  note = &ctNoteSentinel;
  unit_assert_not_ok(xTaskNotifyTake((Task_t *) forged, &note));
  unit_assert_equal(note, &ctNoteSentinel);
  (void) xMemFree(forged);
  unit_end();

  /* xTaskNotificationIsWaiting(): "On failure, remains unchanged"; "This is a non-blocking, non-destructive query" */
  unit_begin("xTaskNotificationIsWaiting - rejects a null task");
  ct_fresh();
  witness = ct_witness();
  res = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskNotificationIsWaiting(null, &res));
  unit_assert_equal(res, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskNotificationIsWaiting - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotificationIsWaiting(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskNotificationIsWaiting - rejects a deleted task");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  res = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskNotificationIsWaiting(stale, &res));
  unit_assert_equal(res, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskNotificationIsWaiting - rejects a forged handle");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  res = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskNotificationIsWaiting((Task_t *) forged, &res));
  unit_assert_equal(res, CT_SENTINEL_BYTE);
  (void) xMemFree(forged);
  unit_end();
  unit_begin("xTaskNotificationIsWaiting - does not consume");
  ct_fresh();
  task = ct_make("PEEK");
  unit_assert_equal(ct_pending(task), 0x0);
  unit_assert_ok(ct_give(task, "P"));

  for(i = 0x0u; i < 0x3u; i++) {
    unit_assert_equal(ct_pending(task), 0x1);
  }

  bytes = 0x0u;
  unit_assert_ok(ct_take(task, &bytes, got));
  unit_assert_equal(bytes, 0x1u);
  unit_end();

  /* xTaskNotifyStateClear(): "If no notification is pending when this function is called, it has no effect and still returns ReturnOK. The operation is
   * idempotent" */
  unit_begin("xTaskNotifyStateClear - discards a pending notification");
  ct_fresh();
  task = ct_make("CLEAR");
  unit_assert_ok(ct_give(task, "DROP"));
  unit_assert_ok(xTaskNotifyStateClear(task));
  unit_assert_equal(ct_pending(task), 0x0);
  note = &ctNoteSentinel;
  unit_assert_not_ok(xTaskNotifyTake(task, &note));
  unit_assert_equal(note, &ctNoteSentinel);
  unit_end();
  unit_begin("xTaskNotifyStateClear - succeeds with nothing pending");
  ct_fresh();
  task = ct_make("CLEAR");
  unit_assert_ok(xTaskNotifyStateClear(task));
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();
  unit_begin("xTaskNotifyStateClear - is idempotent");
  ct_fresh();
  task = ct_make("CLEAR");
  unit_assert_ok(ct_give(task, "X"));
  unit_assert_ok(xTaskNotifyStateClear(task));
  unit_assert_ok(xTaskNotifyStateClear(task));
  unit_assert_equal(ct_pending(task), 0x0);
  unit_end();

  /* "A task in TaskStateWaiting remains in that state after clearing notifications" */
  unit_begin("xTaskNotifyStateClear - keeps the task waiting");
  ct_fresh();
  task = ct_make("CLEAR");
  unit_assert_ok(xTaskWait(task));
  unit_assert_ok(ct_give(task, "X"));
  unit_assert_ok(xTaskNotifyStateClear(task));
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateWaiting);
  unit_end();
  unit_begin("xTaskNotifyStateClear - clears only the given task");
  ct_fresh();
  witness = ct_witness();
  task = ct_make("CLEAR");
  unit_assert_ok(ct_give(task, "X"));
  ct_world(witness, &before);
  unit_assert_ok(xTaskNotifyStateClear(task));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskNotifyStateClear - rejects a null task");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyStateClear(null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskNotifyStateClear - rejects a deleted task");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskNotifyStateClear(stale));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskNotifyStateClear - rejects a forged handle untouched");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();

  if(null != forged) {
    memcpy(copy, forged, sizeof(Task_t));
    unit_assert_not_ok(xTaskNotifyStateClear((Task_t *) forged));
    unit_assert_equal(memcmp(copy, forged, sizeof(Task_t)), 0x0);
    (void) xMemFree(forged);
  } else {
    unit_assert_not_null(forged);
  }

  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetTaskInfo() and xTaskGetAllTaskInfo()
 * ============================================================================
 */
static void ct_section_info(void) {
  Task_t *list[0x3];
  Task_t *task = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Byte_t *forged = null;
  Byte_t *name = null;
  Byte_t text[CONFIG_TASK_NAME_BYTES];
  TaskInfo_t *info = null;
  TaskInfo_t *info2 = null;
  Base_t id = 0x0u;
  Base_t tasks = 0x0u;
  Size_t heap = 0x0u;
  CtWorld_t before;
  CtWorld_t after;
  CtSnap_t snap;
  Return_t ret = ReturnOK;
  unsigned long i = 0x0u;
  unsigned long problems = 0x0u;

  unit_print("--- xTaskGetTaskInfo() and xTaskGetAllTaskInfo() ---");

  /* TaskInfo_t carries the task's id, name and state */
  unit_begin("xTaskGetTaskInfo - matches the individual getters");
  ct_fresh();
  list[0x0] = ct_spawn("INFO0", null, TaskStateSuspended);
  list[0x1] = ct_spawn("INFO1", null, TaskStateRunning);
  list[0x2] = ct_spawn("INFO2", null, TaskStateWaiting);
  problems = 0x0u;

  for(i = 0x0u; i < 0x3u; i++) {
    ct_snap(list[i], &snap);
    info = null;

    if(ERROR(xTaskGetTaskInfo(list[i], &info)) || (null == info) || !snap.ok) {
      problems++;
    } else if((info->id != snap.id) || (info->state != snap.state) || (0x0 != memcmp(info->name, snap.name, CONFIG_TASK_NAME_BYTES))) {
      problems++;
    }

    (void) xMemFree(info);
  }

  unit_assert_equal(problems, 0x0u);
  unit_end();
  unit_begin("xTaskGetTaskInfo - a task that never ran has no run time");
  ct_fresh();
  task = ct_make("IDLE");
  info = null;
  unit_assert_ok(xTaskGetTaskInfo(task, &info));

  if(null != info) {
    unit_assert_equal(info->lastRunTime, 0x0u);
    unit_assert_equal(info->totalRunTime, 0x0u);
    (void) xMemFree(info);
  } else {
    unit_assert_not_null(info);
  }

  unit_end();

  /* "The returned information is a snapshot at the time of the call" */
  unit_begin("xTaskGetTaskInfo - result is a snapshot");
  ct_fresh();
  task = ct_make("SNAP");
  info = null;
  info2 = null;
  unit_assert_ok(xTaskGetTaskInfo(task, &info));
  unit_assert_ok(xTaskResume(task));
  unit_assert_ok(xTaskGetTaskInfo(task, &info2));

  if((null != info) && (null != info2)) {
    unit_assert_equal(info->state, TaskStateSuspended);
    unit_assert_equal(info2->state, TaskStateRunning);
    unit_assert_true(info != info2);
  } else {
    unit_assert_not_null(info);
    unit_assert_not_null(info2);
  }

  (void) xMemFree(info);
  (void) xMemFree(info2);
  unit_end();
  unit_begin("xTaskGetTaskInfo - result is freed back to the heap");
  ct_fresh();
  task = ct_make("TIDY");
  heap = ct_heap_used();
  info = null;
  unit_assert_ok(xTaskGetTaskInfo(task, &info));
  unit_assert_true(ct_heap_used() > heap);
  unit_assert_ok(xMemFree(info));
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();
  unit_begin("xTaskGetTaskInfo - rejects a null task, output kept");
  ct_fresh();
  witness = ct_witness();
  info = &ctInfoSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskInfo(null, &info));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(info, &ctInfoSentinel);
  unit_end();
  unit_begin("xTaskGetTaskInfo - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskInfo(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskGetTaskInfo - rejects a deleted task, no heap used");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  info = &ctInfoSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskInfo(stale, &info));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(info, &ctInfoSentinel);
  unit_end();
  unit_begin("xTaskGetTaskInfo - rejects a forged handle, output kept");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  info = &ctInfoSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskInfo((Task_t *) forged, &info));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(info, &ctInfoSentinel);
  (void) xMemFree(forged);
  unit_end();
  unit_begin("xTaskGetTaskInfo - fails cleanly when the heap is full");
  ct_fresh();
  task = ct_make("HUNGRY");
  info = &ctInfoSentinel;
  ct_heap_fill();
  ret = xTaskGetTaskInfo(task, &info);
  ct_heap_release();
  unit_assert_not_ok(ret);
  unit_assert_equal(info, &ctInfoSentinel);
  unit_end();

  /* xTaskGetAllTaskInfo(): "one TaskInfo_t *structure per task" */
  unit_begin("xTaskGetAllTaskInfo - one entry per task, ids and names");
  ct_fresh();

  for(i = 0x0u; i < 0x6u; i++) {
    ct_name_num(text, 'A', i);
    ctHandles[i] = null;
    (void) xTaskCreate(&ctHandles[i], text, ct_task, null);
  }

  (void) xTaskResume(ctHandles[0x1]);
  (void) xTaskWait(ctHandles[0x2]);
  (void) xTaskResume(ctHandles[0x4]);
  unit_assert_equal(ct_check_all_info(ctHandles, 0x6u), 0x0u);
  unit_end();
  unit_begin("xTaskGetAllTaskInfo - array is freed back to the heap");
  ct_fresh();
  task = ct_make("ONE");
  task = ct_make("TWO");
  heap = ct_heap_used();
  info = null;
  unit_assert_ok(xTaskGetAllTaskInfo(&info, &tasks));
  unit_assert_equal(tasks, 0x2u);
  unit_assert_ok(xMemFree(info));
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();
  unit_begin("xTaskGetAllTaskInfo - rejects a null array, count kept");
  ct_fresh();
  witness = ct_witness();
  tasks = CT_SENTINEL_BYTE;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetAllTaskInfo(null, &tasks));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(tasks, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskGetAllTaskInfo - rejects a null count, no leak");
  ct_fresh();
  witness = ct_witness();
  info = &ctInfoSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetAllTaskInfo(&info, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(info, &ctInfoSentinel);
  unit_end();
  unit_begin("xTaskGetAllTaskInfo - fails cleanly when the heap is full");
  ct_fresh();
  task = ct_make("HUNGRY");
  info = &ctInfoSentinel;
  tasks = CT_SENTINEL_BYTE;
  ct_heap_fill();
  ret = xTaskGetAllTaskInfo(&info, &tasks);
  ct_heap_release();
  unit_assert_not_ok(ret);
  unit_assert_equal(info, &ctInfoSentinel);
  unit_assert_equal(tasks, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskGetAllTaskInfo - ids resolve to tasks with that name");
  ct_fresh();

  for(i = 0x0u; i < 0x5u; i++) {
    ct_name_num(text, 'R', i);
    ctHandles[i] = null;
    (void) xTaskCreate(&ctHandles[i], text, ct_task, null);
  }

  info = null;
  tasks = 0x0u;
  unit_assert_ok(xTaskGetAllTaskInfo(&info, &tasks));
  unit_assert_equal(tasks, 0x5u);
  problems = 0x0u;

  if(null != info) {
    for(i = 0x0u; i < (unsigned long) tasks; i++) {
      task = null;
      id = info[i].id;
      name = null;

      if(ERROR(xTaskGetHandleById(&task, id)) || (null == task)) {
        problems++;
      } else if(ERROR(xTaskGetName(task, &name)) || (null == name) || (0x0 != memcmp(name, info[i].name, CONFIG_TASK_NAME_BYTES))) {
        problems++;
      }

      (void) xMemFree(name);
    }

    (void) xMemFree(info);
  } else {
    problems++;
  }

  unit_assert_equal(problems, 0x0u);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetTaskRunTimeStats() and xTaskGetAllRunTimeStats()
 * ============================================================================
 */
static void ct_section_runtime_api(void) {
  Task_t *task = null;
  Task_t *witness = null;
  Task_t *stale = null;
  Byte_t *forged = null;
  Byte_t text[CONFIG_TASK_NAME_BYTES];
  TaskRunTimeStats_t *stats = null;
  Base_t id = 0x0u;
  Base_t tasks = 0x0u;
  Size_t heap = 0x0u;
  CtWorld_t before;
  CtWorld_t after;
  Return_t ret = ReturnOK;
  unsigned long i = 0x0u;

  unit_print("--- xTaskGetTaskRunTimeStats() and xTaskGetAllRunTimeStats() ---");

  /* "The taskId in the returned structure matches the ID returned by xTaskGetId() for the same task" */
  unit_begin("xTaskGetTaskRunTimeStats - id matches, new task is zero");
  ct_fresh();
  task = ct_make("STATS");
  unit_assert_ok(xTaskGetId(task, &id));
  stats = null;
  unit_assert_ok(xTaskGetTaskRunTimeStats(task, &stats));
  unit_assert_not_null(stats);

  if(null != stats) {
    unit_assert_equal(stats->id, id);
    unit_assert_equal(stats->lastRunTime, 0x0u);
    unit_assert_equal(stats->totalRunTime, 0x0u);
    (void) xMemFree(stats);
  }

  unit_end();
  unit_begin("xTaskGetTaskRunTimeStats - result is freed to the heap");
  ct_fresh();
  task = ct_make("TIDY");
  heap = ct_heap_used();
  stats = null;
  unit_assert_ok(xTaskGetTaskRunTimeStats(task, &stats));
  unit_assert_ok(xMemFree(stats));
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();

  /* "On failure, remains unchanged" */
  unit_begin("xTaskGetTaskRunTimeStats - rejects a null task");
  ct_fresh();
  witness = ct_witness();
  stats = &ctStatsSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskRunTimeStats(null, &stats));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(stats, &ctStatsSentinel);
  unit_end();
  unit_begin("xTaskGetTaskRunTimeStats - rejects a null output");
  ct_fresh();
  witness = ct_witness();
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskRunTimeStats(witness, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_end();
  unit_begin("xTaskGetTaskRunTimeStats - rejects a deleted task");
  ct_fresh();
  witness = ct_witness();
  stale = ct_stale();
  stats = &ctStatsSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetTaskRunTimeStats(stale, &stats));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(stats, &ctStatsSentinel);
  unit_end();
  unit_begin("xTaskGetTaskRunTimeStats - rejects a forged handle");
  ct_fresh();
  witness = ct_witness();
  forged = ct_forge();
  stats = &ctStatsSentinel;
  unit_assert_not_ok(xTaskGetTaskRunTimeStats((Task_t *) forged, &stats));
  unit_assert_equal(stats, &ctStatsSentinel);
  (void) xMemFree(forged);
  unit_end();
  unit_begin("xTaskGetTaskRunTimeStats - fails cleanly, heap full");
  ct_fresh();
  task = ct_make("HUNGRY");
  stats = &ctStatsSentinel;
  ct_heap_fill();
  ret = xTaskGetTaskRunTimeStats(task, &stats);
  ct_heap_release();
  unit_assert_not_ok(ret);
  unit_assert_equal(stats, &ctStatsSentinel);
  unit_end();

  /* xTaskGetAllRunTimeStats(): "One entry per task" */
  unit_begin("xTaskGetAllRunTimeStats - one entry per task by id");
  ct_fresh();

  for(i = 0x0u; i < 0x7u; i++) {
    ct_name_num(text, 'S', i);
    ctHandles[i] = null;
    (void) xTaskCreate(&ctHandles[i], text, ct_task, null);
  }

  unit_assert_equal(ct_check_all_stats(ctHandles, 0x7u), 0x0u);
  unit_end();
  unit_begin("xTaskGetAllRunTimeStats - array is freed to the heap");
  ct_fresh();
  task = ct_make("ONE");
  task = ct_make("TWO");
  heap = ct_heap_used();
  stats = null;
  unit_assert_ok(xTaskGetAllRunTimeStats(&stats, &tasks));
  unit_assert_equal(tasks, 0x2u);
  unit_assert_ok(xMemFree(stats));
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();
  unit_begin("xTaskGetAllRunTimeStats - rejects null stats, count kept");
  ct_fresh();
  witness = ct_witness();
  tasks = CT_SENTINEL_BYTE;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetAllRunTimeStats(null, &tasks));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(tasks, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskGetAllRunTimeStats - rejects null count, stats kept");
  ct_fresh();
  witness = ct_witness();
  stats = &ctStatsSentinel;
  ct_world(witness, &before);
  unit_assert_not_ok(xTaskGetAllRunTimeStats(&stats, null));
  ct_world(witness, &after);
  ct_assert_world(&before, &after);
  unit_assert_equal(stats, &ctStatsSentinel);
  unit_end();

  /* "ReturnError if ... no tasks exist" */
  unit_begin("xTaskGetAllRunTimeStats - fails before any task exists");
  ct_fresh();
  stats = &ctStatsSentinel;
  tasks = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskGetAllRunTimeStats(&stats, &tasks));
  unit_assert_equal(stats, &ctStatsSentinel);
  unit_assert_equal(tasks, CT_SENTINEL_BYTE);
  unit_end();
  unit_begin("xTaskGetAllRunTimeStats - fails once all tasks are deleted");
  ct_fresh();
  task = ct_make("GONE");
  unit_assert_ok(xTaskDelete(task));
  heap = ct_heap_used();
  stats = &ctStatsSentinel;
  tasks = CT_SENTINEL_BYTE;
  unit_assert_not_ok(xTaskGetAllRunTimeStats(&stats, &tasks));
  unit_assert_equal(stats, &ctStatsSentinel);
  unit_assert_equal(tasks, CT_SENTINEL_BYTE);
  unit_assert_equal(ct_heap_used(), heap);
  unit_end();
  unit_begin("xTaskGetAllRunTimeStats - fails cleanly, heap full");
  ct_fresh();
  task = ct_make("HUNGRY");
  stats = &ctStatsSentinel;
  tasks = CT_SENTINEL_BYTE;
  ct_heap_fill();
  ret = xTaskGetAllRunTimeStats(&stats, &tasks);
  ct_heap_release();
  unit_assert_not_ok(ret);
  unit_assert_equal(stats, &ctStatsSentinel);
  unit_assert_equal(tasks, CT_SENTINEL_BYTE);
  unit_end();

  return;
}


/* ============================================================================
 * xTaskGetNumberOfTasks()
 * ============================================================================
 */
static void ct_section_count(void) {
  Task_t *task = null;
  Base_t tasks = 0x0u;
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  unsigned long i = 0x0u;
  unsigned long created = 0x0u;
  unsigned long wrong = 0x0u;

  unit_print("--- xTaskGetNumberOfTasks() ---");
  unit_begin("xTaskGetNumberOfTasks - is zero before any task exists");
  ct_fresh();
  tasks = CT_SENTINEL_BYTE;
  unit_assert_ok(xTaskGetNumberOfTasks(&tasks));
  unit_assert_equal(tasks, 0x0u);
  unit_end();
  unit_begin("xTaskGetNumberOfTasks - rejects a null output");
  ct_fresh();
  task = ct_make("ONE");
  unit_assert_not_null(task);
  unit_assert_not_ok(xTaskGetNumberOfTasks(null));
  unit_assert_equal(ct_count(), 0x1u);
  unit_end();

  /* "This number changes dynamically as tasks are created with xTaskCreate() and deleted with xTaskDelete()" */
  unit_begin("xTaskGetNumberOfTasks - follows every create and delete");
  ct_fresh();
  wrong = 0x0u;

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_name_num(name, 'C', i);
    ctHandles[i] = null;
    (void) xTaskCreate(&ctHandles[i], name, ct_task, null);

    if(ct_count() != (i + 0x1u)) {
      wrong++;
    }
  }

  for(i = 0x0u; i < CT_MANY; i++) {
    (void) xTaskDelete(ctHandles[(i * 0xBu) % CT_MANY]);

    if(ct_count() != (CT_MANY - i - 0x1u)) {
      wrong++;
    }
  }

  unit_assert_equal(wrong, 0x0u);
  unit_assert_equal(ct_count(), 0x0u);
  unit_end();

  /* "The count includes ALL tasks regardless of state" */
  unit_begin("xTaskGetNumberOfTasks - counts tasks in every state");
  ct_fresh();
  (void) ct_spawn("SUSP", null, TaskStateSuspended);
  (void) ct_spawn("RUNS", null, TaskStateRunning);
  (void) ct_spawn("WAITS", null, TaskStateWaiting);
  unit_assert_equal(ct_count(), 0x3u);
  unit_end();

  /* Base_t is 8 bits wide. If the kernel lets more tasks exist than the count can hold, xTaskGetNumberOfTasks() can no longer return "the total count of all
   * tasks"; it must refuse such a task instead. */
  unit_begin("xTaskGetNumberOfTasks - stays exact past 255 live tasks");
  ct_fresh();
  created = 0x0u;

  for(i = 0x0u; i < CT_BIG; i++) {
    ct_name_num(name, 'K', i);
    ctHandles[i] = null;

    if(ERROR(xTaskCreate(&ctHandles[i], name, ct_task, null))) {
      break;
    }

    created++;
  }

  tasks = 0x0u;
  unit_assert_ok(xTaskGetNumberOfTasks(&tasks));
  unit_assert_equal((unsigned long) tasks, created);

  for(i = 0x0u; i < created; i++) {
    (void) xTaskDelete(ctHandles[i]);
  }

  unit_end();

  /* xTaskGetAllTaskInfo() and xTaskGetAllRunTimeStats() return one entry per task and the number of entries in a Base_t. With as many tasks as the kernel lets
   * exist, both must still describe every task exactly once. Run in a child process because a kernel that gets this wrong writes past the array it allocated.
   */
  unit_begin("xTaskGetAllTaskInfo - one entry per task with many tasks");
  unit_assert_equal(ct_isolated(ct_scenario_all_info_many), 0x0);
  unit_end();

  return;
}


/* ============================================================================
 * Walking the task list while tasks are created and deleted
 * ============================================================================
 */
static void ct_section_list(void) {
  Task_t *found = null;
  Task_t *task = null;
  Task_t *alive[CT_MANY];
  Base_t ids[CT_MANY];
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  unsigned long aliveCount = 0x0u;
  unsigned long problems = 0x0u;
  unsigned long i = 0x0u;
  unsigned long j = 0x0u;
  unsigned long made = 0x0u;

  unit_print("--- Task list integrity ---");
  unit_begin("Task list - survivors intact after every other is deleted");
  ct_fresh();

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_name_num(name, 'M', i);
    ctHandles[i] = null;
    (void) xTaskCreate(&ctHandles[i], name, ct_task, null);
    ids[i] = 0x0u;
    (void) xTaskGetId(ctHandles[i], &ids[i]);
  }

  for(i = 0x0u; i < CT_MANY; i += 0x2u) {
    (void) xTaskDelete(ctHandles[i]);
  }

  problems = 0x0u;

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_name_num(name, 'M', i);
    found = null;

    if(0x0u == (i % 0x2u)) {
      if(OK(xTaskGetHandleByName(&found, name)) || OK(xTaskGetHandleById(&found, ids[i]))) {
        problems++;
      }
    } else {
      if(ERROR(xTaskGetHandleByName(&found, name)) || (found != ctHandles[i])) {
        problems++;
      }

      found = null;

      if(ERROR(xTaskGetHandleById(&found, ids[i])) || (found != ctHandles[i])) {
        problems++;
      }

      if(!ct_name_bytes_are(ctHandles[i], name)) {
        problems++;
      }
    }
  }

  unit_assert_equal(problems, 0x0u);
  unit_assert_equal(ct_count(), CT_MANY / 0x2u);
  aliveCount = 0x0u;

  for(i = 0x1u; i < CT_MANY; i += 0x2u) {
    alive[aliveCount] = ctHandles[i];
    aliveCount++;
  }

  unit_assert_equal(ct_check_all_info(alive, aliveCount), 0x0u);
  unit_assert_equal(ct_check_all_stats(alive, aliveCount), 0x0u);
  unit_end();
  unit_begin("Task list - tasks added after deletions are intact");

  for(i = 0x0u; (i < (CT_MANY / 0x4u)) && (aliveCount < CT_MANY); i++) {
    ct_name_num(name, 'Q', i);
    task = null;

    if(OK(xTaskCreate(&task, name, ct_task, null))) {
      alive[aliveCount] = task;
      aliveCount++;
    }
  }

  unit_assert_equal(ct_count(), aliveCount);
  unit_assert_equal(ct_check_all_info(alive, aliveCount), 0x0u);
  unit_assert_equal(ct_check_all_stats(alive, aliveCount), 0x0u);
  unit_end();
  unit_begin("Task list - deleting all in reverse order empties it");
  problems = 0x0u;

  while(0x0u < aliveCount) {
    aliveCount--;

    if(ERROR(xTaskDelete(alive[aliveCount]))) {
      problems++;
    }

    if(ct_count() != aliveCount) {
      problems++;
    }
  }

  unit_assert_equal(problems, 0x0u);
  unit_assert_equal(ct_count(), 0x0u);
  unit_end();

  /* Interleaved creates and deletes, checked against a model of which tasks exist */
  unit_begin("Task list - interleaved create and delete stay exact");
  ct_fresh();
  aliveCount = 0x0u;
  made = 0x0u;
  problems = 0x0u;

  for(i = 0x0u; i < 0x96u; i++) {
    if((0x2u == (i % 0x3u)) && (0x0u < aliveCount)) {
      j = (i / 0x3u) % aliveCount;

      if(ERROR(xTaskDelete(alive[j]))) {
        problems++;
      }

      alive[j] = alive[aliveCount - 0x1u];
      aliveCount--;
    } else if(aliveCount < CT_MANY) {
      ct_name_num(name, 'Z', made);
      task = null;

      if(OK(xTaskCreate(&task, name, ct_task, null))) {
        alive[aliveCount] = task;
        aliveCount++;
      } else {
        problems++;
      }

      made++;
    }

    if(ct_count() != aliveCount) {
      problems++;
    }
  }

  unit_assert_equal(problems, 0x0u);
  unit_assert_equal(ct_check_all_info(alive, aliveCount), 0x0u);
  unit_end();

  return;
}


/* ============================================================================
 * Task ids over the lifetime of the system
 * ============================================================================
 */
static void ct_section_id_exhaustion(void) {
  Task_t *task = null;
  Task_t *keeper = null;
  Task_t *found = null;
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  Base_t id = 0x0u;
  Base_t keeperId = 0x0u;
  unsigned long i = 0x0u;
  unsigned long created = 0x0u;
  unsigned long misses = 0x0u;
  unsigned long reused = 0x0u;
  unsigned long clashes = 0x0u;

  unit_print("--- Task ids over many creations ---");

  /* "The ID can be used with xTaskGetHandleById() to perform reverse lookup". A kernel that runs out of ids may refuse to create tasks, but every task it does
   * create must be reachable by its id. */
  unit_begin("xTaskGetHandleById - finds each of 300 successive tasks");
  ct_fresh();
  created = 0x0u;
  misses = 0x0u;

  for(i = 0x0u; i < CT_CYCLES; i++) {
    ct_name_num(name, 'I', i);
    task = null;

    if(ERROR(xTaskCreate(&task, name, ct_task, null))) {
      break;
    }

    created++;
    found = null;

    if(ERROR(xTaskGetId(task, &id)) || ERROR(xTaskGetHandleById(&found, id)) || (found != task)) {
      misses++;
    }

    (void) xTaskDelete(task);
  }

  unit_assert_true(0x0u < created);
  unit_assert_equal(misses, 0x0u);
  unit_end();

  /* "IDs are never reused even after a task is deleted, so they remain unique throughout system lifetime" */
  unit_begin("xTaskGetId - never reuses an id within one boot");
  ct_fresh();
  memset(ctSeen, 0x0, sizeof(ctSeen));
  reused = 0x0u;

  for(i = 0x0u; i < CT_CYCLES; i++) {
    ct_name_num(name, 'J', i);
    task = null;

    if(ERROR(xTaskCreate(&task, name, ct_task, null))) {
      break;
    }

    if(OK(xTaskGetId(task, &id))) {
      if(0x0u != ctSeen[id]) {
        reused++;
      }

      ctSeen[id] = 0x1u;
    }

    (void) xTaskDelete(task);
  }

  unit_assert_equal(reused, 0x0u);
  unit_end();

  /* "Each task in HeliOS has a unique numeric identifier" */
  unit_begin("xTaskGetId - a live task's id is never handed out again");
  ct_fresh();
  keeper = ct_make("KEEPER");
  unit_assert_ok(xTaskGetId(keeper, &keeperId));
  clashes = 0x0u;

  for(i = 0x0u; i < CT_CYCLES; i++) {
    ct_name_num(name, 'H', i);
    task = null;

    if(ERROR(xTaskCreate(&task, name, ct_task, null))) {
      break;
    }

    if(OK(xTaskGetId(task, &id)) && (id == keeperId)) {
      clashes++;
    }

    (void) xTaskDelete(task);
  }

  unit_assert_equal(clashes, 0x0u);
  found = null;
  unit_assert_ok(xTaskGetHandleById(&found, keeperId));
  unit_assert_equal(found, keeper);
  unit_end();

  return;
}


/* ============================================================================
 * Scheduler state, xTaskSuspendAll(), xTaskResumeAll() and xTaskStartScheduler()
 * ============================================================================
 */
static void ct_hook_state_inside(CtRec_t *rec_, Task_t *task_) {
  (void) task_;

  if(0x1u == rec_->runs) {
    ctResult = xTaskGetSchedulerState(&ctSched1);
    (void) xTaskSuspendAll();
    ctResult2 = xTaskGetSchedulerState(&ctSched2);
  }

  return;
}


static void ct_hook_nested_start(CtRec_t *rec_, Task_t *task_) {
  Byte_t name[CONFIG_TASK_NAME_BYTES];

  (void) task_;

  if(0x1u == rec_->runs) {
    ctResult = xTaskStartScheduler();
    ct_name(name, "INNER");
    ctHandle = &ctTaskSentinel;
    ctResult2 = xTaskCreate(&ctHandle, name, ct_task, null);
  }

  return;
}


/* The scheduler is started with a task list that once held a task but is now empty. No task can ever run to stop it, so it must return. */
static int ct_scenario_start_with_all_deleted(void) {
  Task_t *task = null;

  ct_fresh();
  task = ct_make("ONLY");

  if(null == task) {
    return(0x2);
  }

  if(ERROR(xTaskResumeAll()) || ERROR(xTaskDelete(task))) {
    return(0x3);
  }

  (void) xTaskStartScheduler();

  return(0x0);
}


static void ct_section_scheduler_state(void) {
  Task_t *task = null;
  SchedulerState_t state = SchedulerStateRunning;
  Byte_t name[CONFIG_TASK_NAME_BYTES];

  unit_print("--- Scheduler state ---");
  unit_begin("xTaskGetSchedulerState - rejects a null output");
  ct_fresh();
  task = ct_make("ANY");
  unit_assert_not_ok(xTaskGetSchedulerState(null));
  unit_end();

  /* SchedulerState_t: suspended "after calling xTaskSuspendAll()", running
   * "after calling xTaskResumeAll()" */
  unit_begin("xTaskGetSchedulerState - follows suspend and resume");
  ct_fresh();
  task = ct_make("ANY");
  unit_assert_ok(xTaskSuspendAll());
  unit_assert_ok(xTaskSuspendAll());
  unit_assert_ok(xTaskGetSchedulerState(&state));
  unit_assert_equal(state, SchedulerStateSuspended);
  unit_assert_ok(xTaskResumeAll());
  unit_assert_ok(xTaskResumeAll());
  unit_assert_ok(xTaskGetSchedulerState(&state));
  unit_assert_equal(state, SchedulerStateRunning);
  unit_end();

  /* HeliOS.h: "ReturnOK if state retrieved. ReturnError if state_ is null."
   * The state exists whether or not a task does. */
  unit_begin("xTaskGetSchedulerState - works before any task exists");
  ct_fresh();
  state = (SchedulerState_t) CT_SENTINEL_BYTE;
  unit_assert_ok(xTaskGetSchedulerState(&state));
  unit_assert_true((SchedulerStateRunning == state) || (SchedulerStateSuspended == state));
  unit_end();

  /* "If the scheduler state is SchedulerStateSuspended, this function returns immediately without scheduling any tasks"; "ReturnOK if the scheduler ... is
   * already suspended" */
  unit_begin("xTaskStartScheduler - returns at once while suspended");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  task = ct_spawn("RUNNER", &ctA, TaskStateRunning);
  unit_assert_ok(xTaskSuspendAll());
  unit_assert_ok(xTaskStartScheduler());
  unit_assert_equal(ctA.runs, 0x0u);
  unit_assert_ok(xTaskGetSchedulerState(&state));
  unit_assert_equal(state, SchedulerStateSuspended);
  unit_assert_ok(xTaskResumeAll());
  unit_end();

  /* With no task the scheduler has nothing to run and nothing could ever stop it; it must return an error rather than spin */
  unit_begin("xTaskStartScheduler - returns an error with no task");
  ct_fresh();
  task = ct_make("PRIMER");
  unit_assert_ok(xTaskResumeAll());
  ct_fresh();
  unit_assert_not_ok(xTaskStartScheduler());
  unit_end();
  unit_begin("xTaskStartScheduler - returns once every task is deleted");
  unit_assert_equal(ct_isolated(ct_scenario_start_with_all_deleted), 0x0);
  unit_end();

  /* "Do not call this function multiple times without first suspending the scheduler"; the inner call must fail and leave the outer one running */
  unit_begin("xTaskStartScheduler - a nested call from a task fails");
  ct_fresh();
  ct_rec(&ctG, 0x1u);
  ctG.hook = ct_hook_nested_start;
  ctG.stopAfterRuns = 0x3u;
  ctResult = ReturnOK;
  ctResult2 = ReturnOK;
  task = ct_spawn("OUTER", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_not_ok(ctResult);
  unit_assert_not_ok(ctResult2);
  unit_assert_equal(ctHandle, &ctTaskSentinel);
  unit_assert_equal(ctG.runs, 0x3u);
  unit_assert_false(ctCapHit);
  ct_name(name, "AFTER");
  task = null;
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_end();
  unit_begin("xTaskGetSchedulerState - running inside, then suspended");
  ct_fresh();
  ct_rec(&ctG, 0x1u);
  ctG.hook = ct_hook_state_inside;
  ctResult = ReturnError;
  ctResult2 = ReturnError;
  ctSched1 = SchedulerStateSuspended;
  ctSched2 = SchedulerStateRunning;
  task = ct_spawn("INSIDE", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_ok(ctResult);
  unit_assert_ok(ctResult2);
  unit_assert_equal(ctSched1, SchedulerStateRunning);
  unit_assert_equal(ctSched2, SchedulerStateSuspended);
  unit_assert_ok(xTaskGetSchedulerState(&state));
  unit_assert_equal(state, SchedulerStateSuspended);
  unit_assert_equal(ctG.runs, 0x1u);
  unit_end();

  /* "To resume after suspension, call xTaskResumeAll() followed by xTaskStartScheduler() again" */
  unit_begin("xTaskStartScheduler - runs again after xTaskResumeAll");
  ct_fresh();
  ct_rec(&ctG, 0x1u);
  ctG.stopAfterRuns = 0x2u;
  task = ct_spawn("AGAIN", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctG.runs, 0x2u);
  ctG.stopAfterRuns = 0x5u;
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctG.runs, 0x5u);
  unit_assert_false(ctCapHit);
  unit_end();

  return;
}


/* ============================================================================
 * What the scheduler runs, when and in which order
 * ============================================================================
 */
static void ct_hook_give_target_at_3(CtRec_t *rec_, Task_t *task_) {
  (void) task_;

  if(0x3u == rec_->runs) {
    ctResult = ct_give(ctTarget, "GO");
  }

  return;
}


static void ct_hook_resume_target_at_3(CtRec_t *rec_, Task_t *task_) {
  (void) task_;

  if(0x3u == rec_->runs) {
    ctResult = xTaskResume(ctTarget);
  }

  return;
}


static void ct_hook_suspend_self_at_2(CtRec_t *rec_, Task_t *task_) {
  if(0x2u == rec_->runs) {
    ctResult = xTaskSuspend(task_);
  }

  return;
}


static void ct_hook_suspend_target_at_3(CtRec_t *rec_, Task_t *task_) {
  (void) task_;

  if(0x3u == rec_->runs) {
    ctResult = xTaskSuspend(ctTarget);
  }

  return;
}


static void ct_hook_suspend_target(CtRec_t *rec_, Task_t *task_) {
  (void) rec_;
  (void) task_;
  ctResult = xTaskSuspend(ctTarget);

  return;
}


static void ct_hook_delete_inside(CtRec_t *rec_, Task_t *task_) {
  if(0x1u == rec_->runs) {
    ctResult = xTaskDelete(task_);
    ctResult2 = xTaskDelete(ctTarget);
    ctCount1 = ct_count();
  }

  return;
}


static void ct_hook_create_inside(CtRec_t *rec_, Task_t *task_) {
  Byte_t name[CONFIG_TASK_NAME_BYTES];

  (void) task_;

  if(0x1u == rec_->runs) {
    ct_kstat(&ctK1);
    ct_name(name, "INNER");
    ctHandle = &ctTaskSentinel;
    ctResult = xTaskCreate(&ctHandle, name, ct_task, null);
    ct_kstat(&ctK2);
    ctCount1 = ct_count();
  }

  return;
}


static void ct_section_scheduler(void) {
  Task_t *task = null;
  Task_t *guard = null;
  Task_t *found = null;
  Task_t *list[0x3];
  CtRec_t *recs[0x3];
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  char text[0x6];
  TaskState_t state = TaskStateSuspended;
  long index = 0x0;
  unsigned long i = 0x0u;
  unsigned long problems = 0x0u;

  unit_print("--- Scheduler behavior ---");

  /* The callback is "void func(Task_t *task, TaskParm_t *parm)" and the parameter is "passed to the task function" */
  unit_begin("Scheduler - a task gets its own handle and its parameter");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.stopAfterRuns = 0x1u;
  task = ct_spawn("SELF", &ctA, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctA.runs, 0x1u);
  unit_assert_equal(ctA.self, task);
  unit_assert_equal(ctA.parm, &ctA);
  unit_assert_false(ctCapHit);
  unit_end();
  unit_begin("Scheduler - a null parameter reaches the task as null");
  ct_fresh();
  task = ct_spawn("NOPARM", null, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctNullParmRuns, 0x1u);
  unit_end();
  unit_begin("Scheduler - tasks sharing a callback get their own data");
  ct_fresh();
  recs[0x0] = &ctA;
  recs[0x1] = &ctB;
  recs[0x2] = &ctC;

  for(i = 0x0u; i < 0x3u; i++) {
    ct_rec(recs[i], (Base_t) (i + 0x1u));
    recs[i]->take = true;
    text[0x0] = 'P';
    text[0x1] = (char) ('0' + i);
    text[0x2] = '\0';
    list[i] = ct_spawn(text, recs[i], TaskStateWaiting);
    (void) ct_give(list[i], "GO");
  }

  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x3u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  problems = 0x0u;

  for(i = 0x0u; i < 0x3u; i++) {
    if((0x1u != recs[i]->runs) || (recs[i]->self != list[i]) || (recs[i]->parm != (TaskParm_t *) recs[i]) || (0x1u != recs[i]->taken)) {
      problems++;
    }
  }

  unit_assert_equal(problems, 0x0u);
  unit_end();

  /* TaskState_t: "TaskStateSuspended: Task will NOT be scheduled for execution" - not even with a pending notification or an elapsed timer */
  unit_begin("Scheduler - a suspended task never runs");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  task = ct_spawn("ASLEEP", &ctA, TaskStateSuspended);
  (void) xTaskChangePeriod(task, 0x1u);
  (void) ct_give(task, "WAKE");
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x14u;
  ctG.busyTicks = 0x1u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctG.runs, 0x14u);
  unit_assert_equal(ctA.runs, 0x0u);
  unit_end();

  /* TaskState_t: "TaskStateWaiting: Task will be scheduled only after a task event occurs (e.g., timer expiration, notification)" */
  unit_begin("Scheduler - a waiting task with no event never runs");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  task = ct_spawn("IDLE", &ctW, TaskStateWaiting);
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x14u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctG.runs, 0x14u);
  unit_assert_equal(ctW.runs, 0x0u);
  unit_end();

  /* An event-driven task runs when notified and, having taken the notification, goes back to waiting */
  unit_begin("Scheduler - a notified task runs once and gets the value");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctW.take = true;
  task = ct_spawn("EVENT", &ctW, TaskStateWaiting);
  unit_assert_ok(ct_give(task, "ABC"));
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0xAu;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctW.runs, 0x1u);
  unit_assert_equal(ctW.taken, 0x1u);
  unit_assert_equal(ctW.takenBytes, 0x3u);
  unit_assert_equal(memcmp(ctW.takenValue, "ABC", 0x3u), 0x0);
  unit_assert_equal(ct_pending(task), 0x0);
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateWaiting);
  unit_end();
  unit_begin("Scheduler - a task's notification wakes a waiting task");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctW.take = true;
  ctTarget = ct_spawn("EVENT", &ctW, TaskStateWaiting);
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_give_target_at_3;
  ctG.stopAfterRuns = 0x8u;
  ctResult = ReturnError;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_ok(ctResult);
  unit_assert_equal(ctW.runs, 0x1u);
  unit_assert_equal(ctW.taken, 0x1u);
  index = ct_order_index(0x9u, 0x3u);
  unit_assert_true(0x0 <= index);
  unit_assert_equal(ct_order_count_after(0x1u, index), 0x1u);
  unit_end();

  /* xTaskWait(): "If an event occurs before xTaskWait() is called, the task will execute ... to process it" */
  unit_begin("Scheduler - a value given before xTaskWait still wakes it");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctW.take = true;
  task = ct_spawn("EARLY", &ctW, TaskStateSuspended);
  unit_assert_ok(ct_give(task, "E"));
  unit_assert_ok(xTaskWait(task));
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0xAu;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctW.runs, 0x1u);
  unit_assert_equal(ctW.taken, 0x1u);
  unit_end();

  /* README: "Event-driven tasks wake on notifications or timers and run first" - even when the cooperative task comes first in the task list */
  unit_begin("Scheduler - event-driven tasks run before cooperative ones");
  ct_fresh();
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x3u;
  guard = ct_spawn("COOP", &ctG, TaskStateRunning);
  ct_rec(&ctW, 0x1u);
  ctW.take = true;
  task = ct_spawn("EVENT", &ctW, TaskStateWaiting);
  unit_assert_ok(ct_give(task, "1"));
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_true(0x2u <= ctOrderLen);
  unit_assert_equal(ctOrder[0x0], 0x1u);
  unit_assert_equal(ctOrder[0x1], 0x9u);
  unit_end();

  /* README: "Cooperative tasks share CPU via a runtime-balanced algorithm". Two identical cooperative tasks must both get to run. */
  unit_begin("Scheduler - two cooperative tasks both get to run");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ct_rec(&ctB, 0x2u);
  task = ct_spawn("COOPA", &ctA, TaskStateRunning);
  guard = ct_spawn("COOPB", &ctB, TaskStateRunning);
  unit_assert_ok(ct_run(0x14u));
  unit_assert_equal(ctA.runs + ctB.runs, 0x14u);
  unit_assert_true(0x0u < ctA.runs);
  unit_assert_true(0x0u < ctB.runs);
  unit_end();

  /* xTaskResume(): "This function can be called before or during scheduler execution ... the change takes effect on the next scheduling cycle". The resumed
   * task comes first in the list so the test does not depend on how ties between cooperative tasks are broken. */
  unit_begin("Scheduler - a task resumed by another task runs");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.stopAfterRuns = 0x2u;
  ctTarget = ct_spawn("LATER", &ctA, TaskStateSuspended);
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_resume_target_at_3;
  ctResult = ReturnError;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_ok(ctResult);
  unit_assert_true(0x1u <= ctA.runs);
  index = ct_order_index(0x1u, 0x1u);
  unit_assert_true(index > ct_order_index(0x9u, 0x3u));
  unit_assert_false(ctCapHit);
  unit_end();

  /* xTaskSuspend(): "the task will not be scheduled on subsequent scheduler cycles until resumed" */
  unit_begin("Scheduler - a task that suspends itself stops running");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.hook = ct_hook_suspend_self_at_2;
  task = ct_spawn("QUITTER", &ctA, TaskStateRunning);
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x5u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctA.runs, 0x2u);
  unit_assert_ok(xTaskGetTaskState(task, &state));
  unit_assert_equal(state, TaskStateSuspended);
  unit_assert_equal(ctG.runs, 0x5u);
  unit_end();
  unit_begin("Scheduler - a waiting task suspended by another stops");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctTarget = ct_spawn("EVENT", &ctW, TaskStateWaiting);
  (void) ct_give(ctTarget, "KEEP");
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_suspend_target_at_3;
  ctG.stopAfterRuns = 0x6u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  index = ct_order_index(0x9u, 0x3u);
  unit_assert_true(0x0 <= index);
  unit_assert_equal(ct_order_count_after(0x1u, index), 0x0u);
  unit_assert_true(0x1u <= ctW.runs);
  unit_assert_equal(ct_pending(ctTarget), 0x1);
  unit_end();

  /* TaskState_t: a suspended task "will NOT be scheduled for execution". A cooperative task suspended by an event-driven task that ran before it in the same
   * cycle must not run while suspended. */
  unit_begin("Scheduler - a task suspended earlier in a cycle stays idle");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctTarget = ct_spawn("VICTIM", &ctA, TaskStateRunning);
  ct_rec(&ctW, 0x2u);
  ctW.take = true;
  ctW.hook = ct_hook_suspend_target;
  task = ct_spawn("SUSPEND", &ctW, TaskStateWaiting);
  (void) ct_give(task, "S");
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x3u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctW.runs, 0x1u);
  unit_assert_equal(ctA.ranSuspended, 0x0u);
  unit_assert_equal(ctA.runs, 0x0u);
  unit_end();

  /* xTaskSuspendAll(): "causes the scheduler loop to terminate after the current task completes its execution"; "When the scheduler is suspended, no tasks will
   * execute" */
  unit_begin("Scheduler - xTaskSuspendAll stops the rest of the cycle");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctW.take = true;
  ctW.stopAfterRuns = 0x1u;
  task = ct_spawn("STOPPER", &ctW, TaskStateWaiting);
  (void) ct_give(task, "S");
  ct_rec(&ctB, 0x2u);
  ctB.take = true;
  task = ct_spawn("EVENT", &ctB, TaskStateWaiting);
  (void) ct_give(task, "E");
  ct_rec(&ctG, 0x9u);
  guard = ct_spawn("COOP", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctW.runs, 0x1u);
  unit_assert_equal(ctB.runs, 0x0u);
  unit_assert_equal(ctG.runs, 0x0u);
  unit_end();

  /* xTaskDelete(): "It cannot be called from within a running task while the scheduler is active"; "ReturnError if deletion failed (... scheduler is running
   * ...)" */
  unit_begin("Scheduler - xTaskDelete inside a task is rejected");
  ct_fresh();
  ctTarget = ct_make("TARGET");
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_delete_inside;
  ctG.stopAfterRuns = 0x3u;
  ctResult = ReturnOK;
  ctResult2 = ReturnOK;
  guard = ct_spawn("DELETER", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_not_ok(ctResult);
  unit_assert_not_ok(ctResult2);
  unit_assert_equal(ctCount1, 0x2u);
  unit_assert_equal(ctG.runs, 0x3u);
  ct_name(name, "TARGET");
  found = null;
  unit_assert_ok(xTaskGetHandleByName(&found, name));
  unit_assert_equal(found, ctTarget);
  unit_assert_ok(xTaskDelete(ctTarget));
  unit_end();

  /* xTaskCreate(): "ReturnError if creation failed (e.g., ... scheduler is already running)" */
  unit_begin("Scheduler - xTaskCreate inside a task is rejected cleanly");
  ct_fresh();
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_create_inside;
  ctG.stopAfterRuns = 0x2u;
  ctResult = ReturnOK;
  guard = ct_spawn("CREATOR", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_not_ok(ctResult);
  unit_assert_equal(ctHandle, &ctTaskSentinel);
  unit_assert_equal(ctCount1, 0x1u);
  unit_assert_true(ctK1.ok && ctK2.ok);
  unit_assert_equal(ctK2.avail, ctK1.avail);
  unit_assert_equal(ctK2.allocs, ctK1.allocs);
  unit_assert_equal(ctG.runs, 0x2u);
  unit_end();
  unit_begin("Scheduler - create and delete work again after it stops");
  ct_name(name, "AFTER");
  task = null;
  unit_assert_ok(xTaskCreate(&task, name, ct_task, null));
  unit_assert_equal(ct_count(), 0x2u);
  unit_assert_ok(xTaskDelete(task));
  unit_assert_equal(ct_count(), 0x1u);
  unit_end();

  /* A deleted task is "no longer ... scheduled for execution" */
  unit_begin("Scheduler - a task deleted between runs never runs again");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.take = true;
  task = ct_spawn("DOOMED", &ctA, TaskStateWaiting);
  (void) ct_give(task, "A");
  ct_rec(&ctB, 0x2u);
  ctB.take = true;
  list[0x0] = ct_spawn("SURVIVOR", &ctB, TaskStateWaiting);
  (void) ct_give(list[0x0], "B");
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x3u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctA.runs, 0x1u);
  unit_assert_equal(ctB.runs, 0x1u);
  unit_assert_ok(ct_give(task, "A"));
  unit_assert_ok(xTaskDelete(task));
  unit_assert_ok(ct_give(list[0x0], "B"));
  ctG.runs = 0x0u;
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctA.runs, 0x1u);
  unit_assert_equal(ctB.runs, 0x2u);
  unit_end();
  unit_begin("Scheduler - only survivors run after half are deleted");
  ct_fresh();

  for(i = 0x0u; i < CT_MANY; i++) {
    ct_rec(&ctMany[i], (Base_t) (0x10u + i));
    ctMany[i].take = true;
    ct_name_num(name, 'V', i);
    ctHandles[i] = null;

    if(OK(xTaskCreate(&ctHandles[i], name, ct_task, (TaskParm_t *) &ctMany[i]))) {
      (void) xTaskWait(ctHandles[i]);
      (void) ct_give(ctHandles[i], "V");
    }
  }

  for(i = 0x0u; i < CT_MANY; i += 0x2u) {
    (void) xTaskDelete(ctHandles[i]);
  }

  ct_rec(&ctG, 0x9u);
  ctG.stopAfterRuns = 0x3u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  problems = 0x0u;

  for(i = 0x0u; i < CT_MANY; i++) {
    if(ctMany[i].runs != ((0x0u == (i % 0x2u)) ? 0x0u : 0x1u)) {
      problems++;
    }
  }

  unit_assert_equal(problems, 0x0u);
  unit_end();
  (void) guard;

  return;
}


/* ============================================================================
 * Task timers of event-driven tasks
 * ============================================================================
 */
static void ct_hook_stop_when_target_ran(CtRec_t *rec_, Task_t *task_) {
  (void) task_;

  if((0x1u <= ctTargetRec->runs) || ((__PortGetSysTicks__() - ctStart) >= CT_LIMIT_TICKS)) {
    rec_->stopAfterRuns = rec_->runs;
  }

  return;
}


static void ct_hook_reset_mid_period(CtRec_t *rec_, Task_t *task_) {
  Ticks_t now = __PortGetSysTicks__();

  (void) task_;

  if(!ctFlag && (0x1u <= ctTargetRec->runs) && (ctTargetRec->runs <= CT_TIMES_MAX) && ((now - ctTargetRec->when[ctTargetRec->runs - 0x1u]) >= 0x14u)) {
    ctMark = __PortGetSysTicks__();
    ctResult = xTaskResetTimer(ctTarget);
    ctMarkRuns = ctTargetRec->runs;
    ctFlag = true;
  }

  if((ctFlag && (ctTargetRec->runs > ctMarkRuns)) || ((now - ctStart) >= CT_LIMIT_TICKS)) {
    rec_->stopAfterRuns = rec_->runs;
  }

  return;
}


static void ct_hook_notify_mid_period(CtRec_t *rec_, Task_t *task_) {
  Ticks_t now = __PortGetSysTicks__();

  (void) task_;

  if(!ctFlag && ((now - ctStart) >= 0x14u)) {
    ctResult = ct_give(ctTarget, "N");
    ctFlag = true;
  }

  if((0x0u != ctMark2) || ((now - ctStart) >= CT_LIMIT_TICKS)) {
    rec_->stopAfterRuns = rec_->runs;
  }

  return;
}


/* Runs before the task takes its notification: tells apart a run caused by the notification from a run caused by the timer */
static void ct_hook_note_or_timer(CtRec_t *rec_, Task_t *task_) {
  Base_t pending = false;

  (void) rec_;

  if(OK(xTaskNotificationIsWaiting(task_, &pending)) && pending) {
    if(0x0u == ctMark) {
      ctMark = __PortGetSysTicks__();
    }
  } else if((0x0u != ctMark) && (0x0u == ctMark2)) {
    ctMark2 = __PortGetSysTicks__();
  }

  return;
}


static void ct_hook_speed_up_target(CtRec_t *rec_, Task_t *task_) {
  (void) task_;

  if(0x1u == rec_->runs) {
    ctResult = xTaskChangePeriod(ctTarget, 0xAu);
    ctResult2 = xTaskResetTimer(ctTarget);
  }

  if((0x1u <= ctTargetRec->runs) || ((__PortGetSysTicks__() - ctStart) >= CT_LIMIT_TICKS)) {
    rec_->stopAfterRuns = rec_->runs;
  }

  return;
}


static void ct_section_task_timers(void) {
  Task_t *task = null;
  Task_t *guard = null;
  Ticks_t before = 0x0u;
  unsigned long i = 0x0u;
  unsigned long shortGaps = 0x0u;

  unit_print("--- Task timers ---");

  /* A waiting task with a timer period runs only once the period has elapsed */
  unit_begin("Task timer - a waiting task does not run before its period");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  task = ct_spawn("SLOW", &ctW, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(task, CT_LONG_PERIOD));
  unit_assert_ok(xTaskResetTimer(task));
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterTicks = CT_STOP_TICKS;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_true(0x0u < ctG.runs);
  unit_assert_equal(ctW.runs, 0x0u);
  unit_end();

  /* xTaskResetTimer(): "When this elapsed time meets or exceeds the task's configured period ... the scheduler runs the task" */
  unit_begin("Task timer - a waiting task runs once its period elapsed");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  task = ct_spawn("TIMED", &ctW, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(task, 0x14u));
  before = __PortGetSysTicks__();
  unit_assert_ok(xTaskResetTimer(task));
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_stop_when_target_ran;
  ctTargetRec = &ctW;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_true(0x1u <= ctW.runs);
  unit_assert_true((ctW.when[0x0] - before) >= 0x14u);
  unit_end();

  /* xTaskChangePeriod(): "The period determines the minimum time (in system ticks) between successive executions" */
  unit_begin("Task timer - timer runs are at least a period apart");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  task = ct_spawn("TIMED", &ctW, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(task, 0xFu));
  unit_assert_ok(xTaskResetTimer(task));
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterTicks = 0xA0u;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_true(0x2u <= ctW.runs);
  shortGaps = 0x0u;

  for(i = 0x1u; (i < ctW.runs) && (i < CT_TIMES_MAX); i++) {
    if((ctW.when[i] - ctW.when[i - 0x1u]) < 0xFu) {
      shortGaps++;
    }
  }

  unit_assert_equal(shortGaps, 0x0u);
  unit_end();

  /* xTaskResetTimer(): "forces the task to restart its period measurement from the current moment, delaying the next scheduled execution by one full period" */
  unit_begin("Task timer - xTaskResetTimer postpones the next run");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctTarget = ct_spawn("TIMED", &ctW, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(ctTarget, 0x28u));
  unit_assert_ok(xTaskResetTimer(ctTarget));
  ctTargetRec = &ctW;
  ctFlag = false;
  ctMark = 0x0u;
  ctMarkRuns = 0x0u;
  ctResult = ReturnError;
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_reset_mid_period;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_true(ctFlag);
  unit_assert_ok(ctResult);
  unit_assert_true(ctW.runs > ctMarkRuns);

  if((ctW.runs > ctMarkRuns) && (ctMarkRuns < CT_TIMES_MAX)) {
    unit_assert_true((ctW.when[ctMarkRuns] - ctMark) >= 0x28u);
  }

  unit_end();

  /* xTaskResetTimer(): the timer "tracks how many ticks have passed since the task last executed" - a run caused by a notification counts as an execution */
  unit_begin("Task timer - a notified run restarts the period");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctW.take = true;
  ctW.hook = ct_hook_note_or_timer;
  ctTarget = ct_spawn("BOTH", &ctW, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(ctTarget, 0x3Cu));
  ctFlag = false;
  ctMark = 0x0u;
  ctMark2 = 0x0u;
  ctResult = ReturnError;
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_notify_mid_period;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(xTaskResetTimer(ctTarget));
  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_ok(ctResult);
  unit_assert_true(0x0u != ctMark);
  unit_assert_true(0x0u != ctMark2);
  unit_assert_true((ctMark2 - ctMark) >= 0x3Cu);
  unit_end();

  /* xTaskChangePeriod(): "The period can be changed at any time - even while the scheduler is running" */
  unit_begin("Task timer - a period changed by a task takes effect");
  ct_fresh();
  ct_rec(&ctW, 0x1u);
  ctTarget = ct_spawn("TIMED", &ctW, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(ctTarget, CT_LONG_PERIOD));
  unit_assert_ok(xTaskResetTimer(ctTarget));
  ctTargetRec = &ctW;
  ctResult = ReturnError;
  ctResult2 = ReturnError;
  ct_rec(&ctG, 0x9u);
  ctG.hook = ct_hook_speed_up_target;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_ok(ctResult);
  unit_assert_ok(ctResult2);
  unit_assert_true(0x1u <= ctW.runs);
  unit_end();
  unit_begin("Task timer - a suspended task's timer does not run it");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  task = ct_spawn("ASLEEP", &ctA, TaskStateSuspended);
  unit_assert_ok(xTaskChangePeriod(task, 0x1u));
  unit_assert_ok(xTaskResetTimer(task));
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterTicks = CT_STOP_TICKS;
  guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_true(0x0u < ctG.runs);
  unit_assert_equal(ctA.runs, 0x0u);
  unit_end();
  (void) guard;

  return;
}


/* ============================================================================
 * Run-time statistics of tasks that ran
 * ============================================================================
 */
static void ct_section_runtime_run(void) {
  Task_t *task = null;
  Task_t *guard = null;
  Task_t *list[0x3];
  TaskRunTimeStats_t *stats = null;
  TaskInfo_t *info = null;
  Ticks_t before = 0x0u;
  Ticks_t after = 0x0u;
  Ticks_t total1 = 0x0u;
  unsigned long i = 0x0u;
  unsigned long problems = 0x0u;

  unit_print("--- Run-time statistics after running ---");

  /* TaskRunTimeStats_t: lastRunTime is "the duration in ticks of the task's last runtime", totalRunTime "of the task's total runtime" */
  unit_begin("Run-time stats - measure a busy task's runs");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.busyTicks = 0x3u;
  ctA.stopAfterRuns = 0x3u;
  task = ct_spawn("BUSY", &ctA, TaskStateRunning);
  before = __PortGetSysTicks__();
  unit_assert_ok(ct_run(CT_CAP));
  after = __PortGetSysTicks__();
  unit_assert_equal(ctA.runs, 0x3u);
  stats = null;
  unit_assert_ok(xTaskGetTaskRunTimeStats(task, &stats));

  if(null != stats) {
    unit_assert_true(0x3u <= stats->lastRunTime);
    unit_assert_true(0x9u <= stats->totalRunTime);
    unit_assert_true(stats->lastRunTime <= stats->totalRunTime);
    unit_assert_true(stats->totalRunTime <= (after - before));
    (void) xMemFree(stats);
  } else {
    unit_assert_not_null(stats);
  }

  unit_end();
  unit_begin("Run-time stats - a task that never ran stays at zero");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  task = ct_spawn("NEVER", &ctA, TaskStateSuspended);
  ct_rec(&ctG, 0x9u);
  ctG.busyTicks = 0x2u;
  ctG.stopAfterRuns = 0x2u;
  (void) ct_spawn("GUARD", &ctG, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctG.runs, 0x2u);
  info = null;
  unit_assert_ok(xTaskGetTaskInfo(task, &info));

  if(null != info) {
    unit_assert_equal(info->lastRunTime, 0x0u);
    unit_assert_equal(info->totalRunTime, 0x0u);
    (void) xMemFree(info);
  } else {
    unit_assert_not_null(info);
  }

  unit_end();

  /* The four ways to read run-time statistics must agree */
  unit_begin("Run-time stats - all views agree after a run");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.busyTicks = 0x2u;
  ctA.stopAfterRuns = 0x2u;
  list[0x0] = ct_spawn("BUSY", &ctA, TaskStateRunning);
  ct_rec(&ctW, 0x2u);
  ctW.busyTicks = 0x1u;
  ctW.take = true;
  list[0x1] = ct_spawn("EVENT", &ctW, TaskStateWaiting);
  (void) ct_give(list[0x1], "E");
  list[0x2] = ct_make("IDLE");
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctW.runs, 0x1u);
  unit_assert_equal(ct_check_all_stats(list, 0x3u), 0x0u);
  unit_assert_equal(ct_check_all_info(list, 0x3u), 0x0u);
  problems = 0x0u;

  for(i = 0x0u; i < 0x3u; i++) {
    stats = null;
    info = null;

    if(ERROR(xTaskGetTaskRunTimeStats(list[i], &stats)) || ERROR(xTaskGetTaskInfo(list[i], &info)) || (null == stats) || (null == info)) {
      problems++;
    } else if((stats->lastRunTime != info->lastRunTime) || (stats->totalRunTime != info->totalRunTime) || (stats->id != info->id)) {
      problems++;
    }

    (void) xMemFree(stats);
    (void) xMemFree(info);
  }

  unit_assert_equal(problems, 0x0u);
  unit_end();

  /* totalRunTime is the task's total runtime: it grows with every run */
  unit_begin("Run-time stats - totals grow across scheduler runs");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.busyTicks = 0x1u;
  ctA.stopAfterRuns = 0x2u;
  task = ct_spawn("GROWER", &ctA, TaskStateRunning);
  unit_assert_ok(ct_run(CT_CAP));
  stats = null;
  unit_assert_ok(xTaskGetTaskRunTimeStats(task, &stats));

  if(null != stats) {
    total1 = stats->totalRunTime;
    (void) xMemFree(stats);
  }

  ctA.stopAfterRuns = 0x4u;
  unit_assert_ok(ct_run(CT_CAP));
  unit_assert_equal(ctA.runs, 0x4u);
  stats = null;
  unit_assert_ok(xTaskGetTaskRunTimeStats(task, &stats));

  if(null != stats) {
    unit_assert_true(stats->totalRunTime >= (total1 + 0x2u));
    (void) xMemFree(stats);
  } else {
    unit_assert_not_null(stats);
  }

  unit_end();

  /* Issue #11: the scheduler runs the running task with the least total runtime, and a total that reaches the largest Ticks_t value must not stop the task from
   * running. A waiting guard that runs every tick stops the scheduler if no running task is ever chosen. */
  unit_begin("Run-time stats - a task whose total is the largest value still runs");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.stopAfterRuns = 0x3u;
  task = ct_spawn("MAXED", &ctA, TaskStateRunning);
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterTicks = CT_STOP_TICKS;
  guard = ct_spawn("GUARD", &ctG, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(guard, 0x1u));

  if(null != task) {
    task->totalRunTime = (Ticks_t) ~((Ticks_t) 0x0u);
  }

  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_equal(ctA.runs, 0x3u);
  unit_end();
  unit_begin("Run-time stats - tasks whose totals are the largest value take turns");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.stopAfterRuns = 0x4u;
  list[0x0] = ct_spawn("MAXED_A", &ctA, TaskStateRunning);
  ct_rec(&ctB, 0x2u);
  list[0x1] = ct_spawn("MAXED_B", &ctB, TaskStateRunning);
  ct_rec(&ctG, 0x9u);
  ctG.stopAfterTicks = CT_STOP_TICKS;
  guard = ct_spawn("GUARD", &ctG, TaskStateWaiting);
  unit_assert_ok(xTaskChangePeriod(guard, 0x1u));

  for(i = 0x0u; i < 0x2u; i++) {
    if(null != list[i]) {
      list[i]->totalRunTime = (Ticks_t) ~((Ticks_t) 0x0u);
    }
  }

  unit_assert_ok(ct_run(CT_LONG_CAP));
  unit_assert_equal(ctA.runs, 0x4u);
  unit_assert_true(0x1u <= ctB.runs);
  unit_end();

  /* A total that wraps past the largest value starts again from the task's last runtime, and the task keeps running */
  unit_begin("Run-time stats - a total that wraps is reset and the task keeps running");
  ct_fresh();
  ct_rec(&ctA, 0x1u);
  ctA.busyTicks = 0x2u;
  ctA.stopAfterRuns = 0x3u;
  task = ct_spawn("WRAPPER", &ctA, TaskStateRunning);

  if(null != task) {
    task->totalRunTime = (Ticks_t) ~((Ticks_t) 0x0u) - 0x1u;
  }

  before = __PortGetSysTicks__();
  unit_assert_ok(ct_run(CT_CAP));
  after = __PortGetSysTicks__();
  unit_assert_equal(ctA.runs, 0x3u);
  stats = null;
  unit_assert_ok(xTaskGetTaskRunTimeStats(task, &stats));

  if(null != stats) {
    unit_assert_true(0x2u <= stats->totalRunTime);
    unit_assert_true(stats->totalRunTime <= (after - before));
    (void) xMemFree(stats);
  } else {
    unit_assert_not_null(stats);
  }

  unit_end();

  return;
}


/* ============================================================================
 * The task watchdog timer
 * ============================================================================
 */
static void ct_section_watchdog_run(void) {
#if defined(CONFIG_TASK_WD_TIMER_ENABLE)
    Task_t *task = null;
    Task_t *guard = null;
    TaskState_t state = TaskStateRunning;

    unit_print("--- Task watchdog ---");

    /* xTaskChangeWDPeriod(): "When a task's single execution exceeds the watchdog period, HeliOS automatically suspends it" */
    unit_begin("Watchdog - suspends a task whose run is too long");
    ct_fresh();
    ct_rec(&ctA, 0x1u);
    ctA.busyTicks = 0x5u;
    task = ct_spawn("RUNAWAY", &ctA, TaskStateRunning);
    unit_assert_ok(xTaskChangeWDPeriod(task, 0x2u));
    ct_rec(&ctG, 0x9u);
    ctG.stopAfterRuns = 0x3u;
    guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
    unit_assert_ok(ct_run(CT_CAP));
    unit_assert_equal(ctA.runs, 0x1u);
    unit_assert_ok(xTaskGetTaskState(task, &state));
    unit_assert_equal(state, TaskStateSuspended);
    unit_assert_ok(xTaskGetTaskState(guard, &state));
    unit_assert_equal(state, TaskStateRunning);
    unit_end();

    /* "Suspended tasks must be manually resumed with xTaskResume()" */
    unit_begin("Watchdog - a stopped task runs again only when resumed");
    ctG.runs = 0x0u;
    unit_assert_ok(ct_run(CT_CAP));
    unit_assert_equal(ctG.runs, 0x3u);
    unit_assert_equal(ctA.runs, 0x1u);
    unit_assert_ok(xTaskDelete(guard));
    unit_assert_ok(xTaskResume(task));
    ctA.stopAfterRuns = 0x2u;
    unit_assert_ok(ct_run(CT_CAP));
    unit_assert_equal(ctA.runs, 0x2u);
    unit_end();
    unit_begin("Watchdog - leaves a task whose runs are short enough");
    ct_fresh();
    ct_rec(&ctA, 0x1u);
    ctA.stopAfterRuns = 0x5u;
    task = ct_spawn("PROMPT", &ctA, TaskStateRunning);
    unit_assert_ok(xTaskChangeWDPeriod(task, 0x3E8u));
    unit_assert_ok(ct_run(CT_CAP));
    unit_assert_equal(ctA.runs, 0x5u);
    unit_assert_ok(xTaskGetTaskState(task, &state));
    unit_assert_equal(state, TaskStateRunning);
    unit_end();

    /* "Per-task configuration": a task that was never given a watchdog period is not watched */
    unit_begin("Watchdog - an unwatched task is never suspended");
    ct_fresh();
    ct_rec(&ctA, 0x1u);
    ctA.busyTicks = 0x4u;
    ctA.stopAfterRuns = 0x2u;
    task = ct_spawn("FREE", &ctA, TaskStateRunning);
    unit_assert_ok(ct_run(CT_CAP));
    unit_assert_equal(ctA.runs, 0x2u);
    unit_assert_ok(xTaskGetTaskState(task, &state));
    unit_assert_equal(state, TaskStateRunning);
    unit_end();
    unit_begin("Watchdog - also suspends an event-driven task");
    ct_fresh();
    ct_rec(&ctW, 0x1u);
    ctW.busyTicks = 0x5u;
    task = ct_spawn("EVENT", &ctW, TaskStateWaiting);
    unit_assert_ok(xTaskChangeWDPeriod(task, 0x2u));
    (void) ct_give(task, "E");
    ct_rec(&ctG, 0x9u);
    ctG.stopAfterRuns = 0x4u;
    guard = ct_spawn("GUARD", &ctG, TaskStateRunning);
    unit_assert_ok(ct_run(CT_CAP));
    unit_assert_equal(ctW.runs, 0x1u);
    unit_assert_ok(xTaskGetTaskState(task, &state));
    unit_assert_equal(state, TaskStateSuspended);
    unit_end();
#else  /* if defined(CONFIG_TASK_WD_TIMER_ENABLE) */
    unit_print("--- Task watchdog SKIPPED (CONFIG_TASK_WD_TIMER_ENABLE not defined) ---");
#endif /* if defined(CONFIG_TASK_WD_TIMER_ENABLE) */

  return;
}


/* ============================================================================
 * Scenarios run in a child process
 * ============================================================================
 */


/* Give a one-byte notification whose value is the last byte before an inaccessible page. A kernel that reads more than bytes_ bytes of the value crashes the
 * child. */
static int ct_scenario_give_reads_only_bytes(void) {
  Byte_t *value = ct_guarded(0x1u);
  Task_t *task = null;
  Base_t bytes = 0x0u;
  Byte_t got[CONFIG_NOTIFICATION_VALUE_BYTES];

  if(null == value) {
    return(0xA);
  }

  ct_fresh();
  *value = 0x5Au;
  task = ct_make("EDGE");

  if(null == task) {
    return(0x2);
  }

  if(ERROR(xTaskNotifyGive(task, 0x1u, value))) {
    return(0x3);
  }

  if(ERROR(ct_take(task, &bytes, got)) || (0x1u != bytes) || (0x5Au != got[0x0])) {
    return(0x4);
  }

  return(0x0);
}


/* Create a task from the C string "AB" placed right before an inaccessible page. A kernel that reads past the terminating zero crashes the child. */
static int ct_scenario_create_short_name(void) {
  Byte_t *text = ct_guarded(0x3u);
  Byte_t *name = null;
  Task_t *task = null;
  Task_t *found = null;

  if(null == text) {
    return(0xA);
  }

  ct_fresh();
  text[0x0] = (Byte_t) 'A';
  text[0x1] = (Byte_t) 'B';
  text[0x2] = 0x0u;

  if(ERROR(xTaskCreate(&task, text, ct_task, null)) || (null == task)) {
    return(0x2);
  }

  if(ERROR(xTaskGetName(task, &name)) || (null == name)) {
    return(0x3);
  }

  if(((Byte_t) 'A' != name[0x0]) || ((Byte_t) 'B' != name[0x1]) || (0x0u != name[0x2])) {
    return(0x4);
  }

  if(ERROR(xTaskGetHandleByName(&found, text)) || (found != task)) {
    return(0x5);
  }

  return(0x0);
}


/* Look up a task by the C string "AB" placed right before an inaccessible page. A kernel that reads past the terminating zero crashes the child. */
static int ct_scenario_find_short_name(void) {
  Byte_t *text = ct_guarded(0x3u);
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  Task_t *task = null;
  Task_t *found = null;

  if(null == text) {
    return(0xA);
  }

  ct_fresh();
  ct_name(name, "AB");

  if(ERROR(xTaskCreate(&task, name, ct_task, null)) || (null == task)) {
    return(0x2);
  }

  text[0x0] = (Byte_t) 'A';
  text[0x1] = (Byte_t) 'B';
  text[0x2] = 0x0u;

  if(ERROR(xTaskGetHandleByName(&found, text)) || (found != task)) {
    return(0x3);
  }

  return(0x0);
}


/* Create as many tasks as the kernel allows (at most CT_BIG) and check that xTaskGetAllTaskInfo() and xTaskGetAllRunTimeStats() describe each of them exactly
 * once */
static int ct_scenario_all_info_many(void) {
  Byte_t name[CONFIG_TASK_NAME_BYTES];
  unsigned long i = 0x0u;
  unsigned long created = 0x0u;

  ct_fresh();

  for(i = 0x0u; i < CT_BIG; i++) {
    ct_name_num(name, 'Y', i);
    ctHandles[i] = null;

    if(ERROR(xTaskCreate(&ctHandles[i], name, ct_task, null))) {
      break;
    }

    created++;
  }

  if(0x0u == created) {
    return(0x2);
  }

  if(created > (unsigned long) CT_BASE_MAX) {
    /* More tasks exist than a Base_t count can report, so no answer can be right. Ask anyway and then probe the heap, to tell a wrong count (3) from one that
     * also wrote past the array it returned (6 for the task information, 7 for the run time statistics). */
    return(ct_probe_all_many());
  }

  if(0x0u != ct_check_all_info(ctHandles, created)) {
    return(0x4);
  }

  if(0x0u != ct_check_all_stats(ctHandles, created)) {
    return(0x5);
  }

  return(0x0);
}


/* Whether the heap still hands out, and takes back, a block of every size up to a quarter of the memory region */
static int ct_heap_is_sound(void) {
  volatile Addr_t *block = null;
  Size_t size = 0x0u;

  for(size = 0x10u; size <= (Size_t) (CONFIG_MEMORY_REGION_SIZE / 0x4u); size *= 0x2u) {
    block = null;

    if(ERROR(xMemAlloc(&block, size)) || (null == block)) {
      return(0x0);
    }

    if(ERROR(xMemFree(block))) {
      return(0x0);
    }
  }

  return(0x1);
}


/* With more tasks than a Base_t can count: ask for every task's information and run time statistics, then check that the heap survived each call */
static int ct_probe_all_many(void) {
  TaskInfo_t *info = null;
  TaskRunTimeStats_t *stats = null;
  Base_t tasks = 0x0u;

  if(0x0 == ct_heap_is_sound()) {
    return(0x8);
  }

  if(OK(xTaskGetAllTaskInfo(&info, &tasks)) && (null != info)) {
    (void) xMemFree(info);
  }

  if(0x0 == ct_heap_is_sound()) {
    return(0x6);
  }

  tasks = 0x0u;

  if(OK(xTaskGetAllRunTimeStats(&stats, &tasks)) && (null != stats)) {
    (void) xMemFree(stats);
  }

  if(0x0 == ct_heap_is_sound()) {
    return(0x7);
  }

  return(0x3);
}