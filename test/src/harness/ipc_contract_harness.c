/*UNCRUSTIFY-OFF*/
/**
 * @file ipc_contract_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for timers, message queues and stream buffers
 *
 * Every expected value in this file comes from the documented contract of the
 * syscall (the doc comment in HeliOS.h, config.h and README.md) or from the
 * evident design intent, never from what the kernel happens to do. A test that
 * fails here points at a kernel (or documentation) defect; do not weaken it to
 * make it pass.
 *
 * Each test starts from a clean kernel (reset()) so that one defect cannot
 * cascade into unrelated failures.
 *
 * Tests that crash the test binary because of a kernel defect are compiled
 * only when CONTRACT_KNOWN_CRASHES is defined.
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "ipc_contract_harness.h"
#include "test.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>


/* Capacity of the arrays used to exhaust the kernel and heap memory regions */
#define IPC_FILL_CAP 0x1000u
/* A period no test waits for, so a timer with it never expires in a test */
#define IPC_LONG_PERIOD 0xEA60u /* 60000 ticks */
/* Returned by helpers when no mismatch was found */
#define IPC_NO_MISMATCH 0xFFFFFFFFu
/* Returned by ipcLength() when xQueueGetLength() fails */
#define IPC_BAD_LENGTH 0xFFFFu
/* Sentinel written to result variables before a call that must not touch them */
#define IPC_SENTINEL 0x5Au
/* Size of the heap buffers used as foreign "handles" */
#define IPC_FOREIGN_BYTES 0x40u
/* Marker that starts a foreign heap buffer: the first byte of every HeliOS
 * object, and the frame start byte of the xStreamSend() documentation */
#define IPC_FRAME_START 0xAAu


/* Objects created to exhaust the kernel memory region */
static Timer_t *ipcFillTimers[IPC_FILL_CAP];
static Word_t ipcFillTimerCount = 0x0u;
/* Blocks allocated to exhaust the heap memory region */
static volatile Addr_t *ipcFillBlocks[IPC_FILL_CAP];
static Word_t ipcFillBlockCount = 0x0u;


static void ipcBegin(const char *name_);
static Word_t ipcKernelFree(void);
static Word_t ipcHeapFree(void);
static void ipcFillKernel(void);
static void ipcReleaseKernel(void);
static void ipcFillHeap(void);
static void ipcReleaseHeap(void);
static Word_t ipcRand(Word_t *state_);
static Ticks_t ipcNow(void);
static void ipcWaitSince(const Ticks_t since_, const Ticks_t ticks_);
static void ipcPattern(Byte_t *buf_, const Byte_t seed_);
static Return_t ipcSend(Queue_t *queue_, const Base_t bytes_, const Byte_t seed_);
static Base_t ipcReceiveIs(Queue_t *queue_, const Base_t bytes_, const Byte_t seed_);
static Base_t ipcPeekIs(const Queue_t *queue_, const Base_t bytes_, const Byte_t seed_);
static Word_t ipcLength(const Queue_t *queue_);
static Word_t ipcFifoModel(const Base_t limit_, const Word_t ops_, Word_t rng_);
static Return_t ipcStreamSendAll(StreamBuffer_t *stream_, const Byte_t *src_, const HalfWord_t bytes_);
static Base_t ipcStreamReceiveIs(const StreamBuffer_t *stream_, const Byte_t *expect_, const HalfWord_t bytes_);
static Base_t ipcStreamIsEmpty(const StreamBuffer_t *stream_);
static void ipcStreamPattern(Byte_t *buf_, const HalfWord_t bytes_, const Byte_t seed_);
static Byte_t *ipcForeignBuffer(void);
static void ipcTimerTests(void);
static void ipcTimerTimingTests(void);
static void ipcQueueCreateSendTests(void);
static void ipcQueuePeekDropReceiveTests(void);
static void ipcQueueLockDeleteStatusTests(void);
static void ipcStreamTests(void);
static void ipcStreamReceiveResetDeleteTests(void);
static void ipcWrongKindTests(void);
static void ipcInterleaveTests(void);


#if defined(CONTRACT_KNOWN_CRASHES)
  static void ipcKnownCrashTests(void);
#endif /* if defined(CONTRACT_KNOWN_CRASHES) */


void ipc_contract_harness(void) {
  unit_print("=== IPC CONTRACT TEST SUITE (timers, queues, streams) ===");
  ipcTimerTests();
  ipcTimerTimingTests();
  ipcQueueCreateSendTests();
  ipcQueuePeekDropReceiveTests();
  ipcQueueLockDeleteStatusTests();
  ipcStreamTests();
  ipcStreamReceiveResetDeleteTests();
  ipcWrongKindTests();
  ipcInterleaveTests();
#if defined(CONTRACT_KNOWN_CRASHES)
    ipcKnownCrashTests();
#endif /* if defined(CONTRACT_KNOWN_CRASHES) */
  reset();
  unit_print("=== IPC CONTRACT TEST SUITE COMPLETE ===");
}


/* ============================================================================
 * HELPERS
 * ============================================================================
 */


/* Start a test from a clean kernel */
static void ipcBegin(const char *name_) {
  reset();
  unit_begin(name_);

  return;
}


/* Free bytes in the kernel memory region, or zero if the query failed */
static Word_t ipcKernelFree(void) {
  MemoryRegionStats_t *stats = null;
  Word_t available = 0x0u;


  if(OK(xMemGetKernelStats(&stats)) && (null != stats)) {
    available = stats->availableSpaceInBytes;
    xMemFree(stats);
  }

  return(available);
}


/* Free bytes in the heap memory region, or zero if the query failed */
static Word_t ipcHeapFree(void) {
  MemoryRegionStats_t *stats = null;
  Word_t available = 0x0u;


  if(OK(xMemGetHeapStats(&stats)) && (null != stats)) {
    available = stats->availableSpaceInBytes;
    xMemFree(stats);
  }

  return(available);
}


/* Create timers until the kernel memory region cannot hold another kernel
 * object (a timer is the smallest kernel object) */
static void ipcFillKernel(void) {
  Timer_t *timer = null;


  ipcFillTimerCount = 0x0u;

  while(IPC_FILL_CAP > ipcFillTimerCount) {
    timer = null;

    if(OK(xTimerCreate(&timer, IPC_LONG_PERIOD)) && (null != timer)) {
      ipcFillTimers[ipcFillTimerCount] = timer;
      ipcFillTimerCount++;
    } else {
      break;
    }
  }

  return;
}


static void ipcReleaseKernel(void) {
  while(0x0u < ipcFillTimerCount) {
    ipcFillTimerCount--;
    xTimerDelete(ipcFillTimers[ipcFillTimerCount]);
  }

  return;
}


/* Allocate heap blocks until not even one byte can be allocated */
static void ipcFillHeap(void) {
  static const Size_t sizes[] = {
    0x4000u, 0x1000u, 0x400u, 0x100u, 0x40u, 0x10u, 0x8u, 0x1u
  };
  Word_t i;
  volatile Addr_t *block = null;


  ipcFillBlockCount = 0x0u;

  for(i = 0x0u; i < (sizeof(sizes) / sizeof(sizes[0])); i++) {
    while(IPC_FILL_CAP > ipcFillBlockCount) {
      block = null;

      if(OK(xMemAlloc(&block, sizes[i])) && (null != block)) {
        ipcFillBlocks[ipcFillBlockCount] = block;
        ipcFillBlockCount++;
      } else {
        break;
      }
    }
  }

  return;
}


static void ipcReleaseHeap(void) {
  while(0x0u < ipcFillBlockCount) {
    ipcFillBlockCount--;
    xMemFree(ipcFillBlocks[ipcFillBlockCount]);
  }

  return;
}


/* Deterministic pseudo-random numbers (15 bits) */
static Word_t ipcRand(Word_t *state_) {
  *state_ = (*state_ * 0x41C64E6Du) + 0x3039u;

  return((*state_ >> 0x10u) & 0x7FFFu);
}


static Ticks_t ipcNow(void) {
  return(__PortGetSysTicks__());
}


/* Wait until at least ticks_ system ticks have passed since since_ */
static void ipcWaitSince(const Ticks_t since_, const Ticks_t ticks_) {
  struct timespec pause;


  pause.tv_sec = 0x0;
  pause.tv_nsec = 0x30D40L; /* 0.2 ms */

  while(((Ticks_t) (ipcNow() - since_)) < ticks_) {
    nanosleep(&pause, null);
  }

  return;
}


/* Fill CONFIG_MESSAGE_VALUE_BYTES bytes with a pattern unique to seed_ */
static void ipcPattern(Byte_t *buf_, const Byte_t seed_) {
  Word_t i;


  for(i = 0x0u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
    buf_[i] = (Byte_t) ((seed_ * 0x1Du) + (i * 0x25u) + 0x0Bu);
  }

  return;
}


/* Send the first bytes_ bytes of the pattern for seed_ */
static Return_t ipcSend(Queue_t *queue_, const Base_t bytes_, const Byte_t seed_) {
  Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];


  ipcPattern(buf, seed_);

  return(xQueueSend(queue_, bytes_, buf));
}


/* Receive one message and check its size and value against the pattern for
 * seed_, then free it */
static Base_t ipcReceiveIs(Queue_t *queue_, const Base_t bytes_, const Byte_t seed_) {
  QueueMessage_t *message = null;
  Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];
  Base_t match = false;


  ipcPattern(buf, seed_);

  if(OK(xQueueReceive(queue_, &message)) && (null != message)) {
    if((bytes_ == message->messageBytes) && (0x0 == memcmp(message->messageValue, buf, bytes_))) {
      match = true;
    }

    if(ERROR(xMemFree(message))) {
      match = false;
    }
  }

  return(match);
}


/* Peek one message and check its size and value against the pattern for
 * seed_, then free the copy */
static Base_t ipcPeekIs(const Queue_t *queue_, const Base_t bytes_, const Byte_t seed_) {
  QueueMessage_t *message = null;
  Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];
  Base_t match = false;


  ipcPattern(buf, seed_);

  if(OK(xQueuePeek(queue_, &message)) && (null != message)) {
    if((bytes_ == message->messageBytes) && (0x0 == memcmp(message->messageValue, buf, bytes_))) {
      match = true;
    }

    if(ERROR(xMemFree(message))) {
      match = false;
    }
  }

  return(match);
}


/* Number of messages in a queue, or IPC_BAD_LENGTH if the query failed */
static Word_t ipcLength(const Queue_t *queue_) {
  Base_t length = 0x0u;


  if(OK(xQueueGetLength(queue_, &length))) {
    return((Word_t) length);
  }

  return(IPC_BAD_LENGTH);
}


/* Drive a queue with ops_ pseudo-random sends, receives, peeks and drops and
 * compare every result with a FIFO model. Returns the index of the first
 * operation whose result differed from the model, or IPC_NO_MISMATCH. */
static Word_t ipcFifoModel(const Base_t limit_, const Word_t ops_, Word_t rng_) {
  Queue_t *queue = null;
  QueueMessage_t *message = null;
  Base_t sizes[0x100];
  Byte_t seeds[0x100];
  Word_t head = 0x0u;
  Word_t count = 0x0u;
  Word_t op;
  Word_t action;
  Byte_t nextSeed = 0x0u;
  Base_t size;


  if(ERROR(xQueueCreate(&queue, limit_))) {
    return(0x0u);
  }

  for(op = 0x0u; op < ops_; op++) {
    action = ipcRand(&rng_) % 0xAu;

    if(0x5u > action) {
      size = (Base_t) (0x1u + (ipcRand(&rng_) % CONFIG_MESSAGE_VALUE_BYTES));

      if(count < limit_) {
        if(ERROR(ipcSend(queue, size, nextSeed))) {
          return(op);
        }

        sizes[(head + count) & 0xFFu] = size;
        seeds[(head + count) & 0xFFu] = nextSeed;
        count++;
        nextSeed++;
      } else if(OK(ipcSend(queue, size, nextSeed))) {
        return(op);
      }
    } else if(0x8u > action) {
      if(0x0u < count) {
        if(!ipcReceiveIs(queue, sizes[head], seeds[head])) {
          return(op);
        }

        head = (head + 0x1u) & 0xFFu;
        count--;
      } else if(OK(xQueueReceive(queue, &message))) {
        return(op);
      }
    } else if(0x9u > action) {
      if(0x0u < count) {
        if(!ipcPeekIs(queue, sizes[head], seeds[head])) {
          return(op);
        }
      } else if(OK(xQueuePeek(queue, &message))) {
        return(op);
      }
    } else {
      if(0x0u < count) {
        if(ERROR(xQueueDropMessage(queue))) {
          return(op);
        }

        head = (head + 0x1u) & 0xFFu;
        count--;
      } else if(OK(xQueueDropMessage(queue))) {
        return(op);
      }
    }

    if(ipcLength(queue) != count) {
      return(op);
    }
  }

  while(0x0u < count) {
    if(!ipcReceiveIs(queue, sizes[head], seeds[head])) {
      return(ops_);
    }

    head = (head + 0x1u) & 0xFFu;
    count--;
  }

  if(ERROR(xQueueDelete(queue))) {
    return(ops_);
  }

  return(IPC_NO_MISMATCH);
}


static Return_t ipcStreamSendAll(StreamBuffer_t *stream_, const Byte_t *src_, const HalfWord_t bytes_) {
  HalfWord_t i;


  for(i = 0x0u; i < bytes_; i++) {
    if(ERROR(xStreamSend(stream_, src_[i]))) {
      return(ReturnError);
    }
  }

  return(ReturnOK);
}


/* Receive from a stream and check that exactly bytes_ bytes equal to expect_
 * came back, then free the buffer */
static Base_t ipcStreamReceiveIs(const StreamBuffer_t *stream_, const Byte_t *expect_, const HalfWord_t bytes_) {
  HalfWord_t bytes = 0x0u;
  Byte_t *data = null;
  Base_t match = false;


  if(OK(xStreamReceive(stream_, &bytes, &data)) && (null != data)) {
    if((bytes_ == bytes) && (0x0 == memcmp(data, expect_, bytes_))) {
      match = true;
    }

    if(ERROR(xMemFree(data))) {
      match = false;
    }
  }

  return(match);
}


/* true only if xStreamIsEmpty() succeeds and reports an empty stream */
static Base_t ipcStreamIsEmpty(const StreamBuffer_t *stream_) {
  Base_t empty = false;


  if(OK(xStreamIsEmpty(stream_, &empty)) && empty) {
    return(true);
  }

  return(false);
}


static void ipcStreamPattern(Byte_t *buf_, const HalfWord_t bytes_, const Byte_t seed_) {
  HalfWord_t i;


  for(i = 0x0u; i < bytes_; i++) {
    buf_[i] = (Byte_t) ((seed_ * 0x35u) + (i * 0x0Du) + 0x07u);
  }

  return;
}


/* A heap buffer that is not a HeliOS object but starts with the frame start
 * byte 0xAA, as an application protocol buffer might */
static Byte_t *ipcForeignBuffer(void) {
  Byte_t *buf = null;


  if(OK(xMemAlloc((volatile Addr_t **) &buf, IPC_FOREIGN_BYTES)) && (null != buf)) {
    memset(buf, 0x0, IPC_FOREIGN_BYTES);
    buf[0] = IPC_FRAME_START;
  }

  return(buf);
}


/* ============================================================================
 * TIMERS: CREATION, PERIOD, STATE AND DELETION
 * ============================================================================
 */
static void ipcTimerTests(void) {
  unit_print("--- IPC contract: timers ---");


  ipcBegin("xTimerCreate - new timer is inactive with exact period");
  {
    Timer_t *timer = null;
    Base_t active = true;
    Ticks_t period = 0x0u;


    unit_assert_ok(xTimerCreate(&timer, 0x4D2u));
    unit_assert_not_null(timer);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x4D2u);
  }
  unit_end();


  /* HeliOS.h xTimerCreate(): "period_ ... Must be greater than zero." */
  ipcBegin("xTimerCreate - rejects a zero period");
  {
    Timer_t *timer = null;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    unit_assert_not_ok(xTimerCreate(&timer, 0x0u));
    unit_assert_null(timer);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xTimerCreate - null handle pointer allocates nothing");
  {
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    unit_assert_not_ok(xTimerCreate(null, 0x64u));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xTimerCreate - accepts the largest Ticks_t period");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;
    Base_t expired = true;


    unit_assert_ok(xTimerCreate(&timer, 0xFFFFFFFFu));
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0xFFFFFFFFu);
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  ipcBegin("xTimerCreate - fails cleanly when kernel memory is full");
  {
    Timer_t *timer = null;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    ipcFillKernel();
    unit_assert_true((0x0u < ipcFillTimerCount) && (IPC_FILL_CAP > ipcFillTimerCount));
    unit_assert_not_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_null(timer);
    ipcReleaseKernel();
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xTimerCreate - each timer is an independent object");
  {
    Timer_t *a = null;
    Timer_t *b = null;
    Timer_t *c = null;
    Ticks_t period = 0x0u;
    Base_t active = true;


    unit_assert_ok(xTimerCreate(&a, 0x64u));
    unit_assert_ok(xTimerCreate(&b, 0xC8u));
    unit_assert_ok(xTimerCreate(&c, 0x12Cu));
    unit_assert_true((a != b) && (b != c) && (a != c));
    unit_assert_ok(xTimerStart(b));
    unit_assert_ok(xTimerChangePeriod(c, 0x3E7u));
    unit_assert_ok(xTimerIsTimerActive(a, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerIsTimerActive(c, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerGetPeriod(a, &period));
    unit_assert_equal(period, 0x64u);
    unit_assert_ok(xTimerGetPeriod(b, &period));
    unit_assert_equal(period, 0xC8u);
    unit_assert_ok(xTimerGetPeriod(c, &period));
    unit_assert_equal(period, 0x3E7u);
  }
  unit_end();


  ipcBegin("xTimerDelete - frees all of the timer's kernel memory");
  {
    Timer_t *timer = null;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_true(ipcKernelFree() < before);
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerChangePeriod(timer, 0xC8u));
    unit_assert_ok(xTimerReset(timer));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xTimerDelete - second delete is rejected with no side effect");
  {
    Timer_t *a = null;
    Timer_t *b = null;
    Ticks_t period = 0x0u;
    Word_t before;


    unit_assert_ok(xTimerCreate(&a, 0x64u));
    unit_assert_ok(xTimerCreate(&b, 0xC8u));
    unit_assert_ok(xTimerDelete(a));
    before = ipcKernelFree();
    unit_assert_not_ok(xTimerDelete(a));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_ok(xTimerGetPeriod(b, &period));
    unit_assert_equal(period, 0xC8u);
  }
  unit_end();


  ipcBegin("xTimerDelete - deleting a timer leaves the others intact");
  {
    Timer_t *timers[0x8];
    static const Base_t order[] = {
      0x3u, 0x0u, 0x7u, 0x5u
    };
    Base_t deleted[0x8];
    Word_t i;
    Word_t j;
    Word_t bad = 0x0u;
    Ticks_t period;
    Base_t active;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);

    for(i = 0x0u; i < 0x8u; i++) {
      timers[i] = null;
      deleted[i] = false;

      if(ERROR(xTimerCreate(&timers[i], (Ticks_t) (0x64u + i)))) {
        bad++;
      }

      if((0x0u == (i % 0x2u)) && ERROR(xTimerStart(timers[i]))) {
        bad++;
      }
    }

    for(j = 0x0u; j < (sizeof(order) / sizeof(order[0])); j++) {
      if(ERROR(xTimerDelete(timers[order[j]]))) {
        bad++;
      }

      deleted[order[j]] = true;

      for(i = 0x0u; i < 0x8u; i++) {
        if(!deleted[i]) {
          period = 0x0u;
          active = IPC_SENTINEL;

          if(ERROR(xTimerGetPeriod(timers[i], &period)) || (period != (Ticks_t) (0x64u + i))) {
            bad++;
          }

          if(ERROR(xTimerIsTimerActive(timers[i], &active)) || ((0x0u != active) != (0x0u == (i % 0x2u)))) {
            bad++;
          }
        }
      }
    }

    for(i = 0x0u; i < 0x8u; i++) {
      if(!deleted[i] && ERROR(xTimerDelete(timers[i]))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  /* HeliOS.h xTimerDelete(): "Using a deleted timer handle will result in
   * ReturnError." Each timer below was running when it was deleted, so a
   * rejection cannot be explained by the timer's state. */
  ipcBegin("xTimerStart - rejects a deleted timer");
  {
    Timer_t *timer = null;
    Word_t before;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerDelete(timer));
    before = ipcKernelFree();
    unit_assert_not_ok(xTimerStart(timer));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xTimerStop - rejects a deleted timer");
  {
    Timer_t *timer = null;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_not_ok(xTimerStop(timer));
  }
  unit_end();


  ipcBegin("xTimerReset - rejects a deleted timer");
  {
    Timer_t *timer = null;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_not_ok(xTimerReset(timer));
  }
  unit_end();


  ipcBegin("xTimerChangePeriod - rejects a deleted timer");
  {
    Timer_t *timer = null;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_not_ok(xTimerChangePeriod(timer, 0xC8u));
  }
  unit_end();


  ipcBegin("xTimerGetPeriod - rejects a deleted timer");
  {
    Timer_t *timer = null;
    Ticks_t period = IPC_SENTINEL;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_not_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xTimerIsTimerActive - rejects a deleted timer");
  {
    Timer_t *timer = null;
    Base_t active = IPC_SENTINEL;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_not_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_equal(active, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xTimerHasTimerExpired - rejects a deleted timer");
  {
    Timer_t *timer = null;
    Base_t expired = IPC_SENTINEL;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_not_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_equal(expired, IPC_SENTINEL);
  }
  unit_end();


  /* HeliOS.h xTimerChangePeriod(): "Changing to period value 0 is invalid and
   * will return ReturnError." */
  ipcBegin("xTimerChangePeriod - rejects a zero period");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;
    Base_t active = false;


    unit_assert_ok(xTimerCreate(&timer, 0x1F4u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_not_ok(xTimerChangePeriod(timer, 0x0u));
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x1F4u);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
  }
  unit_end();


  ipcBegin("xTimerChangePeriod - keeps a stopped timer stopped");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;
    Base_t active = true;


    unit_assert_ok(xTimerCreate(&timer, 0x1F4u));
    unit_assert_ok(xTimerChangePeriod(timer, 0x3E8u));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x3E8u);
  }
  unit_end();


  ipcBegin("xTimerChangePeriod - keeps a running timer running");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;
    Base_t active = false;


    unit_assert_ok(xTimerCreate(&timer, 0x1F4u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerChangePeriod(timer, 0x3E8u));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x3E8u);
  }
  unit_end();


  ipcBegin("xTimerGetPeriod - reports every change exactly");
  {
    static const Ticks_t periods[] = {
      0x1u, 0x2u, 0x3E8u, 0xFFFFFFFEu, 0xFFFFFFFFu, 0x7u
    };
    Timer_t *timer = null;
    Ticks_t period;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));

    for(i = 0x0u; i < (sizeof(periods) / sizeof(periods[0])); i++) {
      period = 0x0u;

      if(ERROR(xTimerChangePeriod(timer, periods[i])) || ERROR(xTimerGetPeriod(timer, &period)) || (period != periods[i])) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("xTimerGetPeriod - unchanged by start, stop and reset");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;


    unit_assert_ok(xTimerCreate(&timer, 0x2710u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerReset(timer));
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerReset(timer));
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x2710u);
  }
  unit_end();


  ipcBegin("xTimerGetPeriod - null period pointer leaves the timer as is");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;
    Base_t active = false;


    unit_assert_ok(xTimerCreate(&timer, 0x2710u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_not_ok(xTimerGetPeriod(timer, null));
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x2710u);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
  }
  unit_end();


  ipcBegin("xTimerIsTimerActive - follows start, stop and reset exactly");
  {
    Timer_t *timer = null;
    Base_t active = IPC_SENTINEL;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
    unit_assert_ok(xTimerReset(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerReset(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
  }
  unit_end();


  ipcBegin("xTimerIsTimerActive - null result pointer is rejected");
  {
    Timer_t *timer = null;
    Base_t active = false;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_not_ok(xTimerIsTimerActive(timer, null));
    unit_assert_not_ok(xTimerHasTimerExpired(timer, null));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
  }
  unit_end();


  ipcBegin("xTimerReset - does not start a stopped timer");
  {
    Timer_t *timer = null;
    Base_t active = true;
    Ticks_t period = 0x0u;


    unit_assert_ok(xTimerCreate(&timer, 0x1F4u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerReset(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x1F4u);
  }
  unit_end();


  /* HeliOS.h xTimerStart(): "xTimerStart() is idempotent-calling it multiple
   * times on an already-running timer has no effect and is not an error." */
  ipcBegin("xTimerStart - starting a running timer is not an error");
  {
    Timer_t *timer = null;
    Base_t active = false;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
  }
  unit_end();


  /* HeliOS.h xTimerStop(): "Calling xTimerStop() on a newly created timer has
   * no effect but is not an error." */
  ipcBegin("xTimerStop - stopping a new timer is not an error");
  {
    Timer_t *timer = null;
    Base_t active = true;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
  }
  unit_end();


  /* HeliOS.h xTimerStop(): "xTimerStop() is idempotent-calling it multiple
   * times on an already-stopped timer has no effect and is not an error." */
  ipcBegin("xTimerStop - stopping a stopped timer is not an error");
  {
    Timer_t *timer = null;
    Base_t active = true;
    Ticks_t period = 0x0u;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, IPC_LONG_PERIOD);
  }
  unit_end();


  ipcBegin("xTimerStop - affects only the target timer");
  {
    Timer_t *a = null;
    Timer_t *b = null;
    Base_t active = false;


    unit_assert_ok(xTimerCreate(&a, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerCreate(&b, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStart(a));
    unit_assert_ok(xTimerStart(b));
    unit_assert_ok(xTimerStop(a));
    unit_assert_ok(xTimerIsTimerActive(a, &active));
    unit_assert_false(active);
    unit_assert_ok(xTimerIsTimerActive(b, &active));
    unit_assert_true(active);
  }
  unit_end();


  ipcBegin("Timer syscalls - start, stop and reset allocate no memory");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;
    Base_t res = false;
    Word_t kernelBefore;
    Word_t heapBefore;
    Word_t i;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    kernelBefore = ipcKernelFree();
    heapBefore = ipcHeapFree();
    unit_assert_not_equal(kernelBefore, 0x0u);
    unit_assert_not_equal(heapBefore, 0x0u);

    for(i = 0x0u; i < 0xAu; i++) {
      xTimerStart(timer);
      xTimerReset(timer);
      xTimerChangePeriod(timer, (Ticks_t) (IPC_LONG_PERIOD + i));
      xTimerGetPeriod(timer, &period);
      xTimerIsTimerActive(timer, &res);
      xTimerHasTimerExpired(timer, &res);
      xTimerStop(timer);
    }

    unit_assert_equal(ipcKernelFree(), kernelBefore);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("Timers - many timers keep independent state across deletes");
  {
    Timer_t *timers[0x10];
    Ticks_t periods[0x10];
    Base_t running[0x10];
    Base_t deleted[0x10];
    static const Base_t order[] = {
      0x5u, 0x0u, 0xFu, 0x9u, 0x2u, 0xCu
    };
    Word_t i;
    Word_t j;
    Word_t bad = 0x0u;
    Ticks_t period;
    Base_t active;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);

    for(i = 0x0u; i < 0x10u; i++) {
      timers[i] = null;
      periods[i] = (Ticks_t) ((i + 0x1u) * 0x3E8u);
      running[i] = (Base_t) (0x0u == (i % 0x3u));
      deleted[i] = false;

      if(ERROR(xTimerCreate(&timers[i], periods[i]))) {
        bad++;
      }

      if(running[i] && ERROR(xTimerStart(timers[i]))) {
        bad++;
      }

      if(0x1u == (i % 0x4u)) {
        periods[i] = (Ticks_t) (i + 0x7u);

        if(ERROR(xTimerChangePeriod(timers[i], periods[i]))) {
          bad++;
        }
      }
    }

    unit_assert_equal(bad, 0x0u);

    for(j = 0x0u; j < (sizeof(order) / sizeof(order[0])); j++) {
      if(ERROR(xTimerDelete(timers[order[j]]))) {
        bad++;
      }

      deleted[order[j]] = true;

      for(i = 0x0u; i < 0x10u; i++) {
        if(!deleted[i]) {
          period = 0x0u;
          active = IPC_SENTINEL;

          if(ERROR(xTimerGetPeriod(timers[i], &period)) || (period != periods[i])) {
            bad++;
          }

          if(ERROR(xTimerIsTimerActive(timers[i], &active)) || ((0x0u != active) != (0x0u != running[i]))) {
            bad++;
          }
        }
      }
    }

    for(i = 0x0u; i < 0x10u; i++) {
      if(!deleted[i] && ERROR(xTimerDelete(timers[i]))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("Timer syscalls - null timer handle is rejected everywhere");
  {
    Ticks_t period = IPC_SENTINEL;
    Base_t res = IPC_SENTINEL;
    Word_t kernelBefore = ipcKernelFree();
    Word_t heapBefore = ipcHeapFree();


    unit_assert_not_equal(kernelBefore, 0x0u);
    unit_assert_not_equal(heapBefore, 0x0u);
    unit_assert_not_ok(xTimerDelete(null));
    unit_assert_not_ok(xTimerChangePeriod(null, 0x64u));
    unit_assert_not_ok(xTimerGetPeriod(null, &period));
    unit_assert_not_ok(xTimerIsTimerActive(null, &res));
    unit_assert_not_ok(xTimerHasTimerExpired(null, &res));
    unit_assert_not_ok(xTimerReset(null));
    unit_assert_not_ok(xTimerStart(null));
    unit_assert_not_ok(xTimerStop(null));
    unit_assert_equal(period, IPC_SENTINEL);
    unit_assert_equal(res, IPC_SENTINEL);
    unit_assert_equal(ipcKernelFree(), kernelBefore);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();
}


/* ============================================================================
 * TIMERS: EXPIRY WITH THE POSIX TICK SOURCE
 *
 * On POSIX_ARCH_OTHER a tick is one millisecond of gettimeofday() time. A
 * check that a timer HAS expired waits until more than the period has passed
 * since the moment the start/reset call returned, so it holds however late the
 * check runs. A check that a timer has NOT expired is made with a period far
 * larger than the time the test can take to get there.
 * ============================================================================
 */
static void ipcTimerTimingTests(void) {
  unit_print("--- IPC contract: timer expiry ---");


  /* HeliOS.h xTimerHasTimerExpired(): "res_ ... zero (false) if timer has not
   * expired or is not active." and "@return ReturnOK if query succeeded,
   * ReturnError if query failed due to invalid timer handle or timer not
   * found." */
  ipcBegin("xTimerHasTimerExpired - new timer reports not expired");
  {
    Timer_t *timer = null;
    Base_t expired = true;


    unit_assert_ok(xTimerCreate(&timer, 0x5u));
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  /* HeliOS.h xTimerStop(): "Stopped timers cannot expire.
   * xTimerHasTimerExpired() will return false for stopped timers regardless of
   * elapsed time." */
  ipcBegin("xTimerHasTimerExpired - stopped timer never expires");
  {
    Timer_t *timer = null;
    Base_t expired = true;


    unit_assert_ok(xTimerCreate(&timer, 0x5u));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerStop(timer));
    ipcWaitSince(ipcNow(), 0xFu);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  ipcBegin("xTimerHasTimerExpired - running timer expires after its period");
  {
    Timer_t *timer = null;
    Base_t expired = IPC_SENTINEL;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0xC8u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
    ipcWaitSince(started, 0x32u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
    ipcWaitSince(started, 0xCAu);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  /* HeliOS.h xTimerHasTimerExpired(): "Sticky expiration: Remains expired
   * until xTimerReset() or xTimerStop()" */
  ipcBegin("xTimerHasTimerExpired - stays expired until reset");
  {
    Timer_t *timer = null;
    Base_t expired = false;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x5u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x7u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
    ipcWaitSince(started, 0x1Eu);
    expired = false;
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
    expired = false;
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  ipcBegin("xTimerHasTimerExpired - shorter timer expires first");
  {
    Timer_t *fast = null;
    Timer_t *slow = null;
    Base_t expired = IPC_SENTINEL;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&fast, 0x14u));
    unit_assert_ok(xTimerCreate(&slow, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStart(slow));
    unit_assert_ok(xTimerStart(fast));
    started = ipcNow();
    ipcWaitSince(started, 0x16u);
    unit_assert_ok(xTimerHasTimerExpired(fast, &expired));
    unit_assert_true(expired);
    unit_assert_ok(xTimerHasTimerExpired(slow, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  /* HeliOS.h xTimerIsTimerActive(): "A timer that has expired remains active
   * ... Expiration does not automatically stop the timer." */
  ipcBegin("xTimerIsTimerActive - expiry does not deactivate the timer");
  {
    Timer_t *timer = null;
    Base_t expired = false;
    Base_t active = false;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x5u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x7u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
  }
  unit_end();


  /* HeliOS.h xTimerChangePeriod(): "it may expire immediately if the new
   * period is less than the current elapsed time" */
  ipcBegin("xTimerChangePeriod - shorter period expires a running timer");
  {
    Timer_t *timer = null;
    Base_t expired = IPC_SENTINEL;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x1Eu);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
    unit_assert_ok(xTimerChangePeriod(timer, 0xAu));
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  ipcBegin("xTimerChangePeriod - affects only the target timer");
  {
    Timer_t *a = null;
    Timer_t *b = null;
    Base_t expired = IPC_SENTINEL;
    Ticks_t period = 0x0u;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&a, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerCreate(&b, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerStart(a));
    unit_assert_ok(xTimerStart(b));
    started = ipcNow();
    unit_assert_ok(xTimerChangePeriod(a, 0x5u));
    ipcWaitSince(started, 0x7u);
    unit_assert_ok(xTimerHasTimerExpired(a, &expired));
    unit_assert_true(expired);
    unit_assert_ok(xTimerHasTimerExpired(b, &expired));
    unit_assert_false(expired);
    unit_assert_ok(xTimerGetPeriod(b, &period));
    unit_assert_equal(period, IPC_LONG_PERIOD);
  }
  unit_end();


  ipcBegin("xTimerChangePeriod - new period applies once started");
  {
    Timer_t *timer = null;
    Base_t expired = false;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, IPC_LONG_PERIOD));
    unit_assert_ok(xTimerChangePeriod(timer, 0x5u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x7u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  /* HeliOS.h xTimerReset(): "Clears expiration", "Preserves period", "Next
   * expiration occurs one full period after reset" */
  ipcBegin("xTimerReset - clears expiry and restarts a full period");
  {
    Timer_t *timer = null;
    Base_t expired = IPC_SENTINEL;
    Base_t active = false;
    Ticks_t period = 0x0u;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x3Cu));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x3Eu);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
    unit_assert_ok(xTimerReset(timer));
    started = ipcNow();
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x3Cu);
    ipcWaitSince(started, 0x3Eu);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  ipcBegin("xTimerReset - affects only the target timer");
  {
    Timer_t *a = null;
    Timer_t *b = null;
    Base_t expired = IPC_SENTINEL;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&a, 0x28u));
    unit_assert_ok(xTimerCreate(&b, 0x28u));
    unit_assert_ok(xTimerStart(a));
    unit_assert_ok(xTimerStart(b));
    started = ipcNow();
    ipcWaitSince(started, 0x2Au);
    unit_assert_ok(xTimerReset(a));
    unit_assert_ok(xTimerHasTimerExpired(a, &expired));
    unit_assert_false(expired);
    unit_assert_ok(xTimerHasTimerExpired(b, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  /* HeliOS.h xTimerStart(): "Starting an already-running timer has no
   * effect" - so it must not restart the timing either. */
  ipcBegin("xTimerStart - second start does not restart timing");
  {
    Timer_t *timer = null;
    Base_t expired = false;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x14u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x16u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
    xTimerStart(timer);
    expired = false;
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  /* HeliOS.h xTimerStart(): starting a stopped timer begins a fresh period.
   * 100 ticks before the stop plus 80 after the restart is more than the
   * 150 tick period, but only the 80 ticks since the restart count. */
  ipcBegin("xTimerStart - a restart after a stop begins a fresh period");
  {
    Timer_t *timer = null;
    Base_t expired = true;
    Base_t active = false;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x96u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x64u);
    unit_assert_ok(xTimerStop(timer));
    ipcWaitSince(ipcNow(), 0x1Eu);
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x50u);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  /* A timer that expired, was stopped and is started again must not report
   * the old expiry. */
  ipcBegin("xTimerStart - restart after expiry is not expired");
  {
    Timer_t *timer = null;
    Base_t expired = false;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x3Cu));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x46u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  /* HeliOS.h xTimerStop(): "Halts elapsed time accumulation" - 20 ticks
   * running plus 150 ticks stopped must not count as 170 ticks elapsed against
   * the 100 tick period. */
  ipcBegin("xTimerStart - time spent stopped does not count");
  {
    Timer_t *timer = null;
    Base_t expired = true;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x64u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x14u);
    unit_assert_ok(xTimerStop(timer));
    ipcWaitSince(ipcNow(), 0x96u);
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  /* HeliOS.h xTimerStart(): "Restart from zero: xTimerReset() ->
   * xTimerStart()" */
  ipcBegin("xTimerStart - reset then start times from zero");
  {
    Timer_t *timer = null;
    Base_t expired = IPC_SENTINEL;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x3Cu));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x46u);
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerReset(timer));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
    ipcWaitSince(started, 0x3Eu);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();


  /* HeliOS.h xTimerStop(): "xTimerStop() clears the expiration flag. Even if
   * the timer was expired when stopped, xTimerHasTimerExpired() will return
   * false after the stop." */
  ipcBegin("xTimerStop - clears the expired state");
  {
    Timer_t *timer = null;
    Base_t expired = false;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0x5u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x7u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
    unit_assert_ok(xTimerStop(timer));
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
  }
  unit_end();


  /* HeliOS.h xTimerReset(): "Next expiration occurs one full period after
   * reset". 120 ticks before the reset plus 120 after it is more than the
   * 200 tick period, but only 120 of them count. */
  ipcBegin("xTimerReset - resetting a running timer postpones expiry");
  {
    Timer_t *timer = null;
    Base_t expired = IPC_SENTINEL;
    Ticks_t started;


    unit_assert_ok(xTimerCreate(&timer, 0xC8u));
    unit_assert_ok(xTimerStart(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x78u);
    unit_assert_ok(xTimerReset(timer));
    started = ipcNow();
    ipcWaitSince(started, 0x78u);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_false(expired);
    ipcWaitSince(started, 0xCAu);
    unit_assert_ok(xTimerHasTimerExpired(timer, &expired));
    unit_assert_true(expired);
  }
  unit_end();
}


/* ============================================================================
 * QUEUES: CREATION AND SEND
 * ============================================================================
 */
static void ipcQueueCreateSendTests(void) {
  unit_print("--- IPC contract: queue creation and send ---");


  /* HeliOS.h xQueueCreate(): "limit_ ... Must be at least
   * CONFIG_QUEUE_MINIMUM_LIMIT" */
  ipcBegin("xQueueCreate - rejects every limit below the minimum");
  {
    Queue_t *queue = null;
    Word_t before = ipcKernelFree();
    Word_t limit;
    Word_t bad = 0x0u;


    unit_assert_not_equal(before, 0x0u);

    for(limit = 0x0u; limit < CONFIG_QUEUE_MINIMUM_LIMIT; limit++) {
      if(OK(xQueueCreate(&queue, (Base_t) limit)) || (null != queue)) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xQueueCreate - minimum limit holds exactly that many messages");
  {
    Queue_t *queue = null;
    Base_t full = false;
    Word_t i;
    Word_t sent = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      if(OK(ipcSend(queue, 0x1u, (Byte_t) i))) {
        sent++;
      }
    }

    unit_assert_equal(sent, CONFIG_QUEUE_MINIMUM_LIMIT);
    unit_assert_ok(xQueueIsQueueFull(queue, &full));
    unit_assert_true(full);
    unit_assert_not_ok(ipcSend(queue, 0x1u, 0xEEu));
    unit_assert_equal(ipcLength(queue), CONFIG_QUEUE_MINIMUM_LIMIT);
  }
  unit_end();


  ipcBegin("xQueueCreate - limit 255 holds exactly 255 messages");
  {
    Queue_t *queue = null;
    Base_t full = false;
    Word_t i;
    Word_t sent = 0x0u;
    Word_t matched = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, 0xFFu));

    for(i = 0x0u; i < 0xFFu; i++) {
      if(OK(ipcSend(queue, (Base_t) (0x1u + (i % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) i))) {
        sent++;
      }
    }

    unit_assert_equal(sent, 0xFFu);
    unit_assert_not_ok(ipcSend(queue, 0x1u, 0xEEu));
    unit_assert_equal(ipcLength(queue), 0xFFu);
    unit_assert_ok(xQueueIsQueueFull(queue, &full));
    unit_assert_true(full);

    for(i = 0x0u; i < 0xFFu; i++) {
      if(ipcReceiveIs(queue, (Base_t) (0x1u + (i % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) i)) {
        matched++;
      }
    }

    unit_assert_equal(matched, 0xFFu);
  }
  unit_end();


  ipcBegin("xQueueCreate - null handle pointer allocates nothing");
  {
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    unit_assert_not_ok(xQueueCreate(null, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xQueueCreate - new queue is empty, not full and length 0");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueIsQueueEmpty(queue, &res));
    unit_assert_true(res);
    res = IPC_SENTINEL;
    unit_assert_ok(xQueueIsQueueFull(queue, &res));
    unit_assert_false(res);
    res = IPC_SENTINEL;
    unit_assert_ok(xQueueMessagesWaiting(queue, &res));
    unit_assert_false(res);
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  ipcBegin("xQueueCreate - fails cleanly when kernel memory is full");
  {
    Queue_t *queue = null;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    ipcFillKernel();
    unit_assert_true((0x0u < ipcFillTimerCount) && (IPC_FILL_CAP > ipcFillTimerCount));
    unit_assert_not_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_null(queue);
    ipcReleaseKernel();
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xQueueCreate - a rejected create keeps the caller's handle");
  {
    Queue_t *first = null;
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&first, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(first, 0x3u, 0x11u));
    queue = first;
    unit_assert_not_ok(xQueueCreate(&queue, 0x0u));
    unit_assert_true(queue == first);
    unit_assert_true(ipcReceiveIs(first, 0x3u, 0x11u));
  }
  unit_end();


  ipcBegin("xQueueCreate - each queue enforces its own limit");
  {
    Queue_t *queues[0x3];
    Base_t limits[0x3];
    Word_t q;
    Word_t i;
    Word_t bad = 0x0u;


    limits[0] = CONFIG_QUEUE_MINIMUM_LIMIT;
    limits[1] = (Base_t) (CONFIG_QUEUE_MINIMUM_LIMIT + 0x3u);
    limits[2] = (Base_t) (CONFIG_QUEUE_MINIMUM_LIMIT * 0x2u);

    for(q = 0x0u; q < 0x3u; q++) {
      queues[q] = null;

      if(ERROR(xQueueCreate(&queues[q], limits[q]))) {
        bad++;
      }
    }

    for(q = 0x0u; q < 0x3u; q++) {
      for(i = 0x0u; i < limits[q]; i++) {
        if(ERROR(ipcSend(queues[q], 0x2u, (Byte_t) i))) {
          bad++;
        }
      }

      if(OK(ipcSend(queues[q], 0x2u, 0xEEu))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcLength(queues[0]), limits[0]);
    unit_assert_equal(ipcLength(queues[1]), limits[1]);
    unit_assert_equal(ipcLength(queues[2]), limits[2]);
  }
  unit_end();


  ipcBegin("xQueueSend - rejects zero bytes and keeps the queue as is");
  {
    Queue_t *queue = null;
    Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];
    Word_t before;


    ipcPattern(buf, 0x33u);
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x4u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x5u, 0x02u));
    before = ipcKernelFree();
    unit_assert_not_ok(xQueueSend(queue, 0x0u, buf));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_equal(ipcLength(queue), 0x2u);
    unit_assert_true(ipcReceiveIs(queue, 0x4u, 0x01u));
    unit_assert_true(ipcReceiveIs(queue, 0x5u, 0x02u));
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  ipcBegin("xQueueSend - accepts every size from 1 to the maximum");
  {
    Queue_t *queue = null;
    Word_t size;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(size = 0x1u; size <= CONFIG_MESSAGE_VALUE_BYTES; size++) {
      if(ERROR(ipcSend(queue, (Base_t) size, (Byte_t) (size * 0x3u)))) {
        bad++;
      }

      if(!ipcReceiveIs(queue, (Base_t) size, (Byte_t) (size * 0x3u))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("xQueueSend - CONFIG_MESSAGE_VALUE_BYTES bytes arrive intact");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, CONFIG_MESSAGE_VALUE_BYTES, 0x5Cu));
    unit_assert_true(ipcPeekIs(queue, CONFIG_MESSAGE_VALUE_BYTES, 0x5Cu));
    unit_assert_true(ipcReceiveIs(queue, CONFIG_MESSAGE_VALUE_BYTES, 0x5Cu));
  }
  unit_end();


  ipcBegin("xQueueSend - rejects CONFIG_MESSAGE_VALUE_BYTES + 1 bytes");
  {
    Queue_t *queue = null;
    Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES + 0x1u];
    Word_t before;


    memset(buf, 0x77, sizeof(buf));
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x21u));
    before = ipcKernelFree();
    unit_assert_not_ok(xQueueSend(queue, (Base_t) (CONFIG_MESSAGE_VALUE_BYTES + 0x1u), buf));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x21u));
  }
  unit_end();


  ipcBegin("xQueueSend - rejects the largest Base_t size");
  {
    Queue_t *queue = null;
    Byte_t buf[0x100];


    memset(buf, 0x77, sizeof(buf));
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_not_ok(xQueueSend(queue, 0xFFu, buf));
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  /* HeliOS.h xQueueSend(): "bytes_ Size of the message in bytes" and the
   * documented example xQueueSend(dataQueue, 1, &command) with a one-byte
   * command. The kernel may copy bytes_ bytes from value_ and nothing more:
   * anything past that belongs to the caller and may not even be readable. */
  ipcBegin("xQueueSend - reads no more than bytes_ from value_");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Byte_t src[CONFIG_MESSAGE_VALUE_BYTES * 0x2u];
    Word_t i;
    Word_t leaked = 0x0u;


    memset(src, 0xEE, sizeof(src));
    src[0] = 0x42u;
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueSend(queue, 0x1u, src));
    unit_assert_ok(xQueueReceive(queue, &message));
    unit_assert_not_null(message);

    if(null != message) {
      unit_assert_equal(message->messageBytes, 0x1u);
      unit_assert_equal(message->messageValue[0], 0x42u);

      for(i = 0x1u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
        if(0xEEu == message->messageValue[i]) {
          leaked++;
        }
      }

      unit_assert_equal(leaked, 0x0u);
      unit_assert_ok(xMemFree(message));
    }
  }
  unit_end();


  /* The same defect seen from the caller's side: a value held in a buffer of
   * exactly its own size. Under AddressSanitizer an over-read of value_ shows
   * up here as a stack-buffer-overflow. */
  ipcBegin("xQueueSend - 2-byte value from a 2-byte stack buffer");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Byte_t value[0x2];


    value[0] = 0xC3u;
    value[1] = 0x3Cu;
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueSend(queue, (Base_t) sizeof(value), value));
    unit_assert_ok(xQueueReceive(queue, &message));
    unit_assert_not_null(message);

    if(null != message) {
      unit_assert_equal(message->messageBytes, 0x2u);
      unit_assert_equal(message->messageValue[0], 0xC3u);
      unit_assert_equal(message->messageValue[1], 0x3Cu);
      unit_assert_ok(xMemFree(message));
    }
  }
  unit_end();


  /* As above with a C library heap block, which AddressSanitizer reports as a
   * heap-buffer-overflow. The block is freed before the receive, which also
   * shows that the queue holds a copy. */
  ipcBegin("xQueueSend - 1-byte value from a 1-byte malloc block");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Byte_t *value = (Byte_t *) malloc(0x1u);


    unit_assert_not_null(value);

    if(null != value) {
      value[0] = 0x9Du;
      unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
      unit_assert_ok(xQueueSend(queue, 0x1u, value));
      free(value);
      unit_assert_ok(xQueueReceive(queue, &message));
      unit_assert_not_null(message);

      if(null != message) {
        unit_assert_equal(message->messageBytes, 0x1u);
        unit_assert_equal(message->messageValue[0], 0x9Du);
        unit_assert_ok(xMemFree(message));
      }
    }
  }
  unit_end();


  /* HeliOS.h xQueueSend(): "The message data is COPIED into the queue. The
   * original buffer can be reused or freed immediately" */
  ipcBegin("xQueueSend - copies the data, not the pointer");
  {
    Queue_t *queue = null;
    Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    ipcPattern(buf, 0x61u);
    unit_assert_ok(xQueueSend(queue, CONFIG_MESSAGE_VALUE_BYTES, buf));
    memset(buf, 0x0, sizeof(buf));
    unit_assert_true(ipcReceiveIs(queue, CONFIG_MESSAGE_VALUE_BYTES, 0x61u));
  }
  unit_end();


  ipcBegin("xQueueSend - rejects null value_ and keeps the queue as is");
  {
    Queue_t *queue = null;
    Word_t before;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x09u));
    before = ipcKernelFree();
    unit_assert_not_ok(xQueueSend(queue, 0x3u, null));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x09u));
  }
  unit_end();


  ipcBegin("xQueueSend - rejects a full queue and keeps its contents");
  {
    Queue_t *queue = null;
    Word_t i;
    Word_t matched = 0x0u;
    Word_t before;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, (Base_t) (0x1u + (i % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) (0x10u + i)));
    }

    before = ipcKernelFree();
    unit_assert_not_ok(ipcSend(queue, 0x1u, 0xEEu));
    unit_assert_not_ok(ipcSend(queue, CONFIG_MESSAGE_VALUE_BYTES, 0xEFu));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_equal(ipcLength(queue), CONFIG_QUEUE_MINIMUM_LIMIT);

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      if(ipcReceiveIs(queue, (Base_t) (0x1u + (i % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) (0x10u + i))) {
        matched++;
      }
    }

    unit_assert_equal(matched, CONFIG_QUEUE_MINIMUM_LIMIT);
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  ipcBegin("xQueueSend - a full queue accepts again after one receive");
  {
    Queue_t *queue = null;
    Base_t full = false;
    Word_t i;
    Word_t matched = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, 0x2u, (Byte_t) (0x20u + i)));
    }

    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x20u));
    unit_assert_ok(ipcSend(queue, 0x6u, 0x99u));
    unit_assert_ok(xQueueIsQueueFull(queue, &full));
    unit_assert_true(full);

    for(i = 0x1u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      if(ipcReceiveIs(queue, 0x2u, (Byte_t) (0x20u + i))) {
        matched++;
      }
    }

    unit_assert_equal(matched, CONFIG_QUEUE_MINIMUM_LIMIT - 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x6u, 0x99u));
  }
  unit_end();


  /* HeliOS.h xQueueLockQueue(): "While locked, send operations return
   * ReturnError immediately." */
  ipcBegin("xQueueSend - rejects a locked queue and keeps its contents");
  {
    Queue_t *queue = null;
    Word_t before;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x31u));
    unit_assert_ok(ipcSend(queue, 0x4u, 0x32u));
    unit_assert_ok(xQueueLockQueue(queue));
    before = ipcKernelFree();
    unit_assert_not_ok(ipcSend(queue, 0x5u, 0x33u));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_equal(ipcLength(queue), 0x2u);
    unit_assert_ok(xQueueUnLockQueue(queue));
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x31u));
    unit_assert_true(ipcReceiveIs(queue, 0x4u, 0x32u));
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  ipcBegin("xQueueSend - fails cleanly when kernel memory is full");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x41u));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x42u));
    ipcFillKernel();
    unit_assert_true((0x0u < ipcFillTimerCount) && (IPC_FILL_CAP > ipcFillTimerCount));
    unit_assert_not_ok(ipcSend(queue, 0x4u, 0x43u));
    unit_assert_equal(ipcLength(queue), 0x2u);
    ipcReleaseKernel();
    unit_assert_ok(ipcSend(queue, 0x4u, 0x44u));
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x41u));
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x42u));
    unit_assert_true(ipcReceiveIs(queue, 0x4u, 0x44u));
  }
  unit_end();


  /* HeliOS.h xQueueCreate(): "Variable message size: Each message can be a
   * different size" */
  ipcBegin("xQueueSend - every message keeps its own size");
  {
    Queue_t *queue = null;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, (Base_t) (CONFIG_MESSAGE_VALUE_BYTES * 0x2u)));

    for(i = 0x0u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
      if(ERROR(ipcSend(queue, (Base_t) (i + 0x1u), (Byte_t) (0x40u + i)))) {
        bad++;
      }

      if(ERROR(ipcSend(queue, (Base_t) (CONFIG_MESSAGE_VALUE_BYTES - i), (Byte_t) (0x80u + i)))) {
        bad++;
      }
    }

    for(i = 0x0u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
      if(!ipcReceiveIs(queue, (Base_t) (i + 0x1u), (Byte_t) (0x40u + i))) {
        bad++;
      }

      if(!ipcReceiveIs(queue, (Base_t) (CONFIG_MESSAGE_VALUE_BYTES - i), (Byte_t) (0x80u + i))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("xQueueSend - all 256 byte values survive a round trip");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];
    Word_t value = 0x0u;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    while(0x100u > value) {
      for(i = 0x0u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
        buf[i] = (Byte_t) ((value + i) & 0xFFu);
      }

      message = null;

      if(ERROR(xQueueSend(queue, CONFIG_MESSAGE_VALUE_BYTES, buf)) || ERROR(xQueueReceive(queue, &message)) || (null == message)) {
        bad++;
        break;
      }

      if((CONFIG_MESSAGE_VALUE_BYTES != message->messageBytes) || (0x0 != memcmp(message->messageValue, buf, CONFIG_MESSAGE_VALUE_BYTES))) {
        bad++;
      }

      xMemFree(message);
      value += CONFIG_MESSAGE_VALUE_BYTES;
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("Queue syscalls - null queue handle is rejected everywhere");
  {
    QueueMessage_t *message = null;
    Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];
    Base_t res = IPC_SENTINEL;
    Word_t kernelBefore = ipcKernelFree();
    Word_t heapBefore = ipcHeapFree();


    ipcPattern(buf, 0x01u);
    unit_assert_not_equal(kernelBefore, 0x0u);
    unit_assert_not_equal(heapBefore, 0x0u);
    unit_assert_not_ok(xQueueDelete(null));
    unit_assert_not_ok(xQueueGetLength(null, &res));
    unit_assert_not_ok(xQueueIsQueueEmpty(null, &res));
    unit_assert_not_ok(xQueueIsQueueFull(null, &res));
    unit_assert_not_ok(xQueueMessagesWaiting(null, &res));
    unit_assert_not_ok(xQueueSend(null, 0x1u, buf));
    unit_assert_not_ok(xQueuePeek(null, &message));
    unit_assert_not_ok(xQueueDropMessage(null));
    unit_assert_not_ok(xQueueReceive(null, &message));
    unit_assert_not_ok(xQueueLockQueue(null));
    unit_assert_not_ok(xQueueUnLockQueue(null));
    unit_assert_equal(res, IPC_SENTINEL);
    unit_assert_null(message);
    unit_assert_equal(ipcKernelFree(), kernelBefore);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("xQueueCreate - creating until memory is full leaks nothing");
  {
    static Queue_t *queues[IPC_FILL_CAP];
    Word_t count = 0x0u;
    Word_t i;
    Word_t bad = 0x0u;
    Base_t empty;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);

    while(IPC_FILL_CAP > count) {
      queues[count] = null;

      if(OK(xQueueCreate(&queues[count], CONFIG_QUEUE_MINIMUM_LIMIT)) && (null != queues[count])) {
        count++;
      } else {
        break;
      }
    }

    unit_assert_true((0x0u < count) && (IPC_FILL_CAP > count));

    for(i = 0x0u; i < count; i++) {
      empty = false;

      if(ERROR(xQueueIsQueueEmpty(queues[i], &empty)) || !empty) {
        bad++;
      }
    }

    /* Delete every other queue first so the free blocks must be merged */
    for(i = 0x0u; i < count; i += 0x2u) {
      if(ERROR(xQueueDelete(queues[i]))) {
        bad++;
      }
    }

    for(i = 0x1u; i < count; i += 0x2u) {
      if(ERROR(xQueueDelete(queues[i]))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  /* Kernel memory runs out part way through a run of sends to several
   * queues: every send that succeeded must be received, in order, and the
   * failed send must not disturb any queue. */
  ipcBegin("xQueueSend - kernel memory runs out mid-run, FIFO holds");
  {
    Queue_t *queues[0x3];
    Word_t sent[0x3];
    Word_t q;
    Word_t i;
    Word_t round;
    Word_t total = 0x0u;
    Word_t bad = 0x0u;
    Base_t stopped = false;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);

    for(q = 0x0u; q < 0x3u; q++) {
      queues[q] = null;
      sent[q] = 0x0u;
      unit_assert_ok(xQueueCreate(&queues[q], 0xFFu));
    }

    /* Leave room for only a handful of messages */
    ipcFillKernel();
    unit_assert_true((0xAu < ipcFillTimerCount) && (IPC_FILL_CAP > ipcFillTimerCount));

    for(i = 0x0u; i < 0xAu; i++) {
      ipcFillTimerCount--;
      xTimerDelete(ipcFillTimers[ipcFillTimerCount]);
    }

    for(round = 0x0u; (round < 0xFFu) && !stopped; round++) {
      for(q = 0x0u; q < 0x3u; q++) {
        if(OK(ipcSend(queues[q], (Base_t) (0x1u + ((q + round) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((q * 0x40u) + round)))) {
          sent[q]++;
          total++;
        } else {
          stopped = true;
          break;
        }
      }
    }

    unit_assert_true(stopped);
    unit_assert_true(0x0u < total);

    for(q = 0x0u; q < 0x3u; q++) {
      if(ipcLength(queues[q]) != sent[q]) {
        bad++;
      }

      for(i = 0x0u; i < sent[q]; i++) {
        if(!ipcReceiveIs(queues[q], (Base_t) (0x1u + ((q + i) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((q * 0x40u) + i))) {
          bad++;
        }
      }

      if(0x0u != ipcLength(queues[q])) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    ipcReleaseKernel();

    for(q = 0x0u; q < 0x3u; q++) {
      unit_assert_ok(xQueueDelete(queues[q]));
    }

    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();
}


/* ============================================================================
 * QUEUES: PEEK, DROP AND RECEIVE
 * ============================================================================
 */
static void ipcQueuePeekDropReceiveTests(void) {
  unit_print("--- IPC contract: queue peek, drop and receive ---");


  ipcBegin("xQueuePeek - empty queue is rejected without allocating");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Word_t heapBefore;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    heapBefore = ipcHeapFree();
    unit_assert_not_equal(heapBefore, 0x0u);
    unit_assert_not_ok(xQueuePeek(queue, &message));
    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  ipcBegin("xQueuePeek - returns the oldest message, not the newest");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x6u, 0x02u));
    unit_assert_ok(ipcSend(queue, CONFIG_MESSAGE_VALUE_BYTES, 0x03u));
    unit_assert_true(ipcPeekIs(queue, 0x3u, 0x01u));
  }
  unit_end();


  /* HeliOS.h xQueuePeek(): "xQueuePeek() does not modify the queue
   * state-message count and queue position remain unchanged." */
  ipcBegin("xQueuePeek - leaves length and contents unchanged");
  {
    Queue_t *queue = null;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x6u, 0x02u));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x03u));

    for(i = 0x0u; i < 0x3u; i++) {
      if(!ipcPeekIs(queue, 0x3u, 0x01u)) {
        bad++;
      }

      if(0x3u != ipcLength(queue)) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x01u));
    unit_assert_true(ipcReceiveIs(queue, 0x6u, 0x02u));
    unit_assert_true(ipcReceiveIs(queue, 0x1u, 0x03u));
  }
  unit_end();


  /* HeliOS.h xQueuePeek(): the peeked message is a heap copy that the caller
   * frees with xMemFree(); changing the copy does not change the queue. */
  ipcBegin("xQueuePeek - returns a heap copy that xMemFree releases");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Word_t heapBefore;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x5u, 0x71u));
    heapBefore = ipcHeapFree();
    unit_assert_not_equal(heapBefore, 0x0u);
    unit_assert_ok(xQueuePeek(queue, &message));
    unit_assert_not_null(message);
    unit_assert_true(ipcHeapFree() < heapBefore);

    if(null != message) {
      message->messageValue[0] ^= 0xFFu;
      message->messageBytes = 0x1u;
      unit_assert_ok(xMemFree(message));
    }

    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_true(ipcPeekIs(queue, 0x5u, 0x71u));
  }
  unit_end();


  ipcBegin("xQueuePeek - copy is a heap block big enough for a message");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Size_t size = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x72u));
    unit_assert_ok(xQueuePeek(queue, &message));
    unit_assert_ok(xMemGetSize(message, &size));
    unit_assert_true(size >= sizeof(QueueMessage_t));
    unit_assert_ok(xMemFree(message));
  }
  unit_end();


  ipcBegin("xQueuePeek - null message pointer keeps the queue as is");
  {
    Queue_t *queue = null;
    Word_t heapBefore;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x73u));
    heapBefore = ipcHeapFree();
    unit_assert_not_ok(xQueuePeek(queue, null));
    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x73u));
  }
  unit_end();


  /* HeliOS.h xQueuePeek(): "ReturnError if peek failed due to ... memory
   * allocation failure" */
  ipcBegin("xQueuePeek - fails cleanly when the heap is full");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x4u, 0x74u));
    ipcFillHeap();
    unit_assert_true((0x0u < ipcFillBlockCount) && (IPC_FILL_CAP > ipcFillBlockCount));
    unit_assert_not_ok(xQueuePeek(queue, &message));
    ipcReleaseHeap();
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcPeekIs(queue, 0x4u, 0x74u));
  }
  unit_end();


  ipcBegin("xQueuePeek - follows the head after receive and drop");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x02u));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x03u));
    unit_assert_true(ipcReceiveIs(queue, 0x1u, 0x01u));
    unit_assert_true(ipcPeekIs(queue, 0x2u, 0x02u));
    unit_assert_ok(xQueueDropMessage(queue));
    unit_assert_true(ipcPeekIs(queue, 0x3u, 0x03u));
  }
  unit_end();


  /* HeliOS.h xQueueDropMessage(): "Removes and discards the oldest message" */
  ipcBegin("xQueueDropMessage - removes exactly the oldest message");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x4u, 0x02u));
    unit_assert_ok(ipcSend(queue, 0x6u, 0x03u));
    unit_assert_ok(xQueueDropMessage(queue));
    unit_assert_equal(ipcLength(queue), 0x2u);
    unit_assert_true(ipcReceiveIs(queue, 0x4u, 0x02u));
    unit_assert_true(ipcReceiveIs(queue, 0x6u, 0x03u));
  }
  unit_end();


  ipcBegin("xQueueDropMessage - empty queue is rejected, stays usable");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_not_ok(xQueueDropMessage(queue));
    unit_assert_equal(ipcLength(queue), 0x0u);
    unit_assert_ok(ipcSend(queue, 0x3u, 0x05u));
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x05u));
  }
  unit_end();


  /* HeliOS.h xQueueDropMessage(): the dropped message's memory is freed */
  ipcBegin("xQueueDropMessage - frees the message's kernel memory");
  {
    Queue_t *queue = null;
    Word_t before;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    before = ipcKernelFree();
    unit_assert_not_equal(before, 0x0u);
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x02u));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x03u));
    unit_assert_true(ipcKernelFree() < before);
    unit_assert_ok(xQueueDropMessage(queue));
    unit_assert_ok(xQueueDropMessage(queue));
    unit_assert_ok(xQueueDropMessage(queue));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xQueueDropMessage - drains a full queue exactly");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;
    Word_t i;
    Word_t dropped = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, 0x1u, (Byte_t) i));
    }

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      if(OK(xQueueDropMessage(queue))) {
        dropped++;
      }
    }

    unit_assert_equal(dropped, CONFIG_QUEUE_MINIMUM_LIMIT);
    unit_assert_not_ok(xQueueDropMessage(queue));
    unit_assert_ok(xQueueIsQueueEmpty(queue, &res));
    unit_assert_true(res);
    res = IPC_SENTINEL;
    unit_assert_ok(xQueueIsQueueFull(queue, &res));
    unit_assert_false(res);
  }
  unit_end();


  ipcBegin("xQueueReceive - empty queue is rejected without allocating");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Word_t heapBefore;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    heapBefore = ipcHeapFree();
    unit_assert_not_equal(heapBefore, 0x0u);
    unit_assert_not_ok(xQueueReceive(queue, &message));
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("xQueueReceive - returns messages in FIFO order with sizes");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0xA1u));
    unit_assert_ok(ipcSend(queue, CONFIG_MESSAGE_VALUE_BYTES, 0xA2u));
    unit_assert_ok(ipcSend(queue, 0x3u, 0xA3u));
    unit_assert_ok(ipcSend(queue, 0x2u, 0xA4u));
    unit_assert_true(ipcReceiveIs(queue, 0x1u, 0xA1u));
    unit_assert_true(ipcReceiveIs(queue, CONFIG_MESSAGE_VALUE_BYTES, 0xA2u));
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0xA3u));
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0xA4u));
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  ipcBegin("xQueueReceive - removes exactly one message per call");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, 0x1u, (Byte_t) i));
    }

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      message = null;

      if(ERROR(xQueueReceive(queue, &message)) || (null == message)) {
        bad++;
      } else {
        xMemFree(message);
      }

      if((CONFIG_QUEUE_MINIMUM_LIMIT - i - 0x1u) != ipcLength(queue)) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("xQueueReceive - null message pointer does not drop a message");
  {
    Queue_t *queue = null;
    Word_t heapBefore;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x5u, 0x51u));
    heapBefore = ipcHeapFree();
    unit_assert_not_ok(xQueueReceive(queue, null));
    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x5u, 0x51u));
  }
  unit_end();


  /* HeliOS.h xQueueReceive(): a receive that fails (for example because the
   * copy cannot be allocated) returns ReturnError; it must not consume the
   * message. */
  ipcBegin("xQueueReceive - full heap does not lose the message");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x61u));
    unit_assert_ok(ipcSend(queue, 0x7u, 0x62u));
    ipcFillHeap();
    unit_assert_true((0x0u < ipcFillBlockCount) && (IPC_FILL_CAP > ipcFillBlockCount));
    unit_assert_not_ok(xQueueReceive(queue, &message));
    unit_assert_equal(ipcLength(queue), 0x2u);
    ipcReleaseHeap();
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x61u));
    unit_assert_true(ipcReceiveIs(queue, 0x7u, 0x62u));
  }
  unit_end();


  ipcBegin("xQueueReceive - draining returns kernel and heap memory");
  {
    Queue_t *queue = null;
    Word_t kernelBefore;
    Word_t heapBefore;
    Word_t i;
    Word_t matched = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    kernelBefore = ipcKernelFree();
    heapBefore = ipcHeapFree();
    unit_assert_not_equal(kernelBefore, 0x0u);
    unit_assert_not_equal(heapBefore, 0x0u);

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, 0x4u, (Byte_t) i));
    }

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      if(ipcReceiveIs(queue, 0x4u, (Byte_t) i)) {
        matched++;
      }
    }

    unit_assert_equal(matched, CONFIG_QUEUE_MINIMUM_LIMIT);
    unit_assert_equal(ipcKernelFree(), kernelBefore);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("xQueueReceive - received copy is unaffected by later sends");
  {
    Queue_t *queue = null;
    QueueMessage_t *kept = null;
    Byte_t buf[CONFIG_MESSAGE_VALUE_BYTES];
    Word_t i;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, CONFIG_MESSAGE_VALUE_BYTES, 0x81u));
    unit_assert_ok(xQueueReceive(queue, &kept));
    unit_assert_not_null(kept);

    for(i = 0x0u; i < 0x3u; i++) {
      unit_assert_ok(ipcSend(queue, CONFIG_MESSAGE_VALUE_BYTES, (Byte_t) (0x90u + i)));
    }

    unit_assert_ok(xQueueDropMessage(queue));

    if(null != kept) {
      ipcPattern(buf, 0x81u);
      unit_assert_equal(kept->messageBytes, CONFIG_MESSAGE_VALUE_BYTES);
      unit_assert_equal(memcmp(kept->messageValue, buf, CONFIG_MESSAGE_VALUE_BYTES), 0x0);
      unit_assert_ok(xMemFree(kept));
    }

    unit_assert_true(ipcReceiveIs(queue, CONFIG_MESSAGE_VALUE_BYTES, 0x91u));
  }
  unit_end();


  ipcBegin("xQueueReceive - FIFO holds over 1000 ops at the minimum limit");
  unit_assert_equal(ipcFifoModel(CONFIG_QUEUE_MINIMUM_LIMIT, 0x3E8u, 0x1234u), IPC_NO_MISMATCH);
  unit_end();


  ipcBegin("xQueueReceive - FIFO holds over 1000 ops at limit 64");
  unit_assert_equal(ipcFifoModel(0x40u, 0x3E8u, 0xBEEFu), IPC_NO_MISMATCH);
  unit_end();


  ipcBegin("xQueueReceive - FIFO holds across 50 fill and drain cycles");
  {
    Queue_t *queue = null;
    Base_t limit = (Base_t) (CONFIG_QUEUE_MINIMUM_LIMIT + 0x2u);
    Word_t cycle;
    Word_t i;
    Word_t bad = 0x0u;
    Word_t before;


    unit_assert_ok(xQueueCreate(&queue, limit));
    before = ipcKernelFree();
    unit_assert_not_equal(before, 0x0u);

    for(cycle = 0x0u; cycle < 0x32u; cycle++) {
      for(i = 0x0u; i < limit; i++) {
        if(ERROR(ipcSend(queue, (Base_t) (0x1u + ((cycle + i) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((cycle * 0x10u) + i)))) {
          bad++;
        }
      }

      if(OK(ipcSend(queue, 0x1u, 0xEEu))) {
        bad++;
      }

      for(i = 0x0u; i < limit; i++) {
        if(!ipcReceiveIs(queue, (Base_t) (0x1u + ((cycle + i) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((cycle * 0x10u) + i))) {
          bad++;
        }
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcLength(queue), 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();
}


/* ============================================================================
 * QUEUES: LOCK, DELETE AND STATUS
 * ============================================================================
 */
static void ipcQueueLockDeleteStatusTests(void) {
  unit_print("--- IPC contract: queue lock, delete and status ---");


  /* HeliOS.h xQueueLockQueue(): locked queues still allow receiving, peeking
   * and dropping messages */
  ipcBegin("xQueueLockQueue - receive, peek and drop still work");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x02u));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x03u));
    unit_assert_ok(xQueueLockQueue(queue));
    unit_assert_true(ipcPeekIs(queue, 0x1u, 0x01u));
    unit_assert_true(ipcReceiveIs(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDropMessage(queue));
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x03u));
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  ipcBegin("xQueueLockQueue - status queries still work when locked");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;
    Word_t i;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, 0x1u, (Byte_t) i));
    }

    unit_assert_ok(xQueueLockQueue(queue));
    unit_assert_ok(xQueueIsQueueFull(queue, &res));
    unit_assert_true(res);
    res = IPC_SENTINEL;
    unit_assert_ok(xQueueIsQueueEmpty(queue, &res));
    unit_assert_false(res);
    res = false;
    unit_assert_ok(xQueueMessagesWaiting(queue, &res));
    unit_assert_true(res);
    unit_assert_equal(ipcLength(queue), CONFIG_QUEUE_MINIMUM_LIMIT);
  }
  unit_end();


  /* HeliOS.h xQueueLockQueue(): "Locking an already-locked queue is safe and
   * has no effect." - so one unlock must undo it. The return value of the
   * second lock is not specified, so it is not checked. */
  ipcBegin("xQueueLockQueue - locking twice needs only one unlock");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueLockQueue(queue));
    xQueueLockQueue(queue);
    unit_assert_not_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueUnLockQueue(queue));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x02u));
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x1u, 0x02u));
  }
  unit_end();


  ipcBegin("xQueueLockQueue - locks only the target queue");
  {
    Queue_t *a = null;
    Queue_t *b = null;


    unit_assert_ok(xQueueCreate(&a, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueCreate(&b, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueLockQueue(a));
    unit_assert_not_ok(ipcSend(a, 0x1u, 0x01u));
    unit_assert_ok(ipcSend(b, 0x1u, 0x02u));
    unit_assert_equal(ipcLength(a), 0x0u);
    unit_assert_true(ipcReceiveIs(b, 0x1u, 0x02u));
  }
  unit_end();


  /* HeliOS.h xQueueLockQueue(): locks do not time out or release themselves */
  ipcBegin("xQueueLockQueue - lock survives draining the queue");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueLockQueue(queue));
    unit_assert_true(ipcReceiveIs(queue, 0x1u, 0x01u));
    unit_assert_not_ok(ipcSend(queue, 0x1u, 0x02u));
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  /* HeliOS.h xQueueUnLockQueue(): "Unlocking an already-unlocked queue is safe
   * and has no effect." The return value is not specified, so it is not
   * checked. */
  ipcBegin("xQueueUnLockQueue - unlocking an unlocked queue has no effect");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x01u));
    xQueueUnLockQueue(queue);
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_ok(ipcSend(queue, 0x2u, 0x02u));
    unit_assert_ok(xQueueLockQueue(queue));
    unit_assert_not_ok(ipcSend(queue, 0x2u, 0x03u));
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x01u));
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x02u));
  }
  unit_end();


  ipcBegin("xQueueUnLockQueue - restores sending and keeps contents");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x01u));
    unit_assert_ok(xQueueLockQueue(queue));
    unit_assert_not_ok(ipcSend(queue, 0x3u, 0x02u));
    unit_assert_ok(xQueueUnLockQueue(queue));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x03u));
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x01u));
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x03u));
    unit_assert_equal(ipcLength(queue), 0x0u);
  }
  unit_end();


  /* HeliOS.h xQueueUnLockQueue(): a locked queue may be deleted without
   * unlocking it first */
  ipcBegin("xQueueDelete - deletes a locked queue and frees its memory");
  {
    Queue_t *queue = null;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x02u));
    unit_assert_ok(xQueueLockQueue(queue));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  /* HeliOS.h xQueueDelete(): frees the queue structure and all message
   * memory */
  ipcBegin("xQueueDelete - frees the queue and every queued message");
  {
    Queue_t *queue = null;
    Word_t before = ipcKernelFree();
    Word_t i;


    unit_assert_not_equal(before, 0x0u);
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, CONFIG_MESSAGE_VALUE_BYTES, (Byte_t) i));
    }

    unit_assert_ok(xQueueDelete(queue));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xQueueDelete - second delete is rejected with no side effect");
  {
    Queue_t *a = null;
    Queue_t *b = null;
    Word_t before;


    unit_assert_ok(xQueueCreate(&a, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueCreate(&b, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(a, 0x1u, 0x01u));
    unit_assert_ok(ipcSend(b, 0x2u, 0x02u));
    unit_assert_ok(xQueueDelete(a));
    before = ipcKernelFree();
    unit_assert_not_ok(xQueueDelete(a));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_true(ipcReceiveIs(b, 0x2u, 0x02u));
  }
  unit_end();


  /* HeliOS.h xQueueDelete(): "Using a deleted queue handle will result in
   * ReturnError." Each queue held messages when it was deleted, so a
   * rejection cannot be explained by an empty queue. */
  ipcBegin("xQueueSend - rejects a deleted queue");
  {
    Queue_t *queue = null;
    Word_t before;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    before = ipcKernelFree();
    unit_assert_not_ok(ipcSend(queue, 0x1u, 0x02u));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xQueuePeek - rejects a deleted queue");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Word_t heapBefore;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    heapBefore = ipcHeapFree();
    unit_assert_not_ok(xQueuePeek(queue, &message));
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("xQueueReceive - rejects a deleted queue");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    Word_t heapBefore;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    heapBefore = ipcHeapFree();
    unit_assert_not_ok(xQueueReceive(queue, &message));
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("xQueueDropMessage - rejects a deleted queue");
  {
    Queue_t *queue = null;
    Word_t before;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    before = ipcKernelFree();
    unit_assert_not_ok(xQueueDropMessage(queue));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xQueueGetLength - rejects a deleted queue");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_not_ok(xQueueGetLength(queue, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xQueueIsQueueEmpty - rejects a deleted queue");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_not_ok(xQueueIsQueueEmpty(queue, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xQueueIsQueueFull - rejects a deleted queue");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_not_ok(xQueueIsQueueFull(queue, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xQueueMessagesWaiting - rejects a deleted queue");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_not_ok(xQueueMessagesWaiting(queue, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xQueueLockQueue - rejects a deleted queue");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_not_ok(xQueueLockQueue(queue));
  }
  unit_end();


  ipcBegin("xQueueUnLockQueue - rejects a deleted queue");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_ok(xQueueLockQueue(queue));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_not_ok(xQueueUnLockQueue(queue));
  }
  unit_end();


  /* xQueueGetLength() returns the number of messages in the queue: that is
   * what the 0.4.x contract, the syscall's name and the queue examples built
   * on it mean. (The 0.5.0 doc comment says it returns the limit; that is a
   * documentation defect reported separately.) */
  ipcBegin("xQueueGetLength - counts messages after every operation");
  {
    Queue_t *queue = null;
    Word_t i;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_equal(ipcLength(queue), 0x0u);
    unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_ok(ipcSend(queue, 0x2u, 0x02u));
    unit_assert_equal(ipcLength(queue), 0x2u);
    unit_assert_true(ipcPeekIs(queue, 0x1u, 0x01u));
    unit_assert_equal(ipcLength(queue), 0x2u);
    unit_assert_true(ipcReceiveIs(queue, 0x1u, 0x01u));
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_ok(xQueueDropMessage(queue));
    unit_assert_equal(ipcLength(queue), 0x0u);
    unit_assert_not_ok(xQueueDropMessage(queue));
    unit_assert_equal(ipcLength(queue), 0x0u);

    for(i = 0x0u; i < CONFIG_QUEUE_MINIMUM_LIMIT; i++) {
      unit_assert_ok(ipcSend(queue, 0x1u, (Byte_t) i));
    }

    unit_assert_not_ok(ipcSend(queue, 0x1u, 0xEEu));
    unit_assert_equal(ipcLength(queue), CONFIG_QUEUE_MINIMUM_LIMIT);
  }
  unit_end();


  ipcBegin("xQueueGetLength - null result pointer keeps the queue as is");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x0Fu));
    unit_assert_not_ok(xQueueGetLength(queue, null));
    unit_assert_not_ok(xQueueIsQueueEmpty(queue, null));
    unit_assert_not_ok(xQueueIsQueueFull(queue, null));
    unit_assert_not_ok(xQueueMessagesWaiting(queue, null));
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x0Fu));
  }
  unit_end();


  /* config.h CONFIG_QUEUE_MINIMUM_LIMIT: "When a message queue length equals
   * its limit, the message queue will be considered full" */
  ipcBegin("xQueueIsQueueFull - true exactly at the limit");
  {
    Queue_t *queue = null;
    Base_t limit = (Base_t) (CONFIG_QUEUE_MINIMUM_LIMIT + 0x2u);
    Base_t full;
    Word_t level;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, limit));

    for(level = 0x0u; level <= limit; level++) {
      full = IPC_SENTINEL;

      if(ERROR(xQueueIsQueueFull(queue, &full)) || ((0x0u != full) != (level == limit))) {
        bad++;
      }

      if((level < limit) && ERROR(ipcSend(queue, 0x1u, (Byte_t) level))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_ok(xQueueDropMessage(queue));
    full = IPC_SENTINEL;
    unit_assert_ok(xQueueIsQueueFull(queue, &full));
    unit_assert_false(full);
  }
  unit_end();


  ipcBegin("xQueueIsQueueEmpty - true exactly when no message waits");
  {
    Queue_t *queue = null;
    Base_t limit = (Base_t) (CONFIG_QUEUE_MINIMUM_LIMIT + 0x2u);
    Base_t empty;
    Word_t level;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, limit));

    for(level = 0x0u; level <= limit; level++) {
      empty = IPC_SENTINEL;

      if(ERROR(xQueueIsQueueEmpty(queue, &empty)) || ((0x0u != empty) != (0x0u == level))) {
        bad++;
      }

      if((level < limit) && ERROR(ipcSend(queue, 0x1u, (Byte_t) level))) {
        bad++;
      }
    }

    for(level = limit; level > 0x0u; level--) {
      if(ERROR(xQueueDropMessage(queue))) {
        bad++;
      }

      empty = IPC_SENTINEL;

      if(ERROR(xQueueIsQueueEmpty(queue, &empty)) || ((0x0u != empty) != (0x1u == level))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  /* xQueueMessagesWaiting() answers whether messages are waiting. HeliOS.h
   * (0.5.0) calls res_ a count and 0.4.x a boolean; both agree that it is
   * zero when the queue is empty and non-zero otherwise, which is all this
   * test relies on. */
  ipcBegin("xQueueMessagesWaiting - non-zero exactly when messages wait");
  {
    Queue_t *queue = null;
    Base_t limit = (Base_t) (CONFIG_QUEUE_MINIMUM_LIMIT + 0x2u);
    Base_t waiting;
    Word_t level;
    Word_t bad = 0x0u;


    unit_assert_ok(xQueueCreate(&queue, limit));

    for(level = 0x0u; level <= limit; level++) {
      waiting = IPC_SENTINEL;

      if(ERROR(xQueueMessagesWaiting(queue, &waiting)) || ((0x0u != waiting) != (0x0u < level))) {
        bad++;
      }

      if((level < limit) && ERROR(ipcSend(queue, 0x1u, (Byte_t) level))) {
        bad++;
      }
    }

    for(level = limit; level > 0x0u; level--) {
      if(!ipcReceiveIs(queue, 0x1u, (Byte_t) (limit - level))) {
        bad++;
      }

      waiting = IPC_SENTINEL;

      if(ERROR(xQueueMessagesWaiting(queue, &waiting)) || ((0x0u != waiting) != (0x1u < level))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();
}


/* ============================================================================
 * STREAMS: CREATION, SEND AND STATUS
 * ============================================================================
 */
static void ipcStreamTests(void) {
  unit_print("--- IPC contract: stream creation, send and status ---");


  ipcBegin("xStreamCreate - new stream is empty and not full");
  {
    StreamBuffer_t *stream = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_not_null(stream);
    unit_assert_ok(xStreamIsEmpty(stream, &res));
    unit_assert_true(res);
    res = IPC_SENTINEL;
    unit_assert_ok(xStreamIsFull(stream, &res));
    unit_assert_false(res);
  }
  unit_end();


  /* HeliOS.h xStreamBytesAvailable(): "bytes_ ... contains the number of bytes
   * currently waiting in the stream (0 to CONFIG_STREAM_BUFFER_BYTES)" and
   * ReturnError only for an invalid stream handle */
  ipcBegin("xStreamBytesAvailable - new stream reports zero bytes");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamBytesAvailable(stream, &bytes));
    unit_assert_equal(bytes, 0x0u);
  }
  unit_end();


  ipcBegin("xStreamCreate - null handle pointer allocates nothing");
  {
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    unit_assert_not_ok(xStreamCreate(null));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xStreamCreate - fails cleanly when kernel memory is full");
  {
    StreamBuffer_t *stream = null;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    ipcFillKernel();
    unit_assert_true((0x0u < ipcFillTimerCount) && (IPC_FILL_CAP > ipcFillTimerCount));
    unit_assert_not_ok(xStreamCreate(&stream));
    unit_assert_null(stream);
    ipcReleaseKernel();
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xStreamCreate - each stream is a separate buffer");
  {
    StreamBuffer_t *a = null;
    StreamBuffer_t *b = null;
    static const Byte_t data[] = {
      0x01u, 0x02u, 0x03u
    };


    unit_assert_ok(xStreamCreate(&a));
    unit_assert_ok(xStreamCreate(&b));
    unit_assert_true(a != b);
    unit_assert_ok(ipcStreamSendAll(a, data, sizeof(data)));
    unit_assert_true(ipcStreamIsEmpty(b));
    unit_assert_true(ipcStreamReceiveIs(a, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xStreamSend - bytes come back in the order sent");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[0xA];


    ipcStreamPattern(data, sizeof(data), 0x01u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  /* config.h CONFIG_STREAM_BUFFER_BYTES: "When the length of the stream
   * buffer reaches this value, it is considered full and can no longer be
   * written to" */
  ipcBegin("xStreamSend - holds exactly CONFIG_STREAM_BUFFER_BYTES bytes");
  {
    StreamBuffer_t *stream = null;
    Base_t full = false;
    Word_t i;
    Word_t sent = 0x0u;


    unit_assert_ok(xStreamCreate(&stream));

    for(i = 0x0u; i < CONFIG_STREAM_BUFFER_BYTES; i++) {
      if(OK(xStreamSend(stream, (Byte_t) i))) {
        sent++;
      }
    }

    unit_assert_equal(sent, CONFIG_STREAM_BUFFER_BYTES);
    unit_assert_not_ok(xStreamSend(stream, 0xEEu));
    unit_assert_ok(xStreamIsFull(stream, &full));
    unit_assert_true(full);
  }
  unit_end();


  ipcBegin("xStreamSend - a full stream keeps its contents");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[CONFIG_STREAM_BUFFER_BYTES];
    Word_t before;


    ipcStreamPattern(data, CONFIG_STREAM_BUFFER_BYTES, 0x02u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, CONFIG_STREAM_BUFFER_BYTES));
    before = ipcKernelFree();
    unit_assert_not_ok(xStreamSend(stream, 0xEEu));
    unit_assert_not_ok(xStreamSend(stream, 0xEFu));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_true(ipcStreamReceiveIs(stream, data, CONFIG_STREAM_BUFFER_BYTES));
  }
  unit_end();


  ipcBegin("xStreamSend - zero byte value is stored and counted");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = 0x0u;
    static const Byte_t data[] = {
      0x00u, 0x00u, 0x01u
    };


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_ok(xStreamBytesAvailable(stream, &bytes));
    unit_assert_equal(bytes, sizeof(data));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xStreamSend - all 256 byte values survive a round trip");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[CONFIG_STREAM_BUFFER_BYTES];
    Word_t value = 0x0u;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xStreamCreate(&stream));

    while(0x100u > value) {
      for(i = 0x0u; i < CONFIG_STREAM_BUFFER_BYTES; i++) {
        data[i] = (Byte_t) ((value + i) & 0xFFu);
      }

      if(ERROR(ipcStreamSendAll(stream, data, CONFIG_STREAM_BUFFER_BYTES)) || !ipcStreamReceiveIs(stream, data, CONFIG_STREAM_BUFFER_BYTES)) {
        bad++;
        break;
      }

      value += CONFIG_STREAM_BUFFER_BYTES;
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("xStreamBytesAvailable - counts every send exactly");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xStreamCreate(&stream));

    for(i = 0x0u; i < CONFIG_STREAM_BUFFER_BYTES; i++) {
      bytes = 0x0u;

      if(ERROR(xStreamSend(stream, (Byte_t) i)) || ERROR(xStreamBytesAvailable(stream, &bytes)) || ((i + 0x1u) != bytes)) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  /* HeliOS.h xStreamBytesAvailable(): a read-only query that leaves the
   * stream contents unchanged */
  ipcBegin("xStreamBytesAvailable - does not consume bytes");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes;
    Byte_t data[0x5];
    Word_t i;
    Word_t bad = 0x0u;


    ipcStreamPattern(data, sizeof(data), 0x03u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));

    for(i = 0x0u; i < 0x3u; i++) {
      bytes = 0x0u;

      if(ERROR(xStreamBytesAvailable(stream, &bytes)) || (sizeof(data) != bytes)) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xStreamBytesAvailable - reports zero after a receive");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = IPC_SENTINEL;
    Byte_t data[0x4];


    ipcStreamPattern(data, sizeof(data), 0x04u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
    unit_assert_ok(xStreamBytesAvailable(stream, &bytes));
    unit_assert_equal(bytes, 0x0u);
  }
  unit_end();


  ipcBegin("xStreamBytesAvailable - null bytes pointer keeps the data");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[0x4];


    ipcStreamPattern(data, sizeof(data), 0x05u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_not_ok(xStreamBytesAvailable(stream, null));
    unit_assert_not_ok(xStreamIsEmpty(stream, null));
    unit_assert_not_ok(xStreamIsFull(stream, null));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xStreamIsEmpty - false from one byte up to capacity");
  {
    StreamBuffer_t *stream = null;
    Base_t empty;
    Word_t i;
    Word_t bad = 0x0u;


    unit_assert_ok(xStreamCreate(&stream));

    for(i = 0x0u; i < CONFIG_STREAM_BUFFER_BYTES; i++) {
      empty = IPC_SENTINEL;

      if(ERROR(xStreamSend(stream, (Byte_t) i)) || ERROR(xStreamIsEmpty(stream, &empty)) || (0x0u != empty)) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  /* HeliOS.h xStreamIsFull(): true when CONFIG_STREAM_BUFFER_BYTES bytes are
   * waiting, false while the stream has space */
  ipcBegin("xStreamIsFull - true exactly at capacity");
  {
    StreamBuffer_t *stream = null;
    Base_t full;
    Word_t level;
    Word_t bad = 0x0u;


    unit_assert_ok(xStreamCreate(&stream));

    for(level = 0x0u; level <= CONFIG_STREAM_BUFFER_BYTES; level++) {
      full = IPC_SENTINEL;

      if(ERROR(xStreamIsFull(stream, &full)) || ((0x0u != full) != (CONFIG_STREAM_BUFFER_BYTES == level))) {
        bad++;
      }

      if((CONFIG_STREAM_BUFFER_BYTES > level) && ERROR(xStreamSend(stream, (Byte_t) level))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("xStreamIsFull - false again after a receive");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[CONFIG_STREAM_BUFFER_BYTES];
    Base_t full = true;


    ipcStreamPattern(data, CONFIG_STREAM_BUFFER_BYTES, 0x06u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_true(ipcStreamReceiveIs(stream, data, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_ok(xStreamIsFull(stream, &full));
    unit_assert_false(full);
    unit_assert_true(ipcStreamIsEmpty(stream));
  }
  unit_end();


  ipcBegin("Stream syscalls - null stream handle is rejected everywhere");
  {
    HalfWord_t bytes = IPC_SENTINEL;
    Byte_t *data = null;
    Base_t res = IPC_SENTINEL;
    Word_t kernelBefore = ipcKernelFree();
    Word_t heapBefore = ipcHeapFree();


    unit_assert_not_equal(kernelBefore, 0x0u);
    unit_assert_not_equal(heapBefore, 0x0u);
    unit_assert_not_ok(xStreamDelete(null));
    unit_assert_not_ok(xStreamSend(null, 0x42u));
    unit_assert_not_ok(xStreamReceive(null, &bytes, &data));
    unit_assert_not_ok(xStreamBytesAvailable(null, &bytes));
    unit_assert_not_ok(xStreamReset(null));
    unit_assert_not_ok(xStreamIsEmpty(null, &res));
    unit_assert_not_ok(xStreamIsFull(null, &res));
    unit_assert_equal(bytes, IPC_SENTINEL);
    unit_assert_null(data);
    unit_assert_equal(res, IPC_SENTINEL);
    unit_assert_equal(ipcKernelFree(), kernelBefore);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("xStreamCreate - creating until memory is full leaks nothing");
  {
    static StreamBuffer_t *streams[IPC_FILL_CAP];
    Word_t count = 0x0u;
    Word_t i;
    Word_t bad = 0x0u;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);

    while(IPC_FILL_CAP > count) {
      streams[count] = null;

      if(OK(xStreamCreate(&streams[count])) && (null != streams[count])) {
        count++;
      } else {
        break;
      }
    }

    unit_assert_true((0x0u < count) && (IPC_FILL_CAP > count));

    /* Every stream holds its own byte */
    for(i = 0x0u; i < count; i++) {
      if(ERROR(xStreamSend(streams[i], (Byte_t) i))) {
        bad++;
      }
    }

    for(i = 0x0u; i < count; i++) {
      HalfWord_t bytes = 0x0u;


      if(ERROR(xStreamBytesAvailable(streams[i], &bytes)) || (0x1u != bytes)) {
        bad++;
      }
    }

    for(i = 0x0u; i < count; i += 0x2u) {
      if(ERROR(xStreamDelete(streams[i]))) {
        bad++;
      }
    }

    for(i = 0x1u; i < count; i += 0x2u) {
      if(ERROR(xStreamDelete(streams[i]))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();
}


/* ============================================================================
 * STREAMS: RECEIVE, RESET AND DELETE
 * ============================================================================
 */
static void ipcStreamReceiveResetDeleteTests(void) {
  unit_print("--- IPC contract: stream receive, reset and delete ---");


  /* HeliOS.h xStreamReceive(): "Non-blocking: Returns immediately even if
   * stream is empty (bytes_ = 0)" and "@return ReturnOK if receive operation
   * completed (even if 0 bytes received)" */
  ipcBegin("xStreamReceive - empty stream returns OK with zero bytes");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = IPC_SENTINEL;
    Byte_t *data = null;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamReceive(stream, &bytes, &data));
    unit_assert_equal(bytes, 0x0u);
  }
  unit_end();


  /* HeliOS.h xStreamReceive(): data_ is only to be freed when bytes_ > 0 (the
   * examples free it inside "if (sampleCount > 0)"), so an empty receive must
   * not leave a heap block behind. */
  ipcBegin("xStreamReceive - empty stream allocates no heap memory");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = 0x0u;
    Byte_t *data = null;
    Word_t heapBefore;


    unit_assert_ok(xStreamCreate(&stream));
    heapBefore = ipcHeapFree();
    unit_assert_not_equal(heapBefore, 0x0u);
    xStreamReceive(stream, &bytes, &data);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("xStreamReceive - returns all bytes and empties the stream");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[0x7];
    Base_t full = true;


    ipcStreamPattern(data, sizeof(data), 0x11u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
    unit_assert_true(ipcStreamIsEmpty(stream));
    unit_assert_ok(xStreamIsFull(stream, &full));
    unit_assert_false(full);
  }
  unit_end();


  /* HeliOS.h xStreamReceive(): received bytes are removed from the stream,
   * so each receive returns only the bytes sent since the last one, in
   * order. */
  ipcBegin("xStreamReceive - each receive returns only the new bytes");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[CONFIG_STREAM_BUFFER_BYTES];
    HalfWord_t sizes[0x5];
    Word_t round;
    Word_t bad = 0x0u;


    sizes[0] = 0x5u;
    sizes[1] = 0x1u;
    sizes[2] = 0x7u;
    sizes[3] = CONFIG_STREAM_BUFFER_BYTES;
    sizes[4] = 0x3u;
    unit_assert_ok(xStreamCreate(&stream));

    for(round = 0x0u; round < 0x5u; round++) {
      ipcStreamPattern(data, sizes[round], (Byte_t) (0x20u + round));

      if(ERROR(ipcStreamSendAll(stream, data, sizes[round])) || !ipcStreamReceiveIs(stream, data, sizes[round])) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
  }
  unit_end();


  ipcBegin("xStreamReceive - stream refills to capacity after a receive");
  {
    StreamBuffer_t *stream = null;
    Byte_t first[CONFIG_STREAM_BUFFER_BYTES];
    Byte_t second[CONFIG_STREAM_BUFFER_BYTES];


    ipcStreamPattern(first, CONFIG_STREAM_BUFFER_BYTES, 0x31u);
    ipcStreamPattern(second, CONFIG_STREAM_BUFFER_BYTES, 0x32u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, first, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_true(ipcStreamReceiveIs(stream, first, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_ok(ipcStreamSendAll(stream, second, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_not_ok(xStreamSend(stream, 0xEEu));
    unit_assert_true(ipcStreamReceiveIs(stream, second, CONFIG_STREAM_BUFFER_BYTES));
  }
  unit_end();


  /* HeliOS.h xStreamReceive(): the bytes are returned in a newly allocated
   * heap buffer that the caller frees with xMemFree() */
  ipcBegin("xStreamReceive - returned buffer is a copy the caller owns");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = 0x0u;
    Byte_t *data = null;
    Byte_t first[0x4];
    Byte_t second[0x2];
    Word_t heapBefore;


    ipcStreamPattern(first, sizeof(first), 0x41u);
    ipcStreamPattern(second, sizeof(second), 0x42u);
    unit_assert_ok(xStreamCreate(&stream));
    heapBefore = ipcHeapFree();
    unit_assert_not_equal(heapBefore, 0x0u);
    unit_assert_ok(ipcStreamSendAll(stream, first, sizeof(first)));
    unit_assert_ok(xStreamReceive(stream, &bytes, &data));
    unit_assert_not_null(data);
    unit_assert_equal(bytes, sizeof(first));

    if(null != data) {
      memset(data, 0xEE, bytes);
      unit_assert_ok(xMemFree(data));
    }

    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_ok(ipcStreamSendAll(stream, second, sizeof(second)));
    unit_assert_true(ipcStreamReceiveIs(stream, second, sizeof(second)));
  }
  unit_end();


  ipcBegin("xStreamReceive - buffer holds at least bytes_ bytes");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = 0x0u;
    Byte_t *data = null;
    Size_t size = 0x0u;
    Byte_t sent[CONFIG_STREAM_BUFFER_BYTES];


    ipcStreamPattern(sent, CONFIG_STREAM_BUFFER_BYTES, 0x43u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, sent, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_ok(xStreamReceive(stream, &bytes, &data));
    unit_assert_equal(bytes, CONFIG_STREAM_BUFFER_BYTES);
    unit_assert_ok(xMemGetSize(data, &size));
    unit_assert_true(size >= CONFIG_STREAM_BUFFER_BYTES);
    unit_assert_ok(xMemFree(data));
  }
  unit_end();


  ipcBegin("xStreamReceive - null bytes pointer keeps the data");
  {
    StreamBuffer_t *stream = null;
    Byte_t *data = null;
    Byte_t sent[0x6];
    Word_t heapBefore;


    ipcStreamPattern(sent, sizeof(sent), 0x51u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, sent, sizeof(sent)));
    heapBefore = ipcHeapFree();
    unit_assert_not_ok(xStreamReceive(stream, null, &data));
    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_true(ipcStreamReceiveIs(stream, sent, sizeof(sent)));
  }
  unit_end();


  ipcBegin("xStreamReceive - null data pointer keeps the data");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = 0x0u;
    Byte_t sent[0x6];
    Word_t heapBefore;


    ipcStreamPattern(sent, sizeof(sent), 0x52u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, sent, sizeof(sent)));
    heapBefore = ipcHeapFree();
    unit_assert_not_ok(xStreamReceive(stream, &bytes, null));
    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_true(ipcStreamReceiveIs(stream, sent, sizeof(sent)));
  }
  unit_end();


  /* HeliOS.h xStreamReceive(): ReturnError when the heap buffer cannot be
   * allocated. The bytes must still be there afterwards. */
  ipcBegin("xStreamReceive - full heap does not lose the data");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = 0x0u;
    Byte_t *data = null;
    Byte_t sent[0x6];


    ipcStreamPattern(sent, sizeof(sent), 0x53u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, sent, sizeof(sent)));
    ipcFillHeap();
    unit_assert_true((0x0u < ipcFillBlockCount) && (IPC_FILL_CAP > ipcFillBlockCount));
    unit_assert_not_ok(xStreamReceive(stream, &bytes, &data));
    ipcReleaseHeap();
    unit_assert_true(ipcStreamReceiveIs(stream, sent, sizeof(sent)));
  }
  unit_end();


  ipcBegin("xStreamReset - discards every waiting byte");
  {
    StreamBuffer_t *stream = null;
    Byte_t old[0x9];
    Byte_t fresh[0x2];
    Base_t full = true;


    ipcStreamPattern(old, sizeof(old), 0x61u);
    ipcStreamPattern(fresh, sizeof(fresh), 0x62u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, old, sizeof(old)));
    unit_assert_ok(xStreamReset(stream));
    unit_assert_true(ipcStreamIsEmpty(stream));
    unit_assert_ok(xStreamIsFull(stream, &full));
    unit_assert_false(full);
    unit_assert_ok(ipcStreamSendAll(stream, fresh, sizeof(fresh)));
    unit_assert_true(ipcStreamReceiveIs(stream, fresh, sizeof(fresh)));
  }
  unit_end();


  /* HeliOS.h xStreamReset(): "@return ReturnOK if stream reset successfully,
   * ReturnError if reset failed due to invalid stream handle or stream not
   * found." The documented state machine example resets a stream that may be
   * empty on every pass through its idle state. */
  ipcBegin("xStreamReset - reset of an empty stream succeeds");
  {
    StreamBuffer_t *stream = null;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamReset(stream));
    unit_assert_true(ipcStreamIsEmpty(stream));
    unit_assert_ok(xStreamReset(stream));
    unit_assert_true(ipcStreamIsEmpty(stream));
  }
  unit_end();


  /* HeliOS.h xStreamReset(): "After reset, xStreamBytesAvailable() returns 0,
   * xStreamIsEmpty() returns true, and xStreamIsFull() returns false." */
  ipcBegin("xStreamReset - bytes available is zero after a reset");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamSend(stream, 0x02u));
    unit_assert_ok(xStreamReset(stream));
    unit_assert_ok(xStreamBytesAvailable(stream, &bytes));
    unit_assert_equal(bytes, 0x0u);
  }
  unit_end();


  ipcBegin("xStreamReset - full stream takes a full load after a reset");
  {
    StreamBuffer_t *stream = null;
    Byte_t first[CONFIG_STREAM_BUFFER_BYTES];
    Byte_t second[CONFIG_STREAM_BUFFER_BYTES];


    ipcStreamPattern(first, CONFIG_STREAM_BUFFER_BYTES, 0x63u);
    ipcStreamPattern(second, CONFIG_STREAM_BUFFER_BYTES, 0x64u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, first, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_ok(xStreamReset(stream));
    unit_assert_ok(ipcStreamSendAll(stream, second, CONFIG_STREAM_BUFFER_BYTES));
    unit_assert_not_ok(xStreamSend(stream, 0xEEu));
    unit_assert_true(ipcStreamReceiveIs(stream, second, CONFIG_STREAM_BUFFER_BYTES));
  }
  unit_end();


  ipcBegin("xStreamReset - leaves other streams untouched");
  {
    StreamBuffer_t *a = null;
    StreamBuffer_t *b = null;
    Byte_t dataA[0x3];
    Byte_t dataB[0x5];


    ipcStreamPattern(dataA, sizeof(dataA), 0x65u);
    ipcStreamPattern(dataB, sizeof(dataB), 0x66u);
    unit_assert_ok(xStreamCreate(&a));
    unit_assert_ok(xStreamCreate(&b));
    unit_assert_ok(ipcStreamSendAll(a, dataA, sizeof(dataA)));
    unit_assert_ok(ipcStreamSendAll(b, dataB, sizeof(dataB)));
    unit_assert_ok(xStreamReset(a));
    unit_assert_true(ipcStreamIsEmpty(a));
    unit_assert_true(ipcStreamReceiveIs(b, dataB, sizeof(dataB)));
  }
  unit_end();


  ipcBegin("xStreamDelete - frees all of the stream's kernel memory");
  {
    StreamBuffer_t *stream = null;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_true(ipcKernelFree() < before);
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamDelete(stream));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("xStreamDelete - second delete is rejected with no side effect");
  {
    StreamBuffer_t *a = null;
    StreamBuffer_t *b = null;
    Byte_t data[0x3];
    Word_t before;


    ipcStreamPattern(data, sizeof(data), 0x67u);
    unit_assert_ok(xStreamCreate(&a));
    unit_assert_ok(xStreamCreate(&b));
    unit_assert_ok(ipcStreamSendAll(b, data, sizeof(data)));
    unit_assert_ok(xStreamDelete(a));
    before = ipcKernelFree();
    unit_assert_not_ok(xStreamDelete(a));
    unit_assert_equal(ipcKernelFree(), before);
    unit_assert_true(ipcStreamReceiveIs(b, data, sizeof(data)));
  }
  unit_end();


  /* HeliOS.h xStreamDelete(): using a deleted stream results in
   * ReturnError. Each stream held bytes when it was deleted. */
  ipcBegin("xStreamSend - rejects a deleted stream");
  {
    StreamBuffer_t *stream = null;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamDelete(stream));
    unit_assert_not_ok(xStreamSend(stream, 0x02u));
  }
  unit_end();


  ipcBegin("xStreamReceive - rejects a deleted stream");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = IPC_SENTINEL;
    Byte_t *data = null;
    Word_t heapBefore;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamDelete(stream));
    heapBefore = ipcHeapFree();
    unit_assert_not_ok(xStreamReceive(stream, &bytes, &data));
    unit_assert_equal(ipcHeapFree(), heapBefore);
    unit_assert_equal(bytes, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xStreamBytesAvailable - rejects a deleted stream");
  {
    StreamBuffer_t *stream = null;
    HalfWord_t bytes = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamDelete(stream));
    unit_assert_not_ok(xStreamBytesAvailable(stream, &bytes));
    unit_assert_equal(bytes, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xStreamReset - rejects a deleted stream");
  {
    StreamBuffer_t *stream = null;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamDelete(stream));
    unit_assert_not_ok(xStreamReset(stream));
  }
  unit_end();


  ipcBegin("xStreamIsEmpty - rejects a deleted stream");
  {
    StreamBuffer_t *stream = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamDelete(stream));
    unit_assert_not_ok(xStreamIsEmpty(stream, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xStreamIsFull - rejects a deleted stream");
  {
    StreamBuffer_t *stream = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(xStreamSend(stream, 0x01u));
    unit_assert_ok(xStreamDelete(stream));
    unit_assert_not_ok(xStreamIsFull(stream, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();
}


/* ============================================================================
 * HANDLES OF THE WRONG KIND
 *
 * HeliOS.h requires each handle to be a valid object created by the matching
 * x<Object>Create() and documents ReturnError for an invalid handle. A timer
 * is not a queue and a heap block is not a stream: the syscall must reject
 * them and must not write to them. Only combinations that do not crash the
 * test binary are here; the others are in ipcKnownCrashTests().
 * ============================================================================
 */
static void ipcWrongKindTests(void) {
  unit_print("--- IPC contract: handles of the wrong kind ---");


  ipcBegin("xQueueLockQueue - rejects a timer handle");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;
    Base_t active = true;


    unit_assert_ok(xTimerCreate(&timer, 0x1234u));
    unit_assert_not_ok(xQueueLockQueue((Queue_t *) timer));
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x1234u);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_false(active);
  }
  unit_end();


  ipcBegin("xQueueGetLength - rejects a stream handle");
  {
    StreamBuffer_t *stream = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_not_ok(xQueueGetLength((Queue_t *) stream, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xQueueIsQueueEmpty - rejects a stream handle");
  {
    StreamBuffer_t *stream = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_not_ok(xQueueIsQueueEmpty((Queue_t *) stream, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xQueueDelete - rejects a stream handle");
  {
    StreamBuffer_t *stream = null;
    static const Byte_t data[] = {
      0x01u, 0x02u, 0x03u
    };


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_not_ok(xQueueDelete((Queue_t *) stream));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xQueueLockQueue - rejects a stream handle");
  {
    StreamBuffer_t *stream = null;
    static const Byte_t data[] = {
      0x10u, 0x20u, 0x00u, 0x40u
    };


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_not_ok(xQueueLockQueue((Queue_t *) stream));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xTimerGetPeriod - rejects a queue handle");
  {
    Queue_t *queue = null;
    Ticks_t period = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_not_ok(xTimerGetPeriod((Timer_t *) queue, &period));
    unit_assert_equal(period, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xTimerIsTimerActive - rejects a queue handle");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_not_ok(xTimerIsTimerActive((Timer_t *) queue, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xTimerDelete - rejects a queue handle");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x01u));
    unit_assert_not_ok(xTimerDelete((Timer_t *) queue));
    unit_assert_equal(ipcLength(queue), 0x1u);
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x01u));
  }
  unit_end();


  ipcBegin("xTimerChangePeriod - rejects a stream handle");
  {
    StreamBuffer_t *stream = null;
    Byte_t data[0xC];


    ipcStreamPattern(data, sizeof(data), 0x71u);
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_not_ok(xTimerChangePeriod((Timer_t *) stream, 0x01020304u));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xTimerStart - rejects a stream handle");
  {
    StreamBuffer_t *stream = null;
    static const Byte_t data[] = {
      0x01u, 0x02u, 0x03u, 0x00u, 0x00u, 0x00u, 0x00u, 0x08u,
      0x09u, 0x0Au, 0x0Bu, 0x0Cu, 0x0Du, 0x0Eu, 0x0Fu, 0x10u
    };


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_not_ok(xTimerStart((Timer_t *) stream));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xTimerDelete - rejects a stream handle");
  {
    StreamBuffer_t *stream = null;
    static const Byte_t data[] = {
      0x01u, 0x02u
    };


    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_not_ok(xTimerDelete((Timer_t *) stream));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
  }
  unit_end();


  ipcBegin("xStreamDelete - rejects a timer handle");
  {
    Timer_t *timer = null;
    Ticks_t period = 0x0u;


    unit_assert_ok(xTimerCreate(&timer, 0x1234u));
    unit_assert_not_ok(xStreamDelete((StreamBuffer_t *) timer));
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x1234u);
  }
  unit_end();


  ipcBegin("xStreamDelete - rejects a queue handle");
  {
    Queue_t *queue = null;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_not_ok(xStreamDelete((StreamBuffer_t *) queue));
    unit_assert_ok(ipcSend(queue, 0x2u, 0x01u));
    unit_assert_true(ipcReceiveIs(queue, 0x2u, 0x01u));
  }
  unit_end();


  ipcBegin("xStreamIsEmpty - rejects a timer handle");
  {
    Timer_t *timer = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xTimerCreate(&timer, 0x1234u));
    unit_assert_not_ok(xStreamIsEmpty((StreamBuffer_t *) timer, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xStreamIsFull - rejects a queue handle");
  {
    Queue_t *queue = null;
    Base_t res = IPC_SENTINEL;


    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_not_ok(xStreamIsFull((StreamBuffer_t *) queue, &res));
    unit_assert_equal(res, IPC_SENTINEL);
  }
  unit_end();


  ipcBegin("xQueueLockQueue - rejects heap memory from xMemAlloc");
  {
    Byte_t *buf = ipcForeignBuffer();
    Byte_t copy[IPC_FOREIGN_BYTES];


    unit_assert_not_null(buf);

    if(null != buf) {
      memcpy(copy, buf, IPC_FOREIGN_BYTES);
      unit_assert_not_ok(xQueueLockQueue((Queue_t *) buf));
      unit_assert_equal(memcmp(buf, copy, IPC_FOREIGN_BYTES), 0x0);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xQueueIsQueueEmpty - rejects heap memory from xMemAlloc");
  {
    Byte_t *buf = ipcForeignBuffer();
    Base_t res = IPC_SENTINEL;


    unit_assert_not_null(buf);

    if(null != buf) {
      unit_assert_not_ok(xQueueIsQueueEmpty((Queue_t *) buf, &res));
      unit_assert_equal(res, IPC_SENTINEL);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xQueueDelete - rejects heap memory and does not modify it");
  {
    Byte_t *buf = ipcForeignBuffer();
    Byte_t copy[IPC_FOREIGN_BYTES];


    unit_assert_not_null(buf);

    if(null != buf) {
      memcpy(copy, buf, IPC_FOREIGN_BYTES);
      unit_assert_not_ok(xQueueDelete((Queue_t *) buf));
      unit_assert_equal(memcmp(buf, copy, IPC_FOREIGN_BYTES), 0x0);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xTimerStart - rejects heap memory from xMemAlloc");
  {
    Byte_t *buf = ipcForeignBuffer();
    Byte_t copy[IPC_FOREIGN_BYTES];


    unit_assert_not_null(buf);

    if(null != buf) {
      memcpy(copy, buf, IPC_FOREIGN_BYTES);
      unit_assert_not_ok(xTimerStart((Timer_t *) buf));
      unit_assert_equal(memcmp(buf, copy, IPC_FOREIGN_BYTES), 0x0);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xTimerIsTimerActive - rejects heap memory from xMemAlloc");
  {
    Byte_t *buf = ipcForeignBuffer();
    Base_t res = IPC_SENTINEL;


    unit_assert_not_null(buf);

    if(null != buf) {
      unit_assert_not_ok(xTimerIsTimerActive((Timer_t *) buf, &res));
      unit_assert_equal(res, IPC_SENTINEL);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xTimerDelete - rejects heap memory and does not modify it");
  {
    Byte_t *buf = ipcForeignBuffer();
    Byte_t copy[IPC_FOREIGN_BYTES];


    unit_assert_not_null(buf);

    if(null != buf) {
      memcpy(copy, buf, IPC_FOREIGN_BYTES);
      unit_assert_not_ok(xTimerDelete((Timer_t *) buf));
      unit_assert_equal(memcmp(buf, copy, IPC_FOREIGN_BYTES), 0x0);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xStreamSend - rejects heap memory from xMemAlloc");
  {
    Byte_t *buf = ipcForeignBuffer();
    Byte_t copy[IPC_FOREIGN_BYTES];


    unit_assert_not_null(buf);

    if(null != buf) {
      memcpy(copy, buf, IPC_FOREIGN_BYTES);
      unit_assert_not_ok(xStreamSend((StreamBuffer_t *) buf, 0x42u));
      unit_assert_equal(memcmp(buf, copy, IPC_FOREIGN_BYTES), 0x0);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xStreamIsEmpty - rejects heap memory from xMemAlloc");
  {
    Byte_t *buf = ipcForeignBuffer();
    Base_t res = IPC_SENTINEL;


    unit_assert_not_null(buf);

    if(null != buf) {
      unit_assert_not_ok(xStreamIsEmpty((StreamBuffer_t *) buf, &res));
      unit_assert_equal(res, IPC_SENTINEL);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  ipcBegin("xStreamDelete - rejects heap memory and does not modify it");
  {
    Byte_t *buf = ipcForeignBuffer();
    Byte_t copy[IPC_FOREIGN_BYTES];


    unit_assert_not_null(buf);

    if(null != buf) {
      memcpy(copy, buf, IPC_FOREIGN_BYTES);
      unit_assert_not_ok(xStreamDelete((StreamBuffer_t *) buf));
      unit_assert_equal(memcmp(buf, copy, IPC_FOREIGN_BYTES), 0x0);
      unit_assert_ok(xMemFree(buf));
    }
  }
  unit_end();


  /* A received QueueMessage_t is a heap object handed out by the kernel. */
  ipcBegin("xQueueLockQueue - rejects a received QueueMessage_t");
  {
    Queue_t *queue = null;
    QueueMessage_t *message = null;
    QueueMessage_t copy;
    Byte_t value[CONFIG_MESSAGE_VALUE_BYTES];


    /* A whole CONFIG_MESSAGE_VALUE_BYTES buffer, so that this test does not
     * also trip the xQueueSend() over-read covered above */
    memset(value, 0x0, sizeof(value));
    value[0] = 0x01u;
    value[2] = 0x03u;
    value[3] = 0x04u;
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xQueueSend(queue, 0x4u, value));
    unit_assert_ok(xQueueReceive(queue, &message));
    unit_assert_not_null(message);

    if(null != message) {
      memcpy(&copy, message, sizeof(QueueMessage_t));
      unit_assert_not_ok(xQueueLockQueue((Queue_t *) message));
      unit_assert_equal(memcmp(message, &copy, sizeof(QueueMessage_t)), 0x0);
      unit_assert_ok(xMemFree(message));
    }
  }
  unit_end();


  /* A MemoryRegionStats_t is a heap object handed out by the kernel. */
  ipcBegin("xTimerChangePeriod - rejects a MemoryRegionStats_t");
  {
    MemoryRegionStats_t *stats = null;
    MemoryRegionStats_t copy;


    unit_assert_ok(xMemGetKernelStats(&stats));
    unit_assert_not_null(stats);

    if(null != stats) {
      memcpy(&copy, stats, sizeof(MemoryRegionStats_t));
      unit_assert_not_ok(xTimerChangePeriod((Timer_t *) stats, 0x77u));
      unit_assert_equal(memcmp(stats, &copy, sizeof(MemoryRegionStats_t)), 0x0);
      unit_assert_ok(xMemFree(stats));
    }
  }
  unit_end();
}


/* ============================================================================
 * INTERLEAVING: MANY OBJECTS CREATED AND DELETED IN MIXED ORDER
 * ============================================================================
 */
static void ipcInterleaveTests(void) {
  unit_print("--- IPC contract: interleaving ---");


  ipcBegin("Queues - many queues keep their own contents through deletes");
  {
    Queue_t *queues[0xA];
    Word_t heads[0xA];
    Word_t counts[0xA];
    Base_t deleted[0xA];
    static const Base_t order[] = {
      0x3u, 0x7u, 0x0u, 0x9u
    };
    Word_t q;
    Word_t round;
    Word_t j;
    Word_t bad = 0x0u;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);

    for(q = 0x0u; q < 0xAu; q++) {
      queues[q] = null;
      heads[q] = 0x0u;
      counts[q] = 0x0u;
      deleted[q] = false;

      if(ERROR(xQueueCreate(&queues[q], (Base_t) (CONFIG_QUEUE_MINIMUM_LIMIT + q)))) {
        bad++;
      }
    }

    /* Round-robin sends, so every queue's messages are interleaved in kernel
     * memory with every other queue's */
    for(round = 0x0u; round < CONFIG_QUEUE_MINIMUM_LIMIT; round++) {
      for(q = 0x0u; q < 0xAu; q++) {
        if(ERROR(ipcSend(queues[q], (Base_t) (0x1u + ((q + round) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((q * 0x10u) + round)))) {
          bad++;
        }

        counts[q]++;
      }
    }

    for(j = 0x0u; j < (sizeof(order) / sizeof(order[0])); j++) {
      if(ERROR(xQueueDelete(queues[order[j]]))) {
        bad++;
      }

      deleted[order[j]] = true;

      /* Every surviving queue gives up its oldest message and takes a new
       * one */
      for(q = 0x0u; q < 0xAu; q++) {
        if(!deleted[q]) {
          if(!ipcReceiveIs(queues[q], (Base_t) (0x1u + ((q + heads[q]) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((q * 0x10u) + heads[q]))) {
            bad++;
          }

          heads[q]++;

          if(ERROR(ipcSend(queues[q], (Base_t) (0x1u + ((q + counts[q]) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((q * 0x10u) + counts[q])))) {
            bad++;
          }

          counts[q]++;
        }
      }
    }

    for(q = 0x0u; q < 0xAu; q++) {
      if(!deleted[q]) {
        while(heads[q] < counts[q]) {
          if(!ipcReceiveIs(queues[q], (Base_t) (0x1u + ((q + heads[q]) % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) ((q * 0x10u) + heads[q]))) {
            bad++;
          }

          heads[q]++;
        }

        if((0x0u != ipcLength(queues[q])) || ERROR(xQueueDelete(queues[q]))) {
          bad++;
        }
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("Streams - many streams keep their own bytes through deletes");
  {
    StreamBuffer_t *streams[0x8];
    Byte_t expect[0x8][CONFIG_STREAM_BUFFER_BYTES];
    HalfWord_t lengths[0x8];
    Base_t deleted[0x8];
    static const Base_t order[] = {
      0x6u, 0x1u, 0x4u
    };
    Word_t s;
    Word_t round;
    Word_t j;
    Word_t bad = 0x0u;
    Word_t before = ipcKernelFree();


    unit_assert_not_equal(before, 0x0u);

    for(s = 0x0u; s < 0x8u; s++) {
      streams[s] = null;
      lengths[s] = 0x0u;
      deleted[s] = false;

      if(ERROR(xStreamCreate(&streams[s]))) {
        bad++;
      }
    }

    for(round = 0x0u; round < 0x6u; round++) {
      for(s = 0x0u; s < 0x8u; s++) {
        expect[s][lengths[s]] = (Byte_t) ((s * 0x20u) + round);

        if(ERROR(xStreamSend(streams[s], expect[s][lengths[s]]))) {
          bad++;
        }

        lengths[s]++;
      }
    }

    for(j = 0x0u; j < (sizeof(order) / sizeof(order[0])); j++) {
      if(ERROR(xStreamDelete(streams[order[j]]))) {
        bad++;
      }

      deleted[order[j]] = true;

      for(s = 0x0u; s < 0x8u; s++) {
        if(!deleted[s]) {
          expect[s][lengths[s]] = (Byte_t) (0xF0u + j);

          if(ERROR(xStreamSend(streams[s], expect[s][lengths[s]]))) {
            bad++;
          }

          lengths[s]++;
        }
      }
    }

    for(s = 0x0u; s < 0x8u; s++) {
      if(!deleted[s]) {
        if(!ipcStreamReceiveIs(streams[s], expect[s], lengths[s]) || !ipcStreamIsEmpty(streams[s]) || ERROR(xStreamDelete(streams[s]))) {
          bad++;
        }
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();


  ipcBegin("Queues - mixed create and delete leaves no memory leak");
  {
    Queue_t *slots[0x8];
    Word_t rng = 0x5EEDu;
    Word_t step;
    Word_t slot;
    Word_t n;
    Word_t bad = 0x0u;
    Word_t kernelBefore = ipcKernelFree();
    Word_t heapBefore = ipcHeapFree();
    QueueMessage_t *message = null;


    unit_assert_not_equal(kernelBefore, 0x0u);
    unit_assert_not_equal(heapBefore, 0x0u);

    for(slot = 0x0u; slot < 0x8u; slot++) {
      slots[slot] = null;
    }

    for(step = 0x0u; step < 0x12Cu; step++) {
      slot = ipcRand(&rng) % 0x8u;

      if(null == slots[slot]) {
        if(ERROR(xQueueCreate(&slots[slot], CONFIG_QUEUE_MINIMUM_LIMIT))) {
          bad++;
          slots[slot] = null;
          continue;
        }

        for(n = ipcRand(&rng) % (CONFIG_QUEUE_MINIMUM_LIMIT + 0x1u); n > 0x0u; n--) {
          if(ERROR(ipcSend(slots[slot], (Base_t) (0x1u + (n % CONFIG_MESSAGE_VALUE_BYTES)), (Byte_t) step))) {
            bad++;
          }
        }
      } else if(0x0u == (ipcRand(&rng) % 0x3u)) {
        if(ERROR(xQueueDelete(slots[slot]))) {
          bad++;
        }

        slots[slot] = null;
      } else {
        message = null;

        if(OK(xQueueReceive(slots[slot], &message)) && (null != message)) {
          xMemFree(message);
        }

        ipcSend(slots[slot], 0x1u, (Byte_t) step);
      }
    }

    for(slot = 0x0u; slot < 0x8u; slot++) {
      if((null != slots[slot]) && ERROR(xQueueDelete(slots[slot]))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), kernelBefore);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("Streams - mixed create and delete leaves no memory leak");
  {
    StreamBuffer_t *slots[0x8];
    Word_t rng = 0xC0FFEEu;
    Word_t step;
    Word_t slot;
    Word_t bad = 0x0u;
    Word_t kernelBefore = ipcKernelFree();
    Word_t heapBefore = ipcHeapFree();
    HalfWord_t bytes;
    Byte_t *data;


    unit_assert_not_equal(kernelBefore, 0x0u);
    unit_assert_not_equal(heapBefore, 0x0u);

    for(slot = 0x0u; slot < 0x8u; slot++) {
      slots[slot] = null;
    }

    for(step = 0x0u; step < 0x12Cu; step++) {
      slot = ipcRand(&rng) % 0x8u;

      if(null == slots[slot]) {
        if(ERROR(xStreamCreate(&slots[slot]))) {
          bad++;
          slots[slot] = null;
          continue;
        }

        xStreamSend(slots[slot], (Byte_t) step);
      } else if(0x0u == (ipcRand(&rng) % 0x3u)) {
        if(ERROR(xStreamDelete(slots[slot]))) {
          bad++;
        }

        slots[slot] = null;
      } else if(0x0u == (ipcRand(&rng) % 0x2u)) {
        bytes = 0x0u;
        data = null;

        if(OK(xStreamReceive(slots[slot], &bytes, &data)) && (null != data) && (0x0u < bytes)) {
          xMemFree(data);
        }
      } else {
        xStreamSend(slots[slot], (Byte_t) step);
      }
    }

    for(slot = 0x0u; slot < 0x8u; slot++) {
      if((null != slots[slot]) && ERROR(xStreamDelete(slots[slot]))) {
        bad++;
      }
    }

    unit_assert_equal(bad, 0x0u);
    unit_assert_equal(ipcKernelFree(), kernelBefore);
    unit_assert_equal(ipcHeapFree(), heapBefore);
  }
  unit_end();


  ipcBegin("IPC objects - queues, streams and timers do not interfere");
  {
    Queue_t *queue = null;
    StreamBuffer_t *stream = null;
    Timer_t *timer = null;
    Queue_t *queue2 = null;
    StreamBuffer_t *stream2 = null;
    Timer_t *timer2 = null;
    Byte_t data[0x5];
    Ticks_t period = 0x0u;
    Base_t active = false;
    Word_t before = ipcKernelFree();


    ipcStreamPattern(data, sizeof(data), 0x7Au);
    unit_assert_not_equal(before, 0x0u);
    unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(xTimerCreate(&timer, 0x2222u));
    unit_assert_ok(xStreamCreate(&stream));
    unit_assert_ok(ipcSend(queue, 0x3u, 0x01u));
    unit_assert_ok(xQueueCreate(&queue2, CONFIG_QUEUE_MINIMUM_LIMIT));
    unit_assert_ok(ipcStreamSendAll(stream, data, sizeof(data)));
    unit_assert_ok(xTimerCreate(&timer2, 0x3333u));
    unit_assert_ok(ipcSend(queue, 0x4u, 0x02u));
    unit_assert_ok(xStreamCreate(&stream2));
    unit_assert_ok(xTimerStart(timer));
    unit_assert_ok(ipcSend(queue2, 0x5u, 0x03u));
    unit_assert_ok(xTimerDelete(timer2));
    unit_assert_ok(xStreamDelete(stream2));
    unit_assert_ok(xQueueDelete(queue2));
    unit_assert_true(ipcReceiveIs(queue, 0x3u, 0x01u));
    unit_assert_true(ipcReceiveIs(queue, 0x4u, 0x02u));
    unit_assert_true(ipcStreamReceiveIs(stream, data, sizeof(data)));
    unit_assert_ok(xTimerGetPeriod(timer, &period));
    unit_assert_equal(period, 0x2222u);
    unit_assert_ok(xTimerIsTimerActive(timer, &active));
    unit_assert_true(active);
    unit_assert_ok(xStreamDelete(stream));
    unit_assert_ok(xTimerDelete(timer));
    unit_assert_ok(xQueueDelete(queue));
    unit_assert_equal(ipcKernelFree(), before);
  }
  unit_end();
}


#if defined(CONTRACT_KNOWN_CRASHES)


  /* ============================================================================
   * KNOWN CRASHES
   *
   * Each of these takes the test binary down (SIGSEGV) because the syscall
   * accepts a handle of the wrong kind and follows pointers out of it. They
   * are kept so that the defect stays visible; build with
   * -DCONTRACT_KNOWN_CRASHES to run them.
   * ============================================================================
   */
  static void ipcKnownCrashTests(void) {
    unit_print("--- IPC contract: known crashes ---");


    ipcBegin("xQueueGetLength - rejects a timer handle");
    {
      Timer_t *timer = null;
      Base_t res = IPC_SENTINEL;


      unit_assert_ok(xTimerCreate(&timer, 0x1234u));
      unit_assert_not_ok(xQueueGetLength((Queue_t *) timer, &res));
      unit_assert_equal(res, IPC_SENTINEL);
    }
    unit_end();


    ipcBegin("xQueueSend - rejects a timer handle");
    {
      Timer_t *timer = null;


      unit_assert_ok(xTimerCreate(&timer, 0x1234u));
      unit_assert_not_ok(ipcSend((Queue_t *) timer, 0x1u, 0x01u));
    }
    unit_end();


    ipcBegin("xQueueReceive - rejects a timer handle");
    {
      Timer_t *timer = null;
      QueueMessage_t *message = null;


      unit_assert_ok(xTimerCreate(&timer, 0x1234u));
      unit_assert_not_ok(xQueueReceive((Queue_t *) timer, &message));
    }
    unit_end();


    ipcBegin("xQueueDelete - rejects a timer handle");
    {
      Timer_t *timer = null;
      Ticks_t period = 0x0u;


      unit_assert_ok(xTimerCreate(&timer, 0x1234u));
      unit_assert_not_ok(xQueueDelete((Queue_t *) timer));
      unit_assert_ok(xTimerGetPeriod(timer, &period));
      unit_assert_equal(period, 0x1234u);
    }
    unit_end();


    ipcBegin("xTimerStart - rejects a queue handle, queue still works");
    {
      Queue_t *queue = null;


      unit_assert_ok(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT));
      unit_assert_not_ok(xTimerStart((Timer_t *) queue));
      unit_assert_equal(ipcLength(queue), 0x0u);
      unit_assert_ok(ipcSend(queue, 0x1u, 0x01u));
      unit_assert_true(ipcReceiveIs(queue, 0x1u, 0x01u));
    }
    unit_end();
  }


#endif /* if defined(CONTRACT_KNOWN_CRASHES) */
