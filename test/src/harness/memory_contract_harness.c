/*UNCRUSTIFY-OFF*/
/**
 * @file memory_contract_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for the memory and system syscalls
 *
 * Every expected value in this file comes from the documented contract of the
 * syscall under test (its comment in HeliOS.h, plus config.h and README.md)
 * or from the evident design intent, never from what the kernel happens to
 * do. A test that fails here means the kernel and its contract disagree.
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "memory_contract_harness.h"
#include "test.h"
#include <stdio.h>
#include <string.h>

#if defined(__unix__) || defined(__APPLE__)
  #define MC_HAVE_POSIX_PROCESS
  #include <sys/types.h>
  #include <sys/wait.h>
  #include <fcntl.h>
  #include <signal.h>
  #include <time.h>
  #include <unistd.h>
#endif /* if defined(__unix__) || defined(__APPLE__) */


/* Geometry of a memory region, from config.h and mem.h. A region is
 * CONFIG_MEMORY_REGION_SIZE bytes and every block in it, free or in use,
 * starts with a header of ALIGNED_HEADER_SIZE bytes. */
#define MC_ALIGNMENT ((Size_t) CONFIG_MEMORY_ALIGNMENT)
#define MC_HEADER ((Size_t) ALIGNED_HEADER_SIZE)
#define MC_MINBLOCK ((Size_t) CONFIG_MEMORY_MINIMUM_BLOCK_SIZE)
#define MC_REGION ((Size_t) CONFIG_MEMORY_REGION_SIZE)
#define MC_ALIGNUP(x_) ((Size_t) __AlignUp__((Size_t) (x_), MC_ALIGNMENT))
#define MC_IS_ALIGNED(p_) (0x0u == (((Size_t) (p_)) % MC_ALIGNMENT))
#define MC_STATS_BYTES MC_ALIGNUP(sizeof(MemoryRegionStats_t))
#define MC_SIZE_MAX ((Size_t) -1)
#define MC_MAX_BLOCKS ((CONFIG_MEMORY_REGION_SIZE / (CONFIG_MEMORY_ALIGNMENT + ALIGNED_HEADER_SIZE)) + 0x2u)
/* Sizes used to build heap layouts */
#define MC_SPACER 0x30u
#define MC_HOLE1 0x40u
#define MC_HOLE2 0x80u
#define MC_HOLE3 0x100u
#define MC_MERGE_BLOCK 0x40u
#define MC_LAYOUT_MAX 0x10u
/* Fixture blocks */
#define MC_W1_BYTES 0x28u
#define MC_W2_BYTES 0xC8u
#define MC_W3_BYTES 0x18u
#define MC_GAP_BYTES 0x80u
/* Randomized churn */
#define MC_CHURN_SLOTS 0x40u
#define MC_CHURN_OPS 0xFA0u
/* Counter overflow check: more than a 16-bit counter can hold */
#define MC_COUNTER_LOOPS 0x10010ul
/* Low-water mark checks */
#define MC_LOW_WATER_CASES 0x15u
/* Child process limits */
#define MC_ISO_TIMEOUT_MS 2000ul
#define MC_HALT_WAIT_MS 200ul
#define MC_ISO_EXITED 0x0
#define MC_ISO_SIGNALED 0x1
#define MC_ISO_TIMEOUT 0x2
#define MC_ISO_UNAVAILABLE 0x3
#define MC_CAPTURE_BYTES 0x1000u
#define MC_OVERRUN_BYTES 0x40u
/* Every block of the fixture and of the randomized churn is filled with a
 * pattern that depends on a per-block seed, so two blocks never hold the same
 * bytes at the same offset and any overlap or stray write shows up. */
#define MC_PATTERN(seed_, i_) ((Byte_t) ((seed_) + (Byte_t) ((i_) * 0x1Fu)))


typedef struct McSnap_s {
  Base_t ok;
  Size_t used;
  MemoryRegionStats_t heap;
  MemoryRegionStats_t kernel;
} McSnap_t;
typedef struct McFixture_s {
  Byte_t *w1;
  Byte_t *w2;
  Byte_t *w3;
  Task_t *task;
  Queue_t *queue;
  McSnap_t snap;
} McFixture_t;
typedef struct McChurn_s {
  Byte_t *ptr[MC_CHURN_SLOTS];
  Size_t size[MC_CHURN_SLOTS];
  Byte_t seed[MC_CHURN_SLOTS];
  Size_t live;
  Word_t corrupt;
  Word_t misaligned;
  Word_t outside;
  Word_t overlaps;
  Word_t inconsistent;
  Word_t freeErrors;
  Word_t statsErrors;
  Word_t allocations;
} McChurn_t;


static Byte_t *mc_ptrs[MC_MAX_BLOCKS];
static Size_t mc_sizes[MC_MAX_BLOCKS];
static Queue_t *mc_queues[MC_MAX_BLOCKS];
static Byte_t *mc_layout_ptr[MC_LAYOUT_MAX];
static Size_t mc_layout_size[MC_LAYOUT_MAX];
static Byte_t mc_static_buffer[0x40];
static McChurn_t mc_churn_state;
static Word_t mc_rng_state = 0x0u;
static const Size_t mc_exhaust_sizes[] = {
  0x1u, CONFIG_MEMORY_ALIGNMENT, CONFIG_MEMORY_MINIMUM_BLOCK_SIZE, 0x64u, 0x3E8u, CONFIG_MEMORY_REGION_SIZE / 0x4u, CONFIG_MEMORY_REGION_SIZE / 0x3u
};
static const char *mc_exhaust_names[] = {
  "xMemAlloc - exhaustion point for 1-byte blocks", "xMemAlloc - exhaustion point for alignment-sized blocks",
  "xMemAlloc - exhaustion point for minimum-sized blocks", "xMemAlloc - exhaustion point for 100-byte blocks",
  "xMemAlloc - exhaustion point for 1000-byte blocks", "xMemAlloc - exhaustion point for quarter-region blocks",
  "xMemAlloc - exhaustion point for third-region blocks"
};
static const char *mc_low_water_names[MC_LOW_WATER_CASES] = {
  "Low-water mark <= free after xSystemInit", "Low-water mark <= free after a splitting xMemAlloc",
  "Low-water mark <= free after a whole-block xMemAlloc", "Low-water mark <= free after xMemFree",
  "Low-water mark <= free after xMemFreeAll", "Low-water mark <= free after xSystemGetSystemInfo",
  "Low-water mark <= free after the first xTaskCreate", "Low-water mark <= free after four xTaskCreate calls",
  "Low-water mark <= free after xTaskDelete", "Low-water mark <= free after xQueueCreate", "Low-water mark <= free after xQueueSend",
  "Low-water mark <= free after xQueueReceive", "Low-water mark <= free after xTimerCreate", "Low-water mark <= free after xStreamCreate",
  "Low-water mark <= free after xStreamReceive", "Low-water mark <= free after xTaskGetName", "Low-water mark <= free after xTaskGetTaskInfo",
  "Low-water mark <= free after xTaskGetAllTaskInfo", "Low-water mark <= free after xTaskGetTaskRunTimeStats",
  "Low-water mark <= free after xTaskGetAllRunTimeStats", "Low-water mark <= free after xTaskNotifyTake"
};


/*
 * ============================================================================
 * HELPERS
 * ============================================================================
 */
static void mc_task(Task_t *task_, TaskParm_t *parm_) {
  (void) task_;
  (void) parm_;

  return;
}


/* Puts the kernel in the state of a freshly booted system: everything is
 * cleared by reset() and then xSystemInit() is called exactly once. */
static Base_t mc_fresh(void) {
  reset();

  return(OK(xSystemInit()) ? true : false);
}


static Byte_t *mc_alloc(const Size_t size_) {
  volatile Addr_t *addr = null;


  if(OK(xMemAlloc(&addr, size_))) {
    return((Byte_t *) addr);
  }

  return(null);
}


static void mc_fill(Byte_t *p_, const Size_t size_, const Byte_t seed_) {
  Size_t i = 0x0u;


  for(i = 0x0u; i < size_; i++) {
    p_[i] = MC_PATTERN(seed_, i);
  }

  return;
}


static Base_t mc_check(const Byte_t *p_, const Size_t size_, const Byte_t seed_) {
  Size_t i = 0x0u;


  if(null == p_) {
    return(false);
  }

  for(i = 0x0u; i < size_; i++) {
    if(MC_PATTERN(seed_, i) != p_[i]) {
      return(false);
    }
  }

  return(true);
}


static Base_t mc_all_bytes(const Byte_t *p_, const Size_t size_, const Byte_t value_) {
  Size_t i = 0x0u;


  if(null == p_) {
    return(false);
  }

  for(i = 0x0u; i < size_; i++) {
    if(value_ != p_[i]) {
      return(false);
    }
  }

  return(true);
}


/* True if [a_, a_ + aSize_) and [b_, b_ + bSize_) share a byte */
static Base_t mc_overlap(const Byte_t *a_, const Size_t aSize_, const Byte_t *b_, const Size_t bSize_) {
  if((a_ + aSize_ <= b_) || (b_ + bSize_ <= a_)) {
    return(false);
  }

  return(true);
}


/* True if the block [p_, p_ + size_) lies inside the region that starts at
 * base_, after the region's first block header. */
static Base_t mc_in_region(const Byte_t *base_, const Byte_t *p_, const Size_t size_) {
  if((null == base_) || (null == p_)) {
    return(false);
  }

  if((p_ >= base_ + MC_HEADER) && (p_ + size_ <= base_ + MC_REGION)) {
    return(true);
  }

  return(false);
}


static Word_t mc_rand(void) {
  mc_rng_state = (mc_rng_state * 0x41C64E6Du) + 0x3039u;

  return((mc_rng_state >> 0x10u) & 0x7FFFu);
}


static void mc_name(Byte_t *name_, const Byte_t index_) {
  Size_t i = 0x0u;


  for(i = 0x0u; i < CONFIG_TASK_NAME_BYTES; i++) {
    name_[i] = 0x0u;
  }

  name_[0] = (Byte_t) ('A' + index_);

  return;
}


static Base_t mc_create_task(Task_t **task_, const Byte_t index_) {
  Byte_t name[CONFIG_TASK_NAME_BYTES];


  mc_name(name, index_);
  *task_ = null;

  return(OK(xTaskCreate(task_, name, mc_task, null)) ? true : false);
}


/* Copies the heap statistics and frees the structure the syscall returned.
 * The copy describes the heap while that structure was still allocated. */
static Base_t mc_heap_stats(MemoryRegionStats_t *out_) {
  MemoryRegionStats_t *stats = null;


  if(OK(xMemGetHeapStats(&stats)) && (null != stats)) {
    *out_ = *stats;

    if(OK(xMemFree(stats))) {
      return(true);
    }
  }

  return(false);
}


static Base_t mc_kernel_stats(MemoryRegionStats_t *out_) {
  MemoryRegionStats_t *stats = null;


  if(OK(xMemGetKernelStats(&stats)) && (null != stats)) {
    *out_ = *stats;

    if(OK(xMemFree(stats))) {
      return(true);
    }
  }

  return(false);
}


static Base_t mc_stats_equal(const MemoryRegionStats_t *a_, const MemoryRegionStats_t *b_) {
  return((a_->availableSpaceInBytes == b_->availableSpaceInBytes) && (a_->largestFreeEntryInBytes == b_->largestFreeEntryInBytes) &&
    (a_->smallestFreeEntryInBytes == b_->smallestFreeEntryInBytes) && (a_->numberOfFreeBlocks == b_->numberOfFreeBlocks) &&
    (a_->minimumEverFreeBytesRemaining == b_->minimumEverFreeBytesRemaining) && (a_->successfulAllocations == b_->successfulAllocations) &&
    (a_->successfulFrees == b_->successfulFrees));
}


/* Heap statistics b_ were taken after a_ with nothing in between but calls_
 * statistics calls: the layout is identical and each call added one
 * allocation and, once its result was freed, one free. */
static Base_t mc_heap_stats_unchanged(const MemoryRegionStats_t *a_, const MemoryRegionStats_t *b_, const Word_t calls_) {
  return((a_->availableSpaceInBytes == b_->availableSpaceInBytes) && (a_->largestFreeEntryInBytes == b_->largestFreeEntryInBytes) &&
    (a_->smallestFreeEntryInBytes == b_->smallestFreeEntryInBytes) && (a_->numberOfFreeBlocks == b_->numberOfFreeBlocks) &&
    (a_->minimumEverFreeBytesRemaining == b_->minimumEverFreeBytesRemaining) && (b_->successfulAllocations == a_->successfulAllocations + calls_) &&
    (b_->successfulFrees == a_->successfulFrees + calls_));
}


static void mc_snap(McSnap_t *snap_) {
  snap_->ok = false;

  if(OK(xMemGetUsed(&snap_->used)) && mc_heap_stats(&snap_->heap) && mc_kernel_stats(&snap_->kernel)) {
    snap_->ok = true;
  }

  return;
}


/* b_ was taken after a_. Each snapshot allocates and frees two heap blocks
 * (heap statistics, then kernel statistics), so two snapshots in a row
 * differ by exactly two heap allocations and two heap frees. */
static Base_t mc_snap_same(const McSnap_t *a_, const McSnap_t *b_) {
  if(!a_->ok || !b_->ok) {
    return(false);
  }

  return((a_->used == b_->used) && mc_heap_stats_unchanged(&a_->heap, &b_->heap, 0x2u) && mc_stats_equal(&a_->kernel, &b_->kernel));
}


/* A kernel with live heap blocks (with a free hole between them), a task and
 * a queue. Negative tests make a rejected call against it and then check
 * that nothing changed. */
static Base_t mc_fixture(McFixture_t *fx_) {
  Byte_t *gap = null;


  fx_->w1 = null;
  fx_->w2 = null;
  fx_->w3 = null;
  fx_->task = null;
  fx_->queue = null;
  fx_->snap.ok = false;

  if(!mc_fresh()) {
    return(false);
  }

  if(!mc_create_task(&fx_->task, 0x0u)) {
    return(false);
  }

  if(ERROR(xQueueCreate(&fx_->queue, CONFIG_QUEUE_MINIMUM_LIMIT))) {
    return(false);
  }

  fx_->w1 = mc_alloc(MC_W1_BYTES);
  gap = mc_alloc(MC_GAP_BYTES);
  fx_->w2 = mc_alloc(MC_W2_BYTES);
  fx_->w3 = mc_alloc(MC_W3_BYTES);

  if((null == fx_->w1) || (null == gap) || (null == fx_->w2) || (null == fx_->w3)) {
    return(false);
  }

  mc_fill(fx_->w1, MC_W1_BYTES, 0x11u);
  mc_fill(fx_->w2, MC_W2_BYTES, 0x22u);
  mc_fill(fx_->w3, MC_W3_BYTES, 0x33u);

  if(ERROR(xMemFree(gap))) {
    return(false);
  }

  mc_snap(&fx_->snap);

  return(fx_->snap.ok);
}


/* Compares the memory state with the fixture's last snapshot, then makes the
 * current state the new baseline. */
static Base_t mc_fixture_same(McFixture_t *fx_) {
  McSnap_t now;
  Base_t same = false;


  mc_snap(&now);
  same = mc_snap_same(&fx_->snap, &now);
  fx_->snap = now;

  return(same);
}


/* The fixture's blocks still hold their data and its kernel objects still
 * work. None of these calls allocates. */
static Base_t mc_fixture_intact(const McFixture_t *fx_) {
  Size_t size = 0x0u;
  Base_t tasks = 0x0u;
  Base_t id = 0x0u;
  Base_t length = 0xFFu;


  if(!mc_check(fx_->w1, MC_W1_BYTES, 0x11u) || !mc_check(fx_->w2, MC_W2_BYTES, 0x22u) || !mc_check(fx_->w3, MC_W3_BYTES, 0x33u)) {
    return(false);
  }

  if(ERROR(xMemGetSize(fx_->w1, &size)) || ERROR(xMemGetSize(fx_->w2, &size)) || ERROR(xMemGetSize(fx_->w3, &size))) {
    return(false);
  }

  if(ERROR(xTaskGetNumberOfTasks(&tasks)) || (0x1u != tasks) || ERROR(xTaskGetId(fx_->task, &id))) {
    return(false);
  }

  if(ERROR(xQueueGetLength(fx_->queue, &length)) || (0x0u != length)) {
    return(false);
  }

  return(true);
}


#define MC_ASSERT_UNCHANGED(fx_) \
        unit_assert_true(mc_fixture_same(fx_)); \
        unit_assert_true(mc_fixture_intact(fx_))


/* Address of the heap region: on a fresh heap the first block starts at the
 * beginning of the region. Leaves a fresh heap with one 1-byte block. */
static Byte_t *mc_heap_base(void) {
  Byte_t *p = null;


  if(!mc_fresh()) {
    return(null);
  }

  p = mc_alloc(0x1u);

  if(null == p) {
    return(null);
  }

  return(p - MC_HEADER);
}


/* Address of the kernel region, found the same way with a queue. Leaves a
 * fresh system with one queue. */
static Byte_t *mc_kernel_base(void) {
  Queue_t *queue = null;


  if(!mc_fresh()) {
    return(null);
  }

  if(ERROR(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT)) || (null == queue)) {
    return(null);
  }

  return(((Byte_t *) queue) - MC_HEADER);
}


/* Allocates blocks of size_ on the current heap until an allocation fails */
static Size_t mc_fill_heap(const Size_t size_) {
  Size_t n = 0x0u;
  Byte_t *p = null;


  while(n < MC_MAX_BLOCKS) {
    p = mc_alloc(size_);

    if(null == p) {
      break;
    }

    mc_ptrs[n] = p;
    mc_sizes[n] = size_;
    n++;
  }

  return(n);
}


/* The number of blocks of size_ that a fresh heap holds, from the documented
 * rules: the region is CONFIG_MEMORY_REGION_SIZE bytes, every block has a
 * header, sizes are rounded up to CONFIG_MEMORY_ALIGNMENT, and a free block
 * is split only if what remains can hold a header plus
 * CONFIG_MEMORY_MINIMUM_BLOCK_SIZE bytes (otherwise the whole block is
 * handed out). */
static Size_t mc_model_fit_count(const Size_t size_) {
  Size_t requested = MC_ALIGNUP(size_);
  Size_t available = MC_REGION - MC_HEADER;
  Size_t n = 0x0u;


  while(available >= requested) {
    n++;

    if((available - requested) >= (MC_HEADER + MC_MINBLOCK)) {
      available = available - requested - MC_HEADER;
    } else {
      available = 0x0u;
    }
  }

  return(n);
}


/* Allocates the given sizes in order on a fresh heap, each filled with its
 * own pattern */
static Base_t mc_layout(const Size_t *sizes_, const Size_t count_) {
  Size_t i = 0x0u;


  if(!mc_fresh() || (count_ > MC_LAYOUT_MAX)) {
    return(false);
  }

  for(i = 0x0u; i < count_; i++) {
    mc_layout_size[i] = sizes_[i];
    mc_layout_ptr[i] = mc_alloc(sizes_[i]);

    if(null == mc_layout_ptr[i]) {
      return(false);
    }

    mc_fill(mc_layout_ptr[i], sizes_[i], (Byte_t) (0x40u + i));
  }

  return(true);
}


static Base_t mc_layout_intact(const Size_t index_) {
  return(mc_check(mc_layout_ptr[index_], mc_layout_size[index_], (Byte_t) (0x40u + index_)));
}


/* Layout with three holes of different sizes separated by blocks in use:
 *   [0]spacer [1]decoy [2]spacer [3]hole1 [4]spacer [5]hole2 [6]spacer
 *   [7]hole3 [8]spacer [tail]
 * Blocks 1, 3, 5 and 7 are freed. The decoy is exactly the size of a
 * MemoryRegionStats_t, so best-fit puts the statistics structure there and
 * the statistics describe the three holes and the tail undisturbed. */
static Base_t mc_holes(void) {
  Size_t sizes[9];


  sizes[0] = MC_SPACER;
  sizes[1] = MC_STATS_BYTES;
  sizes[2] = MC_SPACER;
  sizes[3] = MC_HOLE1;
  sizes[4] = MC_SPACER;
  sizes[5] = MC_HOLE2;
  sizes[6] = MC_SPACER;
  sizes[7] = MC_HOLE3;
  sizes[8] = MC_SPACER;

  if(!mc_layout(sizes, 0x9u)) {
    return(false);
  }

  return((OK(xMemFree(mc_layout_ptr[1])) && OK(xMemFree(mc_layout_ptr[3])) && OK(xMemFree(mc_layout_ptr[5])) && OK(xMemFree(mc_layout_ptr[7]))) ?
    true : false);
}


/* Size of the free tail of the mc_holes() layout while the statistics
 * structure sits in the decoy: ten blocks (nine plus the tail), each with a
 * header. */
static Size_t mc_holes_tail(void) {
  return(MC_REGION - (0xAu * MC_HEADER) - ((0x5u * MC_ALIGNUP(MC_SPACER)) + MC_STATS_BYTES + MC_ALIGNUP(MC_HOLE1) + MC_ALIGNUP(MC_HOLE2) + MC_ALIGNUP(
      MC_HOLE3)));
}


/* Layout for merge tests:
 *   [0]spacer [1]decoy [2]spacer [3]A [4]B [5]C [6]spacer [tail]
 * The decoy is freed so that statistics land in it. */
static Base_t mc_merge_layout(void) {
  Size_t sizes[7];


  sizes[0] = MC_SPACER;
  sizes[1] = MC_STATS_BYTES;
  sizes[2] = MC_SPACER;
  sizes[3] = MC_MERGE_BLOCK;
  sizes[4] = MC_MERGE_BLOCK;
  sizes[5] = MC_MERGE_BLOCK;
  sizes[6] = MC_SPACER;

  if(!mc_layout(sizes, 0x7u)) {
    return(false);
  }

  return(OK(xMemFree(mc_layout_ptr[1])) ? true : false);
}


/* Fills a fresh heap with blocks of size_ and frees every even-numbered
 * block except the last, leaving holes of size_ separated by blocks in use.
 * Returns the number of blocks allocated. */
static Size_t mc_fragment(const Size_t size_) {
  Size_t n = 0x0u;
  Size_t i = 0x0u;


  if(!mc_fresh()) {
    return(0x0u);
  }

  n = mc_fill_heap(size_);

  for(i = 0x0u; i < n; i++) {
    mc_fill(mc_ptrs[i], size_, (Byte_t) i);
  }

  for(i = 0x0u; (i + 0x1u) < n; i += 0x2u) {
    if(ERROR(xMemFree(mc_ptrs[i]))) {
      return(0x0u);
    }

    mc_ptrs[i] = null;
  }

  return(n);
}


static Base_t mc_fragment_intact(const Size_t n_, const Size_t size_) {
  Size_t i = 0x0u;


  for(i = 0x0u; i < n_; i++) {
    if((null != mc_ptrs[i]) && !mc_check(mc_ptrs[i], size_, (Byte_t) i)) {
      return(false);
    }
  }

  return(true);
}


/* Statistics that any correct allocator must satisfy */
static Base_t mc_stats_consistent(const MemoryRegionStats_t *s_) {
  Size_t blocks = (Size_t) s_->numberOfFreeBlocks;


  if(0x0u == blocks) {
    return(((0x0u == s_->availableSpaceInBytes) && (0x0u == s_->largestFreeEntryInBytes) && (0x0u == s_->smallestFreeEntryInBytes)) ? true : false);
  }

  if(s_->smallestFreeEntryInBytes > s_->largestFreeEntryInBytes) {
    return(false);
  }

  if(s_->largestFreeEntryInBytes > s_->availableSpaceInBytes) {
    return(false);
  }

  if((Size_t) s_->availableSpaceInBytes > (blocks * (Size_t) s_->largestFreeEntryInBytes)) {
    return(false);
  }

  if((Size_t) s_->availableSpaceInBytes < (blocks * (Size_t) s_->smallestFreeEntryInBytes)) {
    return(false);
  }

  if((Size_t) s_->availableSpaceInBytes > MC_REGION) {
    return(false);
  }

  return(true);
}


/* Checks the live blocks of a churn and, when full_ is set, their placement
 * and the heap statistics */
static void mc_churn_verify(McChurn_t *c_, const Byte_t *base_, const Base_t full_) {
  Size_t i = 0x0u;
  Size_t j = 0x0u;
  Size_t used = 0x0u;
  MemoryRegionStats_t stats;


  for(i = 0x0u; i < MC_CHURN_SLOTS; i++) {
    if((null != c_->ptr[i]) && !mc_check(c_->ptr[i], c_->size[i], c_->seed[i])) {
      c_->corrupt++;
    }
  }

  if(!full_) {
    return;
  }

  for(i = 0x0u; i < MC_CHURN_SLOTS; i++) {
    if(null == c_->ptr[i]) {
      continue;
    }

    if(!mc_in_region(base_, c_->ptr[i], c_->size[i])) {
      c_->outside++;
    }

    for(j = i + 0x1u; j < MC_CHURN_SLOTS; j++) {
      if((null != c_->ptr[j]) && mc_overlap(c_->ptr[i], c_->size[i], c_->ptr[j], c_->size[j])) {
        c_->overlaps++;
      }
    }
  }

  if(ERROR(xMemGetUsed(&used))) {
    c_->statsErrors++;

    return;
  }

  if(!mc_heap_stats(&stats)) {
    c_->statsErrors++;

    return;
  }

  /* The statistics structure was live when the counts were taken */
  if(!mc_stats_consistent(&stats) || ((Size_t) (stats.successfulAllocations - stats.successfulFrees) != (c_->live + 0x1u)) || ((used + (Size_t)
    stats.availableSpaceInBytes) > MC_REGION)) {
    c_->inconsistent++;
  }

  return;
}


/* Runs ops_ random allocations and frees with a fixed seed on the current
 * heap, checking the blocks and the statistics as it goes */
static void mc_churn(McChurn_t *c_, const Word_t seed_, const Size_t ops_, const Byte_t *base_) {
  Size_t op = 0x0u;
  Size_t slot = 0x0u;
  Size_t size = 0x0u;
  Byte_t *p = null;


  for(slot = 0x0u; slot < MC_CHURN_SLOTS; slot++) {
    c_->ptr[slot] = null;
    c_->size[slot] = 0x0u;
    c_->seed[slot] = 0x0u;
  }

  c_->live = 0x0u;
  c_->corrupt = 0x0u;
  c_->misaligned = 0x0u;
  c_->outside = 0x0u;
  c_->overlaps = 0x0u;
  c_->inconsistent = 0x0u;
  c_->freeErrors = 0x0u;
  c_->statsErrors = 0x0u;
  c_->allocations = 0x0u;
  mc_rng_state = seed_;

  for(op = 0x0u; op < ops_; op++) {
    slot = (Size_t) (mc_rand() % MC_CHURN_SLOTS);

    if(null == c_->ptr[slot]) {
      if(0x0u == (mc_rand() % 0x8u)) {
        size = (Size_t) (mc_rand() % 0xFA0u) + 0x1u;
      } else {
        size = (Size_t) (mc_rand() % 0x12Cu) + 0x1u;
      }

      p = mc_alloc(size);

      if(null != p) {
        if(!MC_IS_ALIGNED(p)) {
          c_->misaligned++;
        }

        c_->ptr[slot] = p;
        c_->size[slot] = size;
        c_->seed[slot] = (Byte_t) (op & 0xFFu);
        mc_fill(p, size, c_->seed[slot]);
        c_->live++;
        c_->allocations++;
      }
    } else {
      if(!mc_check(c_->ptr[slot], c_->size[slot], c_->seed[slot])) {
        c_->corrupt++;
      }

      if(ERROR(xMemFree(c_->ptr[slot]))) {
        c_->freeErrors++;
      }

      c_->ptr[slot] = null;
      c_->live--;
    }

    if(0x0u == (op % 0x10u)) {
      mc_churn_verify(c_, base_, (0x0u == (op % 0x40u)) ? true : false);
    }
  }

  mc_churn_verify(c_, base_, true);

  return;
}


static Base_t mc_churn_free_all(McChurn_t *c_) {
  Size_t slot = 0x0u;
  Base_t ok = true;


  for(slot = 0x0u; slot < MC_CHURN_SLOTS; slot++) {
    if(null != c_->ptr[slot]) {
      if(ERROR(xMemFree(c_->ptr[slot]))) {
        ok = false;
      }

      c_->ptr[slot] = null;
    }
  }

  c_->live = 0x0u;

  return(ok);
}


/* Brings a fresh system to the state after one kind of allocation, for the
 * low-water mark checks. Results the syscalls hand out are kept, so the
 * memory they took is still in use when the statistics are read. */
static Base_t mc_low_water_setup(const Size_t case_) {
  Byte_t value[CONFIG_MESSAGE_VALUE_BYTES];
  Byte_t note[CONFIG_NOTIFICATION_VALUE_BYTES];
  Byte_t *a = null;
  Byte_t *b = null;
  Byte_t *c = null;
  Byte_t *bytes = null;
  Byte_t *name = null;
  Size_t i = 0x0u;
  Base_t ok = false;
  Base_t tasks = 0x0u;
  HalfWord_t length = 0x0u;
  Task_t *t0 = null;
  Task_t *t1 = null;
  Task_t *t2 = null;
  Task_t *t3 = null;
  Queue_t *queue = null;
  Timer_t *timer = null;
  StreamBuffer_t *stream = null;
  QueueMessage_t *message = null;
  SystemInfo_t *info = null;
  TaskInfo_t *taskInfo = null;
  TaskRunTimeStats_t *runTime = null;
  TaskNotification_t *notification = null;


  for(i = 0x0u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
    value[i] = (Byte_t) (0x30u + i);
  }

  for(i = 0x0u; i < CONFIG_NOTIFICATION_VALUE_BYTES; i++) {
    note[i] = (Byte_t) (0x60u + i);
  }

  if(!mc_fresh()) {
    return(false);
  }

  switch(case_) {
    case 0x0u:
      ok = true;
      break;

    case 0x1u:
      ok = (null != mc_alloc(0x40u)) ? true : false;
      break;

    case 0x2u:
      /* The hole is handed out whole: what would remain is less than a
       * header plus a minimum block */
      a = mc_alloc(MC_SPACER);
      b = mc_alloc(0x2u * MC_MINBLOCK);
      c = mc_alloc(MC_SPACER);
      ok = ((null != a) && (null != b) && (null != c) && OK(xMemFree(b)) && (b == mc_alloc((0x2u * MC_MINBLOCK) - MC_ALIGNMENT))) ? true : false;
      break;

    case 0x3u:
      a = mc_alloc(0x100u);
      b = mc_alloc(0x40u);
      ok = ((null != a) && (null != b) && OK(xMemFree(a))) ? true : false;
      break;

    case 0x4u:
      a = mc_alloc(0x100u);
      b = mc_alloc(0x400u);
      ok = ((null != a) && (null != b) && OK(xMemFreeAll())) ? true : false;
      break;

    case 0x5u:
      ok = OK(xSystemGetSystemInfo(&info)) ? true : false;
      break;

    case 0x6u:
      ok = mc_create_task(&t0, 0x0u);
      break;

    case 0x7u:
      ok = (mc_create_task(&t0, 0x0u) && mc_create_task(&t1, 0x1u) && mc_create_task(&t2, 0x2u) && mc_create_task(&t3, 0x3u)) ? true : false;
      break;

    case 0x8u:
      ok = (mc_create_task(&t0, 0x0u) && mc_create_task(&t1, 0x1u) && OK(xTaskDelete(t0))) ? true : false;
      break;

    case 0x9u:
      ok = OK(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT)) ? true : false;
      break;

    case 0xAu:
      ok = (OK(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT)) && OK(xQueueSend(queue, 0x4u, value))) ? true : false;
      break;

    case 0xBu:
      ok = (OK(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT)) && OK(xQueueSend(queue, 0x4u, value)) && OK(xQueueSend(queue, 0x4u, value)) && OK(
          xQueueReceive(queue, &message))) ? true : false;
      break;

    case 0xCu:
      ok = OK(xTimerCreate(&timer, 0x10u)) ? true : false;
      break;

    case 0xDu:
      ok = OK(xStreamCreate(&stream)) ? true : false;
      break;

    case 0xEu:
      ok = (OK(xStreamCreate(&stream)) && OK(xStreamSend(stream, 0x41u)) && OK(xStreamSend(stream, 0x42u)) && OK(xStreamReceive(stream, &length, &bytes))) ?
        true : false;
      break;

    case 0xFu:
      ok = (mc_create_task(&t0, 0x0u) && OK(xTaskGetName(t0, &name))) ? true : false;
      break;

    case 0x10u:
      ok = (mc_create_task(&t0, 0x0u) && OK(xTaskGetTaskInfo(t0, &taskInfo))) ? true : false;
      break;

    case 0x11u:
      ok = (mc_create_task(&t0, 0x0u) && mc_create_task(&t1, 0x1u) && OK(xTaskGetAllTaskInfo(&taskInfo, &tasks))) ? true : false;
      break;

    case 0x12u:
      ok = (mc_create_task(&t0, 0x0u) && OK(xTaskGetTaskRunTimeStats(t0, &runTime))) ? true : false;
      break;

    case 0x13u:
      ok = (mc_create_task(&t0, 0x0u) && mc_create_task(&t1, 0x1u) && OK(xTaskGetAllRunTimeStats(&runTime, &tasks))) ? true : false;
      break;

    case 0x14u:
      ok = (mc_create_task(&t0, 0x0u) && OK(xTaskNotifyGive(t0, CONFIG_NOTIFICATION_VALUE_BYTES, note)) && OK(xTaskNotifyTake(t0, &notification))) ? true :
        false;
      break;

    default:
      ok = false;
      break;
  }

  return(ok);
}


#if defined(MC_HAVE_POSIX_PROCESS)


  /* Runs fn_ in a child process so that a crash or a hang in the kernel fails
   * the test instead of taking the whole suite down. The child's output is
   * discarded. */
  static int mc_isolate(int (*fn_)(void), const unsigned long timeoutMs_, int *code_) {
    pid_t pid = 0;
    pid_t done = 0;
    int status = 0;
    int devnull = -1;
    unsigned long waited = 0x0u;
    struct timespec delay;


    *code_ = -1;
    fflush(stdout);
    fflush(stderr);
    pid = fork();

    if(pid < 0) {
      return(MC_ISO_UNAVAILABLE);
    }

    if(0 == pid) {
      devnull = open("/dev/null", O_WRONLY);

      if(devnull >= 0) {
        dup2(devnull, STDOUT_FILENO);
        dup2(devnull, STDERR_FILENO);
      }

      _exit(fn_() & 0xFF);
    }

    delay.tv_sec = 0;
    delay.tv_nsec = 5000000L;

    for(;;) {
      done = waitpid(pid, &status, WNOHANG);

      if(done == pid) {
        if(WIFEXITED(status)) {
          *code_ = WEXITSTATUS(status);

          return(MC_ISO_EXITED);
        }

        return(MC_ISO_SIGNALED);
      }

      if(done < 0) {
        return(MC_ISO_UNAVAILABLE);
      }

      if(waited >= timeoutMs_) {
        kill(pid, SIGKILL);
        waitpid(pid, &status, 0);

        return(MC_ISO_TIMEOUT);
      }

      nanosleep(&delay, null);
      waited += 0x5u;
    }
  }


  static int mc_capture_saved = -1;
  static int mc_capture_read = -1;


  /* Redirects stdout, where the POSIX port's assertion handler prints, into a
   * pipe. The pipe must not fill up before mc_capture_end() drains it. */
  static Base_t mc_capture_begin(void) {
    int fds[2];


    fflush(stdout);

    if(0 != pipe(fds)) {
      return(false);
    }

    mc_capture_saved = dup(STDOUT_FILENO);

    if(mc_capture_saved < 0) {
      close(fds[0]);
      close(fds[1]);

      return(false);
    }

    if(dup2(fds[1], STDOUT_FILENO) < 0) {
      close(fds[0]);
      close(fds[1]);
      close(mc_capture_saved);

      return(false);
    }

    close(fds[1]);
    mc_capture_read = fds[0];

    return(true);
  }


  static void mc_capture_end(char *buf_, const Size_t len_) {
    Size_t total = 0x0u;
    ssize_t n = 0;


    fflush(stdout);
    dup2(mc_capture_saved, STDOUT_FILENO);
    close(mc_capture_saved);

    while(total < (len_ - 0x1u)) {
      n = read(mc_capture_read, buf_ + total, (len_ - 0x1u) - total);

      if(n <= 0) {
        break;
      }

      total += (Size_t) n;
    }

    close(mc_capture_read);
    buf_[total] = '\0';

    return;
  }


  /* Builds two adjacent blocks on a fresh heap, then overruns the first by
   * one pointer's worth of 0xFF bytes past its aligned end: the classic
   * off-by-N write that lands on the next block's header. */
  static Base_t mc_overrun(Byte_t **first_, Byte_t **second_) {
    Byte_t *a = null;
    Byte_t *b = null;
    Size_t i = 0x0u;


    if(!mc_fresh()) {
      return(false);
    }

    a = mc_alloc(MC_OVERRUN_BYTES);
    b = mc_alloc(MC_OVERRUN_BYTES);

    if((null == a) || (null == b) || (b != a + MC_ALIGNUP(MC_OVERRUN_BYTES) + MC_HEADER)) {
      return(false);
    }

    for(i = 0x0u; i < sizeof(Addr_t *); i++) {
      a[MC_ALIGNUP(MC_OVERRUN_BYTES) + i] = 0xFFu;
    }

    *first_ = a;
    *second_ = b;

    return(true);
  }


  /* Child bodies: 0 means the contract held, 1 that it was broken, 2 that
   * the setup failed */
  static int mc_iso_alloc_after_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    volatile Addr_t *addr = null;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    return(ERROR(xMemAlloc(&addr, 0x8u)) ? 0x0 : 0x1);
  }


  static int mc_iso_used_after_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    Size_t used = 0x0u;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    return(ERROR(xMemGetUsed(&used)) ? 0x0 : 0x1);
  }


  static int mc_iso_stats_after_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    MemoryRegionStats_t *stats = null;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    return(ERROR(xMemGetHeapStats(&stats)) ? 0x0 : 0x1);
  }


  static int mc_iso_size_after_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    Size_t size = 0x0u;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    return(ERROR(xMemGetSize(b, &size)) ? 0x0 : 0x1);
  }


  static int mc_iso_free_after_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    return(ERROR(xMemFree(b)) ? 0x0 : 0x1);
  }


  static int mc_iso_freeall_after_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    Size_t used = 0xFFu;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    if(ERROR(xMemFreeAll()) || ERROR(xMemGetUsed(&used)) || (0x0u != used)) {
      return(0x1);
    }

    return((null != mc_alloc(MC_REGION - MC_HEADER)) ? 0x0 : 0x1);
  }


  /* After corruption is found, xMemFreeAll() wipes the heap and it works
   * again */
  static int mc_iso_freeall_after_detected_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    volatile Addr_t *addr = null;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    if(OK(xMemAlloc(&addr, 0x8u))) {
      return(0x1);
    }

    if(ERROR(xMemFreeAll())) {
      return(0x1);
    }

    return((null != mc_alloc(MC_REGION - MC_HEADER)) ? 0x0 : 0x1);
  }


  /* Corruption found in the heap does not stop the kernel region: kernel
   * objects can still be created */
  static int mc_iso_kernel_after_heap_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    volatile Addr_t *addr = null;
    Queue_t *queue = null;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    if(OK(xMemAlloc(&addr, 0x8u))) {
      return(0x1);
    }

    if(ERROR(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT))) {
      return(0x1);
    }

    return(OK(xQueueDelete(queue)) ? 0x0 : 0x1);
  }


  /* Once corruption is found the heap refuses to free blocks, so it does not
   * build further on a corrupt block list */
  static int mc_iso_free_refused_after_overrun(void) {
    Byte_t *a = null;
    Byte_t *b = null;
    volatile Addr_t *addr = null;
    Size_t size = 0x0u;


    if(!mc_overrun(&a, &b)) {
      return(0x2);
    }

    if(OK(xMemAlloc(&addr, 0x8u))) {
      return(0x1);
    }

    if(OK(xMemFree(a))) {
      return(0x1);
    }

    return((OK(xMemGetSize(a, &size)) && (MC_OVERRUN_BYTES == size)) ? 0x0 : 0x1);
  }


  static int mc_iso_halt(void) {
    if(mc_fresh()) {
      (void) xSystemHalt();
    }

    return(0x42);
  }


#endif /* if defined(MC_HAVE_POSIX_PROCESS) */


/*
 * ============================================================================
 * xMemAlloc - POSITIVE
 * ============================================================================
 */
static void mc_alloc_positive(void) {
  volatile Addr_t *addr = null;
  Byte_t *p = null;
  Byte_t *q = null;
  Byte_t *x0 = null;
  Byte_t *x1 = null;
  Byte_t *x2 = null;
  Byte_t *x3 = null;
  Byte_t *h1 = null;
  Byte_t *h2 = null;
  Byte_t *h3 = null;
  Byte_t *base = null;
  Size_t reuse[5];
  Size_t i = 0x0u;
  Size_t j = 0x0u;
  Size_t n = 0x0u;
  Size_t size = 0x0u;
  Base_t ok = false;
  Queue_t *queue = null;
  MemoryRegionStats_t before;
  MemoryRegionStats_t after;


  unit_print("--- Contract: xMemAlloc (positive) ---");
  unit_begin("xMemAlloc - one byte yields a writable pointer");
  unit_assert_true(mc_fresh());
  addr = null;
  unit_assert_equal(xMemAlloc(&addr, 0x1u), ReturnOK);
  unit_assert_not_null(addr);

  if(null != addr) {
    *((volatile Byte_t *) addr) = 0xA5u;
    unit_assert_equal(*((volatile Byte_t *) addr), 0xA5u);
  }

  unit_end();
  unit_begin("xMemAlloc - every returned pointer is aligned");
  unit_assert_true(mc_fresh());
  ok = true;
  n = 0x0u;

  for(size = 0x1u; size <= ((0x4u * MC_ALIGNMENT) + 0x3u); size++) {
    p = mc_alloc(size);

    if((null == p) || !MC_IS_ALIGNED(p)) {
      ok = false;
    }

    n++;
  }

  unit_assert_true(ok);
  unit_assert_equal(n, (0x4u * MC_ALIGNMENT) + 0x3u);
  unit_end();


  /* HeliOS.h, xMemAlloc(): "The allocated memory is automatically zeroed" */
  unit_begin("xMemAlloc - reused memory is zeroed");
  unit_assert_true(mc_fresh());
  p = mc_alloc(0x400u);
  unit_assert_not_null(p);

  if(null != p) {
    memset(p, 0xFF, 0x400u);
  }

  unit_assert_equal(xMemFree(p), ReturnOK);
  reuse[0] = 0x1u;
  reuse[1] = MC_ALIGNMENT - 0x1u;
  reuse[2] = MC_ALIGNMENT;
  reuse[3] = 0x64u;
  reuse[4] = 0x400u;
  ok = true;

  for(i = 0x0u; i < 0x5u; i++) {
    q = mc_alloc(reuse[i]);

    /* Each request lands where the dirty block was */
    if((q != p) || !mc_all_bytes(q, reuse[i], 0x0u)) {
      ok = false;
    }

    if(null != q) {
      memset(q, 0xFF, reuse[i]);

      if(ERROR(xMemFree(q))) {
        ok = false;
      }
    }
  }

  unit_assert_true(ok);
  unit_end();
  unit_begin("xMemAlloc - zeroes a hole that is reused whole");
  unit_assert_true(mc_fresh());
  x0 = mc_alloc(MC_SPACER);
  h1 = mc_alloc(0x2u * MC_MINBLOCK);
  x1 = mc_alloc(MC_SPACER);
  unit_assert_true((null != x0) && (null != h1) && (null != x1));

  if(null != h1) {
    memset(h1, 0xA5, 0x2u * MC_MINBLOCK);
  }

  unit_assert_equal(xMemFree(h1), ReturnOK);
  p = mc_alloc((0x2u * MC_MINBLOCK) - MC_ALIGNMENT);
  unit_assert_true(p == h1);
  unit_assert_true(mc_all_bytes(p, (0x2u * MC_MINBLOCK) - MC_ALIGNMENT, 0x0u));
  unit_end();


  /* A caller may use every byte xMemGetSize() reports (HeliOS.h,
   * xMemGetSize() example 1 processes "up to bufferSize bytes"), so all of
   * them must be zeroed. */
  unit_begin("xMemAlloc - every byte xMemGetSize reports is zeroed");
  unit_assert_true(mc_fresh());
  x0 = mc_alloc(MC_SPACER);
  h1 = mc_alloc(0x2u * MC_MINBLOCK);
  x1 = mc_alloc(MC_SPACER);
  unit_assert_true((null != x0) && (null != h1) && (null != x1));

  if(null != h1) {
    memset(h1, 0xA5, 0x2u * MC_MINBLOCK);
  }

  unit_assert_equal(xMemFree(h1), ReturnOK);
  p = mc_alloc((0x2u * MC_MINBLOCK) - MC_ALIGNMENT);
  unit_assert_not_null(p);
  size = 0x0u;
  unit_assert_equal(xMemGetSize(p, &size), ReturnOK);
  unit_assert_true(mc_all_bytes(p, size, 0x0u));
  unit_end();
  unit_begin("xMemAlloc - blocks never overlap");
  unit_assert_true(mc_fresh());
  n = 0x0u;

  for(i = 0x0u; i < 0x80u; i++) {
    mc_sizes[i] = ((i * 0x25u) % 0x12Cu) + 0x1u;
    mc_ptrs[i] = mc_alloc(mc_sizes[i]);

    if(null == mc_ptrs[i]) {
      break;
    }

    mc_fill(mc_ptrs[i], mc_sizes[i], (Byte_t) i);
    n++;
  }

  unit_assert_equal(n, 0x80u);
  ok = true;

  for(i = 0x0u; i < n; i++) {
    if(!mc_check(mc_ptrs[i], mc_sizes[i], (Byte_t) i)) {
      ok = false;
    }

    for(j = i + 0x1u; j < n; j++) {
      if(mc_overlap(mc_ptrs[i], mc_sizes[i], mc_ptrs[j], mc_sizes[j])) {
        ok = false;
      }
    }
  }

  unit_assert_true(ok);
  unit_end();
  unit_begin("xMemAlloc - every block lies inside the heap region");
  base = mc_heap_base();
  unit_assert_not_null(base);
  n = mc_fill_heap(0x64u);
  unit_assert_true(n > 0x1u);
  ok = true;

  for(i = 0x0u; i < n; i++) {
    if(!mc_in_region(base, mc_ptrs[i], 0x64u)) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_end();
  unit_begin("xMemAlloc - reuses a freed block at the same address");
  unit_assert_true(mc_fresh());
  x0 = mc_alloc(0x40u);
  h1 = mc_alloc(0x40u);
  x1 = mc_alloc(0x40u);
  unit_assert_true((null != x0) && (null != h1) && (null != x1));
  unit_assert_equal(xMemFree(h1), ReturnOK);
  p = mc_alloc(0x40u);
  unit_assert_true(p == h1);
  unit_end();


  /* HeliOS.h, xMemAlloc(): "Best-fit allocation strategy to minimize
   * fragmentation" */
  unit_begin("xMemAlloc - best fit picks the smallest hole that fits");
  unit_assert_true(mc_fresh());
  x0 = mc_alloc(MC_SPACER);
  h3 = mc_alloc(MC_HOLE3);
  x1 = mc_alloc(MC_SPACER);
  h1 = mc_alloc(MC_HOLE1);
  x2 = mc_alloc(MC_SPACER);
  h2 = mc_alloc(MC_HOLE2);
  x3 = mc_alloc(MC_SPACER);
  unit_assert_true((null != x0) && (null != x1) && (null != x2) && (null != x3) && (null != h1) && (null != h2) && (null != h3));
  unit_assert_equal(xMemFree(h3), ReturnOK);
  unit_assert_equal(xMemFree(h1), ReturnOK);
  unit_assert_equal(xMemFree(h2), ReturnOK);
  p = mc_alloc(MC_HOLE1 + 0x8u);
  unit_assert_true(p == h2);
  unit_assert_equal(xMemFree(p), ReturnOK);
  p = mc_alloc(MC_HOLE1 - 0x8u);
  unit_assert_true(p == h1);
  unit_assert_equal(xMemFree(p), ReturnOK);
  p = mc_alloc(MC_HOLE2 + 0x8u);
  unit_assert_true(p == h3);
  unit_assert_equal(xMemFree(p), ReturnOK);
  p = mc_alloc(MC_HOLE3 + 0x8u);
  unit_assert_true(p > x3);
  unit_end();
  unit_begin("xMemAlloc - counts exactly one successful allocation");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_not_null(mc_alloc(0x40u));
  unit_assert_true(mc_heap_stats(&after));


  /* One allocation by the test plus the second statistics structure */
  unit_assert_equal(after.successfulAllocations, before.successfulAllocations + 0x2u);
  unit_assert_equal(after.successfulFrees, before.successfulFrees + 0x1u);
  unit_end();
  unit_begin("xMemAlloc - leaves the kernel region untouched");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&before));
  ok = true;

  for(i = 0x0u; i < 0x20u; i++) {
    if(null == mc_alloc((i * 0x11u) + 0x1u)) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(mc_stats_equal(&before, &after));
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemAlloc - NEGATIVE
 * ============================================================================
 */
static void mc_alloc_negative(void) {
  McFixture_t fx;
  volatile Addr_t *addr = null;
  volatile Addr_t *sentinel = (volatile Addr_t *) &mc_static_buffer[0];
  Byte_t *full = null;
  Size_t used0 = 0x0u;
  Size_t used1 = 0x0u;
  Size_t k = 0x0u;
  Base_t ok = false;


  unit_print("--- Contract: xMemAlloc (negative) ---");
  unit_begin("xMemAlloc - rejects a null address pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemAlloc(null, 0x10u), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemAlloc - rejects a null address with size zero");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemAlloc(null, 0x0u), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* HeliOS.h, xMemAlloc(): size_ "Must be greater than zero" and, on
   * failure, addr_ "is not modified" */
  unit_begin("xMemAlloc - rejects size zero and keeps the pointer");
  unit_assert_true(mc_fixture(&fx));
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, 0x0u), ReturnError);
  unit_assert_true(addr == sentinel);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemAlloc - rejects SIZE_MAX and keeps the pointer");
  unit_assert_true(mc_fixture(&fx));
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, MC_SIZE_MAX), ReturnError);
  unit_assert_true(addr == sentinel);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemAlloc - rejects sizes that overflow when aligned");
  unit_assert_true(mc_fixture(&fx));
  ok = true;

  for(k = 0x0u; k < (MC_ALIGNMENT - 0x1u); k++) {
    addr = sentinel;

    if(OK(xMemAlloc(&addr, MC_SIZE_MAX - k)) || (addr != sentinel)) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemAlloc - rejects sizes that overflow with the header");
  unit_assert_true(mc_fixture(&fx));
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, MC_SIZE_MAX - MC_HEADER + 0x1u), ReturnError);
  unit_assert_equal(xMemAlloc(&addr, MC_SIZE_MAX - MC_HEADER), ReturnError);
  unit_assert_equal(xMemAlloc(&addr, MC_SIZE_MAX - MC_HEADER - MC_ALIGNMENT + 0x1u), ReturnError);
  unit_assert_equal(xMemAlloc(&addr, (MC_SIZE_MAX / 0x2u) + 0x1u), ReturnError);
  unit_assert_true(addr == sentinel);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemAlloc - rejects exactly the region size");
  unit_assert_true(mc_fixture(&fx));
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, MC_REGION), ReturnError);
  unit_assert_true(addr == sentinel);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemAlloc - rejects the region size minus one");
  unit_assert_true(mc_fixture(&fx));
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, MC_REGION - 0x1u), ReturnError);
  unit_assert_true(addr == sentinel);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemAlloc - rejects twice the region size");
  unit_assert_true(mc_fixture(&fx));
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, MC_REGION * 0x2u), ReturnError);
  unit_assert_true(addr == sentinel);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* A fresh heap is one free block: the region less one header */
  unit_begin("xMemAlloc - rejects one byte over the fresh capacity");
  unit_assert_true(mc_fresh());
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, MC_REGION - MC_HEADER + 0x1u), ReturnError);
  unit_assert_true(addr == sentinel);
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(used0, 0x0u);
  unit_assert_not_null(mc_alloc(MC_REGION - MC_HEADER));
  unit_end();
  unit_begin("xMemAlloc - rejects any request on a full heap");
  unit_assert_true(mc_fresh());
  full = mc_alloc(MC_REGION - MC_HEADER);
  unit_assert_not_null(full);

  if(null != full) {
    mc_fill(full, MC_REGION - MC_HEADER, 0x5Au);
  }

  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  addr = sentinel;
  unit_assert_equal(xMemAlloc(&addr, 0x1u), ReturnError);
  unit_assert_equal(xMemAlloc(&addr, MC_ALIGNMENT), ReturnError);
  unit_assert_equal(xMemAlloc(&addr, MC_MINBLOCK), ReturnError);
  unit_assert_true(addr == sentinel);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_assert_true(mc_check(full, MC_REGION - MC_HEADER, 0x5Au));
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemAlloc - BOUNDARIES AND FRAGMENTATION
 * ============================================================================
 */
static void mc_alloc_boundaries(void) {
  volatile Addr_t *addr = null;
  Byte_t *p = null;
  Byte_t *hole = null;
  Size_t i = 0x0u;
  Size_t n = 0x0u;
  Size_t cycle = 0x0u;
  Size_t first = 0x0u;
  Size_t expected = 0x0u;
  Size_t freed = 0x0u;
  Size_t used = 0x0u;
  Base_t ok = false;
  MemoryRegionStats_t stats;
  MemoryRegionStats_t initial;


  unit_print("--- Contract: xMemAlloc (boundaries) ---");
  unit_begin("xMemAlloc - the whole region minus one header fits");
  unit_assert_true(mc_fresh());
  p = mc_alloc(MC_REGION - MC_HEADER);
  unit_assert_not_null(p);
  unit_assert_null(mc_alloc(0x1u));
  unit_end();


  /* config.h, CONFIG_MEMORY_MINIMUM_BLOCK_SIZE: a block is split only if
   * the remainder can hold a header plus the minimum block size */
  unit_begin("xMemAlloc - splits when the remainder fits a minimum block");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(MC_REGION - (0x2u * MC_HEADER) - MC_MINBLOCK));
  unit_assert_not_null(mc_alloc(MC_MINBLOCK));
  unit_assert_null(mc_alloc(0x1u));
  unit_end();
  unit_begin("xMemAlloc - absorbs a remainder below a minimum block");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(MC_REGION - (0x2u * MC_HEADER) - MC_MINBLOCK + MC_ALIGNMENT));
  unit_assert_null(mc_alloc(0x1u));
  unit_end();

  for(i = 0x0u; i < (sizeof(mc_exhaust_sizes) / sizeof(mc_exhaust_sizes[0])); i++) {
    unit_begin(mc_exhaust_names[i]);
    unit_assert_true(mc_fresh());
    n = mc_fill_heap(mc_exhaust_sizes[i]);
    expected = mc_model_fit_count(mc_exhaust_sizes[i]);
    unit_assert_equal(n, expected);


    /* Every block costs its aligned size plus a header */
    unit_assert_true((n * (MC_ALIGNUP(mc_exhaust_sizes[i]) + MC_HEADER)) <= MC_REGION);
    unit_end();
  }

  unit_begin("xMemAlloc - a full heap takes a block again after a free");
  unit_assert_true(mc_fresh());
  n = mc_fill_heap(0x40u);
  unit_assert_true(n > 0x4u);
  hole = mc_ptrs[n / 0x2u];
  unit_assert_equal(xMemFree(hole), ReturnOK);
  p = mc_alloc(0x40u);
  unit_assert_true(p == hole);
  unit_assert_null(mc_alloc(0x40u));
  unit_end();
  unit_begin("xMemAlloc - exhaust and release cycles are repeatable");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&initial));
  ok = true;
  first = 0x0u;

  for(cycle = 0x0u; cycle < 0x5u; cycle++) {
    n = mc_fill_heap(0xC8u);

    if(0x0u == cycle) {
      first = n;
    } else if(n != first) {
      ok = false;
    }

    for(i = 0x0u; i < n; i++) {
      if(ERROR(xMemFree(mc_ptrs[(cycle & 0x1u) ? (n - 0x1u - i) : i]))) {
        ok = false;
      }
    }

    if(!mc_heap_stats(&stats) || (stats.availableSpaceInBytes != initial.availableSpaceInBytes) || (stats.numberOfFreeBlocks != 0x1u)) {
      ok = false;
    }
  }

  unit_assert_true(first > 0x0u);
  unit_assert_true(ok);
  unit_end();


  /* HeliOS.h, xMemAlloc(): "Allocation may fail if insufficient contiguous
   * memory is available, even if the total free memory exceeds the requested
   * size" */
  unit_begin("xMemAlloc - fails when free space is only fragmented");
  n = mc_fragment(0x100u);
  unit_assert_true(n > 0x8u);
  freed = n / 0x2u;
  unit_assert_true((freed * 0x100u) > 0x200u);
  unit_assert_equal(xMemGetUsed(&used), ReturnOK);
  addr = (volatile Addr_t *) &mc_static_buffer[0];
  unit_assert_equal(xMemAlloc(&addr, 0x200u), ReturnError);
  unit_assert_true(addr == (volatile Addr_t *) &mc_static_buffer[0]);
  unit_assert_equal(xMemGetUsed(&expected), ReturnOK);
  unit_assert_equal(expected, used);
  unit_assert_true(mc_fragment_intact(n, 0x100u));
  unit_end();
  unit_begin("xMemAlloc - succeeds once a free merges the holes");
  n = mc_fragment(0x100u);
  unit_assert_true(n > 0x8u);
  unit_assert_equal(xMemFree(mc_ptrs[1]), ReturnOK);
  mc_ptrs[1] = null;
  p = mc_alloc(0x200u);
  unit_assert_true(p == mc_ptrs[3] - (0x3u * (0x100u + MC_HEADER)));
  unit_assert_true(mc_fragment_intact(n, 0x100u));
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemFree - POSITIVE
 * ============================================================================
 */
static void mc_free_positive(void) {
  McFixture_t fx;
  Byte_t *p = null;
  Byte_t *order[0x28];
  Size_t i = 0x0u;
  Size_t j = 0x0u;
  Size_t size = 0x0u;
  Size_t used0 = 0x0u;
  Size_t used1 = 0x0u;
  Size_t used2 = 0x0u;
  Size_t pass = 0x0u;
  Base_t ok = false;
  MemoryRegionStats_t *raw = null;
  MemoryRegionStats_t before;
  MemoryRegionStats_t after;
  SystemInfo_t *info = null;
  const char *names[3];


  unit_print("--- Contract: xMemFree (positive) ---");
  unit_begin("xMemFree - frees a live block");
  unit_assert_true(mc_fresh());
  p = mc_alloc(0x40u);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_equal(xMemGetSize(p, &size), ReturnError);
  unit_end();
  unit_begin("xMemFree - restores used bytes exactly");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(0x18u));
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  p = mc_alloc(0x12Cu);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_end();
  unit_begin("xMemFree - restores free space exactly");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(0x18u));
  unit_assert_true(mc_heap_stats(&before));
  p = mc_alloc(0x12Cu);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.largestFreeEntryInBytes, before.largestFreeEntryInBytes);
  unit_assert_equal(after.smallestFreeEntryInBytes, before.smallestFreeEntryInBytes);
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_end();
  unit_begin("xMemFree - counts exactly one successful free");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&before));
  p = mc_alloc(0x40u);
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));


  /* The first statistics structure and the test's block */
  unit_assert_equal(after.successfulFrees, before.successfulFrees + 0x2u);
  unit_end();
  unit_begin("xMemFree - merges with the following free block");
  unit_assert_true(mc_merge_layout());
  unit_assert_equal(xMemFree(mc_layout_ptr[4]), ReturnOK);
  unit_assert_equal(xMemFree(mc_layout_ptr[3]), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x2u);
  unit_assert_equal(after.smallestFreeEntryInBytes, (0x2u * MC_ALIGNUP(MC_MERGE_BLOCK)) + MC_HEADER);
  unit_end();
  unit_begin("xMemFree - merges with the preceding free block");
  unit_assert_true(mc_merge_layout());
  unit_assert_equal(xMemFree(mc_layout_ptr[3]), ReturnOK);
  unit_assert_equal(xMemFree(mc_layout_ptr[4]), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x2u);
  unit_assert_equal(after.smallestFreeEntryInBytes, (0x2u * MC_ALIGNUP(MC_MERGE_BLOCK)) + MC_HEADER);
  unit_end();
  unit_begin("xMemFree - merges both neighbours into one block");
  unit_assert_true(mc_merge_layout());
  unit_assert_equal(xMemFree(mc_layout_ptr[3]), ReturnOK);
  unit_assert_equal(xMemFree(mc_layout_ptr[5]), ReturnOK);
  unit_assert_equal(xMemFree(mc_layout_ptr[4]), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x2u);
  unit_assert_equal(after.smallestFreeEntryInBytes, (0x3u * MC_ALIGNUP(MC_MERGE_BLOCK)) + (0x2u * MC_HEADER));
  unit_end();
  unit_begin("xMemFree - does not merge across a block in use");
  unit_assert_true(mc_merge_layout());
  unit_assert_equal(xMemFree(mc_layout_ptr[3]), ReturnOK);
  unit_assert_equal(xMemFree(mc_layout_ptr[5]), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x3u);
  unit_assert_equal(after.smallestFreeEntryInBytes, MC_ALIGNUP(MC_MERGE_BLOCK));
  unit_assert_true(mc_layout_intact(4));
  unit_end();
  unit_begin("xMemFree - merges the last block into the free tail");
  unit_assert_true(mc_merge_layout());
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_equal(xMemFree(mc_layout_ptr[6]), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_assert_equal(after.largestFreeEntryInBytes, before.largestFreeEntryInBytes + MC_ALIGNUP(MC_SPACER) + MC_HEADER);
  unit_end();
  unit_begin("xMemFree - leaves neighbouring blocks intact");
  unit_assert_true(mc_merge_layout());
  unit_assert_equal(xMemFree(mc_layout_ptr[4]), ReturnOK);
  unit_assert_true(mc_layout_intact(0));
  unit_assert_true(mc_layout_intact(2));
  unit_assert_true(mc_layout_intact(3));
  unit_assert_true(mc_layout_intact(5));
  unit_assert_true(mc_layout_intact(6));
  unit_end();
  names[0] = "xMemFree - forward order defragments the heap fully";
  names[1] = "xMemFree - reverse order defragments the heap fully";
  names[2] = "xMemFree - random order defragments the heap fully";

  for(pass = 0x0u; pass < 0x3u; pass++) {
    unit_begin(names[pass]);
    unit_assert_true(mc_fresh());
    unit_assert_true(mc_heap_stats(&before));
    ok = true;

    for(i = 0x0u; i < 0x28u; i++) {
      order[i] = mc_alloc(((i * 0x35u) % 0x1F4u) + 0x1u);

      if(null == order[i]) {
        ok = false;
      }
    }

    if(0x1u == pass) {
      for(i = 0x0u; i < 0x14u; i++) {
        p = order[i];
        order[i] = order[0x27u - i];
        order[0x27u - i] = p;
      }
    } else if(0x2u == pass) {
      mc_rng_state = 0xC0FFEEu;

      for(i = 0x27u; i > 0x0u; i--) {
        j = (Size_t) (mc_rand() % (i + 0x1u));
        p = order[i];
        order[i] = order[j];
        order[j] = p;
      }
    }

    for(i = 0x0u; i < 0x28u; i++) {
      if(ERROR(xMemFree(order[i]))) {
        ok = false;
      }
    }

    unit_assert_true(ok);
    unit_assert_true(mc_heap_stats(&after));
    unit_assert_equal(after.numberOfFreeBlocks, 0x1u);
    unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
    unit_assert_equal(after.largestFreeEntryInBytes, before.largestFreeEntryInBytes);
    unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
    unit_assert_equal(used0, 0x0u);
    unit_end();
  }

  unit_begin("xMemFree - releases heap statistics memory");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_true(used1 > used0);
  unit_assert_equal(xMemFree(raw), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used2), ReturnOK);
  unit_assert_equal(used2, used0);
  unit_end();
  unit_begin("xMemFree - releases kernel statistics memory");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(xMemGetKernelStats(&raw), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_true(used1 > used0);
  unit_assert_equal(xMemFree(raw), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used2), ReturnOK);
  unit_assert_equal(used2, used0);
  unit_end();
  unit_begin("xMemFree - releases system information memory");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_true(used1 > used0);
  unit_assert_equal(xMemFree(info), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used2), ReturnOK);
  unit_assert_equal(used2, used0);
  unit_end();


  /* HeliOS.h, xMemFree(): "Passing null is safe and results in no
   * operation" */
  unit_begin("xMemFree - null changes nothing");
  unit_assert_true(mc_fixture(&fx));
  (void) xMemFree(null);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemFree - NEGATIVE
 * ============================================================================
 */
static void mc_free_negative(void) {
  McFixture_t fx;
  Byte_t local[0x40];
  Byte_t *base = null;
  Byte_t *p = null;
  Byte_t *q = null;
  Byte_t *stale0 = null;
  Byte_t *stale1 = null;
  McSnap_t s0;
  McSnap_t s1;


  unit_print("--- Contract: xMemFree (negative) ---");
  memset(local, 0x0, sizeof(local));
  unit_begin("xMemFree - rejects a double free");
  unit_assert_true(mc_fixture(&fx));
  p = mc_alloc(0x40u);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  mc_snap(&fx.snap);
  unit_assert_equal(xMemFree(p), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a double free after a merge");
  unit_assert_true(mc_fixture(&fx));
  p = mc_alloc(0x40u);
  q = mc_alloc(0x40u);
  unit_assert_true((null != p) && (null != q));
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_equal(xMemFree(q), ReturnOK);
  mc_snap(&fx.snap);
  unit_assert_equal(xMemFree(q), ReturnError);
  unit_assert_equal(xMemFree(p), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* HeliOS.h, xMemFree(): "Never free stack-allocated variables or static
   * memory" and @return "ReturnError if the operation failed (invalid
   * address, ...)" */
  unit_begin("xMemFree - rejects a stack address");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(&local[0x20]), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a static address");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(&mc_static_buffer[0x20]), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects an interior pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.w2 + MC_ALIGNMENT), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a pointer one header into a block");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.w2 + MC_HEADER), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a pointer to the last byte of a block");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.w2 + MC_W2_BYTES - 0x1u), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a misaligned pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.w2 + 0x1u), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a pointer just below a block");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.w2 - MC_ALIGNMENT), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects the address of a block header");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.w2 - MC_HEADER), ReturnError);
  unit_assert_equal(xMemFree(fx.w1 - MC_HEADER), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a small integer address");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree((const volatile Addr_t *) (Size_t) 0x10u), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects the address one past the heap end");
  base = mc_heap_base();
  unit_assert_not_null(base);
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(base + MC_REGION), ReturnError);
  unit_assert_equal(xMemFree(base + MC_REGION + MC_HEADER), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects the last aligned address in the heap");
  base = mc_heap_base();
  unit_assert_not_null(base);
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(base + MC_REGION - MC_ALIGNMENT), ReturnError);
  unit_assert_equal(xMemFree(base), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* Kernel objects live in the kernel region and are deleted with their own
   * syscalls; xMemFree() works on the user heap only */
  unit_begin("xMemFree - rejects a kernel task handle");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.task), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemFree - rejects a kernel queue handle");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemFree(fx.queue), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* HeliOS.h, xMemFreeAll(): "every pointer previously returned by
   * xMemAlloc() ... becomes invalid" */
  unit_begin("xMemFree - rejects pointers made stale by xMemFreeAll");
  unit_assert_true(mc_fresh());
  stale0 = mc_alloc(0x40u);
  stale1 = mc_alloc(0x80u);
  unit_assert_true((null != stale0) && (null != stale1));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  mc_snap(&s0);
  unit_assert_equal(xMemFree(stale0), ReturnError);
  unit_assert_equal(xMemFree(stale1), ReturnError);
  mc_snap(&s1);
  unit_assert_true(mc_snap_same(&s0, &s1));
  unit_end();


  /* A bad pointer from the application is its own mistake, not a sign that
   * the heap is corrupt: it is rejected, and the heap keeps working */
  unit_begin("xMemFree - rejected pointers do not stop later allocations");
  unit_assert_true(mc_fixture(&fx));
  p = mc_alloc(0x40u);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_equal(xMemFree(p), ReturnError);
  unit_assert_equal(xMemFree(fx.w2 + MC_ALIGNMENT), ReturnError);
  unit_assert_equal(xMemFree(fx.w2 + 0x1u), ReturnError);
  unit_assert_equal(xMemFree(fx.w2 - MC_HEADER), ReturnError);
  unit_assert_equal(xMemFree(&local[0x20]), ReturnError);
  unit_assert_equal(xMemFree(fx.task), ReturnError);
  q = mc_alloc(0x40u);
  unit_assert_not_null(q);
  unit_assert_equal(xMemFree(q), ReturnOK);
  unit_assert_equal(xMemFree(fx.w2), ReturnOK);
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemFreeAll
 * ============================================================================
 */
static void mc_free_all(void) {
  Byte_t *p = null;
  Byte_t *p0 = null;
  Byte_t *p1 = null;
  Byte_t msg[CONFIG_MESSAGE_VALUE_BYTES];
  Size_t i = 0x0u;
  Size_t n = 0x0u;
  Size_t used = 0xFFu;
  Size_t size = 0x0u;
  Base_t tasks = 0x0u;
  Base_t id = 0x0u;
  Task_t *t1 = null;
  Task_t *t2 = null;
  Queue_t *queue = null;
  Timer_t *timer = null;
  QueueMessage_t *message = null;
  MemoryRegionStats_t initial;
  MemoryRegionStats_t before;
  MemoryRegionStats_t after;


  unit_print("--- Contract: xMemFreeAll ---");

  for(i = 0x0u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
    msg[i] = (Byte_t) ('a' + i);
  }

  unit_begin("xMemFreeAll - returns OK and leaves nothing in use");
  unit_assert_true(mc_fresh());

  for(i = 0x0u; i < 0x10u; i++) {
    unit_assert_not_null(mc_alloc((i * 0x31u) + 0x1u));
  }

  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used), ReturnOK);
  unit_assert_equal(used, 0x0u);
  unit_end();


  /* HeliOS.h, xMemFreeAll(): "resetting the heap to its initial empty
   * state" and "the heap is fully defragmented" */
  unit_begin("xMemFreeAll - restores the layout of a fresh heap");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&initial));
  n = mc_fragment(0x100u);
  unit_assert_true(n > 0x8u);
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x1u);
  unit_assert_equal(after.availableSpaceInBytes, initial.availableSpaceInBytes);
  unit_assert_equal(after.largestFreeEntryInBytes, initial.largestFreeEntryInBytes);
  unit_assert_equal(after.smallestFreeEntryInBytes, initial.smallestFreeEntryInBytes);
  unit_end();
  unit_begin("xMemFreeAll - makes the whole region allocatable");
  n = mc_fragment(0x100u);
  unit_assert_true(n > 0x8u);
  unit_assert_null(mc_alloc(0x200u));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_not_null(mc_alloc(MC_REGION - MC_HEADER));
  unit_end();


  /* HeliOS.h, xMemFreeAll(): "This function does NOT affect kernel memory
   * allocations" */
  unit_begin("xMemFreeAll - leaves the kernel region untouched");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&t1, 0x0u));
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_equal(xTimerCreate(&timer, 0x10u), ReturnOK);

  for(i = 0x0u; i < 0x8u; i++) {
    unit_assert_not_null(mc_alloc(0x40u));
  }

  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(mc_stats_equal(&before, &after));
  unit_end();
  unit_begin("xMemFreeAll - leaves tasks usable");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&t1, 0x0u));
  unit_assert_true(mc_create_task(&t2, 0x1u));
  unit_assert_not_null(mc_alloc(0x100u));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_equal(xTaskGetNumberOfTasks(&tasks), ReturnOK);
  unit_assert_equal(tasks, 0x2u);
  unit_assert_equal(xTaskGetId(t2, &id), ReturnOK);
  unit_assert_equal(xTaskDelete(t1), ReturnOK);
  unit_assert_equal(xTaskGetNumberOfTasks(&tasks), ReturnOK);
  unit_assert_equal(tasks, 0x1u);
  unit_end();
  unit_begin("xMemFreeAll - leaves queued messages intact");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_equal(xQueueSend(queue, 0x3u, msg), ReturnOK);
  unit_assert_not_null(mc_alloc(0x100u));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_equal(xQueueReceive(queue, &message), ReturnOK);
  unit_assert_not_null(message);

  if(null != message) {
    unit_assert_equal(message->messageBytes, 0x3u);
    unit_assert_equal(memcmp(message->messageValue, msg, 0x3u), 0x0u);
    unit_assert_equal(xMemFree(message), ReturnOK);
  }

  unit_end();
  unit_begin("xMemFreeAll - stale pointers fail xMemGetSize");
  unit_assert_true(mc_fresh());
  p0 = mc_alloc(0x40u);
  p1 = mc_alloc(0x80u);
  unit_assert_true((null != p0) && (null != p1));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(p0, &size), ReturnError);
  unit_assert_equal(xMemGetSize(p1, &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  unit_end();
  unit_begin("xMemFreeAll - a second call changes nothing");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(0x100u));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.largestFreeEntryInBytes, before.largestFreeEntryInBytes);
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_assert_equal(xMemGetUsed(&used), ReturnOK);
  unit_assert_equal(used, 0x0u);
  unit_end();
  unit_begin("xMemFreeAll - later allocations are zeroed");
  unit_assert_true(mc_fresh());
  p = mc_alloc(MC_REGION - MC_HEADER);
  unit_assert_not_null(p);

  if(null != p) {
    memset(p, 0xEE, MC_REGION - MC_HEADER);
  }

  unit_assert_equal(xMemFreeAll(), ReturnOK);
  p = mc_alloc(MC_REGION - MC_HEADER);
  unit_assert_not_null(p);
  unit_assert_true(mc_all_bytes(p, MC_REGION - MC_HEADER, 0x0u));
  unit_end();
  unit_begin("xMemFreeAll - empties a completely full heap");
  unit_assert_true(mc_fresh());
  n = mc_fill_heap(0x1u);
  unit_assert_true(n > 0x10u);
  unit_assert_equal(xMemFreeAll(), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used), ReturnOK);
  unit_assert_equal(used, 0x0u);
  unit_assert_not_null(mc_alloc(MC_REGION - MC_HEADER));
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemGetUsed
 * ============================================================================
 */
static void mc_get_used(void) {
  McFixture_t fx;
  Byte_t *p = null;
  Byte_t *blocks[0xA];
  Size_t i = 0x0u;
  Size_t n = 0x0u;
  Size_t used0 = 0x0u;
  Size_t used1 = 0x0u;
  Size_t size = 0x0u;
  Size_t sum = 0x0u;
  Size_t previous = 0x0u;
  Base_t ok = false;
  Task_t *task = null;
  Queue_t *queue = null;
  Timer_t *timer = null;
  StreamBuffer_t *stream = null;
  MemoryRegionStats_t *raw = null;


  unit_print("--- Contract: xMemGetUsed ---");
  unit_begin("xMemGetUsed - zero on a fresh heap");
  unit_assert_true(mc_fresh());
  used0 = 0xFFu;
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(used0, 0x0u);
  unit_end();
  unit_begin("xMemGetUsed - rejects a null pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemGetUsed(null), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* HeliOS.h, xMemGetUsed(): "excluding any internal heap management
   * overhead" and "It does not include heap management overhead (block
   * headers, alignment padding, etc.)" */
  unit_begin("xMemGetUsed - excludes block headers");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_not_null(mc_alloc(0x4u * MC_ALIGNMENT));
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1 - used0, 0x4u * MC_ALIGNMENT);
  unit_end();
  unit_begin("xMemGetUsed - excludes alignment padding");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_not_null(mc_alloc(0x1u));
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1 - used0, 0x1u);
  unit_end();


  /* Both syscalls report allocated bytes without overhead, so the total in
   * use is the sum of the live blocks' sizes */
  unit_begin("xMemGetUsed - equals the sum of live block sizes");
  unit_assert_true(mc_fresh());
  sum = 0x0u;
  ok = true;

  for(i = 0x0u; i < 0xAu; i++) {
    blocks[i] = mc_alloc((i + 0x1u) * MC_ALIGNMENT);

    if((null == blocks[i]) || ERROR(xMemGetSize(blocks[i], &size))) {
      ok = false;
    } else {
      sum += size;
    }
  }

  unit_assert_true(ok);
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(used0, sum);
  unit_end();
  unit_begin("xMemGetUsed - grows with every allocation");
  unit_assert_true(mc_fresh());
  ok = true;
  previous = 0x0u;

  for(i = 0x0u; i < 0x14u; i++) {
    if((null == mc_alloc(i + 0x1u)) || ERROR(xMemGetUsed(&used0)) || (used0 <= previous)) {
      ok = false;
    }

    previous = used0;
  }

  unit_assert_true(ok);
  unit_end();
  unit_begin("xMemGetUsed - returns to its value after a free");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(0x64u));
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  p = mc_alloc(0x3E8u);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_end();
  unit_begin("xMemGetUsed - ignores kernel allocations");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_true(mc_create_task(&task, 0x0u));
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_equal(xTimerCreate(&timer, 0x10u), ReturnOK);
  unit_assert_equal(xStreamCreate(&stream), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_end();
  unit_begin("xMemGetUsed - counts statistics memory until freed");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_true(used1 >= used0 + sizeof(MemoryRegionStats_t));
  unit_assert_equal(xMemFree(raw), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_end();
  unit_begin("xMemGetUsed - never exceeds the region size");
  unit_assert_true(mc_fresh());
  n = mc_fill_heap(0x1u);
  unit_assert_true(n > 0x10u);
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_true(used0 <= MC_REGION);
  unit_assert_true(used0 >= n);
  unit_end();
  unit_begin("xMemGetUsed - does not change the heap");
  unit_assert_true(mc_fixture(&fx));
  ok = true;

  for(i = 0x0u; i < 0x64u; i++) {
    if(ERROR(xMemGetUsed(&used0))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetUsed - works on a full heap");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(MC_REGION - MC_HEADER));
  used0 = 0x0u;
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_true(used0 >= MC_REGION - MC_HEADER);
  unit_assert_true(used0 <= MC_REGION);
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemGetSize
 * ============================================================================
 */
static void mc_get_size(void) {
  McFixture_t fx;
  Byte_t local[0x40];
  Byte_t *p = null;
  Byte_t *x0 = null;
  Byte_t *x1 = null;
  Byte_t *hole = null;
  Byte_t *blocks[0x10];
  Size_t i = 0x0u;
  Size_t size = 0x0u;
  Base_t ok = false;
  MemoryRegionStats_t *raw = null;


  unit_print("--- Contract: xMemGetSize ---");
  memset(local, 0x0, sizeof(local));


  /* HeliOS.h, xMemGetSize(): "The returned size is the exact number of
   * bytes originally requested during allocation ... This matches the size
   * parameter originally passed to xMemAlloc()" */
  unit_begin("xMemGetSize - reports an aligned request exactly");
  unit_assert_true(mc_fresh());
  p = mc_alloc(0x8u * MC_ALIGNMENT);
  unit_assert_not_null(p);
  unit_assert_equal(xMemGetSize(p, &size), ReturnOK);
  unit_assert_equal(size, 0x8u * MC_ALIGNMENT);
  unit_end();
  unit_begin("xMemGetSize - reports unaligned requests exactly");
  unit_assert_true(mc_fresh());
  ok = true;

  for(i = 0x1u; i <= ((0x2u * MC_ALIGNMENT) + 0x1u); i++) {
    if(0x0u == (i % MC_ALIGNMENT)) {
      continue;
    }

    p = mc_alloc(i);
    size = 0x0u;

    if((null == p) || ERROR(xMemGetSize(p, &size)) || (size != i)) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_end();
  unit_begin("xMemGetSize - reports the request when a hole is reused");
  unit_assert_true(mc_fresh());
  x0 = mc_alloc(MC_SPACER);
  hole = mc_alloc(0x2u * MC_MINBLOCK);
  x1 = mc_alloc(MC_SPACER);
  unit_assert_true((null != x0) && (null != hole) && (null != x1));
  unit_assert_equal(xMemFree(hole), ReturnOK);
  p = mc_alloc((0x2u * MC_MINBLOCK) - MC_ALIGNMENT);
  unit_assert_true(p == hole);
  unit_assert_equal(xMemGetSize(p, &size), ReturnOK);
  unit_assert_equal(size, (0x2u * MC_MINBLOCK) - MC_ALIGNMENT);
  unit_end();
  unit_begin("xMemGetSize - reports each live block's own size");
  unit_assert_true(mc_fresh());
  ok = true;

  for(i = 0x0u; i < 0x10u; i++) {
    blocks[i] = mc_alloc((i + 0x1u) * MC_ALIGNMENT);

    if(null == blocks[i]) {
      ok = false;
    }
  }

  for(i = 0x0u; ok && (i < 0x10u); i++) {
    if(ERROR(xMemGetSize(blocks[i], &size)) || (size != ((i + 0x1u) * MC_ALIGNMENT))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_end();


  /* HeliOS.h, xMemGetSize(): "useful when working with buffers returned by
   * HeliOS functions" */
  unit_begin("xMemGetSize - reports the size of heap statistics");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_equal(xMemGetSize(raw, &size), ReturnOK);
  unit_assert_equal(size, sizeof(MemoryRegionStats_t));
  unit_end();


  /* HeliOS.h, xMemGetSize(): "Passing null for addr_ is safe and will
   * return ReturnError with size_ unmodified" */
  unit_begin("xMemGetSize - rejects a null address, size unmodified");
  unit_assert_true(mc_fixture(&fx));
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(null, &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects a null size pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemGetSize(fx.w1, null), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects null for both parameters");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemGetSize(null, null), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* HeliOS.h, xMemGetSize(): "Passing stack addresses, static addresses,
   * or already-freed addresses will result in ReturnError" */
  unit_begin("xMemGetSize - rejects a freed block, size unmodified");
  unit_assert_true(mc_fixture(&fx));
  p = mc_alloc(0x40u);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  mc_snap(&fx.snap);
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(p, &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects a stack address");
  unit_assert_true(mc_fixture(&fx));
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(&local[0x20], &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects a static address");
  unit_assert_true(mc_fixture(&fx));
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(&mc_static_buffer[0x20], &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects an interior pointer");
  unit_assert_true(mc_fixture(&fx));
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(fx.w2 + MC_ALIGNMENT, &size), ReturnError);
  unit_assert_equal(xMemGetSize(fx.w2 + MC_HEADER, &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects a misaligned pointer");
  unit_assert_true(mc_fixture(&fx));
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(fx.w2 + 0x1u, &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects the address of a block header");
  unit_assert_true(mc_fixture(&fx));
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(fx.w2 - MC_HEADER, &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - rejects kernel object handles");
  unit_assert_true(mc_fixture(&fx));
  size = 0x1234u;
  unit_assert_equal(xMemGetSize(fx.task, &size), ReturnError);
  unit_assert_equal(xMemGetSize(fx.queue, &size), ReturnError);
  unit_assert_equal(size, 0x1234u);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
  unit_begin("xMemGetSize - does not change the heap");
  unit_assert_true(mc_fixture(&fx));
  ok = true;

  for(i = 0x0u; i < 0x64u; i++) {
    if(ERROR(xMemGetSize(fx.w2, &size))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemGetHeapStats
 * ============================================================================
 */
static void mc_heap_statistics(void) {
  McFixture_t fx;
  Byte_t local[0x10];
  Byte_t *base = null;
  Byte_t *p = null;
  Byte_t *big = null;
  Byte_t *full = null;
  Byte_t *live[0x11];
  Size_t i = 0x0u;
  Size_t used0 = 0x0u;
  Size_t used1 = 0x0u;
  Size_t size = 0x0u;
  Word_t largest = 0x0u;
  Word_t smallest = 0x0u;
  Word_t low = 0x0u;
  Base_t ok = false;
  unsigned long loop = 0x0u;
  Task_t *task = null;
  Queue_t *queue = null;
  Timer_t *timer = null;
  StreamBuffer_t *stream = null;
  MemoryRegionStats_t *raw = null;
  MemoryRegionStats_t *sentinel = (MemoryRegionStats_t *) &mc_static_buffer[0];
  MemoryRegionStats_t before;
  MemoryRegionStats_t after;
  MemoryRegionStats_t held;


  unit_print("--- Contract: xMemGetHeapStats ---");
  memset(local, 0x0, sizeof(local));
  unit_begin("xMemGetHeapStats - rejects a null pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemGetHeapStats(null), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* HeliOS.h, xMemGetHeapStats(): "The function allocates a
   * MemoryRegionStats_t structure from the heap ... The caller MUST free this
   * structure with xMemFree()" */
  unit_begin("xMemGetHeapStats - returns a live heap block");
  base = mc_heap_base();
  unit_assert_not_null(base);
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_not_null(raw);
  unit_assert_true(mc_in_region(base, (const Byte_t *) raw, sizeof(MemoryRegionStats_t)));
  unit_assert_equal(xMemGetSize(raw, &size), ReturnOK);
  unit_assert_equal(xMemFree(raw), ReturnOK);
  unit_assert_equal(xMemFree(raw), ReturnError);
  unit_end();
  unit_begin("xMemGetHeapStats - fresh heap is one free block");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x1u);
  unit_end();


  /* The region holds the statistics block and one free block, each with a
   * header */
  unit_begin("xMemGetHeapStats - fresh heap accounts for every byte");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, MC_REGION - (0x2u * MC_HEADER) - MC_STATS_BYTES);
  unit_end();
  unit_begin("xMemGetHeapStats - one free block means equal extremes");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.largestFreeEntryInBytes, after.availableSpaceInBytes);
  unit_assert_equal(after.smallestFreeEntryInBytes, after.availableSpaceInBytes);
  unit_end();


  /* HeliOS.h, xMemGetHeapStats(): "Calling this function allocates memory
   * from the heap it's measuring, slightly affecting the reported
   * statistics" */
  unit_begin("xMemGetHeapStats - fresh heap counts only its own block");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.successfulAllocations, 0x1u);
  unit_assert_equal(after.successfulFrees, 0x0u);
  unit_end();


  /* HeliOS.h, xMemGetHeapStats(): "The largestFreeBlock value indicates the
   * maximum allocation size that can succeed" */
  unit_begin("xMemGetHeapStats - largest free entry fits exactly");
  unit_assert_true(mc_fresh());
  big = mc_alloc(MC_REGION / 0x2u);
  unit_assert_not_null(big);
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_not_null(raw);
  largest = (null != raw) ? raw->largestFreeEntryInBytes : 0x0u;
  unit_assert_true(largest > 0x0u);
  unit_assert_not_null(mc_alloc((Size_t) largest));
  unit_end();
  unit_begin("xMemGetHeapStats - nothing above the largest entry fits");
  unit_assert_true(mc_fresh());
  big = mc_alloc(MC_REGION / 0x2u);
  unit_assert_not_null(big);
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_not_null(raw);
  largest = (null != raw) ? raw->largestFreeEntryInBytes : 0x0u;
  unit_assert_null(mc_alloc((Size_t) largest + 0x1u));
  unit_end();
  unit_begin("xMemGetHeapStats - counts free blocks exactly");
  unit_assert_true(MC_STATS_BYTES < MC_ALIGNUP(MC_HOLE1));
  unit_assert_true(mc_holes());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x4u);
  unit_end();
  unit_begin("xMemGetHeapStats - smallest entry is the smallest hole");
  unit_assert_true(mc_holes());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.smallestFreeEntryInBytes, MC_ALIGNUP(MC_HOLE1));
  unit_end();
  unit_begin("xMemGetHeapStats - largest entry is the free tail");
  unit_assert_true(mc_holes());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.largestFreeEntryInBytes, mc_holes_tail());
  unit_end();
  unit_begin("xMemGetHeapStats - available is the sum of free entries");
  unit_assert_true(mc_holes());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, MC_ALIGNUP(MC_HOLE1) + MC_ALIGNUP(MC_HOLE2) + MC_ALIGNUP(MC_HOLE3) + mc_holes_tail());
  unit_end();
  unit_begin("xMemGetHeapStats - smallest entry is allocated from it");
  unit_assert_true(mc_holes());
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_not_null(raw);
  smallest = (null != raw) ? raw->smallestFreeEntryInBytes : 0x0u;
  p = mc_alloc((Size_t) smallest);
  unit_assert_true(p == mc_layout_ptr[3]);
  unit_end();


  /* HeliOS.h, xMemGetHeapStats() example 1: active allocations are
   * successfulAllocations - successfulFrees */
  unit_begin("xMemGetHeapStats - allocations minus frees is live blocks");
  unit_assert_true(mc_fresh());
  ok = true;

  for(i = 0x0u; i < 0x11u; i++) {
    live[i] = mc_alloc((i * 0x13u) + 0x1u);

    if(null == live[i]) {
      ok = false;
    }
  }

  for(i = 0x0u; i < 0x11u; i += 0x4u) {
    if(ERROR(xMemFree(live[i]))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_assert_true(mc_heap_stats(&after));


  /* 17 blocks, 5 freed, plus the statistics structure */
  unit_assert_equal(after.successfulAllocations - after.successfulFrees, 0xCu + 0x1u);
  unit_end();
  unit_begin("xMemGetHeapStats - counts each successful free");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&before));
  ok = true;

  for(i = 0x0u; i < 0xAu; i++) {
    live[i] = mc_alloc(0x20u);
  }

  for(i = 0x0u; i < 0xAu; i++) {
    if(ERROR(xMemFree(live[i]))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.successfulFrees, before.successfulFrees + 0xAu + 0x1u);
  unit_assert_equal(after.successfulAllocations, before.successfulAllocations + 0xAu + 0x1u);
  unit_end();
  unit_begin("xMemGetHeapStats - does not count failed frees");
  unit_assert_true(mc_fresh());
  p = mc_alloc(0x40u);
  unit_assert_not_null(p);
  unit_assert_equal(xMemFree(p), ReturnOK);
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_equal(xMemFree(p), ReturnError);
  unit_assert_equal(xMemFree(&local[0x8]), ReturnError);
  unit_assert_equal(xMemFree(&mc_static_buffer[0x8]), ReturnError);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_true(mc_heap_stats_unchanged(&before, &after, 0x1u));
  unit_end();
  unit_begin("xMemGetHeapStats - does not count failed allocations");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_null(mc_alloc(0x0u));
  unit_assert_null(mc_alloc(MC_REGION));
  unit_assert_null(mc_alloc(MC_SIZE_MAX));
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_true(mc_heap_stats_unchanged(&before, &after, 0x1u));
  unit_end();


  /* MemoryRegionStats_t: minimumEverFreeBytesRemaining is the "Lowest water
   * lever since system initialization of free bytes of memory". The current
   * free space is one of the levels the heap has been at, so the lowest can
   * never be above it. */
  unit_begin("xMemGetHeapStats - minimum free never exceeds current free");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_true(after.minimumEverFreeBytesRemaining <= after.availableSpaceInBytes);
  unit_assert_not_null(mc_alloc(0x100u));
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_true(after.minimumEverFreeBytesRemaining <= after.availableSpaceInBytes);
  unit_end();


  /* With nothing ever freed, free space has only gone down, so its lowest
   * level is where it is now */
  unit_begin("xMemGetHeapStats - minimum equals free while only allocating");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(0x40u));
  unit_assert_not_null(mc_alloc(0x100u));
  unit_assert_not_null(mc_alloc(0x18u));
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnOK);
  unit_assert_not_null(raw);

  if(null != raw) {
    unit_assert_equal(raw->minimumEverFreeBytesRemaining, raw->availableSpaceInBytes);
  }

  unit_end();
  unit_begin("xMemGetHeapStats - minimum free records the low-water mark");
  unit_assert_true(mc_fresh());
  big = mc_alloc(MC_REGION / 0x2u);
  unit_assert_not_null(big);
  unit_assert_true(mc_heap_stats(&held));
  low = held.availableSpaceInBytes;
  unit_assert_equal(xMemFree(big), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_true(after.minimumEverFreeBytesRemaining <= low);
  unit_end();
  unit_begin("xMemGetHeapStats - minimum free never rises after frees");
  unit_assert_true(mc_fresh());
  big = mc_alloc(MC_REGION / 0x2u);
  unit_assert_not_null(big);
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_equal(xMemFree(big), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.minimumEverFreeBytesRemaining, before.minimumEverFreeBytesRemaining);
  unit_end();
  unit_begin("xMemGetHeapStats - failed allocations keep the minimum");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_null(mc_alloc(MC_REGION));
  unit_assert_null(mc_alloc(MC_REGION - MC_HEADER + 0x1u));
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.minimumEverFreeBytesRemaining, before.minimumEverFreeBytesRemaining);
  unit_end();
  unit_begin("xMemGetHeapStats - consecutive calls agree");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_true(mc_heap_stats_unchanged(&before, &after, 0x1u));
  unit_end();


  /* HeliOS.h, xMemGetHeapStats(): ReturnError on "memory allocation error" */
  unit_begin("xMemGetHeapStats - fails on a full heap, changing nothing");
  unit_assert_true(mc_fresh());
  full = mc_alloc(MC_REGION - MC_HEADER);
  unit_assert_not_null(full);
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  raw = sentinel;
  unit_assert_equal(xMemGetHeapStats(&raw), ReturnError);
  unit_assert_true(raw == sentinel);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_assert_equal(xMemFree(full), ReturnOK);
  unit_end();


  /* MemoryRegionStats_t counts successful allocations and frees as Word_t:
   * they must not wrap long before a Word_t would */
  unit_begin("xMemGetHeapStats - counters do not wrap at 65536");
  unit_assert_true(mc_fresh());
  ok = true;

  for(loop = 0x0u; loop < MC_COUNTER_LOOPS; loop++) {
    p = mc_alloc(0x8u);

    if((null == p) || ERROR(xMemFree(p))) {
      ok = false;
      break;
    }
  }

  unit_assert_true(ok);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.successfulAllocations, MC_COUNTER_LOOPS + 0x1u);
  unit_assert_equal(after.successfulFrees, MC_COUNTER_LOOPS);
  unit_end();
  unit_begin("xMemGetHeapStats - ignores kernel allocations");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&before));
  unit_assert_true(mc_create_task(&task, 0x0u));
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_equal(xTimerCreate(&timer, 0x10u), ReturnOK);
  unit_assert_equal(xStreamCreate(&stream), ReturnOK);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_true(mc_heap_stats_unchanged(&before, &after, 0x1u));
  unit_end();

  return;
}


/*
 * ============================================================================
 * xMemGetKernelStats
 * ============================================================================
 */
static void mc_kernel_statistics(void) {
  McFixture_t fx;
  Byte_t msg[CONFIG_MESSAGE_VALUE_BYTES];
  Byte_t *heapBase = null;
  Byte_t *kernelBase = null;
  Byte_t *full = null;
  Size_t i = 0x0u;
  Size_t n = 0x0u;
  Size_t used0 = 0x0u;
  Size_t used1 = 0x0u;
  Size_t size = 0x0u;
  Base_t ok = false;
  Task_t *warm = null;
  Task_t *task = null;
  Task_t *tasks[4];
  Queue_t *queue = null;
  Queue_t *again = null;
  Timer_t *timer = null;
  StreamBuffer_t *stream = null;
  QueueMessage_t *message = null;
  MemoryRegionStats_t *raw = null;
  MemoryRegionStats_t before;
  MemoryRegionStats_t middle;
  MemoryRegionStats_t after;


  unit_print("--- Contract: xMemGetKernelStats ---");

  for(i = 0x0u; i < CONFIG_MESSAGE_VALUE_BYTES; i++) {
    msg[i] = (Byte_t) i;
  }

  unit_begin("xMemGetKernelStats - rejects a null pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemGetKernelStats(null), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* HeliOS.h, xMemGetKernelStats(): "allocates a MemoryRegionStats_t
   * structure from the user heap (not kernel memory)" */
  unit_begin("xMemGetKernelStats - result is a block in the user heap");
  heapBase = mc_heap_base();
  unit_assert_not_null(heapBase);
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(xMemGetKernelStats(&raw), ReturnOK);
  unit_assert_not_null(raw);
  unit_assert_true(mc_in_region(heapBase, (const Byte_t *) raw, sizeof(MemoryRegionStats_t)));
  unit_assert_equal(xMemGetSize(raw, &size), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_true(used1 > used0);
  unit_assert_equal(xMemFree(raw), ReturnOK);
  unit_end();
  unit_begin("xMemGetKernelStats - does not allocate kernel memory");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(mc_stats_equal(&before, &after));
  unit_end();
  unit_begin("xMemGetKernelStats - fresh kernel region is one free block");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x1u);
  unit_assert_equal(after.availableSpaceInBytes, MC_REGION - MC_HEADER);
  unit_assert_equal(after.largestFreeEntryInBytes, MC_REGION - MC_HEADER);
  unit_assert_equal(after.smallestFreeEntryInBytes, MC_REGION - MC_HEADER);
  unit_assert_equal(after.successfulAllocations, 0x0u);
  unit_assert_equal(after.successfulFrees, 0x0u);
  unit_end();
  unit_begin("xMemGetKernelStats - minimum free never exceeds current");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(after.minimumEverFreeBytesRemaining <= after.availableSpaceInBytes);
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(after.minimumEverFreeBytesRemaining <= after.availableSpaceInBytes);
  unit_end();


  /* Four tasks and nothing deleted: kernel free space has only gone down, so
   * its lowest level is the current one (seen on an Arduino Uno build as
   * 216 bytes free with a reported minimum of 232) */
  unit_begin("xMemGetKernelStats - minimum equals free after four tasks");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&tasks[0], 0x0u));
  unit_assert_true(mc_create_task(&tasks[1], 0x1u));
  unit_assert_true(mc_create_task(&tasks[2], 0x2u));
  unit_assert_true(mc_create_task(&tasks[3], 0x3u));
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.minimumEverFreeBytesRemaining, after.availableSpaceInBytes);
  unit_end();
  unit_begin("xMemGetKernelStats - minimum keeps the low-water mark");
  unit_assert_true(mc_fresh());
  ok = true;

  for(i = 0x0u; i < 0x6u; i++) {
    if(ERROR(xQueueCreate(&mc_queues[i], CONFIG_QUEUE_MINIMUM_LIMIT))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_assert_true(mc_kernel_stats(&middle));

  for(i = 0x0u; i < 0x6u; i += 0x2u) {
    if(ERROR(xQueueDelete(mc_queues[i]))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(after.availableSpaceInBytes > middle.availableSpaceInBytes);
  unit_assert_equal(after.minimumEverFreeBytesRemaining, middle.availableSpaceInBytes);
  unit_end();


  /* HeliOS.h, xMemGetKernelStats(): "Kernel memory usage increases
   * primarily when creating tasks, queues, timers, or streams. Deleting these
   * objects frees kernel memory." */
  unit_begin("xMemGetKernelStats - task creation consumes kernel memory");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_true(mc_create_task(&task, 0x0u));
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(after.availableSpaceInBytes + sizeof(Task_t) <= before.availableSpaceInBytes);
  unit_assert_true(after.successfulAllocations > before.successfulAllocations);
  unit_end();
  unit_begin("xMemGetKernelStats - task deletion returns kernel memory");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&warm, 0x0u));
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_true(mc_create_task(&task, 0x1u));
  unit_assert_equal(xTaskDelete(task), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.largestFreeEntryInBytes, before.largestFreeEntryInBytes);
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_assert_equal(after.successfulAllocations - after.successfulFrees, before.successfulAllocations - before.successfulFrees);
  unit_end();
  unit_begin("xMemGetKernelStats - queue create and delete balance");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&middle));
  unit_assert_true(middle.availableSpaceInBytes < before.availableSpaceInBytes);
  unit_assert_equal(xQueueDelete(queue), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_assert_equal(after.successfulAllocations, before.successfulAllocations + 0x1u);
  unit_assert_equal(after.successfulFrees, before.successfulFrees + 0x1u);
  unit_end();
  unit_begin("xMemGetKernelStats - timer create and delete balance");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_equal(xTimerCreate(&timer, 0x10u), ReturnOK);
  unit_assert_true(mc_kernel_stats(&middle));
  unit_assert_true(middle.availableSpaceInBytes < before.availableSpaceInBytes);
  unit_assert_equal(xTimerDelete(timer), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_assert_equal(after.successfulAllocations, before.successfulAllocations + 0x1u);
  unit_assert_equal(after.successfulFrees, before.successfulFrees + 0x1u);
  unit_end();
  unit_begin("xMemGetKernelStats - stream create and delete balance");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_equal(xStreamCreate(&stream), ReturnOK);
  unit_assert_true(mc_kernel_stats(&middle));
  unit_assert_true(middle.availableSpaceInBytes < before.availableSpaceInBytes);
  unit_assert_equal(xStreamDelete(stream), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_assert_equal(after.successfulAllocations, before.successfulAllocations + 0x1u);
  unit_assert_equal(after.successfulFrees, before.successfulFrees + 0x1u);
  unit_end();
  unit_begin("xMemGetKernelStats - queued messages are returned");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_equal(xQueueSend(queue, 0x1u, msg), ReturnOK);
  unit_assert_equal(xQueueSend(queue, 0x2u, msg), ReturnOK);
  unit_assert_equal(xQueueSend(queue, 0x3u, msg), ReturnOK);
  unit_assert_true(mc_kernel_stats(&middle));
  unit_assert_true(middle.availableSpaceInBytes < before.availableSpaceInBytes);
  ok = true;

  for(i = 0x0u; i < 0x3u; i++) {
    message = null;

    if(ERROR(xQueueReceive(queue, &message)) || (null == message) || ERROR(xMemFree(message))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.successfulAllocations - after.successfulFrees, before.successfulAllocations - before.successfulFrees);
  unit_end();
  unit_begin("xMemGetKernelStats - heap allocations leave it unchanged");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&before));
  n = mc_fill_heap(0x100u);
  unit_assert_true(n > 0x10u);

  for(i = 0x0u; i < n; i += 0x3u) {
    (void) xMemFree(mc_ptrs[i]);
  }

  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(mc_stats_equal(&before, &after));
  unit_end();


  /* The statistics structure comes from the user heap, so a full heap means
   * no kernel statistics either */
  unit_begin("xMemGetKernelStats - fails on a full heap");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&before));
  full = mc_alloc(MC_REGION - MC_HEADER);
  unit_assert_not_null(full);
  raw = null;
  unit_assert_equal(xMemGetKernelStats(&raw), ReturnError);
  unit_assert_null(raw);
  unit_assert_equal(xMemFree(full), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(mc_stats_equal(&before, &after));
  unit_end();


  /* HeliOS.h, xMemGetKernelStats(): "Running out of kernel memory prevents
   * creating new tasks, queues, timers, and other kernel objects" */
  unit_begin("xMemGetKernelStats - exhaustion blocks new kernel objects");
  unit_assert_true(mc_fresh());
  n = 0x0u;

  while(n < MC_MAX_BLOCKS) {
    mc_queues[n] = null;

    if(ERROR(xQueueCreate(&mc_queues[n], CONFIG_QUEUE_MINIMUM_LIMIT))) {
      break;
    }

    n++;
  }

  unit_assert_true((n > 0x4u) && (n < MC_MAX_BLOCKS));
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(after.largestFreeEntryInBytes < MC_ALIGNUP(sizeof(Queue_t)));

  if((n > 0x4u) && (n < MC_MAX_BLOCKS)) {
    unit_assert_equal(xQueueDelete(mc_queues[n / 0x2u]), ReturnOK);
    unit_assert_equal(xQueueCreate(&again, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
    unit_assert_true(again == mc_queues[n / 0x2u]);
  }

  unit_end();
  unit_begin("xMemGetKernelStats - kernel object handles are aligned");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&task, 0x0u));
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_equal(xTimerCreate(&timer, 0x10u), ReturnOK);
  unit_assert_equal(xStreamCreate(&stream), ReturnOK);
  unit_assert_true(MC_IS_ALIGNED(task) && MC_IS_ALIGNED(queue) && MC_IS_ALIGNED(timer) && MC_IS_ALIGNED(stream));
  unit_end();


  /* config.h, CONFIG_MEMORY_REGION_SIZE: "HeliOS maintains two separate
   * memory regions (heap and kernel)" */
  unit_begin("xMem - heap and kernel regions do not overlap");
  heapBase = mc_heap_base();
  kernelBase = mc_kernel_base();
  unit_assert_true((null != heapBase) && (null != kernelBase));
  unit_assert_false(mc_overlap(heapBase, MC_REGION, kernelBase, MC_REGION));
  unit_end();

  return;
}


/*
 * ============================================================================
 * LOW-WATER MARK IN BOTH REGIONS
 * ============================================================================
 */
static void mc_low_water(void) {
  Size_t c = 0x0u;
  MemoryRegionStats_t heapStats;
  MemoryRegionStats_t kernelStats;


  unit_print("--- Contract: minimumEverFreeBytesRemaining ---");


  /* MemoryRegionStats_t: minimumEverFreeBytesRemaining is the lowest level
   * free space has reached. Free space now is one such level, so in both
   * regions, after every kind of allocation the kernel makes, the minimum
   * can never be above it. */
  for(c = 0x0u; c < MC_LOW_WATER_CASES; c++) {
    unit_begin(mc_low_water_names[c]);
    unit_assert_true(mc_low_water_setup(c));
    unit_assert_true(mc_heap_stats(&heapStats));
    unit_assert_true(mc_kernel_stats(&kernelStats));
    unit_assert_true(heapStats.minimumEverFreeBytesRemaining <= heapStats.availableSpaceInBytes);
    unit_assert_true(kernelStats.minimumEverFreeBytesRemaining <= kernelStats.availableSpaceInBytes);
    unit_end();
  }

  return;
}


/*
 * ============================================================================
 * HEAP CORRUPTION
 * ============================================================================
 */
static void mc_corruption(void) {
#if defined(MC_HAVE_POSIX_PROCESS)
    int result = 0;
    int code = 0;


    unit_print("--- Contract: heap corruption ---");


    /* HeliOS.h, xMemAlloc(): "Memory safety checks to prevent heap
     * corruption" and @return "ReturnError if allocation failed (...
     * memory system error)"; xMemFreeAll() lists "Error recovery: Clearing
     * all allocations after detecting heap corruption". A clobbered header
     * must be reported, not crash or hang the system. Each case runs in a
     * child process; the result is 0 for a normal exit, 1 for a crash and 2
     * for a hang. */
    unit_begin("xMemAlloc - reports a header clobbered by an overrun");
    result = mc_isolate(mc_iso_alloc_after_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xMemGetUsed - reports a header clobbered by an overrun");
    result = mc_isolate(mc_iso_used_after_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xMemGetHeapStats - reports a clobbered header");
    result = mc_isolate(mc_iso_stats_after_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xMemGetSize - rejects a block whose header was clobbered");
    result = mc_isolate(mc_iso_size_after_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xMemFree - rejects a block whose header was clobbered");
    result = mc_isolate(mc_iso_free_after_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xMemFreeAll - recovers a heap with a clobbered header");
    result = mc_isolate(mc_iso_freeall_after_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xMemFreeAll - recovers the heap after corruption was found");
    result = mc_isolate(mc_iso_freeall_after_detected_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xQueueCreate - works after heap corruption was found");
    result = mc_isolate(mc_iso_kernel_after_heap_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
    unit_begin("xMemFree - refused after heap corruption was found");
    result = mc_isolate(mc_iso_free_refused_after_overrun, MC_ISO_TIMEOUT_MS, &code);
    unit_assert_equal(result, MC_ISO_EXITED);
    unit_assert_equal(code, 0x0);
    unit_end();
#endif /* if defined(MC_HAVE_POSIX_PROCESS) */

  return;
}


/*
 * ============================================================================
 * RANDOMIZED ALLOCATION AND FREE SEQUENCES
 * ============================================================================
 */
static void mc_randomized(void) {
  McChurn_t *c = &mc_churn_state;
  Byte_t *base = null;
  Size_t used = 0xFFu;
  Word_t seed = 0x0u;
  Word_t corrupt = 0x0u;
  Word_t overlaps = 0x0u;
  Word_t outside = 0x0u;
  Word_t misaligned = 0x0u;
  Word_t inconsistent = 0x0u;
  Word_t errors = 0x0u;
  MemoryRegionStats_t initial;
  MemoryRegionStats_t after;


  unit_print("--- Contract: randomized churn ---");
  unit_begin("xMem - randomized churn keeps blocks intact and apart");
  base = mc_heap_base();
  unit_assert_not_null(base);
  unit_assert_true(mc_fresh());
  mc_churn(c, 0x1234567u, MC_CHURN_OPS, base);
  unit_assert_true(c->allocations > (MC_CHURN_OPS / 0x4u));
  unit_assert_equal(c->corrupt, 0x0u);
  unit_assert_equal(c->overlaps, 0x0u);
  unit_assert_equal(c->outside, 0x0u);
  unit_assert_equal(c->misaligned, 0x0u);
  unit_assert_equal(c->freeErrors, 0x0u);
  unit_end();
  unit_begin("xMem - randomized churn keeps statistics consistent");
  base = mc_heap_base();
  unit_assert_not_null(base);
  unit_assert_true(mc_fresh());
  mc_churn(c, 0xBADC0DEu, MC_CHURN_OPS, base);
  unit_assert_equal(c->statsErrors, 0x0u);
  unit_assert_equal(c->inconsistent, 0x0u);
  unit_end();
  unit_begin("xMem - randomized churn then freeing all restores heap");
  base = mc_heap_base();
  unit_assert_not_null(base);
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_heap_stats(&initial));
  mc_churn(c, 0x5EEDu, MC_CHURN_OPS, base);
  unit_assert_true(mc_churn_free_all(c));
  unit_assert_equal(xMemGetUsed(&used), ReturnOK);
  unit_assert_equal(used, 0x0u);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x1u);
  unit_assert_equal(after.availableSpaceInBytes, initial.availableSpaceInBytes);
  unit_assert_equal(after.largestFreeEntryInBytes, initial.largestFreeEntryInBytes);
  unit_end();
  unit_begin("xMem - randomized churn over many seeds");
  base = mc_heap_base();
  unit_assert_not_null(base);

  for(seed = 0x1u; seed <= 0x8u; seed++) {
    if(!mc_fresh()) {
      errors++;
      continue;
    }

    mc_churn(c, seed * 0x9E3779B9u, MC_CHURN_OPS / 0x2u, base);
    corrupt += c->corrupt;
    overlaps += c->overlaps;
    outside += c->outside;
    misaligned += c->misaligned;
    inconsistent += c->inconsistent;
    errors += c->freeErrors + c->statsErrors;

    if(!mc_churn_free_all(c) || ERROR(xMemGetUsed(&used)) || (0x0u != used)) {
      errors++;
    }
  }

  unit_assert_equal(corrupt, 0x0u);
  unit_assert_equal(overlaps, 0x0u);
  unit_assert_equal(outside, 0x0u);
  unit_assert_equal(misaligned, 0x0u);
  unit_assert_equal(inconsistent, 0x0u);
  unit_assert_equal(errors, 0x0u);
  unit_end();

  return;
}


/*
 * ============================================================================
 * xSystemInit
 * ============================================================================
 */
static void mc_system_init(void) {
  Byte_t *p = null;
  Size_t used0 = 0x0u;
  Size_t used1 = 0x0u;
  Size_t size = 0x0u;
  Base_t tasks = 0xFFu;
  Base_t id = 0x0u;
  Task_t *task = null;
  SystemInfo_t *info = null;
  MemoryRegionStats_t before;
  MemoryRegionStats_t after;
  union {
    HalfWord_t word;
    Byte_t bytes[2];
  } probe;


  unit_print("--- Contract: xSystemInit ---");
  unit_begin("xSystemInit - succeeds on a reset system");
  reset();
  unit_assert_equal(xSystemInit(), ReturnOK);
  unit_end();


  /* HeliOS.h, xSystemInit(): "The function maintains internal state to
   * detect and reject multiple initialization attempts, returning ReturnError
   * if called more than once" and "Subsequent calls will return
   * ReturnError". A repeated call must not wipe the running system. */
  unit_begin("xSystemInit - repeated call keeps heap allocations");
  unit_assert_true(mc_fresh());
  p = mc_alloc(0x40u);
  unit_assert_not_null(p);

  if(null != p) {
    mc_fill(p, 0x40u, 0x77u);
  }

  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(xSystemInit(), ReturnError);
  unit_assert_equal(xMemGetSize(p, &size), ReturnOK);
  unit_assert_true(mc_check(p, 0x40u, 0x77u));
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_end();
  unit_begin("xSystemInit - repeated call keeps kernel objects");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&task, 0x0u));
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_equal(xSystemInit(), ReturnError);
  unit_assert_equal(xTaskGetNumberOfTasks(&tasks), ReturnOK);
  unit_assert_equal(tasks, 0x1u);
  unit_assert_equal(xTaskGetId(task, &id), ReturnOK);
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(mc_stats_equal(&before, &after));
  unit_end();


  /* HeliOS.h, xSystemInit(): it "initializes the memory management
   * subsystem" so the system starts with empty memory regions and no
   * tasks */
  unit_begin("xSystemInit - leaves the heap empty");
  unit_assert_true(mc_fresh());
  used0 = 0xFFu;
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(used0, 0x0u);
  unit_assert_not_null(mc_alloc(MC_REGION - MC_HEADER));
  unit_end();
  unit_begin("xSystemInit - leaves the kernel region empty");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_equal(after.numberOfFreeBlocks, 0x1u);
  unit_assert_equal(after.availableSpaceInBytes, MC_REGION - MC_HEADER);
  unit_end();
  unit_begin("xSystemInit - starts with no tasks");
  unit_assert_true(mc_fresh());
  tasks = 0xFFu;
  unit_assert_equal(xTaskGetNumberOfTasks(&tasks), ReturnOK);
  unit_assert_equal(tasks, 0x0u);
  unit_end();
  unit_begin("xSystemInit - detects the host byte order");
  probe.word = 0x0102u;
  unit_assert_true(mc_fresh());
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->littleEndian, (0x02u == probe.bytes[0]) ? true : false);
  }

  unit_end();

  return;
}


/*
 * ============================================================================
 * xSystemGetSystemInfo
 * ============================================================================
 */
static void mc_system_info(void) {
  McFixture_t fx;
  char version[0x40];
  Byte_t *base = null;
  Size_t used0 = 0x0u;
  Size_t used1 = 0x0u;
  Size_t used2 = 0x0u;
  Size_t size = 0x0u;
  Size_t i = 0x0u;
  Base_t tasks = 0x0u;
  Base_t ok = false;
  Task_t *t1 = null;
  Task_t *t2 = null;
  Task_t *t3 = null;
  Queue_t *queue = null;
  SystemInfo_t *info = null;
  SystemInfo_t *info2 = null;
  SystemInfo_t *sentinel = (SystemInfo_t *) &mc_static_buffer[0];
  MemoryRegionStats_t before;
  MemoryRegionStats_t after;


  unit_print("--- Contract: xSystemGetSystemInfo ---");
  unit_begin("xSystemGetSystemInfo - rejects a null pointer");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xSystemGetSystemInfo(null), ReturnError);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();


  /* SystemInfo_t: productName is "always \"HeliOS\"" */
  unit_begin("xSystemGetSystemInfo - product name is HeliOS");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(OS_PRODUCT_NAME_SIZE, 0x6u);
    unit_assert_equal(memcmp(info->productName, "HeliOS", 0x6u), 0x0u);
    unit_assert_equal(memcmp(info->productName, OS_PRODUCT_NAME, OS_PRODUCT_NAME_SIZE), 0x0u);
  }

  unit_end();
  unit_begin("xSystemGetSystemInfo - version fields match the macros");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->majorVersion, OS_MAJOR_VERSION_NO);
    unit_assert_equal(info->minorVersion, OS_MINOR_VERSION_NO);
    unit_assert_equal(info->patchVersion, OS_PATCH_VERSION_NO);
  }

  unit_end();


  /* OS_VERSION_STRING is the version the console prints; it must be the
   * same major.minor.patch that xSystemGetSystemInfo() reports */
  unit_begin("xSystemGetSystemInfo - version matches OS_VERSION_STRING");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_not_null(info);

  if(null != info) {
    sprintf(version, "%u.%u.%u", (unsigned int) info->majorVersion, (unsigned int) info->minorVersion, (unsigned int) info->patchVersion);
    unit_assert_equal(strcmp(version, OS_VERSION_STRING), 0x0u);
  }

  unit_end();
  unit_begin("xSystemGetSystemInfo - task count is zero without tasks");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->numberOfTasks, 0x0u);
  }

  unit_end();
  unit_begin("xSystemGetSystemInfo - task count follows create, delete");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&t1, 0x0u));
  unit_assert_true(mc_create_task(&t2, 0x1u));
  unit_assert_true(mc_create_task(&t3, 0x2u));
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->numberOfTasks, 0x3u);
  }

  unit_assert_equal(xTaskDelete(t2), ReturnOK);
  unit_assert_equal(xSystemGetSystemInfo(&info2), ReturnOK);
  unit_assert_not_null(info2);

  if(null != info2) {
    unit_assert_equal(info2->numberOfTasks, 0x2u);
  }

  unit_end();
  unit_begin("xSystemGetSystemInfo - task count matches the task list");
  unit_assert_true(mc_fresh());
  unit_assert_true(mc_create_task(&t1, 0x0u));
  unit_assert_true(mc_create_task(&t2, 0x1u));
  unit_assert_equal(xTaskGetNumberOfTasks(&tasks), ReturnOK);
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->numberOfTasks, tasks);
  }

  unit_end();


  /* HeliOS.h, xSystemGetSystemInfo(): "Memory for the SystemInfo_t
   * structure is allocated from the user heap using xMemAlloc(). The caller
   * is responsible for freeing this memory using xMemFree()" */
  unit_begin("xSystemGetSystemInfo - result is a heap block to xMemFree");
  base = mc_heap_base();
  unit_assert_not_null(base);
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_true(mc_in_region(base, (const Byte_t *) info, sizeof(SystemInfo_t)));
  unit_assert_equal(xMemGetSize(info, &size), ReturnOK);
  unit_assert_equal(xMemFree(info), ReturnOK);
  unit_assert_equal(xMemFree(info), ReturnError);
  unit_end();
  unit_begin("xSystemGetSystemInfo - allocates from the heap only");
  unit_assert_true(mc_fresh());
  unit_assert_equal(xQueueCreate(&queue, CONFIG_QUEUE_MINIMUM_LIMIT), ReturnOK);
  unit_assert_true(mc_kernel_stats(&before));
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_true(used1 >= used0 + sizeof(SystemInfo_t));
  unit_assert_true(mc_kernel_stats(&after));
  unit_assert_true(mc_stats_equal(&before, &after));
  unit_assert_equal(xMemFree(info), ReturnOK);
  unit_assert_equal(xMemGetUsed(&used2), ReturnOK);
  unit_assert_equal(used2, used0);
  unit_end();
  unit_begin("xSystemGetSystemInfo - each call returns its own copy");
  unit_assert_true(mc_fresh());
  info = null;
  info2 = null;
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnOK);
  unit_assert_equal(xSystemGetSystemInfo(&info2), ReturnOK);
  unit_assert_true((null != info) && (null != info2) && (info != info2));

  if((null != info) && (null != info2)) {
    info->productName[0] = 'X';
    info->majorVersion = 0x7Fu;
    unit_assert_equal(info2->productName[0], 'H');
    unit_assert_equal(xMemFree(info), ReturnOK);
    unit_assert_equal(memcmp(info2->productName, "HeliOS", 0x6u), 0x0u);
    unit_assert_equal(info2->majorVersion, OS_MAJOR_VERSION_NO);
    unit_assert_equal(xMemFree(info2), ReturnOK);
  }

  unit_end();


  /* HeliOS.h, xSystemGetSystemInfo(): info_ "On failure, remains
   * unchanged" */
  unit_begin("xSystemGetSystemInfo - full heap fails, keeping info_");
  unit_assert_true(mc_fresh());
  unit_assert_not_null(mc_alloc(MC_REGION - MC_HEADER));
  info = sentinel;
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnError);
  unit_assert_true(info == sentinel);
  unit_end();
  unit_begin("xSystemGetSystemInfo - does not leak memory");
  unit_assert_true(mc_fixture(&fx));
  unit_assert_equal(xMemGetUsed(&used0), ReturnOK);
  unit_assert_true(mc_heap_stats(&before));
  ok = true;

  for(i = 0x0u; i < 0x1F4u; i++) {
    info = null;

    if(ERROR(xSystemGetSystemInfo(&info)) || ERROR(xMemFree(info))) {
      ok = false;
    }
  }

  unit_assert_true(ok);
  unit_assert_equal(xMemGetUsed(&used1), ReturnOK);
  unit_assert_equal(used1, used0);
  unit_assert_true(mc_heap_stats(&after));
  unit_assert_equal(after.availableSpaceInBytes, before.availableSpaceInBytes);
  unit_assert_equal(after.largestFreeEntryInBytes, before.largestFreeEntryInBytes);
  unit_assert_equal(after.numberOfFreeBlocks, before.numberOfFreeBlocks);
  unit_assert_equal(after.successfulAllocations - after.successfulFrees, before.successfulAllocations - before.successfulFrees);
  unit_assert_true(mc_fixture_intact(&fx));
  unit_end();


  /* HeliOS.h, xSystemGetSystemInfo() @return: "ReturnError if the operation
   * failed (e.g., info_ is null, memory allocation failed, system not
   * initialized)" */
  unit_begin("xSystemGetSystemInfo - fails before xSystemInit");
  reset();
  info = null;
  unit_assert_equal(xSystemGetSystemInfo(&info), ReturnError);
  unit_end();

  return;
}


/*
 * ============================================================================
 * xSystemAssert
 * ============================================================================
 */
static void mc_system_assert(void) {
  McFixture_t fx;
  Return_t ret = ReturnError;


  unit_print("--- Contract: xSystemAssert ---");
  unit_begin("xSystemAssert - does not change memory state");
  unit_assert_true(mc_fixture(&fx));
  ret = xSystemAssert(__FILE__, __LINE__);
  unit_assert_equal(ret, ReturnOK);
  MC_ASSERT_UNCHANGED(&fx);
  unit_end();
#if defined(MC_HAVE_POSIX_PROCESS)
    {
      char out[MC_CAPTURE_BYTES];
      Base_t captured = false;
      Base_t allOk = true;
      volatile Addr_t *addr = null;
      Size_t size = 0x0u;
      MemoryRegionStats_t *stats = null;
      SystemInfo_t *info = null;


      out[0] = '\0';


      /* HeliOS.h, xSystemAssert(): file_ and line_ "help identify exactly
       * where the assertion failed" */
      unit_begin("xSystemAssert - passes file and line to the handler");
      captured = mc_capture_begin();
      ret = xSystemAssert("mc_contract_probe.c", 0x1092);

      if(captured) {
        mc_capture_end(out, sizeof(out));
      }

      unit_assert_true(captured);
      unit_assert_equal(ret, ReturnOK);
      unit_assert_not_null(strstr(out, "mc_contract_probe.c"));
      unit_assert_not_null(strstr(out, "4242"));
      unit_end();
      unit_begin("xSystemAssert - passes zero and negative lines through");
      out[0] = '\0';
      captured = mc_capture_begin();
      ret = xSystemAssert("mc_zero_line.c", 0x0);

      if(OK(ret)) {
        ret = xSystemAssert("mc_negative_line.c", -0x7);
      }

      if(captured) {
        mc_capture_end(out, sizeof(out));
      }

      unit_assert_true(captured);
      unit_assert_equal(ret, ReturnOK);
      unit_assert_not_null(strstr(out, "mc_zero_line.c:0"));
      unit_assert_not_null(strstr(out, "mc_negative_line.c:-7"));
      unit_end();


      /* HeliOS.h, xSystemAssert(): CONFIG_ENABLE_SYSTEM_ASSERT turns on the
       * kernel's own internal assertions, which also call
       * CONFIG_SYSTEM_ASSERT_BEHAVIOR */
      unit_begin("xSystemAssert - kernel reports rejected syscalls");
      unit_assert_true(mc_fresh());
      out[0] = '\0';
      captured = mc_capture_begin();
      ret = xMemAlloc(null, 0x8u);

      if(captured) {
        mc_capture_end(out, sizeof(out));
      }

      unit_assert_true(captured);
      unit_assert_equal(ret, ReturnError);
      unit_assert_not_null(strstr(out, "mem.c"));
      unit_end();


      /* Assertions are for catching programming errors; a syscall that
       * succeeds has caught none */
      unit_begin("xSystemAssert - successful memory syscalls stay silent");
      unit_assert_true(mc_fresh());
      out[0] = '\0';
      captured = mc_capture_begin();
      allOk = OK(xMemAlloc(&addr, 0x40u)) ? true : false;
      allOk = (allOk && OK(xMemGetSize(addr, &size))) ? true : false;
      allOk = (allOk && OK(xMemGetUsed(&size))) ? true : false;
      allOk = (allOk && OK(xMemGetHeapStats(&stats)) && OK(xMemFree(stats))) ? true : false;
      allOk = (allOk && OK(xMemGetKernelStats(&stats)) && OK(xMemFree(stats))) ? true : false;
      allOk = (allOk && OK(xSystemGetSystemInfo(&info)) && OK(xMemFree(info))) ? true : false;
      allOk = (allOk && OK(xMemFree(addr))) ? true : false;
      allOk = (allOk && OK(xMemFreeAll())) ? true : false;

      if(captured) {
        mc_capture_end(out, sizeof(out));
      }

      unit_assert_true(captured);
      unit_assert_true(allOk);
      unit_assert_equal(strlen(out), 0x0u);
      unit_end();


      /* HeliOS.h, xMemFree(): "Passing null is safe and results in no
       * operation". With CONFIG_SYSTEM_ASSERT_BEHAVIOR set to halt, as
       * xSystemAssert() describes, an assertion here would stop the
       * system. */
      unit_begin("xMemFree - null raises no kernel assertion");
      unit_assert_true(mc_fresh());
      out[0] = '\0';
      captured = mc_capture_begin();
      ret = xMemFree(null);

      if(captured) {
        mc_capture_end(out, sizeof(out));
      }

      unit_assert_true(captured);
      unit_assert_equal(ret, ReturnOK);
      unit_assert_equal(strlen(out), 0x0u);
      unit_end();
    }
#endif /* if defined(MC_HAVE_POSIX_PROCESS) */

  return;
}


/*
 * ============================================================================
 * xSystemHalt
 * ============================================================================
 */
/* The allocator runs with interrupts masked. It must put back the state it
 * found: re-enabling interrupts unconditionally on the way out breaks any
 * caller that allocates or frees inside its own critical section, or from an
 * interrupt handler. The POSIX port simulates the interrupt mask so this can
 * be observed. */
static void mc_interrupt_state(void) {
  Byte_t *a = null;
  Byte_t *b = null;
  Size_t used = 0x0u;


  unit_print("--- Interrupt state across xMemAlloc() and xMemFree() ---");

  unit_begin("irq: allocation and free leave enabled interrupts enabled");
  reset();
  unit_assert_ok(xSystemInit());
  unit_assert_true(__PortInterruptsEnabled__());
  unit_assert_ok(xMemAlloc((volatile Addr_t **) &a, 0x20u));
  unit_assert_true(__PortInterruptsEnabled__());
  unit_assert_ok(xMemFree(a));
  unit_assert_true(__PortInterruptsEnabled__());
  unit_end();


  unit_begin("irq: allocation and free inside a critical section keep it masked");
  reset();
  unit_assert_ok(xSystemInit());
  __PortSetInterrupts__(false);
  a = null;
  unit_assert_ok(xMemAlloc((volatile Addr_t **) &a, 0x20u));
  unit_assert_false(__PortInterruptsEnabled__());
  b = null;
  unit_assert_ok(xMemAlloc((volatile Addr_t **) &b, 0x40u));
  unit_assert_false(__PortInterruptsEnabled__());
  unit_assert_ok(xMemFree(a));
  unit_assert_false(__PortInterruptsEnabled__());
  unit_assert_ok(xMemGetUsed(&used));
  unit_assert_false(__PortInterruptsEnabled__());
  unit_assert_ok(xMemFree(b));
  unit_assert_false(__PortInterruptsEnabled__());
  __PortSetInterrupts__(true);
  unit_end();


  unit_begin("irq: failed calls inside a critical section keep it masked");
  reset();
  unit_assert_ok(xSystemInit());
  __PortSetInterrupts__(false);
  a = null;
  unit_assert_not_ok(xMemAlloc((volatile Addr_t **) &a, 0x0u));
  unit_assert_false(__PortInterruptsEnabled__());
  unit_assert_not_ok(xMemAlloc((volatile Addr_t **) &a, (Size_t) -0x1));
  unit_assert_false(__PortInterruptsEnabled__());
  unit_assert_not_ok(xMemFree((Addr_t *) &used));
  unit_assert_false(__PortInterruptsEnabled__());
  __PortSetInterrupts__(true);
  unit_assert_not_ok(xMemFree((Addr_t *) &used));
  unit_assert_true(__PortInterruptsEnabled__());
  unit_end();


  unit_begin("irq: kernel allocations made by syscalls keep a critical section masked");
  {
    Task_t *task = null;


    reset();
    unit_assert_ok(xSystemInit());
    __PortSetInterrupts__(false);
    unit_assert_ok(xTaskCreate(&task, (const Byte_t *) "IRQTASK", mc_task, null));
    unit_assert_false(__PortInterruptsEnabled__());
    unit_assert_ok(xTaskDelete(task));
    unit_assert_false(__PortInterruptsEnabled__());
    __PortSetInterrupts__(true);
  }

  unit_end();
  reset();
}


static void mc_system_halt(void) {
#if defined(MC_HAVE_POSIX_PROCESS)
    int result = 0;
    int code = 0;


    unit_print("--- Contract: xSystemHalt ---");


    /* HeliOS.h, xSystemHalt(): "This function NEVER returns under normal
     * circumstances". It runs in a child process that is killed once the
     * wait is over. */
    unit_begin("xSystemHalt - never returns");
    result = mc_isolate(mc_iso_halt, MC_HALT_WAIT_MS, &code);
    unit_assert_equal(result, MC_ISO_TIMEOUT);
    unit_end();
#endif /* if defined(MC_HAVE_POSIX_PROCESS) */

  return;
}


void memory_contract_harness(void) {
  unit_print("=== MEMORY AND SYSTEM CONTRACT TEST SUITE ===");
  mc_alloc_positive();
  mc_alloc_negative();
  mc_alloc_boundaries();
  mc_free_positive();
  mc_free_negative();
  mc_free_all();
  mc_get_used();
  mc_get_size();
  mc_heap_statistics();
  mc_kernel_statistics();
  mc_low_water();
  mc_corruption();
  mc_randomized();
  mc_system_init();
  mc_system_info();
  mc_system_assert();
  mc_system_halt();
  mc_interrupt_state();
  reset();
  unit_print("=== MEMORY AND SYSTEM CONTRACT TEST SUITE COMPLETE ===");

  return;
}
