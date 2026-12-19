/*UNCRUSTIFY-OFF*/
/**
 * @file HeliOS.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Public API header for HeliOS embedded operating system applications
 *
 * This header file provides the complete public API for HeliOS, a lightweight
 * embedded operating system designed for resource-constrained microcontrollers.
 * It includes all type definitions, enumerations, and system call (syscall)
 * declarations needed to develop applications on HeliOS.
 *
 * HeliOS provides the following subsystems:
 * - Task Management: Create tasks and schedule them co-operatively or
 * event-driven
 * - Memory Management: A zero-initialised heap with block integrity checks,
 * separate from the kernel's own memory region
 * - Device I/O: Abstract device driver interface
 * - Timers: Software timers that tasks poll for expiry
 * - Queues: Inter-task message passing with FIFO semantics
 * - Streams: Byte-oriented data buffers for streaming I/O
 * - Filesystem: FAT32 filesystem support with block device abstraction
 * - Console: UNIX-like command-line interface for system diagnostics and filesystem operations
 *
 * The device I/O, filesystem and console subsystems are built only when
 * CONFIG_ENABLE_IO_SUBSYSTEM is defined (see config.h).
 *
 * All HeliOS system calls follow the naming convention xSubsystem*() where
 * x is the prefix for public APIs and Subsystem identifies the functional area
 * (e.g., xTask, xMem, xQueue). Every syscall returns a Return_t. A syscall that
 * returns memory allocates it from the heap, and the caller frees it with
 * xMemFree().
 *
 * @copyright
 * (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef HELIOS_H_
  #define HELIOS_H_

  #include "posix.h"

  #include <stdint.h>

  #include "config.h"
  #include "defines.h"

  #if defined(DEREF_TASKPARM)
    #undef DEREF_TASKPARM
  #endif /* if defined(DEREF_TASKPARM) */


  /**
   * @brief Macro to access the data a task parameter points to
   *
   * DEREF_TASKPARM(type_, ptr_) converts the task parameter ptr_ (a
   * TaskParm_t *) to a pointer to type_ and dereferences it. The result is an
   * lvalue, so the task can both read and change the data.
   *
   * @code
   * void counter(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   DEREF_TASKPARM(Word_t, parm_)++;
   * }
   * @endcode
   *
   * @sa TaskParm_t
   * @sa xTaskCreate()
   *
   */
  #define DEREF_TASKPARM(type_, ptr_) (*((type_ *) (ptr_)))


  #ifndef TASKSTATE_T_
    /** @cond INCLUDE_GUARD */
    #define TASKSTATE_T_
    /** @endcond */


    /**
     * @brief Enumerated type for the state of a task
     *
     * The state of a task decides whether the scheduler runs it:
     * - TaskStateSuspended: the task is not run. Tasks start in this state.
     * - TaskStateRunning: the task is run co-operatively, and its period is
     * ignored. On each pass the scheduler runs one running task: the one with
     * the least total runtime or, if several are equal, the one that ran least
     * recently.
     * - TaskStateWaiting: the task is event-driven. The scheduler runs it when
     * it has a direct to task notification pending (xTaskNotifyGive()) or when
     * its task timer period (xTaskChangePeriod()) has elapsed.
     *
     * xTaskResume(), xTaskSuspend() and xTaskWait() set the state. The task
     * watchdog timer also suspends a task whose last run took longer than its
     * watchdog period (see xTaskChangeWDPeriod()).
     *
     * @note HeliOS multitasking is co-operative: a task runs until its function
     * returns.
     *
     * @sa xTaskResume()
     * @sa xTaskSuspend()
     * @sa xTaskWait()
     * @sa xTaskGetTaskState()
     *
     */
    typedef enum TaskState_e {
      TaskStateSuspended, /**< The task is not run. This is the state of a new
                           * task, and the state set by xTaskSuspend(). */
      TaskStateRunning, /**< The task is run co-operatively, when it has the
                         * least total runtime of the running tasks; its
                         * period is ignored. Set by xTaskResume(). */
      TaskStateWaiting /**< The task is run only when a notification is pending
                        * or its task timer period has elapsed. Set by
                        * xTaskWait(). */
    } TaskState_t;
  #endif /* ifndef TASKSTATE_T_ */


  #ifndef SCHEDULERSTATE_T_
    /** @cond INCLUDE_GUARD */
    #define SCHEDULERSTATE_T_
    /** @endcond */


    /**
     * @brief Enumerated type for the state of the scheduler
     *
     * The scheduler is in one of the two states of SchedulerState_t.
     * xTaskSuspendAll() and xTaskResumeAll() set the state, and
     * xTaskGetSchedulerState() returns it. The state is SchedulerStateRunning
     * until xTaskSuspendAll() is called.
     *
     * @sa xTaskSuspendAll()
     * @sa xTaskResumeAll()
     * @sa xTaskGetSchedulerState()
     * @sa xTaskStartScheduler()
     *
     */
    typedef enum SchedulerState_e {
      SchedulerStateSuspended,
      /**< State set by xTaskSuspendAll(). xTaskStartScheduler() stops running
       * tasks and returns, and while the scheduler is suspended a call to
       * xTaskStartScheduler() returns at once. */
      SchedulerStateRunning /**< The initial state, and the state set by
                             * xTaskResumeAll(). xTaskStartScheduler() runs
                             * tasks until xTaskSuspendAll() is called. */
    } SchedulerState_t;
  #endif /* ifndef SCHEDULERSTATE_T_ */


  #ifndef RETURN_T_
    /** @cond INCLUDE_GUARD */
    #define RETURN_T_
    /** @endcond */


    /**
     * @brief Enumerated type for syscall return type
     *
     * All HeliOS syscalls return the Return_t type which can either be ReturnOK
     * or ReturnError. The C macros OK() and ERROR() can be used as a more
     * concise way of checking the return value of a syscall (e.g.,
     * if(OK(xMemGetUsed(&size))) {} or if(ERROR(xMemGetUsed(&size))) {}).
     *
     * @sa OK()
     * @sa ERROR()
     *
     */
    typedef enum Return_e {
      ReturnOK, /**< Return value if the syscall was successful. */
      ReturnError /**< Return value if the syscall failed. */
    } Return_t;
  #endif /* ifndef RETURN_T_ */


  #ifndef TASKPARM_T_
    /** @cond INCLUDE_GUARD */
    #define TASKPARM_T_
    /** @endcond */


    /**
     * @brief Data type for the task parameter
     *
     * A task parameter is a pointer given to xTaskCreate(). The scheduler passes
     * it to the task's function each time the task runs, so it can point to any
     * data the task needs. The application owns that data: if it allocated it
     * with xMemAlloc(), it frees it with xMemFree() once no task uses it.
     * DEREF_TASKPARM() accesses the data through the pointer.
     *
     * @sa DEREF_TASKPARM()
     * @sa xTaskCreate()
     * @sa xMemAlloc()
     * @sa xMemFree()
     *
     */
    typedef VOID_TYPE TaskParm_t;
  #endif /* ifndef TASKPARM_T_ */


  #ifndef BASE_T_
    /** @cond INCLUDE_GUARD */
    #define BASE_T_
    /** @endcond */


    /**
     * @brief Data type for the base type
     *
     * The Base_t type is a simple data type often used as an argument or result
     * type for syscalls when the value is known not to exceed its 8-bit width
     * and no data structure requirements exist. There are no guarantees the
     * Base_t will always be 8-bits wide. If an 8-bit data type is needed that is
     * guaranteed to remain 8-bits wide, the Byte_t data type should be used.
     *
     * A Base_t that holds a truth value, such as the result of
     * xQueueIsQueueEmpty(), is nonzero for true and zero for false. The kernel
     * stores true as 0xFF, the value of true in C. In C++, Arduino sketches
     * included, HeliOS.h does not define true and false, so true is the C++
     * keyword with the value 1. Test such a value with if(value) or
     * if(0 != value), never with == true.
     *
     * @sa Byte_t
     *
     */
    typedef UINT8_TYPE Base_t;
  #endif /* ifndef BASE_T_ */


  #ifndef BYTE_T_
    /** @cond INCLUDE_GUARD */
    #define BYTE_T_
    /** @endcond */


    /**
     * @brief Data type for an 8-bit wide byte
     *
     * The Byte_t type is an 8-bit wide unsigned data type and is guaranteed to
     * always be 8-bits wide. Task names, notification values and message values
     * are arrays of Byte_t, so pass a string literal to a syscall with a cast,
     * e.g. (const Byte_t *) "Blink".
     *
     * @sa Base_t
     *
     */
    typedef UINT8_TYPE Byte_t;
  #endif /* ifndef BYTE_T_ */


  #ifndef ADDR_T_
    /** @cond INCLUDE_GUARD */
    #define ADDR_T_
    /** @endcond */


    /**
     * @brief Data type for a pointer to a memory address
     *
     * Addr_t is void, so an Addr_t * is a generic pointer. Syscalls such as
     * xMemAlloc() and xMemFree() use it to pass addresses between the
     * application and the kernel. The application does not need to use Addr_t
     * for its own pointers.
     *
     * @sa xMemAlloc()
     * @sa xMemFree()
     *
     */
    typedef VOID_TYPE Addr_t;
  #endif /* ifndef ADDR_T_ */


  #ifndef SIZE_T_
    /** @cond INCLUDE_GUARD */
    #define SIZE_T_
    /** @endcond */


    /**
     * @brief Data type for the storage requirements of an object in memory
     *
     * The Size_t type is used for the storage requirements of an object in
     * memory and is always represented in bytes. It is the C library size_t.
     *
     */
    typedef SIZE_TYPE Size_t;
  #endif /* ifndef SIZE_T_ */


  #ifndef HALFWORD_T_
    /** @cond INCLUDE_GUARD */
    #define HALFWORD_T_
    /** @endcond */


    /**
     * @brief Data type for a 16-bit half word
     *
     * The HalfWord_t type is a 16-bit wide unsigned data type and is guaranteed
     * to always be 16-bits wide.
     *
     * @sa Word_t
     *
     */
    typedef UINT16_TYPE HalfWord_t;
  #endif /* ifndef HALFWORD_T_ */


  #ifndef WORD_T_
    /** @cond INCLUDE_GUARD */
    #define WORD_T_
    /** @endcond */


    /**
     * @brief Data type for a 32-bit word
     *
     * The Word_t type is a 32-bit wide unsigned data type and is guaranteed to
     * always be 32-bits wide.
     *
     * @sa HalfWord_t
     *
     */
    typedef UINT32_TYPE Word_t;
  #endif /* ifndef WORD_T_ */


  #ifndef TICKS_T_
    /** @cond INCLUDE_GUARD */
    #define TICKS_T_
    /** @endcond */


    /**
     * @brief Data type for system ticks
     *
     * The Ticks_t type is a 32-bit unsigned type that stores ticks from the
     * system clock. On the Arduino and POSIX ports a tick is one millisecond,
     * so a Ticks_t wraps around after about 49.7 days. On other ports the
     * length of a tick depends on the system clock configuration.
     *
     */
    typedef UINT32_TYPE Ticks_t;
  #endif /* ifndef TICKS_T_ */


  #ifndef TASK_T_
    /** @cond INCLUDE_GUARD */
    #define TASK_T_
    /** @endcond */


    /**
     * @brief Data type for a task
     *
     * Task_t is opaque. xTaskCreate() returns a Task_t * handle, which the
     * application passes to the other task syscalls. The kernel allocates the
     * task from the kernel memory region, and xTaskDelete() frees it.
     *
     * @sa xTaskCreate()
     * @sa xTaskDelete()
     *
     */
    typedef VOID_TYPE Task_t;
  #endif /* ifndef TASK_T_ */


  #ifndef TIMER_T_
    /** @cond INCLUDE_GUARD */
    #define TIMER_T_
    /** @endcond */


    /**
     * @brief Data type for a timer
     *
     * Timer_t is opaque. xTimerCreate() returns a Timer_t * handle, which the
     * application passes to the other timer syscalls. The kernel allocates the
     * timer from the kernel memory region, and xTimerDelete() frees it.
     *
     * @sa xTimerCreate()
     * @sa xTimerDelete()
     *
     */
    typedef VOID_TYPE Timer_t;
  #endif /* ifndef TIMER_T_ */


  #ifndef QUEUE_T_
    /** @cond INCLUDE_GUARD */
    #define QUEUE_T_
    /** @endcond */


    /**
     * @brief Data type for a queue
     *
     * Queue_t is opaque. xQueueCreate() returns a Queue_t * handle, which the
     * application passes to the other queue syscalls. The kernel allocates the
     * queue and its messages from the kernel memory region, and xQueueDelete()
     * frees them.
     *
     * @sa xQueueCreate()
     * @sa xQueueDelete()
     *
     */
    typedef VOID_TYPE Queue_t;
  #endif /* ifndef QUEUE_T_ */


  #ifndef STREAMBUFFER_T_
    /** @cond INCLUDE_GUARD */
    #define STREAMBUFFER_T_
    /** @endcond */


    /**
     * @brief Data type for a stream buffer
     *
     * StreamBuffer_t is opaque. xStreamCreate() returns a StreamBuffer_t *
     * handle, which the application passes to the other stream syscalls. The
     * kernel allocates the stream buffer from the kernel memory region, and
     * xStreamDelete() frees it.
     *
     * @sa xStreamCreate()
     * @sa xStreamDelete()
     *
     */
    typedef VOID_TYPE StreamBuffer_t;
  #endif /* ifndef STREAMBUFFER_T_ */


  #ifndef VOLUME_T_
    /** @cond INCLUDE_GUARD */
    #define VOLUME_T_
    /** @endcond */


    /**
     * @brief Data type for a mounted FAT32 volume
     *
     * A Volume_t is an opaque handle. xFSMount() creates one and xFSUnmount()
     * releases it; an application only passes the pointer to the filesystem
     * syscalls and never reads or writes what it points to.
     *
     * @sa xFSMount()
     * @sa xFSUnmount()
     *
     */
    typedef VOID_TYPE Volume_t;
  #endif /* ifndef VOLUME_T_ */


  #ifndef FILE_T_
    /** @cond INCLUDE_GUARD */
    #define FILE_T_
    /** @endcond */


    /**
     * @brief Data type for an open file
     *
     * A File_t is an opaque handle. xFileOpen() creates one and xFileClose()
     * releases it; an application only passes the pointer to the file syscalls
     * and never reads or writes what it points to.
     *
     * @sa xFileOpen()
     * @sa xFileClose()
     *
     */
    typedef VOID_TYPE File_t;
  #endif /* ifndef FILE_T_ */


  #ifndef DIR_T_
    /** @cond INCLUDE_GUARD */
    #define DIR_T_
    /** @endcond */


    /**
     * @brief Data type for an open directory
     *
     * A Dir_t is an opaque handle. xDirOpen() creates one and xDirClose()
     * releases it; an application only passes the pointer to the directory
     * syscalls and never reads or writes what it points to.
     *
     * @sa xDirOpen()
     * @sa xDirClose()
     *
     */
    typedef VOID_TYPE Dir_t;
  #endif /* ifndef DIR_T_ */


  /**
   * @brief Data type for a directory handle
   *
   * @sa Dir_t
   * @sa xDirOpen()
   * @sa xDirClose()
   *
   */
  /**
   * @brief Data structure for directory entry information
   *
   * @sa DirEntry_t *
   * @sa xDirRead()
   * @sa xFileGetInfo()
   *
   */

  #ifndef DIRENTRY_T_
    #define DIRENTRY_T_
    typedef struct DirEntry_s {
      Base_t valid;
      Byte_t name[256];
      Word_t size;
      Word_t firstCluster;
      Base_t isDirectory;
      Base_t isReadOnly;
      Base_t isHidden;
      Base_t isSystem;
    } DirEntry_t;
  #endif /* ifndef DIRENTRY_T_ */


  /**
   * @brief Data type for a directory entry
   *
   * @sa DirEntry_t
   * @sa xDirRead()
   * @sa xFileGetInfo()
   *
   */
  /**
   * @brief Data structure for volume information
   *
   * @sa VolumeInfo_t *
   * @sa xFSGetVolumeInfo()
   *
   */

  #ifndef VOLUMEINFO_T_
    #define VOLUMEINFO_T_
    typedef struct VolumeInfo_s {
      Base_t valid;
      Word_t totalClusters;
      Word_t freeClusters;
      Word_t totalBytes;
      Word_t freeBytes;
      HalfWord_t bytesPerSector;
      Byte_t sectorsPerCluster;
      Word_t bytesPerCluster;
    } VolumeInfo_t;
  #endif /* ifndef VOLUMEINFO_T_ */


  #ifndef TASKNOTIFICATION_T_
    /** @cond INCLUDE_GUARD */
    #define TASKNOTIFICATION_T_
    /** @endcond */


    /**
     * @brief Data structure for a direct to task notification
     *
     * xTaskNotifyTake() returns a task's pending notification in a
     * TaskNotification_t that it allocates from the heap. The caller frees it
     * with xMemFree(). xTaskNotifyGive() sends a notification; it takes the
     * value and its length directly, not a TaskNotification_t. A task in the
     * waiting state (see xTaskWait()) is run as soon as it has a notification
     * pending.
     *
     * @sa xTaskNotifyGive()
     * @sa xTaskNotifyTake()
     * @sa xTaskNotificationIsWaiting()
     * @sa xTaskNotifyStateClear()
     * @sa CONFIG_NOTIFICATION_VALUE_BYTES
     *
     */
    typedef struct TaskNotification_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The number of bytes of notificationValue that hold the notification,
       * from 0 to CONFIG_NOTIFICATION_VALUE_BYTES (default 8). */
      Base_t notificationBytes;
      /** The notification value. The bytes after the first notificationBytes
       * bytes are zero. It is not NUL-terminated. */
      Byte_t notificationValue[CONFIG_NOTIFICATION_VALUE_BYTES];
    } TaskNotification_t;
  #endif /* ifndef TASKNOTIFICATION_T_ */


  #ifndef TASKRUNTIMESTATS_T_
    /** @cond INCLUDE_GUARD */
    #define TASKRUNTIMESTATS_T_
    /** @endcond */


    /**
     * @brief Data structure for task runtime statistics
     *
     * xTaskGetTaskRunTimeStats() returns one TaskRunTimeStats_t, and
     * xTaskGetAllRunTimeStats() returns an array with one element per task.
     * Both allocate the result from the heap, and the caller frees it with
     * xMemFree(). TaskInfo_t holds the same statistics plus the task's name and
     * state.
     *
     * @sa xTaskGetTaskRunTimeStats()
     * @sa xTaskGetAllRunTimeStats()
     * @sa TaskInfo_t
     *
     */
    typedef struct TaskRunTimeStats_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The ID of the task, as returned by xTaskGetId(). */
      Base_t id;
      /** The duration in ticks of the task's last run. */
      Ticks_t lastRunTime;
      /** The total duration in ticks of all of the task's runs. If any task's
       * total overflows, the scheduler resets the total of every task to its
       * lastRunTime. */
      Ticks_t totalRunTime;
    } TaskRunTimeStats_t;
  #endif /* ifndef TASKRUNTIMESTATS_T_ */


  #ifndef MEMORYREGIONSTATS_T_
    /** @cond INCLUDE_GUARD */
    #define MEMORYREGIONSTATS_T_
    /** @endcond */


    /**
     * @brief Data structure for memory region statistics
     *
     * xMemGetHeapStats() and xMemGetKernelStats() return the statistics of the
     * heap and of the kernel memory region in a MemoryRegionStats_t that they
     * allocate from the heap. The caller frees it with xMemFree().
     *
     * Each memory region is CONFIG_MEMORY_REGION_SIZE bytes (default 512) and
     * is divided into blocks. Each block is a header followed by the block's
     * usable bytes. The sizes below count usable bytes only, not headers. The
     * counters and the low-water mark start again whenever a region is
     * initialised: both regions by xSystemInit(), and the heap again by
     * xMemFreeAll().
     *
     * @sa xMemGetHeapStats()
     * @sa xMemGetKernelStats()
     * @sa CONFIG_MEMORY_REGION_SIZE
     *
     */
    typedef struct MemoryRegionStats_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The size in bytes of the largest free block. This is the largest
       * allocation the region can satisfy now. */
      Word_t largestFreeEntryInBytes;
      /** The size in bytes of the smallest free block, or zero if there is no
       * free block. */
      Word_t smallestFreeEntryInBytes;
      /** The number of free blocks. */
      Word_t numberOfFreeBlocks;
      /** The total size in bytes of all free blocks. Because an allocation
       * needs one contiguous block, a smaller allocation can still fail; see
       * largestFreeEntryInBytes. */
      Word_t availableSpaceInBytes;
      /** The number of successful allocations from the region. The counter is
       * 32 bits wide and wraps around. */
      Word_t successfulAllocations;
      /** The number of successful frees to the region, not counting
       * xMemFree(null). The counter is 32 bits wide and wraps around. */
      Word_t successfulFrees;
      /** The low-water mark of free memory: the lowest value of
       * availableSpaceInBytes since the region was initialised. It starts at
       * CONFIG_MEMORY_REGION_SIZE less the size of one block header. */
      Word_t minimumEverFreeBytesRemaining;
    } MemoryRegionStats_t;
  #endif /* ifndef MEMORYREGIONSTATS_T_ */


  #ifndef TASKINFO_T_
    /** @cond INCLUDE_GUARD */
    #define TASKINFO_T_
    /** @endcond */


    /**
     * @brief Data structure for information about a task
     *
     * xTaskGetTaskInfo() returns one TaskInfo_t, and xTaskGetAllTaskInfo()
     * returns an array with one element per task. Both allocate the result from
     * the heap, and the caller frees it with xMemFree(). TaskInfo_t holds the
     * runtime statistics of TaskRunTimeStats_t plus the task's name and state.
     * If only the statistics are needed, use TaskRunTimeStats_t, which is
     * smaller.
     *
     * @sa xTaskGetTaskInfo()
     * @sa xTaskGetAllTaskInfo()
     * @sa TaskRunTimeStats_t
     * @sa CONFIG_TASK_NAME_BYTES
     *
     */
    typedef struct TaskInfo_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The ID of the task, as returned by xTaskGetId(). */
      Base_t id;
      /** The name of the task: the bytes of the name given to xTaskCreate()
       * up to its first NUL byte, at most CONFIG_TASK_NAME_BYTES (default 8)
       * of them, padded with zero bytes. A name that fills the field is not
       * NUL-terminated, so print it with a length, e.g. with the printf()
       * format "%.*s". */
      Byte_t name[CONFIG_TASK_NAME_BYTES];
      /** The state of the task, one of the three TaskState_t states. */
      TaskState_t state;
      /** The duration in ticks of the task's last run. */
      Ticks_t lastRunTime;
      /** The total duration in ticks of all of the task's runs. If any task's
       * total overflows, the scheduler resets the total of every task to its
       * lastRunTime. */
      Ticks_t totalRunTime;
    } TaskInfo_t;
  #endif /* ifndef TASKINFO_T_ */


  #ifndef QUEUEMESSAGE_T_
    /** @cond INCLUDE_GUARD */
    #define QUEUEMESSAGE_T_
    /** @endcond */


    /**
     * @brief Data structure for a queue message
     *
     * xQueuePeek() and xQueueReceive() return a copy of the message at the head
     * of a queue in a QueueMessage_t that they allocate from the heap. The
     * caller frees it with xMemFree(). xQueueSend() sends a message; it takes
     * the value and its length directly, not a QueueMessage_t.
     *
     * @sa xQueueSend()
     * @sa xQueuePeek()
     * @sa xQueueReceive()
     * @sa CONFIG_MESSAGE_VALUE_BYTES
     *
     */
    typedef struct QueueMessage_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The number of bytes of messageValue that hold the message, from 1 to
       * CONFIG_MESSAGE_VALUE_BYTES (default 8). */
      Base_t messageBytes;
      /** The message value. The bytes after the first messageBytes bytes are
       * zero. It is not NUL-terminated. */
      Byte_t messageValue[CONFIG_MESSAGE_VALUE_BYTES];
    } QueueMessage_t;
  #endif /* ifndef QUEUEMESSAGE_T_ */


  #ifndef SYSTEMINFO_T_
    /** @cond INCLUDE_GUARD */
    #define SYSTEMINFO_T_
    /** @endcond */


    /**
     * @brief Data structure for information about the HeliOS system
     *
     * xSystemGetSystemInfo() returns a SystemInfo_t that it allocates from the
     * heap. The caller frees it with xMemFree().
     *
     * @sa xSystemGetSystemInfo()
     *
     */
    typedef struct SystemInfo_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The product name, "HeliOS". It fills all OS_PRODUCT_NAME_SIZE (6)
       * bytes and is not NUL-terminated, so print it with a length, e.g. with
       * the printf() format "%.*s". */
      Byte_t productName[OS_PRODUCT_NAME_SIZE];
      /** The major version number of HeliOS (x in x.y.z). */
      Base_t majorVersion;
      /** The minor version number of HeliOS (y in x.y.z). */
      Base_t minorVersion;
      /** The patch version number of HeliOS (z in x.y.z). */
      Base_t patchVersion;
      /** The number of tasks, in any state. */
      Base_t numberOfTasks;
      /** Nonzero (0xFF) if the system is little-endian, zero if it is
       * big-endian. Test it with if(littleEndian), not with == true (see
       * Base_t). xSystemInit() detects the byte order. */
      Base_t littleEndian;
    } SystemInfo_t;
  #endif /* ifndef SYSTEMINFO_T_ */


  #ifdef __cplusplus
    extern "C" {
  #endif /* ifdef __cplusplus */


  /**
   * @brief Register a device driver with HeliOS
   *
   * Calls the driver's self-register function once. That function adds one or
   * more devices to the kernel's device list by calling `__RegisterDevice__()`.
   * Each device is identified by a 16-bit unique ID (UID), which the other
   * device syscalls take as their first argument. Registration calls none of
   * the driver's callbacks, so call xDeviceInitDevice() next.
   *
   * The device syscalls are built only when CONFIG_ENABLE_IO_SUBSYSTEM is
   * defined. HeliOS.h declares them in every build, so without that option a
   * call to one of them fails to link. They may be called before or after
   * xTaskStartScheduler(). A registered device cannot be unregistered.
   *
   * The drivers in drivers/ register the UIDs 0x0100 (RAMDISK0), 0x0200
   * (USART_TX), 0x1000 (BLOCKDEV) and 0x2000 (CHARDEV0). The filesystem uses
   * the device with UID CONFIG_FS_BLOCK_DEVICE_UID (default 0x1000) and the
   * console the one with UID CONFIG_CHAR_DEVICE_UID (default 0x2000).
   *
   * @par Writing a driver
   * Device_t, DeviceState_t and DeviceMode_t are defined in the kernel header
   * src/types.h, `__RegisterDevice__()` is declared in src/device.h and
   * `__KernelAllocateMemory__()` in src/mem.h; none of them is in HeliOS.h. A
   * driver includes the kernel headers as drivers/template/driver.h does, and
   * drivers/template/driver.c is a skeleton to start from. The self-register
   * function passes `__RegisterDevice__()` the UID (not zero and not used by
   * another device), a name (see CONFIG_DEVICE_NAME_BYTES), the initial
   * DeviceState_t and DeviceMode_t, and six callbacks, none of which may be
   * null. Each callback returns ReturnOK or ReturnError, and the syscall that
   * called it passes the result on:
   * - init(device_) is called by xDeviceInitDevice().
   * - config(device_, size_, config_) is called by xDeviceConfigDevice() with a
   *   kernel copy of the caller's buffer. It may change the copy and lower the
   *   size (not to zero) to send data back to the caller.
   * - write(device_, size_, data_) is called by xDeviceWrite() with a kernel
   *   copy of the caller's data. It may change the size to the number of
   *   bytes it wrote.
   * - read(device_, size_, data_) is called by xDeviceRead() with the number of
   *   bytes the caller asked for. On success it either returns a buffer
   *   allocated with `__KernelAllocateMemory__()` and sets the size to its
   *   length, or sets the size to zero when it has no data. The kernel copies
   *   the buffer to the heap and frees it.
   * - simple_write(device_, data_) and simple_read(device_, data_) are called
   *   by xDeviceSimpleWrite() and xDeviceSimpleRead() and move one byte.
   *
   * A driver may change its device's state, mode and available fields at any
   * time, for example in a callback. The four I/O syscalls refuse a device
   * that is not in DeviceStateRunning or whose mode does not allow the
   * transfer, and xDeviceIsAvailable() returns the available field. The kernel
   * never changes these fields after registration. Every driver should set
   * the available field, and say in its documentation what it means for its
   * device.
   *
   * A driver's self-register function, in a driver source file that includes
   * the kernel headers:
   * @code
   * Return_t MYDEV_self_register(void) {
   *   return __RegisterDevice__(0x3000u, (const Byte_t *) "MYDEV",
   *                             DeviceStateRunning, DeviceModeReadWrite,
   *                             MYDEV_init, MYDEV_config, MYDEV_read,
   *                             MYDEV_write, MYDEV_simple_read,
   *                             MYDEV_simple_write);
   * }
   * @endcode
   *
   * Registering and initializing that device and CHARDEV0 at startup:
   * @code
   * int main(void) {
   *   if (OK(xSystemInit()) &&
   *       OK(xDeviceRegisterDevice(MYDEV_self_register)) &&
   *       OK(xDeviceInitDevice(0x3000u)) &&
   *       OK(xDeviceRegisterDevice(CHARDEV0_self_register)) &&
   *       OK(xDeviceInitDevice(0x2000u))) {
   *     startApplication();
   *   }
   *
   *   xSystemHalt();
   *
   *   return 0;
   * }
   * @endcode
   *
   * @param[in] device_self_register_ The driver's self-register function, by
   *                                  convention named NAME_self_register(),
   *                                  for example CHARDEV0_self_register().
   *
   * @return ReturnOK if the function returned ReturnOK and registered at least
   *         one device. ReturnError if device_self_register_ is null, the
   *         function returned ReturnError (for example because
   *         `__RegisterDevice__()` refused a zero or duplicate UID, a null name
   *         or callback, or could not allocate kernel memory), or it returned
   *         ReturnOK without registering a device. A device with a duplicate
   *         UID is not registered; the first device with that UID is kept.
   *
   * @sa xDeviceInitDevice()
   * @sa xDeviceConfigDevice()
   * @sa xDeviceIsAvailable()
   * @sa CONFIG_ENABLE_IO_SUBSYSTEM
   * @sa CONFIG_DEVICE_NAME_BYTES
   */
  Return_t xDeviceRegisterDevice(Return_t (*device_self_register_)());


  /**
   * @brief Query a device's availability flag
   *
   * Returns the available field of the device with UID uid_. The kernel sets
   * the field to zero when the device is registered and never changes it;
   * only the device's driver does, so what "available" means (for example,
   * that received data is waiting) is defined by the driver's author. The
   * drivers shipped in drivers/ set it as follows:
   * - RAMDISK0: set by xDeviceInitDevice().
   * - BLOCKDEV: set when it accepts a BLOCK_CMD_CONFIG request, cleared by
   *   xDeviceInitDevice().
   * - CHARDEV0: set when it accepts a CHAR_CMD_CONFIG request, cleared by
   *   xDeviceInitDevice().
   * - USART_TX: set while received bytes wait in its receive buffer. Its
   *   receive interrupt sets it; a read that empties the buffer, or
   *   xDeviceInitDevice(), clears it.
   *
   * The call reads the field only: it calls no driver code, allocates no
   * memory, and works whatever the device's state and mode.
   *
   * @code
   * #define SENSOR_UID 0x3000u
   *
   * void sensorTask(Task_t *task_, TaskParm_t *parm_) {
   *   Base_t available = 0x0u;
   *   Size_t size = 0x4u;
   *   Byte_t *data = null;
   *
   *   if (OK(xDeviceIsAvailable(SENSOR_UID, &available)) && available &&
   *       OK(xDeviceRead(SENSOR_UID, &size, (Addr_t **) &data)) &&
   *       (0x0u < size)) {
   *     useReading(data, size);
   *     xMemFree(data);
   *   }
   * }
   * @endcode
   *
   * @param[in]  uid_ UID of a registered device.
   * @param[out] res_ Receives the device's available field: non-zero if the
   *                  driver marked the device available, zero otherwise. Test
   *                  it with if (res) or res != 0, not res == true. Not
   *                  changed if the call fails.
   *
   * @return ReturnOK if res_ was set. ReturnError if uid_ is zero, res_ is
   *         null, or no registered device has the UID uid_.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDeviceRegisterDevice()
   * @sa xDeviceRead()
   */
  Return_t xDeviceIsAvailable(const HalfWord_t uid_, Base_t *res_);


  /**
   * @brief Write one byte to a device
   *
   * Passes data_ to the simple_write callback of the device's driver. On
   * success the device's count of bytes written goes up by one. No memory is
   * allocated. Whether the driver sends the byte at once or buffers it, and
   * whether it waits for the hardware, is up to the driver; while it waits,
   * no other task runs.
   *
   * The device must be in DeviceStateRunning and in DeviceModeWriteOnly or
   * DeviceModeReadWrite. Only its driver can change the state and mode.
   *
   * The examples for the device I/O syscalls use CHARDEV0 (drivers/char, UID
   * 0x2000), configured as shown for xDeviceConfigDevice().
   *
   * @code
   * Return_t serialPutString(const char *text_) {
   *   while ('\0' != *text_) {
   *     if (ERROR(xDeviceSimpleWrite(0x2000u, (Byte_t) *text_))) {
   *       return ReturnError;
   *     }
   *
   *     text_++;
   *   }
   *
   *   return ReturnOK;
   * }
   * @endcode
   *
   * @param[in] uid_  UID of a registered device.
   * @param[in] data_ The byte to write.
   *
   * @return ReturnOK if the driver accepted the byte. ReturnError if uid_ is
   *         zero, no registered device has the UID uid_, the device is not
   *         running or not writable, or the driver returned ReturnError.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDeviceWrite()
   * @sa xDeviceSimpleRead()
   */
  Return_t xDeviceSimpleWrite(const HalfWord_t uid_, Byte_t data_);


  /**
   * @brief Write a buffer to a device
   *
   * Copies *size_ bytes from data_ into a temporary kernel buffer and passes
   * the copy to the write callback of the device's driver, which may change
   * *size_ to the number of bytes it actually wrote. The copy is freed before
   * the call returns. data_ is only read, so it may be on the stack, static or
   * from the heap, and the caller keeps ownership of it.
   *
   * The device must be in DeviceStateRunning and in DeviceModeWriteOnly or
   * DeviceModeReadWrite. Only its driver can change the state and mode.
   * Whether the driver waits for the hardware is up to the driver; while it
   * waits, no other task runs.
   *
   * @code
   * Return_t sendGreeting(void) {
   *   Byte_t message[] = "Hello\r\n";
   *   Size_t size = sizeof(message) - 0x1u;
   *
   *   if (OK(xDeviceWrite(0x2000u, &size, (Addr_t *) message)) &&
   *       ((sizeof(message) - 0x1u) == size)) {
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in]     uid_  UID of a registered device.
   * @param[in,out] size_ On input, the number of bytes to write; must not be
   *                      zero. On success, the number of bytes the driver
   *                      reports as written. On failure it is unchanged unless
   *                      the driver changed it before failing.
   * @param[in]     data_ The bytes to write. Not changed.
   *
   * @return ReturnOK if the driver accepted the data. ReturnError if uid_ is
   *         zero, size_ or data_ is null, *size_ is zero, no registered device
   *         has the UID uid_, the device is not running or not writable,
   *         kernel memory for the copy could not be allocated, or the driver
   *         returned ReturnError.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDeviceSimpleWrite()
   * @sa xDeviceRead()
   */
  Return_t xDeviceWrite(const HalfWord_t uid_, Size_t *size_, Addr_t *data_);


  /**
   * @brief Read one byte from a device
   *
   * Asks the simple_read callback of the device's driver for one byte and
   * stores it in *data_. On success the device's count of bytes read goes up
   * by one. No memory is allocated. What happens when no byte is waiting is
   * up to the driver: it may fail at once or wait for one, and while it waits
   * no other task runs. CHARDEV0 fails when its I/O driver returns no byte.
   *
   * The device must be in DeviceStateRunning and in DeviceModeReadOnly or
   * DeviceModeReadWrite. Only its driver can change the state and mode.
   *
   * @code
   * void echoTask(Task_t *task_, TaskParm_t *parm_) {
   *   Byte_t byte = 0x0u;
   *
   *   if (OK(xDeviceSimpleRead(0x2000u, &byte))) {
   *     xDeviceSimpleWrite(0x2000u, byte);
   *   }
   * }
   * @endcode
   *
   * @param[in]  uid_  UID of a registered device.
   * @param[out] data_ Receives the byte read. Not changed if the call fails.
   *
   * @return ReturnOK if a byte was read. ReturnError if uid_ is zero, data_ is
   *         null, no registered device has the UID uid_, the device is not
   *         running or not readable, or the driver returned ReturnError.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDeviceRead()
   * @sa xDeviceSimpleWrite()
   */
  Return_t xDeviceSimpleRead(const HalfWord_t uid_, Byte_t *data_);


  /**
   * @brief Read a buffer from a device
   *
   * Passes *size_, the number of bytes wanted, to the read callback of the
   * device's driver. How the driver uses that number is driver-specific:
   * CHARDEV0 and RAMDISK0 return at most that many bytes, while BLOCKDEV
   * ignores it and returns the blocks selected by its last
   * BLOCK_CMD_SET_ADDRESS request. The driver returns its data in a kernel
   * buffer, which xDeviceRead() copies into a new buffer from the heap and
   * then frees. The caller owns the heap buffer and must free it with
   * xMemFree().
   *
   * If the driver reports zero bytes, the call still returns ReturnOK, with
   * *size_ set to zero and *data_ set to null, and allocates nothing.
   *
   * The device must be in DeviceStateRunning and in DeviceModeReadOnly or
   * DeviceModeReadWrite. Only its driver can change the state and mode.
   * Whether the driver waits for data is up to the driver; while it waits, no
   * other task runs.
   *
   * @code
   * void serialReadTask(Task_t *task_, TaskParm_t *parm_) {
   *   Size_t size = 0x10u;
   *   Byte_t *data = null;
   *
   *   if (OK(xDeviceRead(0x2000u, &size, (Addr_t **) &data)) &&
   *       (0x0u < size)) {
   *     handleBytes(data, size);
   *     xMemFree(data);
   *   }
   * }
   * @endcode
   *
   * @param[in]     uid_  UID of a registered device.
   * @param[in,out] size_ On input, the number of bytes wanted (passed to the
   *                      driver). On success, the number of bytes in *data_,
   *                      which may be zero. On failure it is unchanged unless
   *                      the driver changed it before failing.
   * @param[out]    data_ Receives the address of a heap buffer holding the
   *                      bytes read, or null if zero bytes were read. Free it
   *                      with xMemFree(). On failure no buffer is left
   *                      allocated and *data_ is unchanged or null.
   *
   * @return ReturnOK if the read succeeded, including when zero bytes were
   *         read. ReturnError if uid_ is zero, size_ or data_ is null, no
   *         registered device has the UID uid_, the device is not running or
   *         not readable, the driver returned ReturnError, the driver
   *         reported a non-zero size without a buffer or with a buffer that
   *         is not kernel memory, or heap memory for the copy could not be
   *         allocated.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDeviceSimpleRead()
   * @sa xDeviceWrite()
   * @sa xMemFree()
   */
  Return_t xDeviceRead(const HalfWord_t uid_, Size_t *size_, Addr_t **data_);


  /**
   * @brief Initialize a device
   *
   * Calls the init callback of the device's driver and returns its result.
   * What initialization does (set up hardware, reset the driver's state) is
   * up to the driver; the kernel changes nothing itself. Call it after
   * xDeviceRegisterDevice() and before using the device; see the example
   * there. It works whatever the device's state and mode. Calling it again is
   * allowed; whether that is safe is up to the driver.
   *
   * @param[in] uid_ UID of a registered device.
   *
   * @return ReturnOK if the driver's init callback returned ReturnOK.
   *         ReturnError if uid_ is zero, no registered device has the UID
   *         uid_, or the callback returned ReturnError.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDeviceRegisterDevice()
   * @sa xDeviceConfigDevice()
   */
  Return_t xDeviceInitDevice(const HalfWord_t uid_);


  /**
   * @brief Send a configuration request to a device and receive its answer
   *
   * Copies *size_ bytes from config_ into a temporary kernel buffer and passes
   * the copy to the config callback of the device's driver. The layout of the
   * buffer and the commands it can carry are defined by the driver; the
   * drivers in drivers/ start every request with a command byte (for example
   * CHAR_CMD_CONFIG or CHAR_CMD_GET_INFO for CHARDEV0). The driver may change
   * the copy and lower *size_ to return an answer. On success the kernel
   * copies the first *size_ bytes of the copy back to config_ and frees the
   * copy. The buffer may be on the stack, static or from the heap.
   *
   * The call works whatever the device's state and mode, so a driver can use
   * a configuration command to change them, for example to resume a
   * suspended device.
   *
   * Pointing CHARDEV0 at the serial driver it sends its bytes through (here
   * UID 0x0200, USART_TX in drivers/usart_stm32). CHARDEV0 answers with the
   * buffer sizes it chose:
   * @code
   * Return_t serialAttach(void) {
   *   CharDeviceConfig_t config;
   *   Size_t size = sizeof(config);
   *
   *   config.command = CHAR_CMD_CONFIG;
   *   config.ioDriverUID = 0x0200u;
   *   config.protocol = CHAR_PROTOCOL_RAW;
   *   config.lineMode = CHAR_LINE_RAW;
   *   config.baudRate = 115200u;
   *   config.rxBufferSize = 0x0u;
   *   config.txBufferSize = 0x0u;
   *
   *   if (OK(xDeviceConfigDevice(0x2000u, &size, (Addr_t *) &config))) {
   *     printf("RX buffer %lu bytes\n", (unsigned long) config.rxBufferSize);
   *
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in]     uid_    UID of a registered device.
   * @param[in,out] size_   On input, the size of the buffer in bytes; must
   *                        not be zero. On success, the number of bytes the
   *                        driver returned, never more than the input value.
   *                        If the driver reports zero or more than the input
   *                        value, the call fails and *size_ is set back to
   *                        the input value.
   * @param[in,out] config_ On input, the request for the driver. On success,
   *                        its first *size_ bytes hold the driver's answer and
   *                        the rest are unchanged. Not changed if the call
   *                        fails.
   *
   * @return ReturnOK if the driver accepted the request. ReturnError if uid_
   *         is zero, size_ or config_ is null, *size_ is zero, no registered
   *         device has the UID uid_, kernel memory for the copy could not be
   *         allocated, the driver returned ReturnError, or the driver
   *         reported a size of zero or larger than the buffer.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDeviceInitDevice()
   * @sa xDeviceRegisterDevice()
   */
  Return_t xDeviceConfigDevice(const HalfWord_t uid_, Size_t *size_, Addr_t *config_);


  /**
   * @brief Allocate memory from the heap
   *
   * Allocates size_ bytes from the heap and returns their address in *addr_.
   * The memory is zeroed. The heap is a memory region of
   * CONFIG_MEMORY_REGION_SIZE bytes (default 512), separate from the kernel
   * memory region that holds tasks, queues and other kernel objects.
   *
   * The returned address is aligned to CONFIG_MEMORY_ALIGNMENT (default 8).
   * Each allocation is rounded up to a multiple of CONFIG_MEMORY_ALIGNMENT and
   * also uses a block header (with the default alignment, 16 bytes on 8- and
   * 32-bit targets and 24 bytes on 64-bit hosts). xMemAlloc() uses the
   * smallest free block that is large enough. If the rest of that block would
   * be smaller than a header plus CONFIG_MEMORY_MINIMUM_BLOCK_SIZE (default 32)
   * bytes, the allocation takes the whole block; otherwise the block is split.
   * The largest possible allocation is CONFIG_MEMORY_REGION_SIZE less one
   * block header.
   *
   * xMemAlloc() checks the header of every block in the heap. If a header is
   * corrupt, for example because a buffer overrun overwrote it, the call fails
   * and the heap's memory-fault flag is set. The other calls that walk the
   * heap, xMemFree() (when it merges free blocks), xMemGetUsed() and
   * xMemGetHeapStats(), do the same. While the flag is set, every allocation
   * from the heap and every free (other than of null) fails. xMemFreeAll()
   * clears the heap and its flag. The kernel memory region has a flag of its
   * own, so corruption in the heap does not stop syscalls that create kernel
   * objects, such as xTaskCreate() and xQueueSend(). The kernel region's flag
   * is cleared only by a reset of the microcontroller.
   *
   * Memory from xMemAlloc() must be freed with xMemFree(). Syscalls that return
   * memory, such as xMemGetHeapStats(), xTaskGetTaskInfo(), xQueueReceive() and
   * xSystemGetSystemInfo(), also allocate it from the heap, and the caller
   * frees it with xMemFree() as well.
   *
   * In this example newSample() returns null if the allocation fails, and the
   * caller frees the sample with xMemFree(). The sample's timestamp is zero
   * because xMemAlloc() zeroes the memory.
   *
   * @code
   * typedef struct {
   *   Word_t timestamp;
   *   HalfWord_t reading;
   * } Sample_t;
   *
   * Sample_t *newSample(HalfWord_t reading_) {
   *   Sample_t *sample = null;
   *
   *   if(OK(xMemAlloc((volatile Addr_t **) &sample, sizeof(Sample_t)))) {
   *     sample->reading = reading_;
   *   }
   *
   *   return(sample);
   * }
   * @endcode
   *
   * @param[out] addr_ The address of the pointer that receives the address of
   *                   the memory, cast to (volatile Addr_t **). It is changed
   *                   only on success.
   * @param[in]  size_ The number of bytes to allocate. Must be greater than
   *                   zero.
   *
   * @return ReturnOK on success. ReturnError if addr_ is null, size_ is zero or
   *         larger than the heap can hold, no free block is large enough (the
   *         heap is full or too fragmented), a block header is corrupt, or the
   *         memory-fault flag is set.
   *
   * @note An allocation needs one contiguous free block, so it can fail even
   * when the total free memory is enough. xMemGetHeapStats() reports the
   * largest free block.
   *
   * @note On the Arduino and Cortex-M ports, xMemAlloc() disables interrupts
   * while it runs and enables them before it returns, even if they were
   * disabled when it was called.
   *
   * @sa xMemFree()
   * @sa xMemFreeAll()
   * @sa xMemGetSize()
   * @sa xMemGetHeapStats()
   * @sa CONFIG_MEMORY_REGION_SIZE
   * @sa CONFIG_MEMORY_ALIGNMENT
   * @sa CONFIG_MEMORY_MINIMUM_BLOCK_SIZE
   */
  Return_t xMemAlloc(volatile Addr_t **addr_, const Size_t size_);


  /**
   * @brief Free memory allocated from the heap
   *
   * Frees a block that xMemAlloc() allocated or that a syscall returned, such
   * as the result of xMemGetHeapStats(), xTaskGetTaskInfo(), xQueueReceive() or
   * xSystemGetSystemInfo(). The block is merged with neighbouring free blocks.
   * Passing null does nothing and returns ReturnOK.
   *
   * xMemFree() does not change the caller's pointer. Setting it to null after
   * freeing, as in the example, makes a second call harmless.
   *
   * @code
   * Byte_t *rxBuffer = null;
   *
   * void releaseRxBuffer(void) {
   *   if(OK(xMemFree(rxBuffer))) {
   *     rxBuffer = null;
   *   }
   * }
   * @endcode
   *
   * @param[in] addr_ The address of a block in use in the heap, or null.
   *
   * @return ReturnOK if the block was freed or addr_ is null. ReturnError if
   *         addr_ is not in the heap (e.g. a stack, static or kernel object
   *         address), is not the address of a block in use (e.g. the block was
   *         already freed), the block's header is corrupt, or the memory-fault
   *         flag is set (see xMemAlloc()).
   *
   * @warning Pass only addresses that xMemAlloc() or a syscall returned and
   * that have not been freed. An address that is not the start of a block in
   * use, such as an address in the middle of a block or a stale address whose
   * block has since been freed, merged or reused (including after
   * xMemFreeAll()), is rejected with ReturnError and does not set the
   * memory-fault flag. A stale address whose memory now holds another block
   * in use frees that block instead.
   *
   * @warning Do not use a block after it has been freed.
   *
   * @note On the Arduino and Cortex-M ports, xMemFree() disables interrupts
   * while it runs and enables them before it returns.
   *
   * @sa xMemAlloc()
   * @sa xMemFreeAll()
   */
  Return_t xMemFree(const volatile Addr_t *addr_);


  /**
   * @brief Free all memory in the heap
   *
   * Reinitialises the heap, as xSystemInit() does: it zeroes the whole heap and
   * makes it one free block. The heap statistics start again, so the
   * allocation and free counters are zero and the low-water mark is the full
   * free size (see MemoryRegionStats_t). The kernel memory region, which holds
   * tasks, queues, timers and other kernel objects, is not affected.
   *
   * Every address in the heap becomes invalid. That includes memory that
   * syscalls returned (statistics, task information, queue messages and so on)
   * and heap memory that tasks use, e.g. through their task parameter. Do not
   * pass such addresses to xMemFree() afterwards (see the warning there).
   *
   * @code
   * Byte_t *workspace = null;
   *
   * Return_t startNewJob(Size_t size_) {
   *   if(ERROR(xMemFreeAll())) {
   *     return(ReturnError);
   *   }
   *
   *   workspace = null;
   *
   *   return(xMemAlloc((volatile Addr_t **) &workspace, size_));
   * }
   * @endcode
   *
   * @return ReturnOK on success. ReturnError only if the heap is not aligned to
   *         CONFIG_MEMORY_ALIGNMENT, in which case xSystemInit() fails too.
   *
   * @warning Make sure no task still uses heap memory, e.g. by calling
   * xMemFreeAll() before the scheduler starts or after xTaskSuspendAll().
   *
   * @note xMemFreeAll() also clears the heap's memory-fault flag (see
   * xMemAlloc()), so allocation works again after heap corruption was found.
   *
   * @sa xMemFree()
   * @sa xMemAlloc()
   * @sa xMemGetHeapStats()
   */
  Return_t xMemFreeAll(void);


  /**
   * @brief Get the number of bytes in use in the heap
   *
   * Walks the heap and returns the sum of the sizes requested for all blocks in
   * use, i.e. the sum of xMemGetSize() over every block in use. Block headers
   * and alignment padding are not included, and neither is the kernel memory
   * region. Memory that syscalls returned, such as statistics, is included
   * until it is freed.
   *
   * xMemGetUsed() checks the header of every block, so it takes time
   * proportional to the number of blocks in the heap.
   *
   * @code
   * void checkForLeak(void (*operation_)(void)) {
   *   Size_t before = 0;
   *   Size_t after = 0;
   *
   *   if(OK(xMemGetUsed(&before))) {
   *     (*operation_)();
   *
   *     if(OK(xMemGetUsed(&after)) && (after > before)) {
   *       printf("%lu bytes not freed\n", (unsigned long) (after - before));
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[out] size_ Receives the number of bytes in use. It is changed only on
   *                   success.
   *
   * @return ReturnOK on success. ReturnError if size_ is null or a block header
   *         is corrupt. A corrupt header also sets the heap's memory-fault
   *         flag (see xMemAlloc()).
   *
   * @sa xMemGetSize()
   * @sa xMemGetHeapStats()
   */
  Return_t xMemGetUsed(Size_t *size_);


  /**
   * @brief Get the size of a block of heap memory
   *
   * Returns the size of the block at addr_: exactly the number of bytes
   * requested when it was allocated, i.e. the size_ given to xMemAlloc(), or
   * the size of the object a syscall returned (e.g. sizeof(MemoryRegionStats_t)
   * for xMemGetHeapStats()). Alignment padding and the block header are not
   * included.
   *
   * @code
   * Return_t sumBuffer(const Byte_t *buffer_, Word_t *sum_) {
   *   Size_t size = 0;
   *   Size_t i = 0;
   *
   *   if(ERROR(xMemGetSize(buffer_, &size))) {
   *     return(ReturnError);
   *   }
   *
   *   *sum_ = 0;
   *
   *   for(i = 0; i < size; i++) {
   *     *sum_ += buffer_[i];
   *   }
   *
   *   return(ReturnOK);
   * }
   * @endcode
   *
   * @param[in]  addr_ The address of a block in use in the heap.
   * @param[out] size_ Receives the size in bytes. It is changed only on
   *                   success.
   *
   * @return ReturnOK on success. ReturnError if addr_ or size_ is null, addr_ is
   *         not in the heap (e.g. a stack, static or kernel object address), the
   *         block is not in use (e.g. it was freed), or its header is corrupt.
   *
   * @note As with xMemFree(), an address that is not the start of a block in
   * use is rejected without setting the memory-fault flag.
   *
   * @sa xMemAlloc()
   * @sa xMemGetUsed()
   */
  Return_t xMemGetSize(const volatile Addr_t *addr_, Size_t *size_);


  /**
   * @brief Get statistics for the heap
   *
   * Allocates a MemoryRegionStats_t from the heap, fills it in with the
   * statistics of the heap and returns it in *stats_. The caller frees it with
   * xMemFree(). See MemoryRegionStats_t for the meaning of each field.
   *
   * Because the structure comes from the heap it describes, the statistics
   * include it: successfulAllocations counts it, and the free memory is
   * measured after it was allocated.
   *
   * @code
   * void printHeapStats(void) {
   *   MemoryRegionStats_t *stats = null;
   *
   *   if(OK(xMemGetHeapStats(&stats))) {
   *     printf("free:          %lu bytes in %lu blocks\n", (unsigned long) stats->availableSpaceInBytes,
   *       (unsigned long) stats->numberOfFreeBlocks);
   *     printf("largest block: %lu bytes\n", (unsigned long) stats->largestFreeEntryInBytes);
   *     printf("low-water:     %lu bytes\n", (unsigned long) stats->minimumEverFreeBytesRemaining);
   *     printf("in use:        %lu blocks\n", (unsigned long) (stats->successfulAllocations - stats->successfulFrees));
   *     xMemFree(stats);
   *   }
   * }
   * @endcode
   *
   * @param[out] stats_ Receives the address of the statistics. It is changed
   *                    only on success.
   *
   * @return ReturnOK on success. ReturnError if stats_ is null or the structure
   *         cannot be allocated (the heap is full or corrupt, or the
   *         memory-fault flag is set; see xMemAlloc()).
   *
   * @sa MemoryRegionStats_t
   * @sa xMemGetKernelStats()
   * @sa xMemGetUsed()
   */
  Return_t xMemGetHeapStats(MemoryRegionStats_t **stats_);


  /**
   * @brief Get statistics for the kernel memory region
   *
   * Returns the statistics of the kernel memory region, which holds the
   * kernel's objects: the task list and tasks, queues and their messages,
   * timers, stream buffers and, with CONFIG_ENABLE_IO_SUBSYSTEM, devices,
   * mounted volumes, open files and directories, and the temporary buffers of
   * device and filesystem operations. Like the heap, it is
   * CONFIG_MEMORY_REGION_SIZE bytes (default 512). When it is full, syscalls
   * that create kernel objects fail.
   *
   * The MemoryRegionStats_t is allocated from the heap, not from the kernel
   * memory region, so it does not change the statistics. The caller frees it
   * with xMemFree(). See MemoryRegionStats_t for the meaning of each field.
   *
   * @code
   * void printKernelMemory(void) {
   *   MemoryRegionStats_t *stats = null;
   *
   *   if(OK(xMemGetKernelStats(&stats))) {
   *     printf("kernel: %lu bytes free, low-water %lu bytes\n", (unsigned long) stats->availableSpaceInBytes,
   *       (unsigned long) stats->minimumEverFreeBytesRemaining);
   *     xMemFree(stats);
   *   }
   * }
   * @endcode
   *
   * @param[out] stats_ Receives the address of the statistics. It is changed
   *                    only on success.
   *
   * @return ReturnOK on success. ReturnError if stats_ is null, the structure
   *         cannot be allocated from the heap (see xMemAlloc()), or the block
   *         list of the kernel memory region is inconsistent.
   *
   * @sa MemoryRegionStats_t
   * @sa xMemGetHeapStats()
   * @sa CONFIG_MEMORY_REGION_SIZE
   */
  Return_t xMemGetKernelStats(MemoryRegionStats_t **stats_);


  /**
   * @brief Create a message queue
   *
   * Creates an empty message queue in kernel memory and returns its handle. A
   * queue holds up to limit_ messages in FIFO order. Each message is a copy of
   * 1 to CONFIG_MESSAGE_VALUE_BYTES (default 8) bytes, so the messages in one
   * queue may have different sizes. Messages are added with xQueueSend() and
   * taken with xQueueReceive(), xQueuePeek() and xQueueDropMessage().
   *
   * Creating a queue allocates only the queue itself; the limit reserves no
   * memory. Each message is allocated from kernel memory when it is sent and
   * freed when it is received or dropped, so xQueueSend() can fail because
   * kernel memory is full even when the queue is below its limit.
   *
   * A valid queue handle is one returned by xQueueCreate() and not yet passed
   * to xQueueDelete(). Every queue syscall checks its handle: null, a deleted
   * queue, a handle of another kind (for example a stream buffer, timer or
   * task) or a pointer to any other memory is rejected with ReturnError, and
   * nothing is changed.
   *
   * No queue syscall blocks; each one returns at once. HeliOS tasks are
   * cooperative and never preempt each other, so tasks can share a queue
   * without further locking. The queue syscalls do not disable interrupts while
   * they change a queue, so do not call them from an interrupt handler.
   *
   * @code
   * Queue_t *queue = null;
   * Word_t overruns = 0x0u;
   *
   * void producerTask(Task_t *task_, TaskParm_t *parm_) {
   *   Byte_t value = readSensor();
   *
   *   if (ERROR(xQueueSend(queue, 0x1u, &value))) {
   *     overruns++;
   *   }
   * }
   *
   * void consumerTask(Task_t *task_, TaskParm_t *parm_) {
   *   QueueMessage_t *message = null;
   *
   *   if (OK(xQueueReceive(queue, &message))) {
   *     useSensorValue(message->messageValue[0]);
   *     xMemFree(message);
   *   }
   * }
   *
   * int main(void) {
   *   Task_t *producer = null;
   *   Task_t *consumer = null;
   *
   *   if (OK(xSystemInit()) && OK(xQueueCreate(&queue, 0x8u)) &&
   *       OK(xTaskCreate(&producer, (const Byte_t *) "PRODUCER", producerTask,
   *                      null)) &&
   *       OK(xTaskCreate(&consumer, (const Byte_t *) "CONSUMER", consumerTask,
   *                      null)) &&
   *       OK(xTaskResume(producer)) && OK(xTaskResume(consumer))) {
   *     xTaskStartScheduler();
   *   }
   *
   *   xSystemHalt();
   *
   *   return 0;
   * }
   * @endcode
   *
   * @param[out] queue_ Address of a Queue_t pointer that receives the handle of
   *                    the new queue. Not changed if the call fails.
   * @param[in]  limit_ Maximum number of messages the queue can hold. Must be
   *                    at least CONFIG_QUEUE_MINIMUM_LIMIT (default 5); a
   *                    smaller limit is rejected, not rounded up. The largest
   *                    limit is the largest Base_t value (255 with the default
   *                    8-bit Base_t).
   *
   * @return ReturnOK if the queue was created. ReturnError if queue_ is null,
   *         limit_ is less than CONFIG_QUEUE_MINIMUM_LIMIT, or kernel memory
   *         for the queue could not be allocated.
   *
   * @sa xQueueDelete()
   * @sa xQueueSend()
   * @sa xQueueReceive()
   * @sa CONFIG_QUEUE_MINIMUM_LIMIT
   * @sa CONFIG_MESSAGE_VALUE_BYTES
   */
  Return_t xQueueCreate(Queue_t **queue_, const Base_t limit_);


  /**
   * @brief Delete a message queue
   *
   * Frees every message still waiting in the queue, then frees the queue. The
   * waiting messages are lost; to keep them, receive them first. The handle is
   * invalid afterwards, and passing it to any queue syscall returns
   * ReturnError. A locked queue can be deleted without unlocking it first.
   * Copies already returned by xQueuePeek() or xQueueReceive() are not
   * affected; the caller still frees them with xMemFree().
   *
   * @code
   * Queue_t *queue = null;
   *
   * void closeQueue(void) {
   *   if (OK(xQueueDelete(queue))) {
   *     queue = null;
   *   }
   * }
   * @endcode
   *
   * @param[in] queue_ Handle of the queue to delete. Must be a valid queue
   *                   handle (see xQueueCreate()).
   *
   * @return ReturnOK if the queue and its messages were freed. ReturnError if
   *         queue_ is not a valid queue handle, in which case nothing is
   *         changed.
   *
   * @sa xQueueCreate()
   * @sa xQueueReceive()
   */
  Return_t xQueueDelete(Queue_t *queue_);


  /**
   * @brief Get the number of messages waiting in a queue
   *
   * Sets res_ to the number of messages currently waiting in the queue, from 0
   * up to the queue's limit. Despite its name, this syscall does not return the
   * limit passed to xQueueCreate(). The queue is not changed.
   *
   * @code
   * Queue_t *queue = null;
   *
   * Base_t queuedMessages(void) {
   *   Base_t length = 0x0u;
   *
   *   if (ERROR(xQueueGetLength(queue, &length))) {
   *     length = 0x0u;
   *   }
   *
   *   return length;
   * }
   * @endcode
   *
   * @param[in]  queue_ Handle of the queue. Must be a valid queue handle (see
   *                    xQueueCreate()).
   * @param[out] res_   Receives the number of messages in the queue.
   *
   * @return ReturnOK on success. ReturnError if queue_ is not a valid queue
   *         handle or res_ is null.
   *
   * @sa xQueueIsQueueEmpty()
   * @sa xQueueIsQueueFull()
   * @sa xQueueMessagesWaiting()
   */
  Return_t xQueueGetLength(const Queue_t *queue_, Base_t *res_);


  /**
   * @brief Check whether a queue is empty
   *
   * Sets res_ to true if no message is waiting in the queue and to false if at
   * least one is. The queue is not changed. xQueueMessagesWaiting() gives the
   * opposite answer.
   *
   * @code
   * Queue_t *queue = null;
   *
   * void discardAll(void) {
   *   Base_t empty = false;
   *
   *   while (OK(xQueueIsQueueEmpty(queue, &empty)) && !empty) {
   *     if (ERROR(xQueueDropMessage(queue))) {
   *       break;
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in]  queue_ Handle of the queue. Must be a valid queue handle (see
   *                    xQueueCreate()).
   * @param[out] res_   Receives true if the queue is empty, false otherwise.
   *
   * @return ReturnOK on success. ReturnError if queue_ is not a valid queue
   *         handle or res_ is null.
   *
   * @sa xQueueMessagesWaiting()
   * @sa xQueueGetLength()
   * @sa xQueueIsQueueFull()
   */
  Return_t xQueueIsQueueEmpty(const Queue_t *queue_, Base_t *res_);


  /**
   * @brief Check whether a queue is full
   *
   * Sets res_ to true if the number of messages waiting in the queue has
   * reached the limit passed to xQueueCreate() and to false otherwise. The
   * queue is not changed. xQueueSend() fails on a full queue; it can also fail
   * on a queue that is not full, if the queue is locked or kernel memory is
   * exhausted.
   *
   * In this example the producer skips reading the sensor while the queue has
   * no room for the reading.
   *
   * @code
   * Queue_t *queue = null;
   * Word_t overruns = 0x0u;
   *
   * void producerTask(Task_t *task_, TaskParm_t *parm_) {
   *   Base_t full = true;
   *   Byte_t value;
   *
   *   if (OK(xQueueIsQueueFull(queue, &full)) && !full) {
   *     value = readSensor();
   *
   *     if (ERROR(xQueueSend(queue, 0x1u, &value))) {
   *       overruns++;
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in]  queue_ Handle of the queue. Must be a valid queue handle (see
   *                    xQueueCreate()).
   * @param[out] res_   Receives true if the queue is full, false otherwise.
   *
   * @return ReturnOK on success. ReturnError if queue_ is not a valid queue
   *         handle or res_ is null.
   *
   * @sa xQueueIsQueueEmpty()
   * @sa xQueueGetLength()
   * @sa xQueueSend()
   */
  Return_t xQueueIsQueueFull(const Queue_t *queue_, Base_t *res_);


  /**
   * @brief Check whether any message is waiting in a queue
   *
   * Sets res_ to true if at least one message is waiting in the queue and to
   * false if the queue is empty. This is a yes-or-no answer, not a count: use
   * xQueueGetLength() for the number of messages. The queue is not changed.
   * xQueueIsQueueEmpty() gives the opposite answer.
   *
   * @code
   * Queue_t *queue = null;
   *
   * void consumerTask(Task_t *task_, TaskParm_t *parm_) {
   *   Base_t waiting = false;
   *   QueueMessage_t *message = null;
   *
   *   if (OK(xQueueMessagesWaiting(queue, &waiting)) && waiting) {
   *     if (OK(xQueueReceive(queue, &message))) {
   *       handleMessage(message->messageValue, message->messageBytes);
   *       xMemFree(message);
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in]  queue_ Handle of the queue. Must be a valid queue handle (see
   *                    xQueueCreate()).
   * @param[out] res_   Receives true if the queue holds at least one message,
   *                    false if it is empty.
   *
   * @return ReturnOK on success. ReturnError if queue_ is not a valid queue
   *         handle or res_ is null.
   *
   * @sa xQueueIsQueueEmpty()
   * @sa xQueueGetLength()
   * @sa xQueueReceive()
   */
  Return_t xQueueMessagesWaiting(const Queue_t *queue_, Base_t *res_);


  /**
   * @brief Send a message to a queue
   *
   * Copies bytes_ bytes from value_ into a new message and adds it to the end
   * of the queue. Exactly bytes_ bytes are read from value_; the rest of the
   * message's CONFIG_MESSAGE_VALUE_BYTES-byte value is set to zero. The caller
   * may reuse value_ as soon as the call returns. The message is allocated from
   * kernel memory and freed when it is received or dropped.
   *
   * The call does not block. It fails, and leaves the queue unchanged, if the
   * queue is full, if it is locked with xQueueLockQueue(), or if kernel memory
   * for the message cannot be allocated. To send more than
   * CONFIG_MESSAGE_VALUE_BYTES bytes, split the data over several messages or
   * raise CONFIG_MESSAGE_VALUE_BYTES.
   *
   * @code
   * Queue_t *queue = null;
   * Word_t dropped = 0x0u;
   *
   * void senderTask(Task_t *task_, TaskParm_t *parm_) {
   *   Byte_t command = 0x42u;
   *   Byte_t reading[2];
   *
   *   reading[0] = 0x12u;
   *   reading[1] = 0x34u;
   *
   *   if (ERROR(xQueueSend(queue, 0x1u, &command))) {
   *     dropped++;
   *   }
   *
   *   if (ERROR(xQueueSend(queue, (Base_t) sizeof(reading), reading))) {
   *     dropped++;
   *   }
   * }
   * @endcode
   *
   * @param[in] queue_ Handle of the queue. Must be a valid queue handle (see
   *                   xQueueCreate()).
   * @param[in] bytes_ Number of bytes to send, from 1 to
   *                   CONFIG_MESSAGE_VALUE_BYTES (default 8).
   * @param[in] value_ The bytes to send. Must point to at least bytes_ readable
   *                   bytes.
   *
   * @return ReturnOK if the message was added to the queue. ReturnError if
   *         queue_ is not a valid queue handle, bytes_ is 0 or greater than
   *         CONFIG_MESSAGE_VALUE_BYTES, value_ is null, the queue is full or
   *         locked, or kernel memory for the message could not be allocated.
   *
   * @sa xQueueReceive()
   * @sa xQueueIsQueueFull()
   * @sa xQueueLockQueue()
   * @sa CONFIG_MESSAGE_VALUE_BYTES
   */
  Return_t xQueueSend(Queue_t *queue_, const Base_t bytes_, const Byte_t *value_);


  /**
   * @brief Copy the oldest message in a queue without removing it
   *
   * Allocates a QueueMessage_t from the heap, copies the oldest message in the
   * queue into it and returns its address in message_. The message stays in
   * the queue, so repeated calls return copies of the same message until it is
   * removed with xQueueReceive() or xQueueDropMessage(). In the copy,
   * messageBytes is the size passed to xQueueSend(), messageValue[0] to
   * messageValue[messageBytes - 1] hold the message, and any remaining bytes of
   * messageValue are zero.
   *
   * The caller owns the copy and must free it with xMemFree(). If the queue is
   * empty, the call returns ReturnError and allocates nothing.
   *
   * @code
   * Queue_t *queue = null;
   *
   * Base_t nextIsUrgent(void) {
   *   QueueMessage_t *message = null;
   *   Base_t urgent = false;
   *
   *   if (OK(xQueuePeek(queue, &message))) {
   *     if (0x01u == message->messageValue[0]) {
   *       urgent = true;
   *     }
   *
   *     xMemFree(message);
   *   }
   *
   *   return urgent;
   * }
   * @endcode
   *
   * @param[in]  queue_   Handle of the queue. Must be a valid queue handle (see
   *                      xQueueCreate()).
   * @param[out] message_ Receives the address of the heap copy of the message.
   *                      Use it only if the call returns ReturnOK.
   *
   * @return ReturnOK if a copy was returned. ReturnError if queue_ is not a
   *         valid queue handle, message_ is null, the queue is empty, or the
   *         heap has no room for the copy. The queue is never changed.
   *
   * @sa xQueueReceive()
   * @sa xQueueDropMessage()
   * @sa QueueMessage_t
   * @sa xMemFree()
   */
  Return_t xQueuePeek(const Queue_t *queue_, QueueMessage_t **message_);


  /**
   * @brief Remove the oldest message from a queue without reading it
   *
   * Removes the oldest message from the queue and frees it. Nothing is copied
   * or allocated, so this is the cheapest way to discard a message, for example
   * after inspecting it with xQueuePeek(). It works on a locked queue.
   *
   * @code
   * Queue_t *queue = null;
   *
   * void keepNewestOnly(void) {
   *   Base_t length = 0x0u;
   *
   *   while (OK(xQueueGetLength(queue, &length)) && (0x1u < length)) {
   *     if (ERROR(xQueueDropMessage(queue))) {
   *       break;
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in] queue_ Handle of the queue. Must be a valid queue handle (see
   *                   xQueueCreate()).
   *
   * @return ReturnOK if a message was removed. ReturnError if queue_ is not a
   *         valid queue handle or the queue is empty.
   *
   * @sa xQueuePeek()
   * @sa xQueueReceive()
   */
  Return_t xQueueDropMessage(Queue_t *queue_);


  /**
   * @brief Receive the oldest message from a queue and remove it
   *
   * Allocates a QueueMessage_t from the heap, copies the oldest message in the
   * queue into it, returns its address in message_ and then removes the
   * message from the queue. In the copy, messageBytes is the size passed to
   * xQueueSend(), messageValue[0] to messageValue[messageBytes - 1] hold the
   * message, and any remaining bytes of messageValue are zero.
   *
   * The caller owns the copy and must free it with xMemFree(). The call does
   * not block: if the queue is empty it returns ReturnError and allocates
   * nothing. If the heap has no room for the copy, the call fails and the
   * message stays in the queue. It works on a locked queue.
   *
   * @note messageValue is a byte array with no particular alignment. Copy a
   * multi-byte value out of it with memcpy() rather than casting the pointer.
   *
   * @code
   * Queue_t *queue = null;
   *
   * void consumerTask(Task_t *task_, TaskParm_t *parm_) {
   *   QueueMessage_t *message = null;
   *
   *   while (OK(xQueueReceive(queue, &message))) {
   *     handleMessage(message->messageValue, message->messageBytes);
   *     xMemFree(message);
   *   }
   * }
   * @endcode
   *
   * @param[in]  queue_   Handle of the queue. Must be a valid queue handle (see
   *                      xQueueCreate()).
   * @param[out] message_ Receives the address of the heap copy of the message.
   *                      Use it only if the call returns ReturnOK.
   *
   * @return ReturnOK if a message was received and removed from the queue.
   *         ReturnError if queue_ is not a valid queue handle, message_ is
   *         null, the queue is empty, or the heap has no room for the copy; in
   *         these cases the queue is not changed.
   *
   * @sa xQueueSend()
   * @sa xQueuePeek()
   * @sa xQueueDropMessage()
   * @sa QueueMessage_t
   * @sa xMemFree()
   */
  Return_t xQueueReceive(Queue_t *queue_, QueueMessage_t **message_);


  /**
   * @brief Lock a queue so that it accepts no new messages
   *
   * While a queue is locked, xQueueSend() returns ReturnError and does not
   * change the queue. The lock affects nothing else: xQueueReceive(),
   * xQueuePeek(), xQueueDropMessage(), xQueueGetLength(), xQueueIsQueueEmpty(),
   * xQueueIsQueueFull(), xQueueMessagesWaiting() and xQueueDelete() work as
   * usual, so a consumer can drain a locked queue. The queue stays locked until
   * xQueueUnLockQueue() is called. Locks are not counted: locking a queue that
   * is already locked returns ReturnOK and changes nothing, and one call to
   * xQueueUnLockQueue() unlocks it.
   *
   * In this example a producer sends a batch of bytes and then locks the queue,
   * so that no task can add to the queue until the consumer has taken the whole
   * batch and unlocked it (see xQueueUnLockQueue()).
   *
   * @code
   * Queue_t *queue = null;
   *
   * void sendBatch(const Byte_t *data_, Base_t count_) {
   *   Base_t i;
   *
   *   for (i = 0x0u; i < count_; i++) {
   *     if (ERROR(xQueueSend(queue, 0x1u, &data_[i]))) {
   *       break;
   *     }
   *   }
   *
   *   xQueueLockQueue(queue);
   * }
   * @endcode
   *
   * @param[in] queue_ Handle of the queue. Must be a valid queue handle (see
   *                   xQueueCreate()).
   *
   * @return ReturnOK if the queue is now locked, including when it was already
   *         locked. ReturnError if queue_ is not a valid queue handle.
   *
   * @sa xQueueUnLockQueue()
   * @sa xQueueSend()
   */
  Return_t xQueueLockQueue(Queue_t *queue_);


  /**
   * @brief Unlock a queue so that it accepts new messages again
   *
   * Removes the lock set by xQueueLockQueue(), so that xQueueSend() can add
   * messages again (as long as the queue is not full). Messages already in the
   * queue are kept. Unlocking a queue that is not locked returns ReturnOK and
   * changes nothing.
   *
   * In this example the consumer of the batch sent in the xQueueLockQueue()
   * example unlocks the queue once it has taken every message.
   *
   * @code
   * Queue_t *queue = null;
   *
   * void consumerTask(Task_t *task_, TaskParm_t *parm_) {
   *   QueueMessage_t *message = null;
   *   Base_t empty = false;
   *
   *   if (OK(xQueueReceive(queue, &message))) {
   *     handleMessage(message->messageValue, message->messageBytes);
   *     xMemFree(message);
   *   }
   *
   *   if (OK(xQueueIsQueueEmpty(queue, &empty)) && empty) {
   *     xQueueUnLockQueue(queue);
   *   }
   * }
   * @endcode
   *
   * @param[in] queue_ Handle of the queue. Must be a valid queue handle (see
   *                   xQueueCreate()).
   *
   * @return ReturnOK if the queue is now unlocked, including when it was not
   *         locked. ReturnError if queue_ is not a valid queue handle.
   *
   * @sa xQueueLockQueue()
   * @sa xQueueSend()
   */
  Return_t xQueueUnLockQueue(Queue_t *queue_);


  /**
   * @brief Create a stream buffer
   *
   * Creates an empty stream buffer in kernel memory and returns its handle. A
   * stream buffer is a byte buffer of fixed size CONFIG_STREAM_BUFFER_BYTES
   * (default 32). xStreamSend() adds one byte at a time to the end, and
   * xStreamReceive() takes every waiting byte at once, oldest first, and leaves
   * the stream empty. Bytes carry no message boundaries: bytes sent by separate
   * calls come back as one sequence, so add your own framing if you need it.
   * Use a message queue (xQueueCreate()) to pass separate messages.
   *
   * The whole buffer is allocated when the stream is created, so xStreamSend()
   * and xStreamReset() never allocate memory. xStreamReceive() allocates its
   * result from the heap.
   *
   * A valid stream handle is one returned by xStreamCreate() and not yet passed
   * to xStreamDelete(). Every stream syscall checks its handle: null, a deleted
   * stream, a handle of another kind (for example a queue, timer or task) or a
   * pointer to any other memory is rejected with ReturnError, and nothing is
   * changed.
   *
   * No stream syscall blocks; each one returns at once. HeliOS tasks are
   * cooperative and never preempt each other, so tasks can share a stream
   * without further locking. The stream syscalls do not disable interrupts
   * while they change a stream, so do not call them from an interrupt handler.
   *
   * @code
   * StreamBuffer_t *stream = null;
   * Word_t overruns = 0x0u;
   *
   * void producerTask(Task_t *task_, TaskParm_t *parm_) {
   *   if (ERROR(xStreamSend(stream, readByte()))) {
   *     overruns++;
   *   }
   * }
   *
   * void consumerTask(Task_t *task_, TaskParm_t *parm_) {
   *   HalfWord_t bytes = 0x0u;
   *   Byte_t *data = null;
   *
   *   if (OK(xStreamReceive(stream, &bytes, &data)) && (0x0u < bytes)) {
   *     handleBytes(data, bytes);
   *     xMemFree(data);
   *   }
   * }
   *
   * Return_t streamInit(void) {
   *   return xStreamCreate(&stream);
   * }
   * @endcode
   *
   * @param[out] stream_ Address of a StreamBuffer_t pointer that receives the
   *                     handle of the new stream. Not changed if the call
   *                     fails.
   *
   * @return ReturnOK if the stream was created. ReturnError if stream_ is null
   *         or kernel memory for the stream could not be allocated.
   *
   * @sa xStreamDelete()
   * @sa xStreamSend()
   * @sa xStreamReceive()
   * @sa CONFIG_STREAM_BUFFER_BYTES
   */
  Return_t xStreamCreate(StreamBuffer_t **stream_);


  /**
   * @brief Delete a stream buffer
   *
   * Frees the stream buffer. Any bytes still waiting in it are lost; to keep
   * them, receive them first. The handle is invalid afterwards, and passing it
   * to any stream syscall returns ReturnError. Buffers already returned by
   * xStreamReceive() are not affected; the caller still frees them with
   * xMemFree().
   *
   * @code
   * StreamBuffer_t *stream = null;
   *
   * void closeStream(void) {
   *   if (OK(xStreamDelete(stream))) {
   *     stream = null;
   *   }
   * }
   * @endcode
   *
   * @param[in] stream_ Handle of the stream to delete. Must be a valid stream
   *                    handle (see xStreamCreate()).
   *
   * @return ReturnOK if the stream was freed. ReturnError if stream_ is not a
   *         valid stream handle, in which case nothing is changed.
   *
   * @sa xStreamCreate()
   * @sa xStreamReceive()
   */
  Return_t xStreamDelete(const StreamBuffer_t *stream_);


  /**
   * @brief Send one byte to a stream buffer
   *
   * Adds byte_ to the end of the stream. Any value from 0x00 to 0xFF can be
   * sent. The call does not block: if the stream already holds
   * CONFIG_STREAM_BUFFER_BYTES (default 32) bytes, it returns ReturnError and
   * the stream is not changed. Only xStreamReceive() and xStreamReset() make
   * room again. To send several bytes, call xStreamSend() once for each byte;
   * check the free space with xStreamBytesAvailable() first if the bytes must
   * all go in or none.
   *
   * @code
   * StreamBuffer_t *stream = null;
   *
   * Return_t sendFrame(const Byte_t *frame_, HalfWord_t length_) {
   *   HalfWord_t waiting = 0x0u;
   *   HalfWord_t i;
   *
   *   if (ERROR(xStreamBytesAvailable(stream, &waiting)) ||
   *       ((CONFIG_STREAM_BUFFER_BYTES - waiting) < length_)) {
   *     return ReturnError;
   *   }
   *
   *   for (i = 0x0u; i < length_; i++) {
   *     if (ERROR(xStreamSend(stream, frame_[i]))) {
   *       return ReturnError;
   *     }
   *   }
   *
   *   return ReturnOK;
   * }
   * @endcode
   *
   * @param[in] stream_ Handle of the stream. Must be a valid stream handle (see
   *                    xStreamCreate()).
   * @param[in] byte_   The byte to send.
   *
   * @return ReturnOK if the byte was added. ReturnError if stream_ is not a
   *         valid stream handle or the stream is full.
   *
   * @sa xStreamReceive()
   * @sa xStreamIsFull()
   * @sa xStreamBytesAvailable()
   * @sa CONFIG_STREAM_BUFFER_BYTES
   */
  Return_t xStreamSend(StreamBuffer_t *stream_, const Byte_t byte_);


  /**
   * @brief Receive every byte waiting in a stream buffer
   *
   * Copies all bytes waiting in the stream, oldest first, into a new heap
   * buffer, returns the buffer's address in data_ and the number of bytes in
   * bytes_, and empties the stream. The caller owns the buffer and must free it
   * with xMemFree(). The buffer holds bytes_ bytes and is not NUL-terminated.
   *
   * If the stream is empty, the call returns ReturnOK, sets bytes_ to 0 and
   * data_ to null, and allocates nothing, so there is nothing to free. If the
   * heap has no room for the buffer, the call fails and the bytes stay in the
   * stream.
   *
   * @code
   * StreamBuffer_t *stream = null;
   *
   * void consumerTask(Task_t *task_, TaskParm_t *parm_) {
   *   HalfWord_t bytes = 0x0u;
   *   Byte_t *data = null;
   *
   *   if (OK(xStreamReceive(stream, &bytes, &data)) && (0x0u < bytes)) {
   *     handleBytes(data, bytes);
   *     xMemFree(data);
   *   }
   * }
   * @endcode
   *
   * @param[in]  stream_ Handle of the stream. Must be a valid stream handle
   *                     (see xStreamCreate()). The stream is emptied even
   *                     though the parameter is declared const.
   * @param[out] bytes_  Receives the number of bytes received, from 0 to
   *                     CONFIG_STREAM_BUFFER_BYTES.
   * @param[out] data_   Receives the address of the heap buffer holding the
   *                     bytes, or null if the stream was empty.
   *
   * @return ReturnOK if the bytes were received, or if the stream was empty.
   *         ReturnError if stream_ is not a valid stream handle, bytes_ or
   *         data_ is null, or the heap has no room for the buffer; in these
   *         cases the stream is not changed.
   *
   * @sa xStreamSend()
   * @sa xStreamBytesAvailable()
   * @sa xMemFree()
   */
  Return_t xStreamReceive(const StreamBuffer_t *stream_, HalfWord_t *bytes_, Byte_t **data_);


  /**
   * @brief Get the number of bytes waiting in a stream buffer
   *
   * Sets bytes_ to the number of bytes waiting in the stream, from 0 to
   * CONFIG_STREAM_BUFFER_BYTES. An empty stream is not an error: the call
   * succeeds and sets bytes_ to 0. The stream is not changed. The free space in
   * the stream is CONFIG_STREAM_BUFFER_BYTES minus this number.
   *
   * In this example the consumer waits until a whole 4-byte frame has arrived
   * before it receives.
   *
   * @code
   * #define FRAME_BYTES 0x4u
   *
   * StreamBuffer_t *stream = null;
   *
   * void frameTask(Task_t *task_, TaskParm_t *parm_) {
   *   HalfWord_t waiting = 0x0u;
   *   HalfWord_t bytes = 0x0u;
   *   Byte_t *data = null;
   *
   *   if (OK(xStreamBytesAvailable(stream, &waiting)) &&
   *       (FRAME_BYTES <= waiting)) {
   *     if (OK(xStreamReceive(stream, &bytes, &data))) {
   *       handleBytes(data, bytes);
   *       xMemFree(data);
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in]  stream_ Handle of the stream. Must be a valid stream handle
   *                     (see xStreamCreate()).
   * @param[out] bytes_  Receives the number of bytes waiting.
   *
   * @return ReturnOK on success, including for an empty stream. ReturnError if
   *         stream_ is not a valid stream handle or bytes_ is null.
   *
   * @sa xStreamIsEmpty()
   * @sa xStreamIsFull()
   * @sa xStreamReceive()
   */
  Return_t xStreamBytesAvailable(const StreamBuffer_t *stream_, HalfWord_t *bytes_);


  /**
   * @brief Discard every byte waiting in a stream buffer
   *
   * Empties the stream and clears its buffer, as if it had just been created.
   * The bytes are discarded, not returned. The handle stays valid, and the
   * stream again has room for CONFIG_STREAM_BUFFER_BYTES bytes. Resetting an
   * empty stream succeeds.
   *
   * In this example a task discards a partial frame when a timer, created and
   * started elsewhere, expires before the rest of the frame arrives.
   *
   * @code
   * StreamBuffer_t *stream = null;
   * Timer_t *timeout = null;
   *
   * void timeoutTask(Task_t *task_, TaskParm_t *parm_) {
   *   Base_t expired = false;
   *
   *   if (OK(xTimerHasTimerExpired(timeout, &expired)) && expired) {
   *     if (OK(xStreamReset(stream))) {
   *       xTimerReset(timeout);
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in] stream_ Handle of the stream. Must be a valid stream handle (see
   *                    xStreamCreate()). The stream is emptied even though the
   *                    parameter is declared const.
   *
   * @return ReturnOK if the stream was emptied. ReturnError only if stream_ is
   *         not a valid stream handle.
   *
   * @sa xStreamReceive()
   * @sa xStreamDelete()
   */
  Return_t xStreamReset(const StreamBuffer_t *stream_);


  /**
   * @brief Check whether a stream buffer is empty
   *
   * Sets res_ to true if no byte is waiting in the stream and to false if at
   * least one is. The stream is not changed.
   *
   * @code
   * StreamBuffer_t *stream = null;
   *
   * void consumerTask(Task_t *task_, TaskParm_t *parm_) {
   *   Base_t empty = true;
   *   HalfWord_t bytes = 0x0u;
   *   Byte_t *data = null;
   *
   *   if (OK(xStreamIsEmpty(stream, &empty)) && !empty) {
   *     if (OK(xStreamReceive(stream, &bytes, &data))) {
   *       handleBytes(data, bytes);
   *       xMemFree(data);
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in]  stream_ Handle of the stream. Must be a valid stream handle
   *                     (see xStreamCreate()).
   * @param[out] res_    Receives true if the stream is empty, false otherwise.
   *
   * @return ReturnOK on success. ReturnError if stream_ is not a valid stream
   *         handle or res_ is null.
   *
   * @sa xStreamIsFull()
   * @sa xStreamBytesAvailable()
   */
  Return_t xStreamIsEmpty(const StreamBuffer_t *stream_, Base_t *res_);


  /**
   * @brief Check whether a stream buffer is full
   *
   * Sets res_ to true if the stream holds CONFIG_STREAM_BUFFER_BYTES (default
   * 32) bytes, so that xStreamSend() would fail, and to false otherwise. The
   * stream is not changed.
   *
   * In this example a full stream is reset so that the newest sample is kept
   * and the older ones are dropped.
   *
   * @code
   * StreamBuffer_t *stream = null;
   *
   * Return_t recordSample(Byte_t sample_) {
   *   Base_t full = false;
   *
   *   if (OK(xStreamIsFull(stream, &full)) && full) {
   *     if (ERROR(xStreamReset(stream))) {
   *       return ReturnError;
   *     }
   *   }
   *
   *   return xStreamSend(stream, sample_);
   * }
   * @endcode
   *
   * @param[in]  stream_ Handle of the stream. Must be a valid stream handle
   *                     (see xStreamCreate()).
   * @param[out] res_    Receives true if the stream is full, false otherwise.
   *
   * @return ReturnOK on success. ReturnError if stream_ is not a valid stream
   *         handle or res_ is null.
   *
   * @sa xStreamIsEmpty()
   * @sa xStreamBytesAvailable()
   * @sa xStreamSend()
   */
  Return_t xStreamIsFull(const StreamBuffer_t *stream_, Base_t *res_);


  /**
   * @brief Report a failed assertion
   *
   * Calls CONFIG_SYSTEM_ASSERT_BEHAVIOR(file_, line_) if that macro is defined
   * when HeliOS is built; it is not defined by default (see config.h). The
   * macro decides what happens, e.g. it prints the location or halts the
   * system with xSystemHalt(). If the macro is not defined, xSystemAssert() does
   * nothing.
   *
   * Applications can call xSystemAssert() themselves. The kernel calls it, with
   * its own file name and line number, whenever a syscall fails (for example
   * xMemAlloc() with a null addr_), but only if CONFIG_ENABLE_SYSTEM_ASSERT is
   * defined when HeliOS is built. Successful syscalls, including xMemFree(null),
   * do not call it.
   *
   * @code
   * Base_t volume = 0;
   *
   * Return_t setVolume(Base_t volume_) {
   *   if(volume_ > 10u) {
   *     xSystemAssert(__FILE__, __LINE__);
   *
   *     return(ReturnError);
   *   }
   *
   *   volume = volume_;
   *
   *   return(ReturnOK);
   * }
   * @endcode
   *
   * @param[in] file_ The name of the source file, normally __FILE__. It is
   *                  passed to CONFIG_SYSTEM_ASSERT_BEHAVIOR unchanged.
   * @param[in] line_ The line number, normally __LINE__. It is passed to
   *                  CONFIG_SYSTEM_ASSERT_BEHAVIOR unchanged.
   *
   * @return ReturnOK if CONFIG_SYSTEM_ASSERT_BEHAVIOR is defined (once it
   *         returns, if it does). ReturnError if it is not defined.
   *
   * @note With CONFIG_ENABLE_SYSTEM_ASSERT, the kernel asserts on every failed
   * syscall, including expected failures such as sending to a full queue. It
   * is meant for debugging; leave it undefined in production builds.
   *
   * @sa CONFIG_SYSTEM_ASSERT_BEHAVIOR
   * @sa CONFIG_ENABLE_SYSTEM_ASSERT
   * @sa xSystemHalt()
   */
  Return_t xSystemAssert(const char *file_, const int line_);


  /**
   * @brief Initialise HeliOS
   *
   * Call xSystemInit() once, before any other syscall. It:
   * - checks that CONFIG_MEMORY_ALIGNMENT is a power of two and that both
   * memory regions start on a CONFIG_MEMORY_ALIGNMENT boundary;
   * - clears the heap and the kernel memory region, resets their statistics and
   * clears their memory-fault flags (see xMemAlloc());
   * - detects the byte order of the system (see SystemInfo_t);
   * - runs the initialisation of the port (on Cortex-M it starts the SysTick
   * timer).
   *
   * It does not create tasks or start the scheduler. After xSystemInit(), create
   * tasks with xTaskCreate() and then call xTaskStartScheduler().
   *
   * Only xSystemGetSystemInfo() checks whether the system has been initialised
   * (it returns ReturnError before xSystemInit()). Other syscalls do not check,
   * but calling them first is not supported: xSystemInit() clears both memory
   * regions, so heap memory and kernel objects created before it are destroyed.
   *
   * @code
   * void heartbeat(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   * }
   *
   * int main(void) {
   *   Task_t *task = null;
   *
   *   if(ERROR(xSystemInit())) {
   *     xSystemHalt();
   *   }
   *
   *   if(ERROR(xTaskCreate(&task, (const Byte_t *) "Beat", heartbeat, null)) || ERROR(xTaskResume(task))) {
   *     xSystemHalt();
   *   }
   *
   *   xTaskStartScheduler();
   *
   *   return(0);
   * }
   * @endcode
   *
   * @return ReturnOK on success. ReturnError if xSystemInit() has already been
   *         called, CONFIG_MEMORY_ALIGNMENT is not a power of two, a memory
   *         region is not aligned to CONFIG_MEMORY_ALIGNMENT, or the
   *         initialisation of the port fails.
   *
   * @warning xSystemInit() can be called only once. A second call returns
   * ReturnError and leaves the running system as it is; HeliOS cannot be
   * initialised again without a reset of the microcontroller.
   *
   * @sa xTaskCreate()
   * @sa xTaskStartScheduler()
   * @sa xSystemGetSystemInfo()
   * @sa CONFIG_MEMORY_ALIGNMENT
   */
  Return_t xSystemInit(void);


  /**
   * @brief Halt the system
   *
   * Disables interrupts and enters an infinite loop; xSystemHalt() never
   * returns. Only a reset of the microcontroller, e.g. by a watchdog timer that
   * is still running, restarts the system. On the POSIX and ESP32 ports there
   * are no interrupts to disable, and xSystemHalt() only loops.
   *
   * Use it for errors the application cannot recover from, for example in
   * CONFIG_SYSTEM_ASSERT_BEHAVIOR.
   *
   * @code
   * void requireOK(Return_t result_) {
   *   if(ERROR(result_)) {
   *     xSystemHalt();
   *   }
   * }
   * @endcode
   *
   * @return Does not return.
   *
   * @sa xSystemAssert()
   * @sa CONFIG_SYSTEM_ASSERT_BEHAVIOR
   */
  Return_t xSystemHalt(void);


  /**
   * @brief Get information about the system
   *
   * Allocates a SystemInfo_t from the heap, fills it in and returns it in
   * *info_. The caller frees it with xMemFree(). It holds the product name
   * ("HeliOS", OS_PRODUCT_NAME_SIZE bytes, not NUL-terminated), the major,
   * minor and patch version numbers, the number of tasks and the byte order.
   * See SystemInfo_t.
   *
   * xSystemGetSystemInfo() can be called at any time after xSystemInit(),
   * before or after the scheduler starts.
   *
   * @code
   * void printSystemInfo(void) {
   *   SystemInfo_t *info = null;
   *
   *   if(OK(xSystemGetSystemInfo(&info))) {
   *     printf("%.*s %u.%u.%u, %u tasks, %s-endian\n", (int) OS_PRODUCT_NAME_SIZE, (const char *) info->productName,
   *       (unsigned int) info->majorVersion, (unsigned int) info->minorVersion, (unsigned int) info->patchVersion,
   *       (unsigned int) info->numberOfTasks, info->littleEndian ? "little" : "big");
   *     xMemFree(info);
   *   }
   * }
   * @endcode
   *
   * @param[out] info_ Receives the address of the information. If the call
   *                   fails, do not use or free *info_.
   *
   * @return ReturnOK on success. ReturnError if info_ is null, xSystemInit() has
   *         not been called, the structure cannot be allocated from the heap
   *         (see xMemAlloc()), or the task list is inconsistent.
   *
   * @sa SystemInfo_t
   * @sa xSystemInit()
   * @sa xTaskGetNumberOfTasks()
   */
  Return_t xSystemGetSystemInfo(SystemInfo_t **info_);


  /**
   * @brief Create a task
   *
   * Creates a task and appends it to the task list. The new task is in
   * TaskStateSuspended, so it does not run until xTaskResume() or xTaskWait()
   * changes its state. Its timer period and watchdog period are 0 and it has
   * no pending notification.
   *
   * Each time the scheduler runs the task, it calls callback_ with the task's
   * own handle and taskParameter_. HeliOS does not preempt tasks: the callback
   * must return before any other task can run.
   *
   * The task gets the next id: the first task created after boot gets id 1,
   * the next gets id 2, and so on. Ids are never reused, even after a task is
   * deleted. Ids are Base_t (8 bits), so at most 255 tasks can be created in
   * one boot, counting tasks that have since been deleted. After that,
   * xTaskCreate() returns ReturnError. With CONFIG_ENABLE_CONSOLE defined,
   * xTaskStartScheduler() also creates a task each time it starts.
   *
   * The name is copied into the task. It ends at its first NUL byte or after
   * CONFIG_TASK_NAME_BYTES (default 8) bytes, whichever comes first, and the
   * kernel never reads past the first NUL. It is stored padded with zero
   * bytes: "LED" is stored as 'L', 'E', 'D' and five zero bytes, and a name of
   * 8 or more characters is stored as its first 8 characters with no NUL.
   * Spaces are ordinary characters, not padding, so "LED" and "LED     " are
   * different names. Names need not be unique.
   *
   * A task handle stays valid until the task is deleted. Every syscall that
   * takes a Task_t handle returns ReturnError for a null pointer, the handle of
   * a deleted task (but see xTaskDelete()), or any pointer that is not a task
   * handle.
   *
   * @warning xTaskCreate() returns ReturnError while the scheduler is running,
   * that is, when it is called from a task or from anything else that
   * xTaskStartScheduler() calls. Create tasks before calling
   * xTaskStartScheduler() or after it has returned.
   *
   * This example creates a task that runs every 500 ticks and passes it a pin
   * number:
   * @code
   * void blinkTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   printf("toggle pin %d\n", DEREF_TASKPARM(int, parm_));
   * }
   *
   * int main(void) {
   *   static int pin = 13;
   *   Task_t *blink = null;
   *
   *   if (ERROR(xSystemInit())) {
   *     return 1;
   *   }
   *
   *   if (OK(xTaskCreate(&blink, (const Byte_t *) "Blink", blinkTask, (TaskParm_t *) &pin)) &&
   *       OK(xTaskWait(blink)) && OK(xTaskChangePeriod(blink, 500)) && OK(xTaskResetTimer(blink))) {
   *     xTaskStartScheduler();
   *   }
   *
   *   return 0;
   * }
   * @endcode
   *
   * @param[out] task_          Receives the handle of the new task.
   * @param[in]  name_          Name of the task: up to CONFIG_TASK_NAME_BYTES
   *                            bytes, ending at the first NUL byte (see above).
   *                            Must not be null.
   * @param[in]  callback_      Function the scheduler calls to run the task.
   *                            Must not be null.
   * @param[in]  taskParameter_ Pointer passed to callback_ on every run, or
   *                            null. The kernel neither copies nor frees it, so
   *                            what it points to must stay valid while the task
   *                            exists.
   *
   * @return ReturnOK if the task was created. ReturnError if task_, name_ or
   *         callback_ is null, the scheduler is running, 255 tasks have already
   *         been created in this boot, or kernel memory is exhausted.
   *
   * @sa xTaskDelete()
   * @sa xTaskResume()
   * @sa xTaskWait()
   * @sa xTaskStartScheduler()
   * @sa CONFIG_TASK_NAME_BYTES
   */
  Return_t xTaskCreate(Task_t **task_, const Byte_t *name_, void (*callback_)(Task_t *task_, TaskParm_t *parm_), TaskParm_t *taskParameter_);


  /**
   * @brief Delete a task
   *
   * Removes a task from the task list and frees its kernel memory, including
   * any pending notification. Memory the task allocated itself, for example
   * with xMemAlloc(), is not freed, and neither is its task parameter. To stop
   * a task for a while, use xTaskSuspend() instead.
   *
   * After deletion the handle is no longer valid, and syscalls given it return
   * ReturnError. Do not keep it, though: a task created later may be given the
   * same kernel memory, and the old handle then refers to that new task.
   *
   * @warning xTaskDelete() returns ReturnError while the scheduler is running,
   * so a task cannot delete itself or any other task. Delete tasks before
   * calling xTaskStartScheduler() or after it has returned. A task can call
   * xTaskSuspendAll() to make xTaskStartScheduler() return, as below.
   *
   * @code
   * Task_t *setup = null;
   * Task_t *worker = null;
   *
   * void setupTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *   printf("setup done\n");
   *   xTaskSuspendAll();
   * }
   *
   * void workerTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *   printf("working\n");
   * }
   *
   * int main(void) {
   *   if (ERROR(xSystemInit())) {
   *     return 1;
   *   }
   *
   *   if (OK(xTaskCreate(&setup, (const Byte_t *) "Setup", setupTask, null)) &&
   *       OK(xTaskResume(setup))) {
   *     xTaskStartScheduler();
   *   }
   *
   *   if (OK(xTaskDelete(setup)) &&
   *       OK(xTaskCreate(&worker, (const Byte_t *) "Worker", workerTask, null)) &&
   *       OK(xTaskResume(worker)) && OK(xTaskResumeAll())) {
   *     xTaskStartScheduler();
   *   }
   *
   *   return 0;
   * }
   * @endcode
   *
   * @param[in] task_ Handle of the task to delete.
   *
   * @return ReturnOK if the task was deleted. ReturnError if task_ is not a
   *         live task (null, deleted or not a task handle) or the scheduler is
   *         running.
   *
   * @sa xTaskCreate()
   * @sa xTaskSuspend()
   * @sa xTaskSuspendAll()
   */
  Return_t xTaskDelete(const Task_t *task_);


  /**
   * @brief Get the handle of a task from its name
   *
   * Searches the task list in creation order and returns the first task whose
   * name matches name_. name_ is read the same way as by xTaskCreate(): it
   * ends at its first NUL byte or after CONFIG_TASK_NAME_BYTES (default 8)
   * bytes, whichever comes first, and is padded with zero bytes before it is
   * compared. So the C string "LED" finds a task created as "LED", while
   * "LED     " (with spaces) does not, and a name longer than
   * CONFIG_TASK_NAME_BYTES matches on its first CONFIG_TASK_NAME_BYTES bytes.
   * The comparison is case-sensitive.
   *
   * @code
   * Return_t suspendByName(const char *name) {
   *   Task_t *task = null;
   *
   *   if (OK(xTaskGetHandleByName(&task, (const Byte_t *) name))) {
   *     return xTaskSuspend(task);
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[out] task_ Receives the handle of the first task with that name.
   *                   Not changed if no task matches.
   * @param[in]  name_ Name to look for, as described above. Must not be null.
   *
   * @return ReturnOK if a task was found. ReturnError if task_ or name_ is
   *         null, or no task has that name.
   *
   * @sa xTaskCreate()
   * @sa xTaskGetHandleById()
   * @sa xTaskGetName()
   * @sa CONFIG_TASK_NAME_BYTES
   */
  Return_t xTaskGetHandleByName(Task_t **task_, const Byte_t *name_);


  /**
   * @brief Get the handle of a task from its id
   *
   * Searches the task list for the task whose id is id_. Ids start at 1 and
   * are never reused during a boot (see xTaskCreate()), so the id of a deleted
   * task never matches again. A task's id comes from xTaskGetId() or from the
   * id field of TaskInfo_t and TaskRunTimeStats_t.
   *
   * Ids are not array indexes: once tasks have been deleted they are not
   * contiguous. To visit every task, use xTaskGetAllTaskInfo().
   *
   * @code
   * Return_t resumeById(const Base_t id) {
   *   Task_t *task = null;
   *
   *   if (OK(xTaskGetHandleById(&task, id))) {
   *     return xTaskResume(task);
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[out] task_ Receives the handle of the task. Not changed if no task
   *                   has that id.
   * @param[in]  id_   Id to look for. Ids start at 1.
   *
   * @return ReturnOK if a task was found. ReturnError if task_ is null, id_ is
   *         0, or no task has that id.
   *
   * @sa xTaskGetId()
   * @sa xTaskGetHandleByName()
   * @sa xTaskGetAllTaskInfo()
   */
  Return_t xTaskGetHandleById(Task_t **task_, const Base_t id_);


  /**
   * @brief Get the run-time statistics of every task
   *
   * Allocates an array from the heap with one TaskRunTimeStats_t for each task,
   * in task list (creation) order, and returns it with the number of entries.
   * Each entry holds a snapshot of the task's id, lastRunTime (the length of
   * its most recent run) and totalRunTime (the sum of the lengths of its runs).
   * The array is not indexed by id; use each entry's id field. The caller must
   * free the array with one call to xMemFree().
   *
   * Run times are measured in the port's system ticks (milliseconds on the
   * Arduino and POSIX ports) around each call of the task's callback, so a run
   * shorter than a tick may count as 0. A task that has never run has 0 for
   * both. If any task's total run time overflows, the scheduler resets the
   * total of every task to its last run time at the start of its next pass.
   *
   * @code
   * void printRunTimes(void) {
   *   TaskRunTimeStats_t *stats = null;
   *   Base_t tasks = 0;
   *   Base_t i = 0;
   *
   *   if (OK(xTaskGetAllRunTimeStats(&stats, &tasks))) {
   *     for (i = 0; i < tasks; i++) {
   *       printf("task %u: last %lu, total %lu ticks\n", (unsigned int) stats[i].id,
   *              (unsigned long) stats[i].lastRunTime, (unsigned long) stats[i].totalRunTime);
   *     }
   *
   *     xMemFree(stats);
   *   }
   * }
   * @endcode
   *
   * @param[out] stats_ Receives the array of *tasks_ entries, allocated from
   *                    the heap. Free it with xMemFree().
   * @param[out] tasks_ Receives the number of entries, which is the number of
   *                    tasks.
   *
   * @return ReturnOK if the array was returned. ReturnError if stats_ or tasks_
   *         is null, no task exists, or the heap is exhausted.
   *
   * @sa xTaskGetTaskRunTimeStats()
   * @sa xTaskGetAllTaskInfo()
   * @sa xMemFree()
   */
  Return_t xTaskGetAllRunTimeStats(TaskRunTimeStats_t **stats_, Base_t *tasks_);


  /**
   * @brief Get the run-time statistics of a task
   *
   * Allocates a TaskRunTimeStats_t from the heap and fills it with a snapshot
   * of the task's id, lastRunTime and totalRunTime, in ticks. See
   * xTaskGetAllRunTimeStats() for what the run times measure. The caller must
   * free the structure with xMemFree().
   *
   * @code
   * void printRunTime(const Task_t *task) {
   *   TaskRunTimeStats_t *stats = null;
   *
   *   if (OK(xTaskGetTaskRunTimeStats(task, &stats))) {
   *     printf("task %u: last %lu, total %lu ticks\n", (unsigned int) stats->id,
   *            (unsigned long) stats->lastRunTime, (unsigned long) stats->totalRunTime);
   *     xMemFree(stats);
   *   }
   * }
   * @endcode
   *
   * @param[in]  task_  Handle of the task.
   * @param[out] stats_ Receives the statistics, allocated from the heap. Free
   *                    them with xMemFree().
   *
   * @return ReturnOK if the statistics were returned. ReturnError if task_ is
   *         not a live task (null, deleted or not a task handle), stats_ is
   *         null, or the heap is exhausted.
   *
   * @sa xTaskGetAllRunTimeStats()
   * @sa xTaskGetTaskInfo()
   * @sa xMemFree()
   */
  Return_t xTaskGetTaskRunTimeStats(const Task_t *task_, TaskRunTimeStats_t **stats_);


  /**
   * @brief Get the number of tasks
   *
   * Returns the number of tasks that exist, in any state. It is 0 before the
   * first task is created and after every task has been deleted.
   *
   * @code
   * void printTaskCount(void) {
   *   Base_t tasks = 0;
   *
   *   if (OK(xTaskGetNumberOfTasks(&tasks))) {
   *     printf("%u tasks\n", (unsigned int) tasks);
   *   }
   * }
   * @endcode
   *
   * @param[out] tasks_ Receives the number of tasks.
   *
   * @return ReturnOK if the number was returned. ReturnError if tasks_ is
   *         null.
   *
   * @sa xTaskGetAllTaskInfo()
   */
  Return_t xTaskGetNumberOfTasks(Base_t *tasks_);


  /**
   * @brief Get information about a task
   *
   * Allocates a TaskInfo_t from the heap and fills it with a snapshot of the
   * task's id, name, state, lastRunTime and totalRunTime (see
   * xTaskGetAllRunTimeStats() for the run times). The name is the
   * CONFIG_TASK_NAME_BYTES (default 8) bytes stored by xTaskCreate(), padded
   * with zero bytes. It is not NUL-terminated when it is
   * CONFIG_TASK_NAME_BYTES characters long, so print or compare it with an
   * explicit length. The caller must free the structure with xMemFree().
   *
   * @code
   * void printTaskInfo(const Task_t *task) {
   *   TaskInfo_t *info = null;
   *
   *   if (OK(xTaskGetTaskInfo(task, &info))) {
   *     printf("task %u %.*s: state %d, total %lu ticks\n", (unsigned int) info->id,
   *            (int) CONFIG_TASK_NAME_BYTES, (const char *) info->name, (int) info->state,
   *            (unsigned long) info->totalRunTime);
   *     xMemFree(info);
   *   }
   * }
   * @endcode
   *
   * @param[in]  task_ Handle of the task.
   * @param[out] info_ Receives the information, allocated from the heap. Free
   *                   it with xMemFree().
   *
   * @return ReturnOK if the information was returned. ReturnError if task_ is
   *         not a live task (null, deleted or not a task handle), info_ is
   *         null, or the heap is exhausted.
   *
   * @sa xTaskGetAllTaskInfo()
   * @sa xTaskGetTaskRunTimeStats()
   * @sa xMemFree()
   */
  Return_t xTaskGetTaskInfo(const Task_t *task_, TaskInfo_t **info_);


  /**
   * @brief Get information about every task
   *
   * Allocates an array from the heap with one TaskInfo_t for each task, in task
   * list (creation) order, and returns it with the number of entries. Each
   * entry is filled as by xTaskGetTaskInfo(). The array is not indexed by id;
   * use each entry's id field. It takes *tasks_ times sizeof(TaskInfo_t) bytes
   * of heap, and the caller must free it with one call to xMemFree().
   *
   * @code
   * void listTasks(void) {
   *   TaskInfo_t *info = null;
   *   Base_t tasks = 0;
   *   Base_t i = 0;
   *
   *   if (OK(xTaskGetAllTaskInfo(&info, &tasks))) {
   *     for (i = 0; i < tasks; i++) {
   *       printf("%3u %-8.*s %s\n", (unsigned int) info[i].id, (int) CONFIG_TASK_NAME_BYTES,
   *              (const char *) info[i].name,
   *              (TaskStateRunning == info[i].state) ? "running" :
   *              (TaskStateWaiting == info[i].state) ? "waiting" : "suspended");
   *     }
   *
   *     xMemFree(info);
   *   }
   * }
   * @endcode
   *
   * @param[out] info_  Receives the array of *tasks_ entries, allocated from the
   *                    heap. Free it with xMemFree().
   * @param[out] tasks_ Receives the number of entries, which is the number of
   *                    tasks.
   *
   * @return ReturnOK if the array was returned. ReturnError if info_ or tasks_
   *         is null, no task exists, or the heap is exhausted.
   *
   * @sa xTaskGetTaskInfo()
   * @sa xTaskGetAllRunTimeStats()
   * @sa xMemFree()
   */
  Return_t xTaskGetAllTaskInfo(TaskInfo_t **info_, Base_t *tasks_);


  /**
   * @brief Get the state of a task
   *
   * Returns the task's state, which xTaskResume(), xTaskSuspend() and
   * xTaskWait() set. The task watchdog can also suspend a task (see
   * xTaskChangeWDPeriod()). Notifications and runs do not change the state.
   * - TaskStateSuspended: the task never runs. New tasks start in this state.
   * - TaskStateRunning: the task is scheduled cooperatively, by run time.
   * - TaskStateWaiting: the task runs only when a notification is pending or
   *   its timer period has elapsed.
   *
   * See xTaskStartScheduler() for how the scheduler picks tasks in each state.
   *
   * @code
   * Return_t ensureNotSuspended(Task_t *task) {
   *   TaskState_t state = TaskStateSuspended;
   *
   *   if (ERROR(xTaskGetTaskState(task, &state))) {
   *     return ReturnError;
   *   }
   *
   *   if (TaskStateSuspended == state) {
   *     return xTaskResume(task);
   *   }
   *
   *   return ReturnOK;
   * }
   * @endcode
   *
   * @param[in]  task_  Handle of the task.
   * @param[out] state_ Receives the task's state.
   *
   * @return ReturnOK if the state was returned. ReturnError if task_ is not a
   *         live task (null, deleted or not a task handle) or state_ is null.
   *
   * @sa xTaskResume()
   * @sa xTaskSuspend()
   * @sa xTaskWait()
   * @sa TaskState_t
   */
  Return_t xTaskGetTaskState(const Task_t *task_, TaskState_t *state_);


  /**
   * @brief Get the name of a task
   *
   * Allocates a buffer of exactly CONFIG_TASK_NAME_BYTES (default 8) bytes from
   * the heap and copies the task's name into it. xTaskCreate() stored the name
   * padded with zero bytes, so a shorter name is NUL-terminated, but a name of
   * CONFIG_TASK_NAME_BYTES characters is not. Print or compare it with an
   * explicit length, as below. The caller must free the buffer with
   * xMemFree().
   *
   * @code
   * void printTaskName(const Task_t *task) {
   *   Byte_t *name = null;
   *
   *   if (OK(xTaskGetName(task, &name))) {
   *     printf("%.*s\n", (int) CONFIG_TASK_NAME_BYTES, (const char *) name);
   *     xMemFree(name);
   *   }
   * }
   * @endcode
   *
   * @param[in]  task_ Handle of the task.
   * @param[out] name_ Receives the CONFIG_TASK_NAME_BYTES byte buffer, allocated
   *                   from the heap. Free it with xMemFree().
   *
   * @return ReturnOK if the name was returned. ReturnError if task_ is not a
   *         live task (null, deleted or not a task handle), name_ is null, or
   *         the heap is exhausted.
   *
   * @sa xTaskCreate()
   * @sa xTaskGetHandleByName()
   * @sa xMemFree()
   * @sa CONFIG_TASK_NAME_BYTES
   */
  Return_t xTaskGetName(const Task_t *task_, Byte_t **name_);


  /**
   * @brief Get the id of a task
   *
   * Returns the id that xTaskCreate() gave the task. Ids start at 1, go up by
   * one with each task created, and are never reused during a boot, even after
   * a task is deleted, so a task keeps its id for its whole life. As ids are
   * Base_t (8 bits), they run from 1 to 255. They are not array indexes: once
   * tasks have been deleted they are not contiguous. xTaskGetHandleById() turns
   * an id back into a handle.
   *
   * @code
   * void printTaskId(const Task_t *task) {
   *   Base_t id = 0;
   *
   *   if (OK(xTaskGetId(task, &id))) {
   *     printf("task id %u\n", (unsigned int) id);
   *   }
   * }
   * @endcode
   *
   * @param[in]  task_ Handle of the task.
   * @param[out] id_   Receives the task's id.
   *
   * @return ReturnOK if the id was returned. ReturnError if task_ is not a live
   *         task (null, deleted or not a task handle) or id_ is null.
   *
   * @sa xTaskGetHandleById()
   * @sa xTaskCreate()
   */
  Return_t xTaskGetId(const Task_t *task_, Base_t *id_);


  /**
   * @brief Discard a task's pending notification
   *
   * Discards the task's notification, if one is pending, so that none is
   * pending afterwards. It succeeds whether or not one was pending, and it does
   * not change the task's state.
   *
   * A task in TaskStateWaiting runs on every scheduler pass while it has a
   * notification pending, so a waiting task that does not need the value must
   * discard it (or take it with xTaskNotifyTake()) to stop being run.
   *
   * @code
   * void alarmTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) parm_;
   *   printf("alarm\n");
   *   xTaskNotifyStateClear(task_);
   * }
   * @endcode
   *
   * @param[in] task_ Handle of the task.
   *
   * @return ReturnOK if the notification state was cleared, whether or not a
   *         notification was pending. ReturnError if task_ is not a live task
   *         (null, deleted or not a task handle).
   *
   * @sa xTaskNotifyGive()
   * @sa xTaskNotifyTake()
   * @sa xTaskNotificationIsWaiting()
   */
  Return_t xTaskNotifyStateClear(Task_t *task_);


  /**
   * @brief Check whether a task has a pending notification
   *
   * Sets res_ to true if a notification given with xTaskNotifyGive() is
   * pending for the task, or to false if not. The notification is not
   * consumed.
   *
   * @code
   * Return_t notifyIfNonePending(Task_t *task) {
   *   Base_t pending = false;
   *
   *   if (ERROR(xTaskNotificationIsWaiting(task, &pending))) {
   *     return ReturnError;
   *   }
   *
   *   if (pending) {
   *     return ReturnOK;
   *   }
   *
   *   return xTaskNotifyGive(task, 0, null);
   * }
   * @endcode
   *
   * @param[in]  task_ Handle of the task.
   * @param[out] res_  Receives true if a notification is pending, false if not.
   *
   * @return ReturnOK if res_ was set. ReturnError if task_ is not a live task
   *         (null, deleted or not a task handle) or res_ is null.
   *
   * @sa xTaskNotifyGive()
   * @sa xTaskNotifyTake()
   * @sa xTaskNotifyStateClear()
   */
  Return_t xTaskNotificationIsWaiting(const Task_t *task_, Base_t *res_);


  /**
   * @brief Give a task a direct-to-task notification
   *
   * Copies bytes_ bytes from value_ into the task's notification and marks it
   * pending. A task holds at most one notification: a new one replaces any
   * pending one. Only bytes_ bytes are read from value_, and value_ may be null
   * when bytes_ is 0, which gives a notification with no value. As the value
   * is copied, value_ may be reused as soon as the call returns.
   *
   * A notification does not change the task's state. A task in
   * TaskStateWaiting runs on every scheduler pass while a notification is
   * pending, until it takes the notification with xTaskNotifyTake() or
   * discards it with xTaskNotifyStateClear(). For a task in TaskStateRunning or
   * TaskStateSuspended the notification simply stays pending until it is taken
   * or discarded; if the task is later put in TaskStateWaiting, it runs.
   *
   * @code
   * Task_t *motor = null;
   *
   * void controlTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *
   *   if (ERROR(xTaskNotifyGive(motor, 2, (const Byte_t *) "GO"))) {
   *     printf("cannot notify the motor task\n");
   *   }
   * }
   * @endcode
   *
   * @param[in] task_  Handle of the task to notify.
   * @param[in] bytes_ Number of bytes in the value, from 0 to
   *                   CONFIG_NOTIFICATION_VALUE_BYTES (default 8).
   * @param[in] value_ The value: at least bytes_ readable bytes. May be null
   *                   when bytes_ is 0.
   *
   * @return ReturnOK if the notification was given. ReturnError if task_ is not
   *         a live task (null, deleted or not a task handle), bytes_ is
   *         greater than CONFIG_NOTIFICATION_VALUE_BYTES, or value_ is null and
   *         bytes_ is not 0.
   *
   * @sa xTaskNotifyTake()
   * @sa xTaskNotifyStateClear()
   * @sa xTaskNotificationIsWaiting()
   * @sa xTaskWait()
   * @sa CONFIG_NOTIFICATION_VALUE_BYTES
   */
  Return_t xTaskNotifyGive(Task_t *task_, const Base_t bytes_, const Byte_t *value_);


  /**
   * @brief Take a task's pending notification
   *
   * If a notification is pending for the task, allocates a TaskNotification_t
   * from the heap, copies the notification into it and clears the task's
   * notification, so none is pending afterwards. notificationBytes is the
   * bytes_ given to xTaskNotifyGive(), and the first notificationBytes bytes of
   * notificationValue hold the value; the rest of its
   * CONFIG_NOTIFICATION_VALUE_BYTES (default 8) bytes are zero, and the value
   * is not NUL-terminated when it fills the array. The caller must free the
   * structure with xMemFree().
   *
   * xTaskNotifyTake() never waits: if no notification is pending, it returns
   * ReturnError at once. It is usually called by a task in TaskStateWaiting,
   * which the scheduler runs because a notification is pending. Taking the
   * notification keeps the task from being run again until the next one
   * arrives or its timer period elapses.
   *
   * @code
   * void motorTask(Task_t *task_, TaskParm_t *parm_) {
   *   TaskNotification_t *note = null;
   *
   *   (void) parm_;
   *
   *   if (OK(xTaskNotifyTake(task_, &note))) {
   *     printf("command %.*s\n", (int) note->notificationBytes,
   *            (const char *) note->notificationValue);
   *     xMemFree(note);
   *   }
   * }
   * @endcode
   *
   * @param[in]  task_         Handle of the task whose notification to take.
   * @param[out] notification_ Receives the notification, allocated from the
   *                           heap. Free it with xMemFree().
   *
   * @return ReturnOK if a notification was taken. ReturnError if task_ is not a
   *         live task (null, deleted or not a task handle), notification_ is
   *         null, no notification is pending, or the heap is exhausted (the
   *         notification then stays pending).
   *
   * @sa xTaskNotifyGive()
   * @sa xTaskNotifyStateClear()
   * @sa xTaskNotificationIsWaiting()
   * @sa TaskNotification_t
   * @sa xMemFree()
   */
  Return_t xTaskNotifyTake(Task_t *task_, TaskNotification_t **notification_);


  /**
   * @brief Make a task a running (cooperative) task
   *
   * Puts the task in TaskStateRunning, whatever its state. Running tasks are
   * scheduled cooperatively: on each scheduler pass, the running task with the
   * least total run time runs, and ties go to the task that ran least recently
   * (see xTaskStartScheduler()). A running task ignores its timer period, and a
   * notification does not make it run. xTaskResume() also lets a task that the
   * watchdog suspended run again.
   *
   * It may be called before the scheduler starts or from a task while the
   * scheduler runs.
   *
   * @code
   * void counterTask(Task_t *task_, TaskParm_t *parm_) {
   *   static unsigned long count = 0;
   *
   *   (void) task_;
   *   (void) parm_;
   *   count++;
   * }
   *
   * int main(void) {
   *   Task_t *counter = null;
   *
   *   if (OK(xSystemInit()) &&
   *       OK(xTaskCreate(&counter, (const Byte_t *) "Counter", counterTask, null)) &&
   *       OK(xTaskResume(counter))) {
   *     xTaskStartScheduler();
   *   }
   *
   *   return 0;
   * }
   * @endcode
   *
   * @param[in] task_ Handle of the task.
   *
   * @return ReturnOK if the task is now in TaskStateRunning. ReturnError if
   *         task_ is not a live task (null, deleted or not a task handle).
   *
   * @sa xTaskSuspend()
   * @sa xTaskWait()
   * @sa xTaskStartScheduler()
   * @sa TaskState_t
   */
  Return_t xTaskResume(Task_t *task_);


  /**
   * @brief Suspend a task
   *
   * Puts the task in TaskStateSuspended, whatever its state. A suspended task
   * never runs, but it keeps its handle, id, periods, run-time statistics and
   * any pending notification, and xTaskResume() or xTaskWait() makes it run
   * again. A task may suspend itself; it stops being run once its callback
   * returns. To stop the scheduler as a whole, use xTaskSuspendAll().
   *
   * It may be called before the scheduler starts or from a task while the
   * scheduler runs.
   *
   * @code
   * Task_t *radio = null;
   * int lowPower = 0;
   *
   * void powerTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *
   *   if (lowPower) {
   *     xTaskSuspend(radio);
   *   } else {
   *     xTaskResume(radio);
   *   }
   * }
   * @endcode
   *
   * @param[in] task_ Handle of the task.
   *
   * @return ReturnOK if the task is now in TaskStateSuspended. ReturnError if
   *         task_ is not a live task (null, deleted or not a task handle).
   *
   * @sa xTaskResume()
   * @sa xTaskWait()
   * @sa xTaskDelete()
   * @sa xTaskSuspendAll()
   * @sa TaskState_t
   */
  Return_t xTaskSuspend(Task_t *task_);


  /**
   * @brief Make a task a waiting (event-driven) task
   *
   * Puts the task in TaskStateWaiting, whatever its state. On each scheduler
   * pass, a waiting task runs if:
   * - a notification is pending for it (see xTaskNotifyGive()), or
   * - its timer period is above 0 and at least that many ticks have passed
   *   since its timer was last started (elapsed >= period).
   *
   * Its timer restarts after every run, including runs caused by a
   * notification. A waiting task whose period is 0 runs only when notified.
   *
   * Notifications are level-triggered: the task runs on every pass while a
   * notification is pending, so it must take the notification with
   * xTaskNotifyTake() or discard it with xTaskNotifyStateClear(). A
   * notification given before xTaskWait() is called also makes the task run.
   * Running does not change the task's state: it stays in TaskStateWaiting
   * until xTaskResume(), xTaskSuspend() or the task watchdog changes it.
   *
   * It may be called before the scheduler starts or from a task while the
   * scheduler runs.
   *
   * @code
   * Task_t *button = null;
   *
   * void buttonTask(Task_t *task_, TaskParm_t *parm_) {
   *   TaskNotification_t *note = null;
   *
   *   (void) parm_;
   *
   *   if (OK(xTaskNotifyTake(task_, &note))) {
   *     printf("button %u pressed\n", (unsigned int) note->notificationValue[0]);
   *     xMemFree(note);
   *   }
   * }
   *
   * void scanTask(Task_t *task_, TaskParm_t *parm_) {
   *   Byte_t pressed = 2;
   *
   *   (void) task_;
   *   (void) parm_;
   *   xTaskNotifyGive(button, 1, &pressed);
   * }
   *
   * int main(void) {
   *   Task_t *scan = null;
   *
   *   if (ERROR(xSystemInit())) {
   *     return 1;
   *   }
   *
   *   if (OK(xTaskCreate(&button, (const Byte_t *) "Button", buttonTask, null)) &&
   *       OK(xTaskWait(button)) &&
   *       OK(xTaskCreate(&scan, (const Byte_t *) "Scan", scanTask, null)) &&
   *       OK(xTaskWait(scan)) && OK(xTaskChangePeriod(scan, 1000)) && OK(xTaskResetTimer(scan))) {
   *     xTaskStartScheduler();
   *   }
   *
   *   return 0;
   * }
   * @endcode
   *
   * @param[in] task_ Handle of the task.
   *
   * @return ReturnOK if the task is now in TaskStateWaiting. ReturnError if
   *         task_ is not a live task (null, deleted or not a task handle).
   *
   * @sa xTaskNotifyGive()
   * @sa xTaskNotifyTake()
   * @sa xTaskNotifyStateClear()
   * @sa xTaskChangePeriod()
   * @sa xTaskResetTimer()
   * @sa xTaskResume()
   * @sa TaskState_t
   */
  Return_t xTaskWait(Task_t *task_);


  /**
   * @brief Set a task's timer period
   *
   * Sets the period of the task's timer, in ticks. The period matters only
   * while the task is in TaskStateWaiting: the task then runs once at least
   * period_ ticks have passed since its timer was last started (elapsed >=
   * period_), and the timer restarts after every run. Period 0, the default,
   * turns the timer off, so a waiting task with period 0 runs only when
   * notified. A task in TaskStateRunning ignores its period.
   *
   * A tick is the port's system tick: a millisecond on the Arduino and POSIX
   * ports. The period is a minimum, as a task runs only when the scheduler
   * reaches it.
   *
   * Neither xTaskChangePeriod() nor xTaskWait() restarts the timer. It starts
   * at tick 0 when the task is created and is restarted only by
   * xTaskResetTimer() and by runs in TaskStateWaiting, so a task that has just
   * been made to wait may run on the first pass. Call xTaskResetTimer() to
   * start a full period now. The period may be changed at any time, including
   * from a task while the scheduler runs.
   *
   * @code
   * Return_t runEvery(Task_t *task, const Ticks_t ticks) {
   *   if (OK(xTaskWait(task)) && OK(xTaskChangePeriod(task, ticks)) && OK(xTaskResetTimer(task))) {
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in] task_   Handle of the task.
   * @param[in] period_ Period in ticks. 0 turns the timer off.
   *
   * @return ReturnOK if the period was set. ReturnError if task_ is not a live
   *         task (null, deleted or not a task handle).
   *
   * @sa xTaskGetPeriod()
   * @sa xTaskResetTimer()
   * @sa xTaskWait()
   */
  Return_t xTaskChangePeriod(Task_t *task_, const Ticks_t period_);


  /**
   * @brief Set a task's watchdog period
   *
   * Sets the period of the task's watchdog, in ticks. After each run of the
   * task, if the period is above 0 and the run took longer than the period,
   * the scheduler puts the task in TaskStateSuspended. The watchdog cannot
   * interrupt a run: it acts once the callback has returned. It applies to
   * running and waiting tasks alike. Period 0, the default, turns the watchdog
   * off for the task. A task the watchdog suspended stays suspended until
   * xTaskResume() or xTaskWait() is called for it.
   *
   * The watchdog exists only when CONFIG_TASK_WD_TIMER_ENABLE is defined,
   * which config.h does by default. Without it, xTaskChangeWDPeriod() changes
   * nothing and always returns ReturnError.
   *
   * @code
   * void checkWatchdog(Task_t *task) {
   *   TaskState_t state = TaskStateRunning;
   *
   *   if (OK(xTaskGetTaskState(task, &state)) && (TaskStateSuspended == state)) {
   *     printf("watchdog suspended the task\n");
   *     xTaskResume(task);
   *   }
   * }
   *
   * Return_t watch(Task_t *task) {
   *   return xTaskChangeWDPeriod(task, 50);
   * }
   * @endcode
   *
   * @param[in] task_   Handle of the task.
   * @param[in] period_ Longest run allowed, in ticks. 0 turns the watchdog off.
   *
   * @return ReturnOK if the watchdog period was set. ReturnError if task_ is
   *         not a live task (null, deleted or not a task handle), or
   *         CONFIG_TASK_WD_TIMER_ENABLE is not defined.
   *
   * @sa xTaskGetWDPeriod()
   * @sa xTaskResume()
   * @sa CONFIG_TASK_WD_TIMER_ENABLE
   */
  Return_t xTaskChangeWDPeriod(Task_t *task_, const Ticks_t period_);


  /**
   * @brief Get a task's timer period
   *
   * Returns the period set with xTaskChangePeriod(), in ticks. 0, the default,
   * means the timer is off. See xTaskChangePeriod() for how the period is used.
   *
   * @code
   * void printPeriod(const Task_t *task) {
   *   Ticks_t period = 0;
   *
   *   if (OK(xTaskGetPeriod(task, &period))) {
   *     printf("period %lu ticks\n", (unsigned long) period);
   *   }
   * }
   * @endcode
   *
   * @param[in]  task_   Handle of the task.
   * @param[out] period_ Receives the period in ticks.
   *
   * @return ReturnOK if the period was returned. ReturnError if task_ is not a
   *         live task (null, deleted or not a task handle) or period_ is null.
   *
   * @sa xTaskChangePeriod()
   */
  Return_t xTaskGetPeriod(const Task_t *task_, Ticks_t *period_);


  /**
   * @brief Restart a task's timer
   *
   * Starts the task's timer again at the current tick, without changing its
   * period. A task in TaskStateWaiting with a period above 0 then next runs on
   * its timer once a full period has passed from now, although a notification
   * can still make it run sooner. The scheduler restarts the timer itself
   * after every run of a waiting task, so xTaskResetTimer() is needed only to
   * start the first period after setting it, or to put off the next run. The
   * timer matters only to waiting tasks with a period above 0.
   *
   * @code
   * int busy = 0;
   *
   * void sampleTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) parm_;
   *
   *   if (busy) {
   *     xTaskResetTimer(task_);
   *     return;
   *   }
   *
   *   printf("sample\n");
   * }
   * @endcode
   *
   * @param[in] task_ Handle of the task.
   *
   * @return ReturnOK if the timer was restarted. ReturnError if task_ is not a
   *         live task (null, deleted or not a task handle).
   *
   * @sa xTaskChangePeriod()
   * @sa xTaskGetPeriod()
   * @sa xTaskWait()
   */
  Return_t xTaskResetTimer(Task_t *task_);


  /**
   * @brief Start the scheduler
   *
   * Runs tasks until a task calls xTaskSuspendAll(). Otherwise it does not
   * return, so it is normally the last call in main(), after xSystemInit() and
   * the creation of the tasks.
   *
   * Each pass of the scheduler walks the task list in creation order:
   * - A task in TaskStateWaiting runs if a notification is pending for it, or
   *   if its timer period is above 0 and at least that many ticks have passed
   *   since its timer was last started. Its timer then restarts. Such tasks run
   *   during the walk, in list order.
   * - Of the tasks in TaskStateRunning, the one with the least total run time
   *   is picked, and ties go to the task that ran least recently. That one task
   *   runs after the walk.
   * - Tasks in TaskStateSuspended never run.
   *
   * To run a task, the scheduler calls its callback, measures how many ticks
   * the call took for the run-time statistics and, if the task watchdog is
   * enabled, suspends the task if the run took longer than its watchdog period
   * (see xTaskChangeWDPeriod()). Tasks are not preempted: each callback must
   * return before another task can run.
   *
   * If CONFIG_ENABLE_IDLE_HOOK is defined (it is not by default), a pass in
   * which no task in TaskStateRunning runs calls vApplicationIdleHook()
   * instead, a function with the prototype void vApplicationIdleHook(void) that
   * the application must define.
   *
   * xTaskSuspendAll() stops the scheduler once the calling task's callback
   * returns: no other task runs in that pass, and xTaskStartScheduler() returns
   * ReturnOK. While the scheduler state is SchedulerStateSuspended, calling
   * xTaskStartScheduler() again returns ReturnOK at once without running any
   * task, so call xTaskResumeAll() first. xTaskCreate() and xTaskDelete() return
   * ReturnError while the scheduler runs and work again once it has returned.
   *
   * If CONFIG_ENABLE_CONSOLE is defined, every call that does not return
   * ReturnError first creates a task named "Console" that runs the console
   * (see CONFIG_CONSOLE_TASK_MODE), so restarting the scheduler creates another
   * console task.
   *
   * @code
   * unsigned long workDone = 0;
   *
   * void workTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *   workDone++;
   * }
   *
   * void tickTask(Task_t *task_, TaskParm_t *parm_) {
   *   static int ticks = 0;
   *
   *   (void) task_;
   *   (void) parm_;
   *   printf("tick: %lu work done\n", workDone);
   *
   *   if (++ticks == 10) {
   *     xTaskSuspendAll();
   *   }
   * }
   *
   * int main(void) {
   *   Task_t *work = null;
   *   Task_t *tick = null;
   *
   *   if (ERROR(xSystemInit())) {
   *     return 1;
   *   }
   *
   *   if (OK(xTaskCreate(&work, (const Byte_t *) "Work", workTask, null)) &&
   *       OK(xTaskResume(work)) &&
   *       OK(xTaskCreate(&tick, (const Byte_t *) "Tick", tickTask, null)) &&
   *       OK(xTaskWait(tick)) && OK(xTaskChangePeriod(tick, 500)) && OK(xTaskResetTimer(tick))) {
   *     if (OK(xTaskStartScheduler())) {
   *       printf("the scheduler stopped\n");
   *     }
   *   }
   *
   *   return 0;
   * }
   * @endcode
   *
   * @return ReturnOK once the scheduler has stopped after xTaskSuspendAll(), or
   *         at once if the scheduler state is SchedulerStateSuspended.
   *         ReturnError if no task exists or the scheduler is already running
   *         (that is, xTaskStartScheduler() was called from a task).
   *
   * @sa xTaskSuspendAll()
   * @sa xTaskResumeAll()
   * @sa xTaskGetSchedulerState()
   * @sa xTaskResume()
   * @sa xTaskWait()
   */
  Return_t xTaskStartScheduler(void);


  /**
   * @brief Set the scheduler state to running
   *
   * Sets the scheduler state to SchedulerStateRunning, undoing
   * xTaskSuspendAll(). It does not run any task itself: it lets the next call
   * to xTaskStartScheduler() run tasks instead of returning at once. The state
   * is SchedulerStateRunning at boot, so xTaskResumeAll() is needed only after
   * xTaskSuspendAll(). Called from a task after xTaskSuspendAll() in the same
   * run, it keeps the scheduler from stopping.
   *
   * @code
   * Return_t restartScheduler(void) {
   *   if (OK(xTaskResumeAll())) {
   *     return xTaskStartScheduler();
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @return ReturnOK if the state was set. ReturnError if no task has been
   *         created since boot.
   *
   * @sa xTaskSuspendAll()
   * @sa xTaskStartScheduler()
   * @sa xTaskGetSchedulerState()
   * @sa SchedulerState_t
   */
  Return_t xTaskResumeAll(void);


  /**
   * @brief Stop the scheduler
   *
   * Sets the scheduler state to SchedulerStateSuspended. Called from a task, it
   * stops the scheduler as soon as that task's callback returns: no other task
   * runs in that pass, and xTaskStartScheduler() returns ReturnOK to its
   * caller. Called before xTaskStartScheduler(), it makes that call return at
   * once without running any task.
   *
   * Once xTaskStartScheduler() has returned, the application can do what is
   * refused while the scheduler runs, such as creating and deleting tasks. To
   * run the tasks again, call xTaskResumeAll() and then xTaskStartScheduler().
   *
   * @code
   * void workerTask(Task_t *task_, TaskParm_t *parm_) {
   *   static int runs = 0;
   *
   *   (void) task_;
   *   (void) parm_;
   *
   *   if (++runs == 10) {
   *     xTaskSuspendAll();
   *   }
   * }
   *
   * int main(void) {
   *   Task_t *worker = null;
   *
   *   if (OK(xSystemInit()) &&
   *       OK(xTaskCreate(&worker, (const Byte_t *) "Worker", workerTask, null)) &&
   *       OK(xTaskResume(worker))) {
   *     xTaskStartScheduler();
   *     printf("the scheduler stopped\n");
   *     xTaskDelete(worker);
   *   }
   *
   *   return 0;
   * }
   * @endcode
   *
   * @return ReturnOK if the state was set. ReturnError if no task has been
   *         created since boot.
   *
   * @sa xTaskResumeAll()
   * @sa xTaskStartScheduler()
   * @sa xTaskGetSchedulerState()
   * @sa SchedulerState_t
   */
  Return_t xTaskSuspendAll(void);


  /**
   * @brief Get the scheduler state
   *
   * Returns SchedulerStateRunning, the state at boot and after
   * xTaskResumeAll(), or SchedulerStateSuspended, the state after
   * xTaskSuspendAll(). The state tells whether xTaskStartScheduler() will run
   * tasks; it does not tell whether xTaskStartScheduler() is executing now.
   * It may be called before any task exists.
   *
   * @code
   * void printSchedulerState(void) {
   *   SchedulerState_t state = SchedulerStateRunning;
   *
   *   if (OK(xTaskGetSchedulerState(&state))) {
   *     printf("scheduler %s\n", (SchedulerStateRunning == state) ? "running" : "suspended");
   *   }
   * }
   * @endcode
   *
   * @param[out] state_ Receives the scheduler state.
   *
   * @return ReturnOK if the state was returned. ReturnError if state_ is null.
   *
   * @sa xTaskSuspendAll()
   * @sa xTaskResumeAll()
   * @sa xTaskStartScheduler()
   * @sa SchedulerState_t
   */
  Return_t xTaskGetSchedulerState(SchedulerState_t *state_);


  /**
   * @brief Get a task's watchdog period
   *
   * Returns the watchdog period set with xTaskChangeWDPeriod(), in ticks. 0,
   * the default, means the watchdog is off for the task. The watchdog exists
   * only when CONFIG_TASK_WD_TIMER_ENABLE is defined, which config.h does by
   * default; without it, xTaskGetWDPeriod() always returns ReturnError.
   *
   * @code
   * void printWatchdog(const Task_t *task) {
   *   Ticks_t period = 0;
   *
   *   if (OK(xTaskGetWDPeriod(task, &period))) {
   *     printf("watchdog %lu ticks\n", (unsigned long) period);
   *   }
   * }
   * @endcode
   *
   * @param[in]  task_   Handle of the task.
   * @param[out] period_ Receives the watchdog period in ticks.
   *
   * @return ReturnOK if the period was returned. ReturnError if task_ is not a
   *         live task (null, deleted or not a task handle), period_ is null, or
   *         CONFIG_TASK_WD_TIMER_ENABLE is not defined.
   *
   * @sa xTaskChangeWDPeriod()
   * @sa CONFIG_TASK_WD_TIMER_ENABLE
   */
  Return_t xTaskGetWDPeriod(const Task_t *task_, Ticks_t *period_);


  /**
   * @brief Create a timer
   *
   * Allocates a timer with a period of period_ ticks and returns its handle
   * in *timer_. A timer is a stopwatch with a period: once started, it reports
   * when at least period_ ticks have passed. The new timer is stopped; call
   * xTimerStart() to start it.
   *
   * How timers work:
   * - A timer is either stopped or running. xTimerStart() starts a stopped
   *   timer, xTimerStop() stops a running one, and xTimerIsTimerActive()
   *   reports which it is.
   * - Starting a timer times a fresh period from that moment. Time counted
   *   before an earlier xTimerStop() is not kept.
   * - xTimerHasTimerExpired() reports true when the timer is running and the
   *   ticks elapsed since it was started or last reset are greater than or
   *   equal to its period.
   * - Expiry is worked out each time it is asked for; it is not latched. A
   *   running timer that has expired keeps reporting so until xTimerReset()
   *   restarts the elapsed count or xTimerStop() stops it. xTimerChangePeriod()
   *   does not restart the elapsed count, so the new period applies to the
   *   ticks already counted.
   * - Timers are polled. Nothing runs when a timer expires: there are no
   *   callbacks, and an expiry does not wake or notify a task. A task checks
   *   the timer each time it runs, so how soon an expiry is seen depends on
   *   how often that task runs.
   *
   * Ticks come from the port, not from the scheduler, so timers do not need
   * the scheduler to be running. On Arduino a tick is one millisecond (the
   * value of millis()), as it is on the POSIX build. On the CMSIS Cortex-M
   * port a tick is one SysTick interrupt.
   *
   * The timer is allocated from the kernel memory region, which is
   * CONFIG_MEMORY_REGION_SIZE bytes (default 512) and also holds tasks, queues
   * and other kernel objects. The kernel owns this memory: free a timer with
   * xTimerDelete(), not xMemFree(). Timers may be created before the scheduler
   * starts or from a running task.
   *
   * This example turns a light off 10000 ticks (ten seconds with 1 ms ticks)
   * after the last button press, like examples/AutoOffLight. buttonPressed(),
   * lightOn() and lightOff() are application functions.
   * @code
   * static Timer_t *offTimer = null;
   *
   * void lightTaskMain(Task_t *task_, TaskParm_t *parm_) {
   *   Base_t active = false;
   *   Base_t expired = false;
   *
   *   (void) task_;
   *   (void) parm_;
   *
   *   if(ERROR(xTimerIsTimerActive(offTimer, &active))) {
   *     return;
   *   }
   *
   *   if(buttonPressed()) {
   *     if(active) {
   *       xTimerReset(offTimer);
   *     } else {
   *       xTimerStart(offTimer);
   *       lightOn();
   *     }
   *   } else if(active && OK(xTimerHasTimerExpired(offTimer, &expired))) {
   *     if(expired) {
   *       xTimerStop(offTimer);
   *       lightOff();
   *     }
   *   }
   * }
   *
   * int main(void) {
   *   Task_t *lightTask = null;
   *
   *   if(ERROR(xSystemInit())) {
   *     xSystemHalt();
   *   }
   *
   *   if(ERROR(xTimerCreate(&offTimer, 10000))) {
   *     xSystemHalt();
   *   }
   *
   *   if(ERROR(xTaskCreate(&lightTask, (const Byte_t *) "Light   ",
   *                        lightTaskMain, null))) {
   *     xSystemHalt();
   *   }
   *
   *   if(ERROR(xTaskWait(lightTask))) {
   *     xSystemHalt();
   *   }
   *
   *   if(ERROR(xTaskChangePeriod(lightTask, 20))) {
   *     xSystemHalt();
   *   }
   *
   *   xTaskStartScheduler();
   *   xSystemHalt();
   *
   *   return 0;
   * }
   * @endcode
   *
   * @param[out] timer_  Address of the Timer_t pointer that receives the
   *                     handle of the new timer. Must not be null. Not changed
   *                     on failure.
   * @param[in]  period_ Period in ticks. Must be greater than zero.
   *
   * @return             ReturnOK if the timer was created. ReturnError if
   *                     timer_ is null, period_ is zero, or the kernel memory
   *                     region has no room for the timer.
   *
   * @sa xTimerStart()
   * @sa xTimerHasTimerExpired()
   * @sa xTimerDelete()
   * @sa CONFIG_MEMORY_REGION_SIZE
   */
  Return_t xTimerCreate(Timer_t **timer_, const Ticks_t period_);


  /**
   * @brief Delete a timer
   *
   * Deletes a timer and returns its memory to the kernel memory region. The
   * timer may be running or stopped; there is no need to stop it first.
   *
   * @code
   * Return_t releaseTimer(Timer_t **timer) {
   *   if(OK(xTimerDelete(*timer))) {
   *     *timer = null;
   *
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in] timer_ Handle of the timer to delete.
   *
   * @return           ReturnOK if the timer was deleted. ReturnError if timer_
   *                   is not a live timer: null, already deleted, or not a
   *                   timer handle.
   *
   * @warning Do not use a handle after deleting its timer; set it to null, as
   * the example does. Timer syscalls, including a second xTimerDelete(),
   * reject it with ReturnError only until the kernel reuses the memory. If a
   * later xTimerCreate() gets the same memory, the old handle refers to the
   * new timer and is accepted.
   *
   * @sa xTimerCreate()
   */
  Return_t xTimerDelete(const Timer_t *timer_);


  /**
   * @brief Change the period of a timer
   *
   * Sets the timer's period to period_ ticks. The call does not start or stop
   * the timer and does not restart its elapsed count, so the new period
   * applies to the ticks already counted. On a running timer:
   * - a period that is less than or equal to the elapsed count makes the timer
   *   report expired at once;
   * - a period greater than the elapsed count makes an expired timer report
   *   not expired again.
   *
   * To time a full new period from now, call xTimerReset() after changing the
   * period. A stopped timer uses the new period when it is next started.
   *
   * This example doubles a retry interval, up to 8000 ticks, and times the
   * next retry from now.
   * @code
   * void backOff(Timer_t *retryTimer) {
   *   Ticks_t period = 0;
   *
   *   if(OK(xTimerGetPeriod(retryTimer, &period)) && (period <= 4000)) {
   *     xTimerChangePeriod(retryTimer, period * 2);
   *   }
   *
   *   xTimerReset(retryTimer);
   * }
   * @endcode
   *
   * @param[in] timer_  Handle of a live timer.
   * @param[in] period_ New period in ticks. Must be greater than zero.
   *
   * @return            ReturnOK if the period was changed. ReturnError if
   *                    timer_ is not a live timer (null, deleted, or not a
   *                    timer handle) or period_ is zero; the timer is then not
   *                    changed.
   *
   * @sa xTimerGetPeriod()
   * @sa xTimerReset()
   */
  Return_t xTimerChangePeriod(Timer_t *timer_, const Ticks_t period_);


  /**
   * @brief Get the period of a timer
   *
   * Copies the timer's period, in ticks, to *period_. This is the value set by
   * xTimerCreate() or by the last successful xTimerChangePeriod(). HeliOS has
   * no call that returns a timer's elapsed or remaining time.
   *
   * @code
   * void printPeriod(const Timer_t *timer) {
   *   Ticks_t period = 0;
   *
   *   if(OK(xTimerGetPeriod(timer, &period))) {
   *     printf("period: %lu ticks\n", (unsigned long) period);
   *   }
   * }
   * @endcode
   *
   * @param[in]  timer_  Handle of a live timer.
   * @param[out] period_ Receives the period in ticks. Must not be null.
   *
   * @return             ReturnOK if the period was copied. ReturnError if
   *                     timer_ is not a live timer (null, deleted, or not a
   *                     timer handle) or period_ is null; *period_ is then not
   *                     changed.
   *
   * @sa xTimerChangePeriod()
   */
  Return_t xTimerGetPeriod(const Timer_t *timer_, Ticks_t *period_);


  /**
   * @brief Report whether a timer is running
   *
   * Sets *res_ to true if the timer is running and to false if it is stopped.
   * A timer runs from xTimerStart() until xTimerStop(). A new timer is
   * stopped. Expiry does not stop a timer and xTimerReset() does not change
   * whether it is running, so an expired timer is still active.
   *
   * This example, called on each button press, turns a light on and starts
   * its off timer, or keeps the light on for longer if it is already on.
   * @code
   * void onButtonPress(Timer_t *offTimer) {
   *   Base_t active = false;
   *
   *   if(OK(xTimerIsTimerActive(offTimer, &active))) {
   *     if(active) {
   *       xTimerReset(offTimer);
   *     } else if(OK(xTimerStart(offTimer))) {
   *       lightOn();
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in]  timer_ Handle of a live timer.
   * @param[out] res_   Receives true if the timer is running, false if it is
   *                    stopped. Must not be null.
   *
   * @return            ReturnOK if *res_ was set. ReturnError if timer_ is not
   *                    a live timer (null, deleted, or not a timer handle) or
   *                    res_ is null; *res_ is then not changed.
   *
   * @sa xTimerStart()
   * @sa xTimerStop()
   * @sa xTimerHasTimerExpired()
   */
  Return_t xTimerIsTimerActive(const Timer_t *timer_, Base_t *res_);


  /**
   * @brief Report whether a timer has expired
   *
   * Sets *res_ to true if the timer is running and the ticks elapsed since it
   * was started or last reset are greater than or equal to its period, and to
   * false otherwise. A stopped timer never reports expired.
   *
   * Expiry is worked out on each call from the current tick count. It is not
   * latched, and the call does not change the timer. Once a running timer has
   * expired, every call reports true until one of these happens:
   * - xTimerReset() restarts the elapsed count;
   * - xTimerStop() stops the timer (a later xTimerStart() times a fresh
   *   period);
   * - xTimerChangePeriod() sets a period greater than the elapsed count.
   *
   * Timers are polled: nothing happens when a timer expires until a task calls
   * xTimerHasTimerExpired() and acts on the result.
   *
   * In this example the timer is passed to the task as its task parameter. The
   * task takes a sample each time the period has passed. takeSample() is an
   * application function.
   * @code
   * void sampleTaskMain(Task_t *task_, TaskParm_t *parm_) {
   *   Timer_t *sampleTimer = (Timer_t *) parm_;
   *   Base_t expired = false;
   *
   *   (void) task_;
   *
   *   if(OK(xTimerHasTimerExpired(sampleTimer, &expired)) && expired) {
   *     takeSample();
   *     xTimerReset(sampleTimer);
   *   }
   * }
   * @endcode
   *
   * @param[in]  timer_ Handle of a live timer.
   * @param[out] res_   Receives true if the timer has expired, false if it has
   *                    not or is stopped. Must not be null.
   *
   * @return            ReturnOK if *res_ was set. ReturnError if timer_ is not
   *                    a live timer (null, deleted, or not a timer handle) or
   *                    res_ is null; *res_ is then not changed.
   *
   * @note The elapsed count is the difference between two Ticks_t values, so
   * it stays correct when the tick counter wraps. A running timer that is not
   * reset for 2^32 ticks or more (about 49.7 days of 1 ms ticks) wraps as
   * well, and then reports not expired until its period has passed again.
   *
   * @sa xTimerReset()
   * @sa xTimerIsTimerActive()
   * @sa xTimerChangePeriod()
   */
  Return_t xTimerHasTimerExpired(const Timer_t *timer_, Base_t *res_);


  /**
   * @brief Restart a timer's elapsed count
   *
   * Restarts the timer's elapsed count from now. A running timer then expires
   * one full period from now, and no longer reports an expiry it had reached.
   * The call does not change whether the timer is running: it does not start a
   * stopped timer and does not stop an expired one. On a stopped timer it has
   * no visible effect, because xTimerStart() times a fresh period anyway. The
   * period is not changed.
   *
   * Use xTimerReset() to acknowledge an expiry and time the next period, or to
   * put off an expiry. The count restarts from the moment of the call, not from
   * the moment the timer expired, so a timer that is reset after each expiry
   * drifts by however late each check ran.
   *
   * In this example the timer is passed to the task as its task parameter.
   * Each message from the peer puts off the timeout; if no message arrives
   * for a full period, the link is reported lost once. messageReceived() and
   * reportLinkLost() are application functions.
   * @code
   * void linkTaskMain(Task_t *task_, TaskParm_t *parm_) {
   *   Timer_t *silenceTimer = (Timer_t *) parm_;
   *   Base_t expired = false;
   *
   *   (void) task_;
   *
   *   if(messageReceived()) {
   *     xTimerReset(silenceTimer);
   *   } else if(OK(xTimerHasTimerExpired(silenceTimer, &expired)) && expired) {
   *     xTimerStop(silenceTimer);
   *     reportLinkLost();
   *   }
   * }
   * @endcode
   *
   * @param[in] timer_ Handle of a live timer.
   *
   * @return           ReturnOK if the elapsed count was restarted. ReturnError
   *                   if timer_ is not a live timer (null, deleted, or not a
   *                   timer handle).
   *
   * @sa xTimerHasTimerExpired()
   * @sa xTimerStart()
   */
  Return_t xTimerReset(Timer_t *timer_);


  /**
   * @brief Start a timer
   *
   * Starts a stopped timer. The timer then times a fresh period from now: it
   * expires once its period has passed since this call. Time counted before an
   * earlier xTimerStop() is not kept, so a stopped timer cannot be resumed
   * where it left off.
   *
   * On a running timer xTimerStart() has no effect and returns ReturnOK. In
   * particular it does not restart the elapsed count; use xTimerReset() for
   * that. To time a fresh period whether or not the timer is running, call
   * xTimerReset() and then xTimerStart().
   *
   * This example sends a request and allows the timer's period for the reply.
   * sendRequest() is an application function.
   * @code
   * Return_t sendWithTimeout(Timer_t *replyTimer) {
   *   sendRequest();
   *
   *   if(OK(xTimerReset(replyTimer)) && OK(xTimerStart(replyTimer))) {
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in] timer_ Handle of a live timer.
   *
   * @return           ReturnOK if the timer was started or was already
   *                   running. ReturnError if timer_ is not a live timer (null,
   *                   deleted, or not a timer handle).
   *
   * @sa xTimerStop()
   * @sa xTimerReset()
   * @sa xTimerIsTimerActive()
   */
  Return_t xTimerStart(Timer_t *timer_);


  /**
   * @brief Stop a timer
   *
   * Stops a running timer. A stopped timer never reports expired, so
   * xTimerHasTimerExpired() reports false after xTimerStop() even if the timer
   * had expired. The elapsed count is not kept: a later xTimerStart() times a
   * fresh period. The timer keeps its period and its memory; use
   * xTimerDelete() to free it.
   *
   * On a stopped timer, including a new one, xTimerStop() has no effect and
   * returns ReturnOK.
   *
   * This example completes the one in xTimerStart(). The timer is passed to
   * the task as its task parameter. The task stops the timer when the reply
   * arrives in time, or when the timer expires so that the timeout is handled
   * once. replyReceived(), handleReply() and handleTimeout() are application
   * functions.
   * @code
   * void replyTaskMain(Task_t *task_, TaskParm_t *parm_) {
   *   Timer_t *replyTimer = (Timer_t *) parm_;
   *   Base_t expired = false;
   *
   *   (void) task_;
   *
   *   if(replyReceived()) {
   *     xTimerStop(replyTimer);
   *     handleReply();
   *   } else if(OK(xTimerHasTimerExpired(replyTimer, &expired)) && expired) {
   *     xTimerStop(replyTimer);
   *     handleTimeout();
   *   }
   * }
   * @endcode
   *
   * @param[in] timer_ Handle of a live timer.
   *
   * @return           ReturnOK if the timer was stopped or was already
   *                   stopped. ReturnError if timer_ is not a live timer (null,
   *                   deleted, or not a timer handle).
   *
   * @sa xTimerStart()
   * @sa xTimerDelete()
   */
  Return_t xTimerStop(Timer_t *timer_);


  /* Filesystem syscalls */


  /**
   * @brief Format a block device with a FAT32 filesystem
   *
   * Initializes a block device with a FAT32 filesystem structure, creating the
   * boot sector, file allocation tables, and root directory. This operation
   * prepares a storage device for use with HeliOS filesystem operations by
   * writing the complete FAT32 metadata structures.
   *
   * Formatting is destructive—all existing data on the block device is lost.
   * This operation should only be performed on new devices or when explicitly
   * reinitializing storage. After formatting, the device must be mounted with
   * xFSMount() before files can be created or accessed.
   *
   * The formatting process:
   * 1. Validates block device is registered and operational
   * 2. Calculates optimal FAT32 parameters based on device size
   * 3. Writes boot sector with filesystem parameters
   * 4. Initializes two file allocation tables (FAT1 and FAT2 for redundancy)
   * 5. Creates empty root directory
   * 6. Sets volume label if provided
   *
   * Common scenarios:
   * - **Initial setup**: Format new RAM disk or flash storage
   * - **Factory reset**: Erase all data and reinitialize filesystem
   * - **Corruption recovery**: Reformat after filesystem corruption
   * - **Testing**: Create clean filesystem for unit tests
   *
   * Example 1: Format RAM disk with volume label
   * @code
   * #include "block_driver.h"
   * #include "ramdisk_driver.h"
   *
   * #define RAMDISK_UID 0x0100   // RAMDISK0
   * #define BLOCKDEV_UID 0x1000  // BLOCKDEV, the default CONFIG_FS_BLOCK_DEVICE_UID
   *
   * BlockDeviceConfig_t *config = null;
   * Size_t size = sizeof(BlockDeviceConfig_t);
   *
   * // Register and initialize the RAM disk and block device drivers
   * if (OK(xDeviceRegisterDevice(RAMDISK0_self_register)) && OK(xDeviceInitDevice(RAMDISK_UID)) &&
   *     OK(xDeviceRegisterDevice(BLOCKDEV_self_register)) && OK(xDeviceInitDevice(BLOCKDEV_UID)) &&
   *     OK(xMemAlloc((volatile Addr_t **)&config, sizeof(BlockDeviceConfig_t)))) {
   *   // Configure block device to use RAM disk
   *   config->command = BLOCK_CMD_CONFIG;
   *   config->ioDriverUID = RAMDISK_UID;
   *   config->protocol = BLOCK_PROTOCOL_RAW;
   *   config->blockSize = 512;
   *   config->totalBlocks = CONFIG_RAMDISK_SIZE_BYTES / 512;
   *
   *   if (OK(xDeviceConfigDevice(BLOCKDEV_UID, &size, (Addr_t *)config))) {
   *     // Format with volume label (exactly 11 characters, space padded)
   *     if (OK(xFSFormat((const Byte_t *)"HELIOS_VOL "))) {
   *       // Filesystem ready to mount
   *     }
   *   }
   *
   *   xMemFree((Addr_t *)config);
   * }
   * @endcode
   *
   * Example 2: Format and mount in one operation
   * @code
   * Return_t initializeFilesystem(Volume_t **volume) {
   *   // Format the block device (CONFIG_FS_BLOCK_DEVICE_UID)
   *   if (ERROR(xFSFormat((const Byte_t *)"STORAGE    "))) {
   *     return ReturnError;
   *   }
   *
   *   // Mount the freshly formatted filesystem
   *   if (ERROR(xFSMount(volume))) {
   *     return ReturnError;
   *   }
   *
   *   // Filesystem formatted and ready for use
   *   return ReturnOK;
   * }
   * @endcode
   *
   * Example 3: Factory reset function
   * @code
   * Volume_t *systemVolume;
   *
   * void factoryReset(void) {
   *   // Unmount if currently mounted
   *   xFSUnmount(systemVolume);
   *
   *   // Reformat - destroys all data
   *   if (OK(xFSFormat((const Byte_t *)"FACTORY    "))) {
   *     // Remount fresh filesystem
   *     if (OK(xFSMount(&systemVolume))) {
   *       // Create default configuration files
   *       createDefaultConfig(systemVolume);
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in] volumeLabel_ Pointer to the volume label: exactly 11 bytes,
   *                         padded with spaces (for example "DATA       ").
   *                         Must not be null. The label is stored in the boot
   *                         sector.
   *
   * @return                 ReturnOK if format succeeded, ReturnError if format
   *                         failed due to invalid block device UID, device not
   *                         available, insufficient device size, or write
   *                         errors during format operation.
   *
   * @warning This operation is DESTRUCTIVE. All existing data on the block
   * device will be permanently lost. Ensure any important data is backed up
   * before formatting.
   *
   * @warning The block device must be large enough to hold FAT32 structures.
   * Very small devices may fail to format. Minimum practical size depends on
   * sector size and cluster size calculations.
   *
   * @warning Do not format a currently mounted volume. Always call xFSUnmount()
   * before formatting to prevent filesystem corruption.
   *
   * @note After formatting, the volume must be mounted with xFSMount() before
   * any file operations can be performed.
   *
   * @note HeliOS uses FAT32 filesystem format for compatibility with standard
   * FAT32 implementations and tools.
   *
   * @note The volume label is optional but recommended for identifying storage
   * volumes in systems with multiple devices.
   *
   * @note The block device UID is configured via CONFIG_FS_BLOCK_DEVICE_UID in
   * config.h and must be set to a registered block device.
   *
   * @sa xFSMount() - Mount formatted volume for file operations
   * @sa xFSUnmount() - Unmount volume before reformatting
   * @sa xFSGetVolumeInfo() - Query volume information including label
   * @sa xDeviceRegisterDevice() - Register the block device driver before formatting
   */
  Return_t xFSFormat(const Byte_t *volumeLabel_);


  /**
   * @brief Mount a FAT32 filesystem from a block device
   *
   * Mounts a FAT32 filesystem from a formatted block device, making it
   * available for file and directory operations. Mounting reads and validates
   * the filesystem metadata (boot sector, FAT tables) and creates a volume
   * handle used in all subsequent filesystem operations.
   *
   * A volume must be mounted before any file operations (open, read, write,
   * etc.) can be performed. The volume handle returned by this function is
   * required by all file and directory functions to identify which filesystem
   * to operate on.
   *
   * Mount process:
   * 1. Validates block device UID and availability
   * 2. Reads boot sector from block device
   * 3. Validates FAT32 boot sector signature and parameters
   * 4. Allocates volume structure in kernel memory
   * 5. Stores filesystem parameters for subsequent operations
   * 6. Returns volume handle for use in file/directory operations
   *
   * Common usage patterns:
   * - **System initialization**: Mount filesystem during startup
   * - **Removable media**: Mount when device inserted, unmount when removed
   * - **Multi-volume systems**: Mount multiple block devices as separate
   * volumes
   * - **Filesystem switching**: Unmount and remount different filesystems
   *
   * Example 1: Basic mount operation
   * @code
   * Volume_t *myVolume;
   *
   * // Mount the filesystem
   * if (OK(xFSMount(&myVolume))) {
   *   // Volume mounted - can now open files
   *   File_t *file;
   *   if (OK(xFileOpen(&file, myVolume, (Byte_t*)"/data.txt", FS_MODE_READ))) {
   *     // File opened successfully
   *     xFileClose(file);
   *   }
   *
   *   // Always unmount when done
   *   xFSUnmount(myVolume);
   * }
   * @endcode
   *
   * Example 2: System initialization with mount
   * @code
   * Volume_t *systemVolume;
   *
   * // The block device (CONFIG_FS_BLOCK_DEVICE_UID) must already be registered and configured
   * void initStorage(void) {
   *   // Try to mount existing filesystem
   *   if (ERROR(xFSMount(&systemVolume))) {
   *     // Mount failed - format and mount fresh filesystem
   *     if (OK(xFSFormat((const Byte_t *)"SYSTEM     "))) {
   *       xFSMount(&systemVolume);
   *     }
   *   }
   * }
   * @endcode
   *
   * Example 3: Several files on one volume
   * @code
   * Volume_t *volume;
   * File_t *dataFile;
   * File_t *configFile;
   *
   * void openDataAndConfig(void) {
   *   // HeliOS mounts one block device (CONFIG_FS_BLOCK_DEVICE_UID); every file goes through the same handle
   *   if (OK(xFSMount(&volume))) {
   *     if (OK(xFileOpen(&dataFile, volume, (const Byte_t *)"/data.bin", FS_MODE_READ))) {
   *       if (OK(xFileOpen(&configFile, volume, (const Byte_t *)"/config.txt", FS_MODE_READ))) {
   *         // Both files open on the one mounted volume
   *       }
   *     }
   *   }
   * }
   * @endcode
   *
   * Example 4: Mount with volume information query
   * @code
   * Volume_t *vol;
   *
   * if (OK(xFSMount(&vol))) {
   *   // Query volume information
   *   VolumeInfo_t *info;
   *   if (OK(xFSGetVolumeInfo(vol, &info))) {
   *     // Check available space
   *     if (info->freeBytes > (100 * 1024)) {  // 100 KB free
   *       // Sufficient space for operations
   *       performFileOperations(vol);
   *     }
   *     xMemFree((Addr_t *)info);
   *   }
   *
   *   xFSUnmount(vol);
   * }
   * @endcode
   *
   * @param[out] volume_ Pointer to Volume_t *handle to be initialized. On
   *                     success, this handle is used in all subsequent file and
   *                     directory operations. The handle remains valid until
   *                     xFSUnmount() is called.
   *
   * @return             ReturnOK if mount succeeded, ReturnError if mount
   *                     failed due to invalid block device UID, device not
   *                     available, invalid FAT32 filesystem, corrupted boot
   *                     sector, or memory allocation failure.
   *
   * @warning The block device must contain a valid FAT32 filesystem created by
   * xFSFormat() or another FAT32-compatible tool. Attempting to mount an
   * unformatted or corrupted device will fail.
   *
   * @warning Only one volume can be mounted per block device at a time.
   * Attempting to mount an already-mounted device will fail.
   *
   * @warning The volume handle must remain valid for the duration of all file
   * operations. Do not unmount a volume while files are still open.
   *
   * @note The volume handle is allocated from kernel memory and persists until
   * xFSUnmount() is called. Always unmount volumes when finished to free kernel
   * resources.
   *
   * @note After mounting, use xFSGetVolumeInfo() to query volume capacity, free
   * space, and other filesystem parameters.
   *
   * @note The block device UID is configured via CONFIG_FS_BLOCK_DEVICE_UID in
   * config.h and must be set to a registered block device that has been
   * formatted with xFSFormat().
   *
   * @sa xFSUnmount() - Unmount volume and free resources
   * @sa xFSFormat() - Format block device with FAT32 filesystem
   * @sa xFSGetVolumeInfo() - Query volume information
   * @sa xFileOpen() - Open file on mounted volume
   * @sa xDirOpen() - Open directory on mounted volume
   */
  Return_t xFSMount(Volume_t **volume_);


  /**
   * @brief Unmount a FAT32 filesystem volume
   *
   * Unmounts a previously mounted FAT32 volume, flushing any pending writes and
   * freeing all associated kernel resources. After unmounting, the volume
   * handle becomes invalid and must not be used in any subsequent filesystem
   * operations.
   *
   * Unmounting ensures filesystem consistency by finalizing all pending
   * operations and is essential for proper resource management in embedded
   * systems. Always unmount volumes before system shutdown, device removal, or
   * when the filesystem is no longer needed.
   *
   * Unmount process:
   * 1. Validates volume handle
   * 2. Flushes any cached filesystem data to block device
   * 3. Updates FAT tables if necessary
   * 4. Frees volume structure from kernel memory
   * 5. Invalidates volume handle
   *
   * Common scenarios:
   * - **System shutdown**: Unmount all volumes before power-off
   * - **Resource cleanup**: Free kernel memory when filesystem not needed
   * - **Device removal**: Safely unmount before removing storage media
   * - **Filesystem switching**: Unmount before reformatting or mounting
   * different volume
   *
   * Example 1: Basic mount/unmount lifecycle
   * @code
   * Volume_t *vol;
   *
   * // Mount volume
   * if (OK(xFSMount(&vol))) {
   *   // Perform file operations
   *   File_t *file;
   *   xFileOpen(&file, vol, (Byte_t*)"/data.txt", FS_MODE_WRITE | FS_MODE_CREATE);
   *   xFileWrite(file, 5, (Byte_t*)"Hello");
   *   xFileClose(file);
   *
   *   // Always unmount when done
   *   xFSUnmount(vol);
   *   // vol is now invalid - do not use
   * }
   * @endcode
   *
   * Example 2: System shutdown cleanup
   * @code
   * Volume_t *dataVolume;
   * Volume_t *configVolume;
   *
   * void shutdownFilesystems(void) {
   *   // Unmount all volumes before shutdown
   *   xFSUnmount(dataVolume);
   *   xFSUnmount(configVolume);
   *
   *   // Volumes now unmounted and resources freed
   * }
   * @endcode
   *
   * Example 3: Safe volume handle cleanup
   * @code
   * Volume_t *vol = null;
   *
   * void useVolume(void) {
   *   if (OK(xFSMount(&vol))) {
   *     performOperations(vol);
   *
   *     // Unmount and nullify handle
   *     xFSUnmount(vol);
   *     vol = null;  // Prevent use-after-unmount
   *   }
   * }
   * @endcode
   *
   * @param[in] volume_ Handle to the mounted volume to unmount. Must be a valid
   *                    volume obtained from a previous successful xFSMount()
   *                    call. After unmounting, this handle becomes invalid.
   *
   * @return            ReturnOK if unmount succeeded, ReturnError if unmount
   *                    failed due to invalid volume handle or volume not found.
   *
   * @warning All files and directories must be closed before unmounting.
   * Unmounting a volume with open file handles may cause resource leaks or
   * undefined behavior.
   *
   * @warning After calling xFSUnmount(), the volume handle becomes invalid and
   * must not be used in any filesystem operations. Attempting to use an
   * unmounted volume will result in ReturnError.
   *
   * @warning Always unmount volumes before reformatting the block device or
   * removing storage media to prevent filesystem corruption.
   *
   * @note It is good practice to set the volume handle to null after unmounting
   * to prevent accidental use of an invalid handle.
   *
   * @note Unmounting frees kernel memory allocated during xFSMount(). In
   * long-running systems, always unmount volumes when they are no longer
   * needed.
   *
   * @sa xFSMount() - Mount a FAT32 filesystem volume
   * @sa xFileClose() - Close files before unmounting
   * @sa xDirClose() - Close directories before unmounting
   * @sa xFileSync() - Explicitly flush file data before unmount
   */
  Return_t xFSUnmount(Volume_t *volume_);


  /**
   * @brief Query information about a mounted FAT32 volume
   *
   * Retrieves comprehensive information about a mounted volume including
   * capacity, free space, and filesystem parameters. This information is useful
   * for monitoring storage utilization, checking available space before write
   * operations, and reporting filesystem status.
   *
   * The volume information includes both logical (cluster-based) and physical
   * (byte-based) size metrics, allowing applications to make informed decisions
   * about storage management and space allocation.
   *
   * Information provided:
   * - Total and free space in clusters and bytes
   * - Bytes per sector (typically 512)
   * - Sectors per cluster
   * - Bytes per cluster (sector size × sectors per cluster)
   *
   * Common use cases:
   * - **Space checking**: Verify sufficient space before write operations
   * - **Usage monitoring**: Track filesystem utilization over time
   * - **Status reporting**: Display storage capacity to user/diagnostic
   * interface
   * - **Quota management**: Implement storage quotas based on available space
   *
   * Example 1: Check space before writing file
   * @code
   * Volume_t *vol;
   * VolumeInfo_t *info;
   *
   * Return_t writeDataFile(Volume_t *vol, Byte_t *data, Size_t dataSize) {
   *   // Check available space
   *   if (OK(xFSGetVolumeInfo(vol, &info))) {
   *     if (info->freeBytes >= dataSize) {
   *       // Sufficient space - proceed with write
   *       File_t *file;
   *       if (OK(xFileOpen(&file, vol, (Byte_t*)"/data.bin",
   *                        FS_MODE_WRITE | FS_MODE_CREATE))) {
   *         xFileWrite(file, dataSize, data);
   *         xFileClose(file);
   *         return ReturnOK;
   *       }
   *     } else {
   *       // Insufficient space
   *       return ReturnError;
   *     }
   *     xMemFree((Addr_t *)info);
   *   }
   *   return ReturnError;
   * }
   * @endcode
   *
   * Example 2: Storage utilization monitoring
   * @code
   * Volume_t *vol;
   *
   * void reportStorageStatus(void) {
   *   VolumeInfo_t *info;
   *
   *   if (OK(xFSGetVolumeInfo(vol, &info))) {
   *     Word_t usedBytes = info->totalBytes - info->freeBytes;
   *     Byte_t percentUsed = (Byte_t)((usedBytes * 100) / info->totalBytes);
   *
   *     // Report to diagnostic interface
   *     printf("Storage: %lu / %lu bytes (%u%% used)\n",
   *            usedBytes, info->totalBytes, percentUsed);
   *
   *     // Warn if nearly full
   *     if (percentUsed > 90) {
   *       logWarning("Storage nearly full");
   *     }
   *     xMemFree((Addr_t *)info);
   *   }
   * }
   * @endcode
   *
   * Example 3: Filesystem parameter reporting
   * @code
   * void displayVolumeDetails(Volume_t *vol) {
   *   VolumeInfo_t *info;
   *
   *   if (OK(xFSGetVolumeInfo(vol, &info))) {
   *     printf("Volume Information:\n");
   *     printf("  Total: %lu bytes (%lu clusters)\n",
   *            info->totalBytes, info->totalClusters);
   *     printf("  Free:  %lu bytes (%lu clusters)\n",
   *            info->freeBytes, info->freeClusters);
   *     printf("  Cluster size: %lu bytes\n", info->bytesPerCluster);
   *     printf("  Sector size:  %u bytes\n", info->bytesPerSector);
   *     printf("  Sectors/cluster: %u\n", info->sectorsPerCluster);
   *     xMemFree((Addr_t *)info);
   *   }
   * }
   * @endcode
   *
   * @param[in]  volume_ Handle to the mounted volume to query. Must be a valid
   *                     volume obtained from xFSMount().
   * @param[out] info_   Pointer to VolumeInfo_t *structure to receive volume
   *                     information. On success, this structure is populated
   *                     with current volume statistics and parameters.
   *
   * @return             ReturnOK if query succeeded, ReturnError if query
   *                     failed due to invalid volume handle or volume not
   *                     mounted.
   *
   * @note Free space calculation requires scanning the File Allocation Table
   * (FAT), which may take time on large volumes. Cache the result if you need
   * to check free space frequently.
   *
   * @note The free space reported is the total free space on the volume. Actual
   * usable space may be less due to filesystem overhead and cluster alignment.
   *
   * @note All byte values are in units of bytes. Cluster values represent the
   * number of allocation units (clusters) used by the filesystem.
   *
   * @sa xFSMount() - Mount volume before querying information
   * @sa xFSFormat() - Format operation sets volume parameters
   * @sa xFileGetSize() - Get size of individual files
   */
  Return_t xFSGetVolumeInfo(const Volume_t *volume_, VolumeInfo_t **info_);


  /**
   * @brief Open a file on a mounted FAT32 volume
   *
   * Opens a file for reading, writing, or both, creating a file handle used for
   * subsequent file operations. The file can be opened in various modes
   * controlling read/write access, creation behavior, and positioning. File
   * paths use forward slash notation (/path/to/file.txt) following standard
   * POSIX conventions.
   *
   * Opening a file allocates kernel resources and establishes the connection
   * between the application and the filesystem. The returned file handle must
   * be used in all subsequent operations on that file and must be closed with
   * xFileClose() when finished to prevent resource leaks.
   *
   * File open modes (can be combined with bitwise OR):
   * - **FS_MODE_READ (0x01)**: Open for reading. File must exist.
   * - **FS_MODE_WRITE (0x02)**: Open for writing. Truncates existing file to
   * zero length.
   * - **FS_MODE_APPEND (0x04)**: Open for appending. Positions at end of file.
   * - **FS_MODE_CREATE (0x08)**: Create file if it doesn't exist. Combine with
   * WRITE or APPEND.
   *
   * Common mode combinations:
   * - Read-only: FS_MODE_READ
   * - Write (truncate): FS_MODE_WRITE
   * - Write (create if needed): FS_MODE_WRITE | FS_MODE_CREATE
   * - Append: FS_MODE_APPEND | FS_MODE_CREATE
   * - Read/Write: FS_MODE_READ | FS_MODE_WRITE
   *
   * Path format:
   * - Use forward slashes: "/file.txt" or "/dir/subdir/file.dat"
   * - Root directory files: "/filename.ext"
   * - Subdirectory files: "/directory/filename.ext"
   * - Maximum path length: CONFIG_FS_MAX_PATH_LENGTH (default 256 characters)
   *
   * Example 1: Read existing file
   * @code
   * Volume_t *vol;
   * File_t *file;
   *
   * if (OK(xFSMount(&vol))) {
   *   // Open file for reading
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)"/config.txt", FS_MODE_READ))) {
   *     Byte_t *data;
   *     Word_t fileSize;
   *
   *     // Get file size and read all data
   *     if (OK(xFileGetSize(file, &fileSize))) {
   *       if (OK(xFileRead(file, fileSize, &data))) {
   *         processData(data, fileSize);
   *         xMemFree((Addr_t *)data);
   *       }
   *     }
   *
   *     xFileClose(file);
   *   }
   *   xFSUnmount(vol);
   * }
   * @endcode
   *
   * Example 2: Create and write new file
   * @code
   * Volume_t *vol;
   * File_t *file;
   *
   * if (OK(xFSMount(&vol))) {
   *   // Open file for writing, create if doesn't exist
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)"/data.bin",
   *                     FS_MODE_WRITE | FS_MODE_CREATE))) {
   *     Byte_t buffer[128];
   *     generateData(buffer, sizeof(buffer));
   *
   *     // Write data
   *     if (OK(xFileWrite(file, sizeof(buffer), buffer))) {
   *       // Data written successfully
   *     }
   *
   *     xFileClose(file);
   *   }
   *   xFSUnmount(vol);
   * }
   * @endcode
   *
   * Example 3: Append to log file
   * @code
   * Volume_t *vol;
   *
   * void logMessage(const char *message) {
   *   File_t *logFile;
   *
   *   // Open log file in append mode, create if doesn't exist
   *   if (OK(xFileOpen(&logFile, vol, (Byte_t*)"/system.log",
   *                     FS_MODE_APPEND | FS_MODE_CREATE))) {
   *     Size_t msgLen = strlen(message);
   *     xFileWrite(logFile, msgLen, (Byte_t*)message);
   *     xFileWrite(logFile, 1, (Byte_t*)"\n");  // Add newline
   *
   *     xFileClose(logFile);
   *   }
   * }
   * @endcode
   *
   * Example 4: Update existing file (read/write)
   * @code
   * File_t *file;
   *
   * // Open for both reading and writing
   * if (OK(xFileOpen(&file, vol, (Byte_t*)"/counter.dat",
   *                   FS_MODE_READ | FS_MODE_WRITE))) {
   *   Byte_t *data;
   *   Word_t counter;
   *
   *   // Read current value
   *   if (OK(xFileRead(file, sizeof(Word_t), &data))) {
   *     counter = *(Word_t*)data;
   *     xMemFree((Addr_t *)data);
   *
   *     // Increment counter
   *     counter++;
   *
   *     // Seek back to start and write new value
   *     xFileSeek(file, 0, FS_SEEK_SET);
   *     xFileWrite(file, sizeof(Word_t), (Byte_t*)&counter);
   *   }
   *
   *   xFileClose(file);
   * }
   * @endcode
   *
   * @param[out] file_   Pointer to File_t *handle to be initialized. On
   *                     success, this handle is used for all subsequent
   *                     operations on the opened file. The handle remains valid
   *                     until xFileClose() is called.
   * @param[in]  volume_ Handle to mounted volume containing the file. Must be a
   *                     valid volume from xFSMount().
   * @param[in]  path_   Pointer to null-terminated string containing file path.
   *                     Use forward slashes (/) for directory separators. Path
   *                     is relative to volume root.
   * @param[in]  mode_   File open mode flags. Combine flags with bitwise OR
   *                     (|). See FS_MODE_* constants for available modes.
   *
   * @return             ReturnOK if file opened successfully, ReturnError if
   *                     open failed due to invalid volume, file not found (read
   *                     mode without CREATE), insufficient space (create mode),
   *                     invalid path, or too many open files.
   *
   * @warning The file handle must be closed with xFileClose() when finished.
   * Failure to close files causes resource leaks and may prevent other files
   * from being opened.
   *
   * @warning Opening a file with FS_MODE_WRITE (without APPEND) truncates the
   * file to zero length immediately, destroying existing content. Use
   * FS_MODE_READ |
   *          FS_MODE_WRITE if you need to modify existing content without
   * truncation.
   *
   * @warning File paths are case-sensitive. "/File.txt" and "/file.txt" are
   * different files.
   *
   * @warning Do not attempt to open the same file multiple times
   * simultaneously. This may cause data corruption or filesystem
   * inconsistencies.
   *
   * @note File handles are allocated from kernel memory and limited by system
   * resources. Always close files promptly after use.
   *
   * @note When creating files with FS_MODE_CREATE, parent directories must
   * already exist. Use xDirMake() to create directories before creating files
   * within them.
   *
   * @note File position starts at 0 for READ and WRITE modes, and at
   * end-of-file for APPEND mode. Use xFileSeek() to change position after
   * opening.
   *
   * @sa xFileClose() - Close file and free resources
   * @sa xFileRead() - Read data from file
   * @sa xFileWrite() - Write data to file
   * @sa xFileSeek() - Change file position
   * @sa xFSMount() - Mount volume before opening files
   */
  Return_t xFileOpen(File_t **file_, Volume_t *volume_, const Byte_t *path_, const Byte_t mode_);


  /**
   * @brief Close an open file
   *
   * Closes a previously opened file, flushing any pending writes to storage and
   * freeing the file handle and associated kernel resources. After closing, the
   * file handle becomes invalid and must not be used in any subsequent file
   * operations.
   *
   * Closing a file ensures data integrity by committing all buffered writes to
   * the filesystem and updating file metadata (size, modification time, etc.).
   * Always close files when finished to prevent data loss and resource leaks.
   *
   * Close process:
   * 1. Flushes any buffered write data to block device
   * 2. Updates file directory entry (size, attributes)
   * 3. Updates File Allocation Table if file size changed
   * 4. Frees file handle from kernel memory
   * 5. Invalidates file handle
   *
   * Common scenarios:
   * - **Normal completion**: Close file after successful read/write operations
   * - **Error handling**: Close file even if operations failed
   * - **Resource management**: Close files promptly to free kernel resources
   * - **Shutdown**: Close all open files before unmounting volume
   *
   * Example 1: Basic open/close pattern
   * @code
   * File_t *file;
   *
   * if (OK(xFileOpen(&file, vol, (Byte_t*)"/data.txt", FS_MODE_READ))) {
   *   // Perform file operations
   *   Byte_t *data;
   *   if (OK(xFileRead(file, 100, &data))) {
   *     processData(data, 100);
   *     xMemFree((Addr_t *)data);
   *   }
   *
   *   // Always close when done
   *   xFileClose(file);
   *   // file is now invalid - do not use
   * }
   * @endcode
   *
   * Example 2: Error handling with guaranteed close
   * @code
   * Return_t writeData(Volume_t *vol, const char *path, Byte_t *data, Size_t size) {
   *   File_t *file;
   *   Return_t result = ReturnError;
   *
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)path, FS_MODE_WRITE | FS_MODE_CREATE))) {
   *     if (OK(xFileWrite(file, size, data))) {
   *       result = ReturnOK;
   *     }
   *
   *     // Close file regardless of write success/failure
   *     xFileClose(file);
   *   }
   *
   *   return result;
   * }
   * @endcode
   *
   * Example 3: Multiple file handling
   * @code
   * void processFiles(Volume_t *vol) {
   *   File_t *input, *output;
   *
   *   // Open input file
   *   if (OK(xFileOpen(&input, vol, (Byte_t*)"/input.dat", FS_MODE_READ))) {
   *     // Open output file
   *     if (OK(xFileOpen(&output, vol, (Byte_t*)"/output.dat",
   *                       FS_MODE_WRITE | FS_MODE_CREATE))) {
   *       // Process data from input to output
   *       Byte_t *data;
   *       Word_t size;
   *       if (OK(xFileGetSize(input, &size)) && OK(xFileRead(input, size, &data))) {
   *         xFileWrite(output, size, data);
   *         xMemFree((Addr_t *)data);
   *       }
   *
   *       xFileClose(output);  // Close output first
   *     }
   *
   *     xFileClose(input);  // Close input
   *   }
   * }
   * @endcode
   *
   * Example 4: Safe file handle cleanup
   * @code
   * File_t *file = null;
   *
   * void useFile(Volume_t *vol) {
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)"/temp.dat", FS_MODE_WRITE))) {
   *     performOperations(file);
   *
   *     // Close and nullify handle
   *     xFileClose(file);
   *     file = null;  // Prevent use-after-close
   *   }
   * }
   * @endcode
   *
   * @param[in] file_ Handle to the open file to close. Must be a valid file
   *                  handle obtained from a previous successful xFileOpen()
   *                  call. After closing, this handle becomes invalid.
   *
   * @return          ReturnOK if close succeeded, ReturnError if close failed
   *                  due to invalid file handle, file not open, or flush/write
   *                  errors during close.
   *
   * @warning After calling xFileClose(), the file handle becomes invalid and
   * must not be used in any file operations. Attempting to use a closed file
   * will result in ReturnError.
   *
   * @warning If xFileClose() fails (returns ReturnError), data may not have
   * been fully written to storage. Consider using xFileSync() before close for
   * critical data to detect write failures earlier.
   *
   * @warning All files must be closed before unmounting the volume. Unmounting
   * with open files may cause data loss or filesystem corruption.
   *
   * @note It is good practice to set the file handle to null after closing to
   * prevent accidental use of an invalid handle (use-after-close bugs).
   *
   * @note Closing a file that was opened for writing commits the final file
   * size to the directory entry. File size is updated only on close, not during
   * write.
   *
   * @note File handles are a limited resource. Always close files promptly
   * after use to make handles available for other operations.
   *
   * @sa xFileOpen() - Open a file
   * @sa xFileSync() - Flush writes before close
   * @sa xFSUnmount() - Unmount volume (close all files first)
   */
  Return_t xFileClose(File_t *file_);


  /**
   * @brief Read data from a file
   *
   * Reads a specified number of bytes from the current file position,
   * allocating memory to hold the retrieved data and advancing the file
   * position. The caller is responsible for freeing the allocated memory with
   * xMemFree() after processing the data.
   *
   * Reading retrieves data from the file starting at the current file position
   * (initially 0, or set by xFileSeek()). After a successful read, the file
   * position advances by the number of bytes read, positioning for the next
   * sequential read.
   *
   * Memory allocation pattern:
   * - xFileRead() allocates memory from user heap for the read data
   * - Caller receives pointer to allocated buffer via data_ parameter
   * - Caller must call xMemFree() after processing to prevent memory leaks
   * - Memory size equals the number of bytes successfully read
   *
   * Read behavior:
   * - Reads up to size_ bytes, may read fewer if EOF reached
   * - Returns actual bytes read (could be less than requested)
   * - File position advances by number of bytes read
   * - Reading past EOF returns 0 bytes
   * - Sequential reads retrieve consecutive file data
   *
   * Common scenarios:
   * - **Full file read**: Get file size, read entire file in one call
   * - **Chunked reading**: Read file in smaller blocks to conserve memory
   * - **Partial reads**: Read specific portions using xFileSeek()
   * - **Sequential processing**: Read file sequentially in fixed-size chunks
   *
   * Example 1: Read entire file
   * @code
   * File_t *file;
   *
   * if (OK(xFileOpen(&file, vol, (Byte_t*)"/config.txt", FS_MODE_READ))) {
   *   Word_t fileSize;
   *   Byte_t *data;
   *
   *   // Get file size
   *   if (OK(xFileGetSize(file, &fileSize))) {
   *     // Read all data
   *     if (OK(xFileRead(file, fileSize, &data))) {
   *       // Process data
   *       parseConfig(data, fileSize);
   *
   *       // Always free allocated memory
   *       xMemFree((Addr_t *)data);
   *     }
   *   }
   *
   *   xFileClose(file);
   * }
   * @endcode
   *
   * Example 2: Read file in chunks
   * @code
   * File_t *file;
   *
   * #define CHUNK_SIZE 512
   *
   * void processLargeFile(File_t *file) {
   *   Base_t eof = 0;
   *   Byte_t *chunk;
   *
   *   // Read until end of file
   *   while (!eof) {
   *     if (OK(xFileRead(file, CHUNK_SIZE, &chunk))) {
   *       // Process this chunk
   *       processChunk(chunk, CHUNK_SIZE);
   *       xMemFree((Addr_t *)chunk);
   *
   *       // Check if reached EOF
   *       xFileEOF(file, &eof);
   *     } else {
   *       break;
   *     }
   *   }
   * }
   * @endcode
   *
   * Example 3: Read specific portion of file
   * @code
   * File_t *file;
   *
   * // Read 100 bytes starting at offset 500
   * Return_t readFileSection(File_t *file, Word_t offset, Size_t count, Byte_t **data) {
   *   // Seek to desired position
   *   if (ERROR(xFileSeek(file, offset, FS_SEEK_SET))) {
   *     return ReturnError;
   *   }
   *
   *   // Read data from that position
   *   if (ERROR(xFileRead(file, count, data))) {
   *     return ReturnError;
   *   }
   *
   *   return ReturnOK;
   * }
   *
   * // Usage
   * Byte_t *sectionData;
   * if (OK(readFileSection(file, 500, 100, &sectionData))) {
   *   processData(sectionData, 100);
   *   xMemFree((Addr_t *)sectionData);
   * }
   * @endcode
   *
   * Example 4: Read with EOF detection
   * @code
   * File_t *file;
   *
   * void copyFileData(File_t *srcFile, File_t *dstFile) {
   *   Byte_t *buffer;
   *   Base_t eof;
   *
   *   do {
   *     // Read chunk from source
   *     if (OK(xFileRead(srcFile, 1024, &buffer))) {
   *       // Write to destination
   *       xFileWrite(dstFile, 1024, buffer);
   *       xMemFree((Addr_t *)buffer);
   *     }
   *
   *     // Check if source EOF reached
   *     xFileEOF(srcFile, &eof);
   *   } while (!eof);
   * }
   * @endcode
   *
   * @param[in]  file_ Handle to the open file to read from. Must be a valid
   *                   file opened with FS_MODE_READ permission.
   * @param[in]  size_ Number of bytes to read from file. Actual bytes read may
   *                   be less if end-of-file is reached before size_ bytes are
   *                   available.
   * @param[out] data_ Pointer to variable receiving address of newly allocated
   *                   buffer containing the read data. Memory is allocated from
   *                   user heap and must be freed with xMemFree() after use.
   *
   * @return           ReturnOK if read succeeded (even if fewer than size_
   *                   bytes read), ReturnError if read failed due to invalid
   *                   file handle, file not open for reading, memory allocation
   *                   failure, or device read error.
   *
   * @warning The memory allocated for data_ MUST be freed by the caller using
   * xMemFree() after processing. Failure to free this memory will cause a
   * memory leak. Always pair xFileRead() with xMemFree() in your code.
   *
   * @warning The file must have been opened with FS_MODE_READ permission.
   * Attempting to read from a write-only file will fail.
   *
   * @warning xFileRead() may return fewer bytes than requested if EOF is
   * reached. Check actual data size or use xFileEOF() to detect end-of-file
   * condition.
   *
   * @note After a successful read, the file position advances by the number of
   * bytes read. Subsequent reads continue from the new position.
   *
   * @note Reading 0 bytes or reading past EOF is not an error—it returns
   * ReturnOK with zero bytes allocated. Always check the actual bytes read.
   *
   * @note For large files, consider reading in chunks rather than loading the
   * entire file into memory to conserve heap space.
   *
   * @sa xFileWrite() - Write data to file
   * @sa xFileSeek() - Change file position before reading
   * @sa xFileGetSize() - Get total file size
   * @sa xFileEOF() - Check if end-of-file reached
   * @sa xMemFree() - Free memory allocated by xFileRead()
   * @sa xFileOpen() - Open file with read permission
   */
  Return_t xFileRead(File_t *file_, const Size_t size_, Byte_t **data_);


  /**
   * @brief Write data to a file
   *
   * Writes a specified number of bytes to the file at the current file
   * position, advancing the file position and potentially extending the file
   * size. Data is written from the provided buffer to the filesystem, and
   * changes are committed to storage when the file is closed or explicitly
   * synced.
   *
   * Writing appends or overwrites data at the current file position, which
   * depends on the mode the file was opened with (WRITE starts at 0, APPEND
   * starts at EOF). After a successful write, the file position advances by the
   * number of bytes written, and the file size is updated if the write extended
   * beyond the previous end-of-file.
   *
   * Write behavior:
   * - Writes size_ bytes from data_ buffer to file
   * - File position advances by number of bytes written
   * - File size updated if write extends file
   * - Data buffered until xFileClose() or xFileSync()
   * - Allocates clusters from filesystem as needed
   *
   * File modes and write behavior:
   * - **FS_MODE_WRITE**: Position starts at 0, overwrites from beginning
   * - **FS_MODE_APPEND**: Position starts at EOF, extends file
   * - **FS_MODE_READ | FS_MODE_WRITE**: Can write at any position via
   * xFileSeek()
   *
   * Common scenarios:
   * - **Create new file**: Open with WRITE | CREATE, write data
   * - **Append to log**: Open with APPEND | CREATE, write entries
   * - **Update existing**: Open with READ | WRITE, seek and write
   * - **Replace content**: Open with WRITE (truncates), write new data
   *
   * Example 1: Write new file
   * @code
   * File_t *file;
   *
   * if (OK(xFileOpen(&file, vol, (Byte_t*)"/data.bin",
   *                   FS_MODE_WRITE | FS_MODE_CREATE))) {
   *   Byte_t buffer[256];
   *   generateData(buffer, sizeof(buffer));
   *
   *   // Write data
   *   if (OK(xFileWrite(file, sizeof(buffer), buffer))) {
   *     // Data written successfully
   *   }
   *
   *   xFileClose(file);  // Commits write to storage
   * }
   * @endcode
   *
   * Example 2: Append to log file
   * @code
   * void logEvent(Volume_t *vol, const char *event) {
   *   File_t *logFile;
   *
   *   // Open in append mode
   *   if (OK(xFileOpen(&logFile, vol, (Byte_t*)"/events.log",
   *                     FS_MODE_APPEND | FS_MODE_CREATE))) {
   *     Size_t eventLen = strlen(event);
   *
   *     // Write event message
   *     xFileWrite(logFile, eventLen, (Byte_t*)event);
   *     xFileWrite(logFile, 1, (Byte_t*)"\n");
   *
   *     xFileClose(logFile);
   *   }
   * }
   * @endcode
   *
   * Example 3: Update specific file location
   * @code
   * File_t *file;
   *
   * // Update bytes at specific offset
   * Return_t updateFileBytes(File_t *file, Word_t offset, Byte_t *newData, Size_t size) {
   *   // Seek to update position
   *   if (ERROR(xFileSeek(file, offset, FS_SEEK_SET))) {
   *     return ReturnError;
   *   }
   *
   *   // Write new data at that position
   *   return xFileWrite(file, size, newData);
   * }
   *
   * // Usage
   * if (OK(xFileOpen(&file, vol, (Byte_t*)"/config.dat", FS_MODE_READ | FS_MODE_WRITE))) {
   *   Byte_t newValue = 0x42;
   *   updateFileBytes(file, 100, &newValue, 1);  // Update byte at offset 100
   *   xFileClose(file);
   * }
   * @endcode
   *
   * Example 4: Write with explicit sync
   * @code
   * File_t *file;
   *
   * if (OK(xFileOpen(&file, vol, (Byte_t*)"/critical.dat",
   *                   FS_MODE_WRITE | FS_MODE_CREATE))) {
   *   Byte_t importantData[512];
   *   prepareData(importantData, sizeof(importantData));
   *
   *   // Write data
   *   if (OK(xFileWrite(file, sizeof(importantData), importantData))) {
   *     // Force write to storage immediately
   *     if (OK(xFileSync(file))) {
   *       // Data guaranteed on disk
   *     } else {
   *       // Sync failed - write may not be persistent
   *       handleSyncError();
   *     }
   *   }
   *
   *   xFileClose(file);
   * }
   * @endcode
   *
   * @param[in] file_ Handle to the open file to write to. Must be a valid file
   *                  opened with FS_MODE_WRITE or FS_MODE_APPEND permission.
   * @param[in] size_ Number of bytes to write to file. Data buffer must contain
   *                  at least this many bytes.
   * @param[in] data_ Pointer to buffer containing data to write. Buffer must be
   *                  at least size_ bytes in length.
   *
   * @return          ReturnOK if write succeeded, ReturnError if write failed
   *                  due to invalid file handle, file not open for writing,
   *                  insufficient disk space, device write error, or FAT
   *                  allocation failure.
   *
   * @warning The file must have been opened with FS_MODE_WRITE or
   * FS_MODE_APPEND permission. Attempting to write to a read-only file will
   * fail.
   *
   * @warning Writes are buffered and not guaranteed to be on storage until
   * xFileClose() or xFileSync() is called. For critical data, call xFileSync()
   * explicitly to ensure persistence before continuing.
   *
   * @warning If insufficient disk space is available, write will fail with
   * ReturnError. Use xFSGetVolumeInfo() to check free space before writing
   * large amounts of data.
   *
   * @warning Opening a file with FS_MODE_WRITE (without APPEND) truncates the
   * file immediately. The first write starts at position 0, replacing all
   * previous content.
   *
   * @note After a successful write, the file position advances by size_ bytes.
   * Use xFileTell() to query current position or xFileSeek() to change it.
   *
   * @note The data_ buffer is not modified by xFileWrite(). It can be a const
   * buffer or reused after the call returns.
   *
   * @note File size is updated as writes extend the file, but the final size is
   * only committed to the directory entry when xFileClose() is called.
   *
   * @sa xFileRead() - Read data from file
   * @sa xFileOpen() - Open file with write permission
   * @sa xFileClose() - Close file and commit writes
   * @sa xFileSync() - Flush writes to storage
   * @sa xFileSeek() - Change write position
   * @sa xFSGetVolumeInfo() - Check available disk space
   */
  Return_t xFileWrite(File_t *file_, const Size_t size_, const Byte_t *data_);


  /**
   * @brief Change the file position for reading or writing
   *
   * Moves the file position indicator to a new location within the file,
   * controlling where subsequent read or write operations will occur. The file
   * position can be set relative to the beginning of the file, the current
   * position, or the end of the file using the origin parameter.
   *
   * File positioning is essential for random access operations, allowing
   * applications to read or write specific portions of a file without
   * processing the entire file sequentially. The position is measured in bytes
   * from the specified origin point.
   *
   * Seek origins (defined in fs.h):
   * - **FS_SEEK_SET (0)**: Offset from beginning of file. offset_ is absolute
   * position.
   * - **FS_SEEK_CUR (1)**: Offset from current position. offset_ is relative
   * (can be negative).
   * - **FS_SEEK_END (2)**: Offset from end of file. offset_ is typically 0 or
   * negative.
   *
   * Common positioning operations:
   * - **Rewind to start**: xFileSeek(file, 0, FS_SEEK_SET)
   * - **Jump to end**: xFileSeek(file, 0, FS_SEEK_END)
   * - **Skip forward**: xFileSeek(file, 100, FS_SEEK_CUR)
   * - **Skip backward**: xFileSeek(file, -50, FS_SEEK_CUR)
   * - **Absolute position**: xFileSeek(file, 1000, FS_SEEK_SET)
   *
   * Common scenarios:
   * - **Read file header then skip to data**: Seek past header to data section
   * - **Update specific record**: Seek to record position, write new data
   * - **Append detection**: Seek to end to get file size
   * - **Reread data**: Seek back to previous position
   *
   * Example 1: Read file header and data separately
   * @code
   * File_t *file;
   *
   * typedef struct {
   *   Word_t magic;
   *   Word_t version;
   *   Word_t dataOffset;
   * } FileHeader_t;
   *
   * if (OK(xFileOpen(&file, vol, (Byte_t*)"/data.bin", FS_MODE_READ))) {
   *   Byte_t *headerData;
   *   FileHeader_t *header;
   *
   *   // Read header at beginning
   *   if (OK(xFileRead(file, sizeof(FileHeader_t), &headerData))) {
   *     header = (FileHeader_t*)headerData;
   *
   *     // Validate and seek to data section
   *     if (header->magic == 0xDEADBEEF) {
   *       xFileSeek(file, header->dataOffset, FS_SEEK_SET);
   *
   *       // Read data from new position
   *       Byte_t *data;
   *       xFileRead(file, 1024, &data);
   *       xMemFree((Addr_t *)data);
   *     }
   *     xMemFree((Addr_t *)headerData);
   *   }
   *   xFileClose(file);
   * }
   * @endcode
   *
   * Example 2: Update specific record in file
   * @code
   * typedef struct {
   *   Word_t id;
   *   Byte_t status;
   *   Byte_t data[64];
   * } Record_t;
   *
   * Return_t updateRecord(File_t *file, Word_t recordIndex, Record_t *newRecord) {
   *   Word_t recordOffset = recordIndex * sizeof(Record_t);
   *
   *   // Seek to record position
   *   if (ERROR(xFileSeek(file, recordOffset, FS_SEEK_SET))) {
   *     return ReturnError;
   *   }
   *
   *   // Write updated record
   *   return xFileWrite(file, sizeof(Record_t), (Byte_t*)newRecord);
   * }
   * @endcode
   *
   * Example 3: Get file size using seek to end
   * @code
   * Word_t getFileSize(File_t *file) {
   *   Word_t size;
   *   Word_t currentPos;
   *
   *   // Save current position
   *   xFileTell(file, &currentPos);
   *
   *   // Seek to end and get position (which equals file size)
   *   xFileSeek(file, 0, FS_SEEK_END);
   *   xFileTell(file, &size);
   *
   *   // Restore original position
   *   xFileSeek(file, currentPos, FS_SEEK_SET);
   *
   *   return size;
   * }
   * @endcode
   *
   * Example 4: Skip chunks when processing
   * @code
   * File_t *file;
   *
   * #define CHUNK_SIZE 512
   * #define CHUNK_GAP 128
   *
   * void processAlternateChunks(File_t *file) {
   *   Byte_t *chunk;
   *   Base_t eof = 0;
   *
   *   while (!eof) {
   *     // Read chunk
   *     if (OK(xFileRead(file, CHUNK_SIZE, &chunk))) {
   *       processChunk(chunk, CHUNK_SIZE);
   *       xMemFree((Addr_t *)chunk);
   *
   *       // Skip gap to next chunk
   *       xFileSeek(file, CHUNK_GAP, FS_SEEK_CUR);
   *
   *       xFileEOF(file, &eof);
   *     } else {
   *       break;
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in] file_   Handle to the open file. Must be a valid file from
   *                    xFileOpen().
   * @param[in] offset_ Number of bytes to offset from origin. Can be positive
   *                    or negative depending on origin. For FS_SEEK_SET, must
   *                    be >= 0.
   * @param[in] origin_ Reference point for offset. Use FS_SEEK_SET for absolute
   *                    position, FS_SEEK_CUR for relative to current,
   *                    FS_SEEK_END for relative to end of file.
   *
   * @return            ReturnOK if seek succeeded, ReturnError if seek failed
   *                    due to invalid file handle, invalid origin value, or
   *                    resulting position would be before start of file or
   *                    beyond reasonable file bounds.
   *
   * @warning Seeking beyond the end of the file and then writing creates a
   * sparse file with undefined data in the gap. The gap will contain whatever
   * data was previously in those disk sectors.
   *
   * @warning Some seek operations may fail if they would position before the
   * start of the file (negative absolute position).
   *
   * @note After a seek operation, the next read or write occurs at the new
   * position. The position indicator is updated immediately.
   *
   * @note Seeking does not change the file size. Only writing beyond the
   * current end-of-file extends the file.
   *
   * @note For FS_SEEK_CUR, offset_ can be negative to move backwards, or
   * positive to move forwards from the current position.
   *
   * @sa xFileTell() - Get current file position
   * @sa xFileGetSize() - Get file size without seeking
   * @sa xFileRead() - Read from current position
   * @sa xFileWrite() - Write at current position
   * @sa xFileEOF() - Check if at end of file
   */
  Return_t xFileSeek(File_t *file_, const Word_t offset_, const Byte_t origin_);


  /**
   * @brief Get the current file position
   *
   * Retrieves the current byte offset of the file position indicator, which
   * indicates where the next read or write operation will occur. The position
   * is measured in bytes from the beginning of the file, with 0 representing
   * the first byte.
   *
   * The file position changes automatically after read and write operations,
   * and can be explicitly set with xFileSeek(). Knowing the current position is
   * useful for saving and restoring read/write locations, calculating how much
   * data has been processed, or implementing custom file navigation.
   *
   * Position characteristics:
   * - Measured in bytes from beginning of file (0-based)
   * - Advances automatically after read/write operations
   * - Can be set explicitly with xFileSeek()
   * - Equals file size when at end-of-file
   * - Starts at 0 for READ/WRITE modes, at EOF for APPEND mode
   *
   * Common use cases:
   * - **Save/restore position**: Remember position to return later
   * - **Progress tracking**: Monitor how much of file has been processed
   * - **Size calculation**: Position after seek-to-end equals file size
   * - **Offset calculation**: Compute relative offsets for records
   *
   * Example 1: Save and restore file position
   * @code
   * File_t *file;
   * Word_t savedPosition;
   *
   * // Save current position
   * xFileTell(file, &savedPosition);
   *
   * // Perform some operation that changes position
   * xFileSeek(file, 0, FS_SEEK_SET);
   * Byte_t *header;
   * xFileRead(file, 64, &header);
   * processHeader(header);
   * xMemFree((Addr_t *)header);
   *
   * // Restore original position
   * xFileSeek(file, savedPosition, FS_SEEK_SET);
   *
   * // Continue from where we left off
   * Byte_t *data;
   * xFileRead(file, 512, &data);
   * xMemFree((Addr_t *)data);
   * @endcode
   *
   * Example 2: Track read progress
   * @code
   * File_t *file;
   * Word_t fileSize;
   * Word_t currentPos;
   *
   * xFileGetSize(file, &fileSize);
   *
   * while (1) {
   *   Byte_t *chunk;
   *   if (OK(xFileRead(file, 1024, &chunk))) {
   *     processChunk(chunk, 1024);
   *     xMemFree((Addr_t *)chunk);
   *
   *     // Show progress
   *     xFileTell(file, &currentPos);
   *     Byte_t percent = (Byte_t)((currentPos * 100) / fileSize);
   *     updateProgressBar(percent);
   *
   *     if (currentPos >= fileSize) break;
   *   } else {
   *     break;
   *   }
   * }
   * @endcode
   *
   * Example 3: Record file offset of data sections
   * @code
   * typedef struct {
   *   Word_t sectionOffset;
   *   Word_t sectionSize;
   * } SectionInfo_t;
   *
   * SectionInfo_t sections[10];
   * Byte_t sectionCount = 0;
   *
   * void indexFileSections(File_t *file) {
   *   Byte_t *sectionHeader;
   *
   *   while (sectionCount < 10) {
   *     // Record where this section starts
   *     xFileTell(file, &sections[sectionCount].sectionOffset);
   *
   *     // Read section header to get size
   *     if (OK(xFileRead(file, 4, &sectionHeader))) {
   *       sections[sectionCount].sectionSize = *(Word_t*)sectionHeader;
   *       xMemFree((Addr_t *)sectionHeader);
   *
   *       // Skip to next section
   *       xFileSeek(file, sections[sectionCount].sectionSize, FS_SEEK_CUR);
   *       sectionCount++;
   *     } else {
   *       break;
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in]  file_     Handle to the open file. Must be a valid file from
   *                       xFileOpen().
   * @param[out] position_ Pointer to variable receiving the current file
   *                       position in bytes. Position 0 is the first byte of
   *                       the file.
   *
   * @return               ReturnOK if query succeeded, ReturnError if query
   *                       failed due to invalid file handle or file not open.
   *
   * @note The position returned is always measured from the beginning of the
   * file, regardless of how the file was opened or what seek operations were
   * used.
   *
   * @note When a file is first opened with FS_MODE_APPEND, xFileTell() will
   * return the file size (position is at end of file).
   *
   * @note The position advances after each read/write by the number of bytes
   * transferred.
   *
   * @sa xFileSeek() - Change file position
   * @sa xFileGetSize() - Get total file size
   * @sa xFileEOF() - Check if at end of file
   * @sa xFileRead() - Read from current position
   * @sa xFileWrite() - Write at current position
   */
  Return_t xFileTell(const File_t *file_, Word_t *position_);


  /**
   * @brief Get the size of a file in bytes
   *
   * Retrieves the total size of an open file in bytes. This is the number of
   * bytes of actual data content in the file, not including any filesystem
   * metadata or directory entries. File size is useful for validating file
   * integrity, allocating read buffers, calculating progress, or checking
   * available data.
   *
   * The file size represents the current data content and may change as write
   * operations extend the file. Size is updated dynamically during write
   * operations but is only committed to the directory entry when the file is
   * closed.
   *
   * Size characteristics:
   * - Measured in bytes of actual file content
   * - Does not include filesystem metadata or overhead
   * - Updates as file is written and extended
   * - Committed to directory entry on xFileClose()
   * - Zero for newly created empty files
   *
   * Common use cases:
   * - **Buffer allocation**: Allocate exactly enough memory for file contents
   * - **Validation**: Verify file has expected size
   * - **Progress tracking**: Calculate percentage read/written
   * - **Bounds checking**: Ensure reads don't exceed file bounds
   * - **Empty file detection**: Check if size is zero
   *
   * Example 1: Read entire file into memory
   * @code
   * File_t *file;
   *
   * Return_t readEntireFile(Volume_t *vol, const char *path, Byte_t **fileData, Word_t *size) {
   *   File_t *file;
   *
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)path, FS_MODE_READ))) {
   *     // Get file size
   *     if (OK(xFileGetSize(file, size))) {
   *       // Read entire file
   *       if (OK(xFileRead(file, *size, fileData))) {
   *         xFileClose(file);
   *         return ReturnOK;
   *       }
   *     }
   *     xFileClose(file);
   *   }
   *   return ReturnError;
   * }
   *
   * // Usage
   * Byte_t *data;
   * Word_t dataSize;
   * if (OK(readEntireFile(vol, "/config.txt", &data, &dataSize))) {
   *   processData(data, dataSize);
   *   xMemFree((Addr_t *)data);
   * }
   * @endcode
   *
   * Example 2: Validate file size before processing
   * @code
   * #define MIN_VALID_SIZE 100
   * #define MAX_VALID_SIZE 10000
   *
   * Return_t processValidatedFile(File_t *file) {
   *   Word_t size;
   *
   *   // Check file size is in valid range
   *   if (OK(xFileGetSize(file, &size))) {
   *     if (size < MIN_VALID_SIZE) {
   *       logError("File too small");
   *       return ReturnError;
   *     }
   *     if (size > MAX_VALID_SIZE) {
   *       logError("File too large");
   *       return ReturnError;
   *     }
   *
   *     // Size valid - proceed with processing
   *     return processFile(file, size);
   *   }
   *   return ReturnError;
   * }
   * @endcode
   *
   * Example 3: Copy file with progress reporting
   * @code
   * void copyFileWithProgress(File_t *src, File_t *dst) {
   *   Word_t totalSize;
   *   Word_t bytesProcessed = 0;
   *   Byte_t *buffer;
   *
   *   xFileGetSize(src, &totalSize);
   *
   *   while (bytesProcessed < totalSize) {
   *     Size_t chunkSize = (totalSize - bytesProcessed > 512) ? 512 : (totalSize - bytesProcessed);
   *
   *     if (OK(xFileRead(src, chunkSize, &buffer))) {
   *       xFileWrite(dst, chunkSize, buffer);
   *       xMemFree((Addr_t *)buffer);
   *
   *       bytesProcessed += chunkSize;
   *
   *       // Report progress
   *       Byte_t percent = (Byte_t)((bytesProcessed * 100) / totalSize);
   *       updateProgress(percent);
   *     } else {
   *       break;
   *     }
   *   }
   * }
   * @endcode
   *
   * Example 4: Check for empty file
   * @code
   * Base_t isFileEmpty(File_t *file) {
   *   Word_t size;
   *
   *   if (OK(xFileGetSize(file, &size))) {
   *     return (size == 0) ? 1 : 0;
   *   }
   *   return 0;
   * }
   *
   * // Usage
   * if (isFileEmpty(logFile)) {
   *   // File is empty - write header
   *   xFileWrite(logFile, strlen(HEADER), (Byte_t*)HEADER);
   * }
   * @endcode
   *
   * @param[in]  file_ Handle to the open file. Must be a valid file from
   *                   xFileOpen().
   * @param[out] size_ Pointer to variable receiving the file size in bytes.
   *
   * @return           ReturnOK if query succeeded, ReturnError if query failed
   *                   due to invalid file handle or file not open.
   *
   * @note The size returned is the current file content size. For files open
   * for writing, the size may increase as write operations extend the file.
   *
   * @note File size is independent of file position. You can get the size at
   * any time without affecting the current read/write position.
   *
   * @note The size reported is the logical file size (bytes of content), not
   * the physical storage size (which may be larger due to cluster allocation).
   *
   * @sa xFileSeek() - Position within file based on size
   * @sa xFileTell() - Get current position (may equal size at EOF)
   * @sa xFileEOF() - Check if at end of file
   * @sa xFileRead() - Read file data
   * @sa xFSGetVolumeInfo() - Get total volume space
   */
  Return_t xFileGetSize(const File_t *file_, Word_t *size_);


  /**
   * @brief Flush file writes to storage
   *
   * Forces any buffered write data for the file to be written to the underlying
   * storage device immediately, ensuring data persistence. This operation
   * updates the file's directory entry and File Allocation Table (FAT) to
   * reflect the current file size and cluster allocation.
   *
   * Normally, write operations are buffered and only committed to storage when
   * xFileClose() is called. For critical data that must survive system failures
   * or power loss, call xFileSync() explicitly to guarantee the data is
   * physically written to the storage device.
   *
   * Sync ensures:
   * - All buffered write data is written to storage
   * - Directory entry is updated with current file size
   * - FAT is updated with current cluster allocation
   * - Data is persistent even if system crashes after sync
   * - File remains open for continued operations
   *
   * When to use sync:
   * - **Critical data**: Financial transactions, configuration changes
   * - **Checkpointing**: Periodic saves during long operations
   * - **Error detection**: Verify writes succeeded before continuing
   * - **Power-loss protection**: Ensure data written before risky operations
   * - **Real-time logging**: Guarantee log entries are stored immediately
   *
   * Example 1: Write critical configuration with sync
   * @code
   * Return_t saveConfig(Volume_t *vol, Byte_t *configData, Size_t dataSize) {
   *   File_t *file;
   *
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)"/config.dat",
   *                     FS_MODE_WRITE | FS_MODE_CREATE))) {
   *     // Write configuration data
   *     if (OK(xFileWrite(file, dataSize, configData))) {
   *       // Force write to storage before continuing
   *       if (OK(xFileSync(file))) {
   *         // Data guaranteed on disk
   *         xFileClose(file);
   *         return ReturnOK;
   *       } else {
   *         // Sync failed - data may be lost
   *         xFileClose(file);
   *         return ReturnError;
   *       }
   *     }
   *     xFileClose(file);
   *   }
   *   return ReturnError;
   * }
   * @endcode
   *
   * Example 2: Periodic checkpointing during long write
   * @code
   * File_t *dataFile;
   *
   * #define CHECKPOINT_INTERVAL 10
   *
   * void processLargeDataset(Byte_t *dataset, Word_t recordCount) {
   *   Word_t i;
   *
   *   for (i = 0; i < recordCount; i++) {
   *     // Write record
   *     xFileWrite(dataFile, RECORD_SIZE, &dataset[i * RECORD_SIZE]);
   *
   *     // Checkpoint every N records
   *     if ((i % CHECKPOINT_INTERVAL) == 0) {
   *       if (OK(xFileSync(dataFile))) {
   *         logInfo("Checkpoint at record %lu", i);
   *       } else {
   *         logError("Checkpoint failed - aborting");
   *         break;
   *       }
   *     }
   *   }
   * }
   * @endcode
   *
   * Example 3: Real-time event logging
   * @code
   * File_t *eventLog;
   *
   * void logCriticalEvent(const char *eventMsg) {
   *   Size_t msgLen = strlen(eventMsg);
   *
   *   // Write event
   *   xFileWrite(eventLog, msgLen, (Byte_t*)eventMsg);
   *   xFileWrite(eventLog, 1, (Byte_t*)"\n");
   *
   *   // Force immediate write to storage
   *   if (ERROR(xFileSync(eventLog))) {
   *     // Could not guarantee persistence
   *     handleLogFailure();
   *   }
   *   // Event now safely on disk
   * }
   * @endcode
   *
   * Example 4: Transaction-style write with rollback
   * @code
   * Return_t atomicUpdate(File_t *file, Byte_t *newData, Size_t dataSize) {
   *   Word_t originalPos;
   *   Word_t originalSize;
   *
   *   // Save state for rollback
   *   xFileTell(file, &originalPos);
   *   xFileGetSize(file, &originalSize);
   *
   *   // Attempt write
   *   if (OK(xFileWrite(file, dataSize, newData))) {
   *     // Try to commit
   *     if (OK(xFileSync(file))) {
   *       return ReturnOK;  // Success - data committed
   *     } else {
   *       // Sync failed - truncate back to original size
   *       xFileTruncate(file, originalSize);
   *       xFileSeek(file, originalPos, FS_SEEK_SET);
   *       return ReturnError;
   *     }
   *   }
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in] file_ Handle to the open file to sync. Must be a valid file
   *                  opened with write permission (FS_MODE_WRITE or
   *                  FS_MODE_APPEND).
   *
   * @return          ReturnOK if sync succeeded, ReturnError if sync failed due
   *                  to invalid file handle, file not open for writing, or
   *                  device write errors during flush operation.
   *
   * @warning Sync operations involve multiple disk writes (data, FAT, directory
   * entry) and may take significant time, especially on slow storage devices.
   * Use sync judiciously to balance data safety with performance.
   *
   * @warning If xFileSync() returns ReturnError, some data may have been
   * written but the filesystem may be in an inconsistent state. Close and
   * reopen the file or check filesystem integrity.
   *
   * @note xFileSync() does NOT close the file. After sync completes, the file
   * remains open and can be used for additional read or write operations.
   *
   * @note Calling xFileClose() automatically performs a sync before closing, so
   * explicit xFileSync() is not required at the end of normal file operations.
   *
   * @note For read-only files, xFileSync() has no effect and returns ReturnOK
   * immediately.
   *
   * @sa xFileWrite() - Write data that may be buffered until sync
   * @sa xFileClose() - Close file (automatically syncs)
   * @sa xFileTruncate() - Change file size
   */
  Return_t xFileSync(File_t *file_);


  /**
   * @brief Resize a file to a specified size
   *
   * Changes the size of an open file to the specified number of bytes, either
   * extending the file with undefined data or truncating it by discarding data
   * beyond the new size. This operation allows precise control over file size
   * independent of write operations.
   *
   * Truncation behavior:
   * - If new size < current size: File is shortened, data beyond new size is
   * lost
   * - If new size > current size: File is extended, gap filled with undefined
   * data
   * - If new size == current size: No change, operation succeeds
   * - File position is preserved if still valid after truncation
   * - Freed clusters are returned to filesystem free space
   *
   * Common use cases:
   * - **Preallocate space**: Extend file to reserve disk space before writing
   * - **Remove trailing data**: Truncate to exact data size
   * - **Rollback writes**: Shorten file to previous checkpoint
   * - **Clear file**: Truncate to zero to erase all content
   * - **Fixed-size files**: Ensure file is exact required size
   *
   * Example 1: Truncate file to zero (clear contents)
   * @code
   * File_t *file;
   *
   * Return_t clearFile(Volume_t *vol, const char *path) {
   *   File_t *file;
   *
   *   // Open for writing
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)path, FS_MODE_WRITE))) {
   *     // Truncate to zero bytes
   *     if (OK(xFileTruncate(file, 0))) {
   *       xFileClose(file);
   *       return ReturnOK;
   *     }
   *     xFileClose(file);
   *   }
   *   return ReturnError;
   * }
   * @endcode
   *
   * Example 2: Preallocate file space
   * @code
   * #define PREALLOCATE_SIZE (100 * 1024)  // 100 KB
   *
   * Return_t createPreallocatedFile(Volume_t *vol, const char *path) {
   *   File_t *file;
   *
   *   // Create new file
   *   if (OK(xFileOpen(&file, vol, (Byte_t*)path, FS_MODE_WRITE | FS_MODE_CREATE))) {
   *     // Preallocate space
   *     if (OK(xFileTruncate(file, PREALLOCATE_SIZE))) {
   *       // Space reserved - reset position to start
   *       xFileSeek(file, 0, FS_SEEK_SET);
   *       xFileClose(file);
   *       return ReturnOK;
   *     }
   *     xFileClose(file);
   *   }
   *   return ReturnError;
   * }
   * @endcode
   *
   * Example 3: Trim file to actual data size
   * @code
   * File_t *file;
   *
   * void trimLogFile(File_t *file, Word_t actualDataSize) {
   *   Word_t currentSize;
   *
   *   // Get current file size
   *   if (OK(xFileGetSize(file, &currentSize))) {
   *     if (currentSize > actualDataSize) {
   *       // File is larger than needed - truncate excess
   *       xFileTruncate(file, actualDataSize);
   *       logInfo("Trimmed %lu bytes from log file", currentSize - actualDataSize);
   *     }
   *   }
   * }
   * @endcode
   *
   * Example 4: Rollback to checkpoint
   * @code
   * File_t *dataFile;
   * Word_t checkpointSize;
   *
   * void saveCheckpoint(File_t *file) {
   *   // Save current size as checkpoint
   *   xFileGetSize(file, &checkpointSize);
   * }
   *
   * void rollbackToCheckpoint(File_t *file) {
   *   Word_t currentSize;
   *
   *   xFileGetSize(file, &currentSize);
   *
   *   if (currentSize > checkpointSize) {
   *     // Discard data written after checkpoint
   *     if (OK(xFileTruncate(file, checkpointSize))) {
   *       xFileSeek(file, checkpointSize, FS_SEEK_SET);
   *       logInfo("Rolled back to checkpoint");
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in] file_ Handle to the open file to resize. Must be a valid file
   *                  opened with write permission (FS_MODE_WRITE or
   *                  FS_MODE_APPEND).
   * @param[in] size_ New file size in bytes. Can be larger (extend) or smaller
   *                  (truncate) than current size.
   *
   * @return          ReturnOK if truncate succeeded, ReturnError if operation
   *                  failed due to invalid file handle, file not open for
   *                  writing, insufficient disk space (for extension), or FAT
   *                  update errors.
   *
   * @warning Truncating a file to a smaller size permanently deletes data
   * beyond the new size. This data cannot be recovered. Ensure the new size is
   * correct before calling this function.
   *
   * @warning If extending a file, the gap between the old size and new size
   * contains undefined data (whatever was previously in those disk sectors). Do
   * not rely on gap data being zero or any specific value.
   *
   * @warning The file position is not changed by truncation unless it exceeds
   * the new file size, in which case it is clamped to the new size.
   *
   * @note Truncating to zero is an efficient way to clear a file while keeping
   * it open.
   *
   * @note Extending a file with xFileTruncate() allocates disk space but does
   * not initialize the new space with any specific values.
   *
   * @note The new file size is committed when xFileClose() or xFileSync() is
   * called.
   *
   * @sa xFileGetSize() - Query current file size
   * @sa xFileWrite() - Write data (changes size automatically)
   * @sa xFileSeek() - Change file position
   * @sa xFileSync() - Commit size change to storage
   * @sa xFileClose() - Close file and commit size
   */
  Return_t xFileTruncate(File_t *file_, const Word_t size_);


  /**
   * @brief Check whether a file's position is at or past its end
   *
   * Sets *eof_ to nonzero if the position of file_ is at or past the end of
   * the file, and to zero if bytes are left to read. Test it with if (eof),
   * not with == true (see Base_t). The call works for an open handle in any
   * mode and does not read the disk.
   *
   * The position starts at 0, or at the end of the file for FS_MODE_APPEND, so
   * EOF is true at once for an empty file and for an APPEND handle.
   * xFileRead() and xFileWrite() move the position past the bytes they
   * transfer, so EOF is true after reading the last byte or after writing at
   * the end of the file. xFileSeek() can move the position back, which makes
   * EOF false, or past the end.
   *
   * A read loop does not need xFileEOF(): at or past the end, xFileRead()
   * returns ReturnOK with a null buffer. Adding up the bytes from the position
   * of a file opened with FS_MODE_READ to its end, 64 bytes at a time:
   * @code
   * Return_t sumFile(File_t *file_, unsigned long *sum_) {
   *   Base_t eof = 0;
   *   Byte_t *chunk = null;
   *   Size_t length = 0;
   *   Size_t i = 0;
   *
   *   *sum_ = 0;
   *
   *   if (ERROR(xFileEOF(file_, &eof))) {
   *     return ReturnError;
   *   }
   *
   *   while (!eof) {
   *     if (ERROR(xFileRead(file_, 64, &chunk))) {
   *       return ReturnError;
   *     }
   *
   *     if (OK(xMemGetSize(chunk, &length))) {
   *       for (i = 0; i < length; i++) {
   *         *sum_ += chunk[i];
   *       }
   *     }
   *
   *     xMemFree(chunk);
   *
   *     if (ERROR(xFileEOF(file_, &eof))) {
   *       return ReturnError;
   *     }
   *   }
   *
   *   return ReturnOK;
   * }
   * @endcode
   *
   * @param[in]  file_ A handle from xFileOpen() that is still open.
   * @param[out] eof_  Receives nonzero at or past the end of the file, zero
   *                   otherwise. Not changed if the call fails.
   *
   * @return ReturnOK if *eof_ was set. ReturnError if eof_ is null or file_ is
   *         not an open file handle: never opened, already closed, or
   *         released by xFSUnmount().
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileRead()
   * @sa xFileSeek()
   * @sa xFileTell()
   * @sa xFileGetSize()
   */
  Return_t xFileEOF(const File_t *file_, Base_t *eof_);


  /**
   * @brief Check whether a path names a file
   *
   * Sets *exists_ to nonzero if path_ names a file on volume_, and to zero if
   * it does not. Test it with if (exists), not with == true (see Base_t).
   * path_ follows the path rules in xFileOpen(), and only a file counts:
   * - a path that names a file, without a trailing '/', gives nonzero;
   * - the root ("/"), a directory, or a file path that ends in '/' gives
   *   zero;
   * - a missing name, or a path whose parent directory is missing or is a
   *   file, gives zero. So does a disk read that fails during the search.
   *
   * In all these cases the call returns ReturnOK. It returns ReturnError only
   * when it cannot answer, for example because path_ breaks the path rules
   * (an empty path, a '.' or '..' component, or a name that is not a valid
   * 8.3 name). Use xFileGetInfo() to find out whether a path names a
   * directory.
   *
   * Writing a default /config.txt unless the file is already there:
   * @code
   * Return_t ensureConfig(Volume_t *volume_) {
   *   static const Byte_t defaults[] = "rate=10\n";
   *   Base_t exists = 0;
   *   File_t *file = null;
   *   Return_t result = ReturnError;
   *
   *   if (ERROR(xFileExists(volume_, (const Byte_t *) "/config.txt", &exists))) {
   *     return ReturnError;
   *   }
   *
   *   if (exists) {
   *     return ReturnOK;
   *   }
   *
   *   if (OK(xFileOpen(&file, volume_, (const Byte_t *) "/config.txt",
   *                    FS_MODE_CREATE | FS_MODE_WRITE))) {
   *     result = xFileWrite(file, sizeof(defaults) - 1, defaults);
   *
   *     if (ERROR(xFileClose(file))) {
   *       result = ReturnError;
   *     }
   *   }
   *
   *   return result;
   * }
   * @endcode
   *
   * @param[in]  volume_ A volume from xFSMount() that is still mounted.
   * @param[in]  path_   The path, a null-terminated string.
   * @param[out] exists_ Receives nonzero if path_ names a file, zero
   *                     otherwise. Not changed if the call fails.
   *
   * @return ReturnOK if *exists_ was set. ReturnError if volume_ is not a
   *         mounted volume, path_ or exists_ is null, or path_ breaks the
   *         path rules in xFileOpen().
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileGetInfo()
   * @sa xFileOpen()
   */
  Return_t xFileExists(Volume_t *volume_, const Byte_t *path_, Base_t *exists_);


  /**
   * @brief Delete a file
   *
   * Deletes the file that path_ names on volume_: marks its directory entry
   * deleted and returns its clusters to the free pool, where later writes
   * reuse them. The deletion cannot be undone.
   *
   * path_ follows the path rules in xFileOpen() and must name a file, without
   * a trailing '/'. The call refuses the root and directories (remove an
   * empty directory with xDirRemove()), and it refuses a file that has a
   * handle open in any mode: close every handle on the file first. The
   * read-only attribute does not protect a file from deletion.
   *
   * Deleting /temp.dat if it is there:
   * @code
   * Return_t removeTemp(Volume_t *volume_) {
   *   Base_t exists = 0;
   *
   *   if (ERROR(xFileExists(volume_, (const Byte_t *) "/temp.dat", &exists))) {
   *     return ReturnError;
   *   }
   *
   *   if (exists) {
   *     return xFileUnlink(volume_, (const Byte_t *) "/temp.dat");
   *   }
   *
   *   return ReturnOK;
   * }
   * @endcode
   *
   * @param[in] volume_ A volume from xFSMount() that is still mounted.
   * @param[in] path_   The path of the file, a null-terminated string.
   *
   * @return ReturnOK if the file was deleted. ReturnError if volume_ is not a
   *         mounted volume, path_ is null or breaks the path rules, path_
   *         names nothing, the root or a directory, or ends in '/', a handle
   *         is open on the file, or a disk read or write failed. If a write
   *         fails after the entry was deleted, the file is gone but some of
   *         its clusters stay allocated.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirRemove()
   * @sa xFileRename()
   * @sa xFileClose()
   */
  Return_t xFileUnlink(Volume_t *volume_, const Byte_t *path_);


  /**
   * @brief Rename or move a file, or rename a directory
   *
   * Gives the file or directory that oldPath_ names the path newPath_. Only
   * directory entries change: the call writes a new entry in the destination
   * directory with the old entry's size, attributes and first cluster, then
   * deletes the old entry (if that fails, it removes the new entry again). No
   * data is copied, so the call takes the same time for a file of any size.
   *
   * Both paths follow the path rules in xFileOpen().
   * - oldPath_ must name an existing file or directory, not the root. A file
   *   with a handle open in any mode is refused.
   * - newPath_ is the full new path, name included, and must not exist: the
   *   call never replaces a file or directory, and renaming an entry to its
   *   own name fails. The parent directory of newPath_ must exist. To move
   *   /log.txt into the directory /old, pass "/old/log.txt", not "/old".
   * - For a file, neither path may end in '/'. A directory's paths may.
   * - A file can move to any directory. A directory can only be renamed
   *   within its own parent directory.
   *
   * Replacing /config.txt so that its old contents are deleted only once the
   * new contents are on the disk under another name:
   * @code
   * Return_t replaceConfig(Volume_t *volume_, const Byte_t *data_, Size_t size_) {
   *   File_t *file = null;
   *   Base_t exists = 0;
   *   Return_t written = ReturnError;
   *
   *   if (ERROR(xFileOpen(&file, volume_, (const Byte_t *) "/config.new",
   *                       FS_MODE_CREATE | FS_MODE_WRITE))) {
   *     return ReturnError;
   *   }
   *
   *   written = xFileWrite(file, size_, data_);
   *
   *   if (ERROR(xFileClose(file)) || ERROR(written)) {
   *     return ReturnError;
   *   }
   *
   *   if (ERROR(xFileExists(volume_, (const Byte_t *) "/config.txt", &exists)) ||
   *       (exists && ERROR(xFileUnlink(volume_, (const Byte_t *) "/config.txt")))) {
   *     return ReturnError;
   *   }
   *
   *   return xFileRename(volume_, (const Byte_t *) "/config.new",
   *                      (const Byte_t *) "/config.txt");
   * }
   * @endcode
   *
   * @param[in] volume_  A volume from xFSMount() that is still mounted.
   * @param[in] oldPath_ The path of the existing file or directory, a
   *                     null-terminated string.
   * @param[in] newPath_ The new path, a null-terminated string.
   *
   * @return ReturnOK if the entry was renamed. ReturnError if volume_ is not a
   *         mounted volume; either path is null or breaks the path rules;
   *         newPath_ names the root or anything that exists, or its parent
   *         directory is missing or is a file; oldPath_ names nothing or the
   *         root; a handle is open on the file; a file's path ends in '/'; a
   *         directory would move to another parent; or a disk read or write
   *         failed, for example because the destination directory had to
   *         grow and the volume is full.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileUnlink()
   * @sa xFileExists()
   * @sa xDirMake()
   */
  Return_t xFileRename(Volume_t *volume_, const Byte_t *oldPath_, const Byte_t *newPath_);


  /**
   * @brief Get the directory entry of a file or directory
   *
   * Allocates a DirEntry_t from the heap, fills it from the directory entry
   * that path_ names and returns it in *entry_. The caller frees it with
   * xMemFree(). The entry is a copy: changing it changes nothing on the disk.
   *
   * path_ follows the path rules in xFileOpen() and may name a file or a
   * directory. A directory's path may end in '/', a file's may not. The root
   * has no directory entry, so "/" is refused. The fields are filled as
   * follows (xDirRead() fills them the same way):
   * - name: the 8.3 name as stored on the disk, in upper case, for example
   *   "DATA.BIN": null-terminated, at most 12 characters.
   * - size: the file size in bytes, 0 for a directory.
   * - firstCluster: the first cluster of the data, 0 for an empty file.
   * - isDirectory, isReadOnly, isHidden, isSystem: nonzero if the entry has
   *   that attribute. HeliOS never sets the last three, but a disk written by
   *   another system may have them. A read-only file cannot be opened with
   *   FS_MODE_WRITE or FS_MODE_APPEND.
   *
   * @code
   * void printSize(Volume_t *volume_, const char *path_) {
   *   DirEntry_t *entry = null;
   *
   *   if (OK(xFileGetInfo(volume_, (const Byte_t *) path_, &entry))) {
   *     if (entry->isDirectory) {
   *       printf("%s is a directory\n", (const char *) entry->name);
   *     } else {
   *       printf("%s: %lu bytes\n", (const char *) entry->name,
   *              (unsigned long) entry->size);
   *     }
   *
   *     xMemFree(entry);
   *   }
   * }
   * @endcode
   *
   * @param[in]  volume_ A volume from xFSMount() that is still mounted.
   * @param[in]  path_   The path, a null-terminated string.
   * @param[out] entry_  Receives the address of the new DirEntry_t. Not
   *                     changed if the call fails.
   *
   * @return ReturnOK if *entry_ was set. ReturnError if volume_ is not a
   *         mounted volume, path_ or entry_ is null, path_ breaks the path
   *         rules, names nothing or the root, or is a file's path that ends
   *         in '/', a disk read failed, or the heap has no room for the
   *         DirEntry_t.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileExists()
   * @sa xDirRead()
   * @sa xMemFree()
   */
  Return_t xFileGetInfo(Volume_t *volume_, const Byte_t *path_, DirEntry_t **entry_);


  /**
   * @brief Open a directory to read its entries
   *
   * Allocates a Dir_t from kernel memory, positioned at the first entry of
   * the directory that path_ names, and returns it in *dir_. Read the entries
   * with xDirRead(), and release the handle with xDirClose(), not xMemFree().
   *
   * path_ follows the path rules in xFileOpen() and may name the root ("/")
   * or a directory, with or without a trailing '/'. A file or a missing path
   * is refused. Several handles can be open on one directory, each with its
   * own position.
   *
   * Listing a directory:
   * @code
   * Return_t listDirectory(Volume_t *volume_, const char *path_) {
   *   Dir_t *dir = null;
   *   DirEntry_t *entry = null;
   *
   *   if (ERROR(xDirOpen(&dir, volume_, (const Byte_t *) path_))) {
   *     return ReturnError;
   *   }
   *
   *   while (OK(xDirRead(dir, &entry))) {
   *     if (entry->isDirectory) {
   *       printf("[DIR]  %s\n", (const char *) entry->name);
   *     } else {
   *       printf("[FILE] %s (%lu bytes)\n", (const char *) entry->name,
   *              (unsigned long) entry->size);
   *     }
   *
   *     xMemFree(entry);
   *   }
   *
   *   return xDirClose(dir);
   * }
   * @endcode
   *
   * @param[out] dir_    Receives the new handle. Not changed if the call
   *                     fails.
   * @param[in]  volume_ A volume from xFSMount() that is still mounted.
   * @param[in]  path_   The path of the directory, a null-terminated string.
   *
   * @return ReturnOK if *dir_ was set. ReturnError if dir_ or path_ is null,
   *         volume_ is not a mounted volume, path_ breaks the path rules or
   *         names nothing or a file, or there is no kernel memory for the
   *         handle.
   *
   * @warning Open Dir_t handles are not tracked. xDirRemove() removes a
   * directory even while a handle has it open, and a later xDirRead() on that
   * handle reads freed clusters that new files may already use. xFSUnmount()
   * does not close Dir_t handles either: close them before unmounting, because
   * after the unmount xDirClose() is the only call a handle may be passed to.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirRead()
   * @sa xDirRewind()
   * @sa xDirClose()
   */
  Return_t xDirOpen(Dir_t **dir_, Volume_t *volume_, const Byte_t *path_);


  /**
   * @brief Close a directory handle
   *
   * Releases a handle from xDirOpen(). The handle must not be used again, not
   * even to close it a second time: once its memory is reused, a second call
   * can close another handle. Closing reads neither the disk nor the volume,
   * so it is the one call that still works on a handle whose volume was
   * unmounted. See xDirOpen() for an example.
   *
   * @param[in] dir_ A handle from xDirOpen() that is still open.
   *
   * @return ReturnOK if the handle was released. ReturnError if dir_ is null
   *         or not an open directory handle.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirOpen()
   */
  Return_t xDirClose(Dir_t *dir_);


  /**
   * @brief Read the next entry of an open directory
   *
   * Allocates a DirEntry_t from the heap, fills it from the next entry of the
   * directory (the fields are described in xFileGetInfo()), returns it in
   * *entry_ and moves the handle past that entry. The caller frees each
   * entry with xMemFree().
   *
   * Entries come in the order they are stored on the disk. Deleted entries,
   * long-file-name entries and the volume label are skipped, so a file that
   * another system gave a long name is listed under its 8.3 name. The first
   * two entries of a subdirectory are "." and ".."; the root has neither.
   *
   * After the last entry the call returns ReturnError, and goes on doing so
   * until xDirRewind(). ReturnError does not tell the end of the directory
   * from a failure.
   *
   * Adding up the sizes of the files (not the subdirectories) in a directory:
   * @code
   * Return_t directorySize(Volume_t *volume_, const char *path_,
   *                        unsigned long *total_) {
   *   Dir_t *dir = null;
   *   DirEntry_t *entry = null;
   *
   *   *total_ = 0;
   *
   *   if (ERROR(xDirOpen(&dir, volume_, (const Byte_t *) path_))) {
   *     return ReturnError;
   *   }
   *
   *   while (OK(xDirRead(dir, &entry))) {
   *     if (!entry->isDirectory) {
   *       *total_ += (unsigned long) entry->size;
   *     }
   *
   *     xMemFree(entry);
   *   }
   *
   *   return xDirClose(dir);
   * }
   * @endcode
   *
   * @param[in]  dir_   A handle from xDirOpen() that is still open.
   * @param[out] entry_ Receives the address of the new DirEntry_t. Not
   *                    changed if the call fails.
   *
   * @return ReturnOK if *entry_ was set. ReturnError at the end of the
   *         directory, or if dir_ is not an open directory handle, entry_ is
   *         null, the volume was unmounted, a disk read failed, or the heap
   *         has no room for the DirEntry_t (that entry is then skipped).
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirOpen()
   * @sa xDirRewind()
   * @sa xFileGetInfo()
   * @sa xMemFree()
   */
  Return_t xDirRead(Dir_t *dir_, DirEntry_t **entry_);


  /**
   * @brief Move a directory handle back to the first entry
   *
   * The next xDirRead() on dir_ returns the first entry of the directory
   * again, also after the end was reached. Entries created or deleted since
   * the handle was opened are seen. The call does not read the disk.
   *
   * Counting the entries of an open directory, then listing them:
   * @code
   * void countThenList(Dir_t *dir_) {
   *   DirEntry_t *entry = null;
   *   unsigned long count = 0;
   *
   *   while (OK(xDirRead(dir_, &entry))) {
   *     count++;
   *     xMemFree(entry);
   *   }
   *
   *   printf("%lu entries:\n", count);
   *
   *   if (OK(xDirRewind(dir_))) {
   *     while (OK(xDirRead(dir_, &entry))) {
   *       printf("  %s\n", (const char *) entry->name);
   *       xMemFree(entry);
   *     }
   *   }
   * }
   * @endcode
   *
   * @param[in] dir_ A handle from xDirOpen() that is still open.
   *
   * @return ReturnOK if the handle was moved back. ReturnError if dir_ is
   *         null or not an open directory handle.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirRead()
   * @sa xDirOpen()
   */
  Return_t xDirRewind(Dir_t *dir_);


  /**
   * @brief Create a directory
   *
   * Creates an empty directory at path_: allocates a cluster for it, writes
   * its "." and ".." entries, and adds its entry to the parent directory,
   * which takes one more cluster if it is full.
   *
   * path_ follows the path rules in xFileOpen() and names the new directory;
   * it may end in '/'. The parent directory must already exist: xDirMake()
   * creates one level at a time. The root, and a name that already exists as
   * a file or a directory, are refused.
   *
   * Creating /logs unless it exists, then the empty file /logs/boot.txt in
   * it:
   * @code
   * Return_t createLog(Volume_t *volume_) {
   *   DirEntry_t *entry = null;
   *   File_t *file = null;
   *
   *   if (OK(xFileGetInfo(volume_, (const Byte_t *) "/logs", &entry))) {
   *     xMemFree(entry);
   *   } else if (ERROR(xDirMake(volume_, (const Byte_t *) "/logs"))) {
   *     return ReturnError;
   *   }
   *
   *   if (ERROR(xFileOpen(&file, volume_, (const Byte_t *) "/logs/boot.txt",
   *                       FS_MODE_CREATE | FS_MODE_WRITE))) {
   *     return ReturnError;
   *   }
   *
   *   return xFileClose(file);
   * }
   * @endcode
   *
   * @param[in] volume_ A volume from xFSMount() that is still mounted.
   * @param[in] path_   The path of the new directory, a null-terminated
   *                    string.
   *
   * @return ReturnOK if the directory was created. ReturnError if volume_ is
   *         not a mounted volume, path_ is null or breaks the path rules,
   *         path_ names the root or an existing file or directory, its parent
   *         directory is missing or is a file, the volume has no free
   *         cluster, or a disk read or write failed.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirRemove()
   * @sa xDirOpen()
   */
  Return_t xDirMake(Volume_t *volume_, const Byte_t *path_);


  /**
   * @brief Delete an empty directory
   *
   * Deletes the directory that path_ names: removes its entry from the
   * parent directory and frees its clusters. The directory must be empty,
   * holding nothing but its "." and ".." entries.
   *
   * path_ follows the path rules in xFileOpen() and must name a directory; it
   * may end in '/'. The root, files (delete those with xFileUnlink()) and
   * missing paths are refused.
   *
   * Deleting every file in /tmp, then /tmp itself (which fails if /tmp holds
   * a subdirectory):
   * @code
   * Return_t removeTmp(Volume_t *volume_) {
   *   Dir_t *dir = null;
   *   DirEntry_t *entry = null;
   *   char path[18];
   *   Return_t result = ReturnOK;
   *
   *   if (ERROR(xDirOpen(&dir, volume_, (const Byte_t *) "/tmp"))) {
   *     return ReturnError;
   *   }
   *
   *   while (OK(xDirRead(dir, &entry))) {
   *     if (!entry->isDirectory) {
   *       strcpy(path, "/tmp/");
   *       strcat(path, (const char *) entry->name);
   *
   *       if (ERROR(xFileUnlink(volume_, (const Byte_t *) path))) {
   *         result = ReturnError;
   *       }
   *     }
   *
   *     xMemFree(entry);
   *   }
   *
   *   if (ERROR(xDirClose(dir)) || ERROR(result)) {
   *     return ReturnError;
   *   }
   *
   *   return xDirRemove(volume_, (const Byte_t *) "/tmp");
   * }
   * @endcode
   *
   * @param[in] volume_ A volume from xFSMount() that is still mounted.
   * @param[in] path_   The path of the directory, a null-terminated string.
   *
   * @return ReturnOK if the directory was deleted. ReturnError if volume_ is
   *         not a mounted volume, path_ is null or breaks the path rules,
   *         path_ names nothing, the root or a file, the directory is not
   *         empty, or a disk read or write failed.
   *
   * @warning Open Dir_t handles are not tracked, so the directory is deleted
   * even while a Dir_t has it open. Close such handles first: reading one
   * afterwards reads freed clusters that new files may already use.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirMake()
   * @sa xFileUnlink()
   */
  Return_t xDirRemove(Volume_t *volume_, const Byte_t *path_);


  #if defined(CONFIG_ENABLE_CONSOLE)


    /**
     * @brief Initialize or reset the console
     *
     * Puts the console in its starting state:
     * - typed-character echo is on if CONFIG_CONSOLE_ECHO_ENABLED is defined
     *   (it is by default), off otherwise;
     * - a partly typed line is discarded;
     * - the working directory is "/";
     * - the volume the console mounted, if any, is unmounted with
     *   xFSUnmount();
     * - the console counts its character device as disconnected, so the next
     *   time vConsoleTask() runs and finds the device running, it prints the
     *   banner, mounts the filesystem again and prints the prompt.
     *
     * An application does not have to call it. When xTaskStartScheduler()
     * starts the scheduler for the first time (at least one task exists and
     * it was not called from a task), it calls xConsoleInit() and then creates
     * a task named "Console" that runs vConsoleTask(), in the mode set by
     * CONFIG_CONSOLE_TASK_MODE. Later starts create no further console task;
     * only if creating the task failed does the next start try again.
     *
     * Calling it while the console runs resets the console as listed above.
     *
     * The console and the application cannot both have the volume mounted,
     * because xFSMount() refuses a block device that is already mounted:
     * whichever mounts it first keeps it. If the application mounts it before
     * starting the scheduler, the console prints "Warning: Filesystem not
     * available." when it connects, and its filesystem commands report
     * "Error: No filesystem mounted.". Once the console has the volume, an
     * application takes it by calling xConsoleInit() and then xFSMount() in
     * the same task run:
     * @code
     * Volume_t *takeVolume(void) {
     *   Volume_t *volume = null;
     *
     *   if (OK(xConsoleInit()) && OK(xFSMount(&volume))) {
     *     return volume;
     *   }
     *
     *   return null;
     * }
     * @endcode
     *
     * @return ReturnOK. The call cannot fail.
     *
     * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM. HeliOS.h declares it only when
     * CONFIG_ENABLE_CONSOLE is defined.
     *
     * @sa vConsoleTask()
     * @sa xTaskStartScheduler()
     * @sa CONFIG_ENABLE_CONSOLE
     * @sa CONFIG_CONSOLE_TASK_MODE
     */
    Return_t xConsoleInit(void);


    /**
     * @brief The console task's callback
     *
     * The callback of the task named "Console" that xTaskStartScheduler()
     * creates (see xConsoleInit()). It does not use its arguments. An
     * application does not call it or create a task for it. The console task
     * is an ordinary task: it counts in xTaskGetNumberOfTasks(), and each
     * command runs to completion within one run of the task, so a long
     * command such as cat of a large file holds up every other task.
     *
     * @par Character device
     * The console talks through the device with UID CONFIG_CHAR_DEVICE_UID
     * (default 0x2000, CHARDEV0 in drivers/char). It calls the device's driver
     * directly and sends it a CHAR_CMD_SET_PARAMS request before each read and
     * write, so the device must be CHARDEV0 or a driver that accepts the same
     * requests. Before starting the scheduler, register and initialize the I/O
     * device that CHARDEV0 sends its bytes through (for example USART_TX,
     * 0x0200) and CHARDEV0 itself, then configure CHARDEV0 with a
     * CHAR_CMD_CONFIG request through xDeviceConfigDevice() that names that
     * I/O device and sets the protocol CHAR_PROTOCOL_RAW (CHARDEV0 refuses to
     * read or write with any other). CHARDEV0 is in DeviceStateRunning from
     * registration on, so the console connects the first time its task runs;
     * if the device is not configured by then, the banner and the first prompt
     * are lost. For the filesystem commands, also set up the block device as
     * shown in xFSMount().
     *
     * @par Connecting
     * Each time it runs, the task looks for the device in DeviceStateRunning.
     * - If the device is missing or not running, the task does nothing else.
     *   If the console was connected, it disconnects: it discards a partly
     *   typed line and unmounts its volume. The working directory and the echo
     *   setting are kept.
     * - If the device is running and the console was not connected (the first
     *   run, after xConsoleInit(), or after the device stopped running), the
     *   console connects: it prints the banner (the HeliOS logo, "HeliOS
     *   Embedded Operating System", the version OS_VERSION_STRING, and the
     *   copyright and license lines), mounts the filesystem with xFSMount(),
     *   prints "Filesystem mounted successfully." or "Warning: Filesystem not
     *   available.", and prints the prompt CONFIG_CONSOLE_PROMPT (default
     *   "$ "). A failed mount is not retried until the console connects again.
     *
     * @par Input
     * Each run reads at most one character (see CONFIG_CONSOLE_TIMER_PERIOD_MS
     * for what that means for typing speed).
     * - A printable character (0x20 to 0x7E) is added to the line and, if echo
     *   is on, echoed. Characters beyond CONFIG_CONSOLE_MAX_COMMAND_LENGTH
     *   (default 80) are ignored.
     * - Backspace (0x08) or DEL (0x7F) removes the last character and, if echo
     *   is on, prints backspace, space, backspace.
     * - CR or LF ends the line; CR followed by LF ends only one. The console
     *   prints CR LF, runs the line if it is not empty, and prints the prompt.
     * - Every other byte is ignored.
     *
     * @par Commands
     * The first word of a line is the command name, matched exactly and case
     * sensitively. The rest of the line, after the spaces that follow the
     * name, is its argument. An unknown name prints "Unknown command: " with
     * the name and a hint to type help. A command that fails prints a line that
     * starts with "Error: ". Numbers are printed in hexadecimal with a 0x
     * prefix.
     * - help: lists the commands, each with a short description.
     * - version: prints the OS name, OS_VERSION_STRING, copyright and license.
     * - tasks: prints one line per task with its id, its state (Running,
     *   Suspended or Waiting) and its total run time, from
     *   xTaskGetAllTaskInfo().
     * - mem: prints the heap's available space, number of free blocks, and
     *   largest and smallest free block, from xMemGetHeapStats().
     * - clear: sends the ANSI sequence ESC[2J ESC[H, which clears the screen.
     * - echo [text]: prints text. Without an argument it turns the echo of
     *   typed characters off or on.
     * - pwd: prints the working directory.
     * - cd [dir]: makes dir the working directory if it is a directory.
     *   Without an argument it goes to "/".
     * - ls [dir]: lists dir, or without an argument the working directory, one
     *   entry per line as "[DIR]  NAME" or "[FILE] NAME (size bytes)",
     *   including the "." and ".." of a subdirectory.
     * - cat file: prints the file, with each LF sent as CR LF.
     * - mv old new: renames or moves with xFileRename().
     * - rm file: deletes a file with xFileUnlink(). No command deletes a
     *   directory.
     * - mkdir dir: creates a directory with xDirMake().
     *
     * @par Paths
     * The filesystem commands use the volume the console mounted, and without
     * one they print "Error: No filesystem mounted.". A path that starts with
     * '/' is absolute; any other path is appended to the working directory.
     * The commands then resolve "." and ".." components (".." at the root
     * stays at the root) and drop empty ones. The result must follow the path
     * rules in xFileOpen(), so names are 8.3 names, matched without regard to
     * case. ls
     * shows names as stored, in upper case; pwd shows the working directory as
     * it was typed.
     *
     * Starting the console on CHARDEV0 over USART_TX, next to an application
     * task:
     * @code
     * void blinkTask(Task_t *task_, TaskParm_t *parm_) {
     *   (void) task_;
     *   (void) parm_;
     *   toggleLed();
     * }
     *
     * void USART2_IRQHandler(void) {
     *   USART_TX_IRQHandler();
     * }
     *
     * int main(void) {
     *   Task_t *blink = null;
     *   USARTSTMInitConfig_t serial;
     *   Size_t serialSize = sizeof(serial);
     *   CharDeviceConfig_t config;
     *   Size_t size = sizeof(config);
     *
     *   serial.command = USART_CMD_INIT;
     *   serial.usartInstance = USART2;
     *   serial.irqNumber = USART2_IRQn;
     *   serial.baudRate = 115200u;
     *   serial.dataBits = CHAR_IO_DATA_BITS_8;
     *   serial.parity = CHAR_IO_PARITY_NONE;
     *   serial.stopBits = CHAR_IO_STOP_BITS_1;
     *
     *   config.command = CHAR_CMD_CONFIG;
     *   config.ioDriverUID = 0x0200u;
     *   config.protocol = CHAR_PROTOCOL_RAW;
     *   config.lineMode = CHAR_LINE_RAW;
     *   config.baudRate = 115200u;
     *   config.rxBufferSize = 0x0u;
     *   config.txBufferSize = 0x0u;
     *
     *   if (OK(xSystemInit()) &&
     *       OK(xDeviceRegisterDevice(USART_TX_self_register)) &&
     *       OK(xDeviceInitDevice(0x0200u)) &&
     *       OK(xDeviceConfigDevice(0x0200u, &serialSize, (Addr_t *) &serial)) &&
     *       OK(xDeviceRegisterDevice(CHARDEV0_self_register)) &&
     *       OK(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID)) &&
     *       OK(xDeviceConfigDevice(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) &config)) &&
     *       OK(xTaskCreate(&blink, (const Byte_t *) "Blink", blinkTask, null)) &&
     *       OK(xTaskWait(blink)) && OK(xTaskChangePeriod(blink, 500))) {
     *     xTaskStartScheduler();
     *   }
     *
     *   xSystemHalt();
     *
     *   return 0;
     * }
     * @endcode
     *
     * @param[in] task_ Not used.
     * @param[in] parm_ Not used.
     *
     * @note The filesystem commands build their paths on the console task's
     * stack, in buffers of CONFIG_FS_MAX_PATH_LENGTH bytes: two for mv, one
     * for the others.
     *
     * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM. HeliOS.h declares it only when
     * CONFIG_ENABLE_CONSOLE is defined.
     *
     * @sa xConsoleInit()
     * @sa CONFIG_CHAR_DEVICE_UID
     * @sa CONFIG_CONSOLE_TASK_MODE
     * @sa CONFIG_CONSOLE_MAX_COMMAND_LENGTH
     * @sa CONFIG_CONSOLE_PROMPT
     */
    void vConsoleTask(Task_t *task_, TaskParm_t *parm_);


  #endif /* if defined(CONFIG_ENABLE_CONSOLE) */

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */

#endif /* ifndef HELIOS_H_ */