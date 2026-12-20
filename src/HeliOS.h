/*UNCRUSTIFY-OFF*/
/**
 * @file HeliOS.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Public API header for HeliOS embedded operating system applications
 *
 * HeliOS.h is the only header an application includes. It declares every
 * type and system call (syscall) of the HeliOS public API. The introduction
 * of the developer's guide (@ref index) gives an overview, and the guide
 * describes the syscalls by subsystem.
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef HELIOS_H_
  #define HELIOS_H_

  #include "posix.h"

  #include <stdint.h>

  #include "config.h"
  #include "defines.h"

  /**
   * @mainpage HeliOS Developer's Guide
   *
   * HeliOS is an embedded operating system for small microcontrollers. It
   * runs tasks co-operatively or when an event occurs, and its services are
   * system calls (syscalls) declared in HeliOS.h, the only header an
   * application includes.
   *
   * @section intro_subsystems Subsystems
   * Each subsystem has a chapter of its own:
   * - @ref system "System": initialise and halt HeliOS, and get information
   *   about it.
   * - @ref tasks "Tasks and the scheduler": create tasks and schedule them
   *   co-operatively or when an event occurs.
   * - @ref memory "Memory": a zero-initialised heap with block integrity
   *   checks, separate from the kernel's own memory region.
   * - @ref queues "Message queues": pass short messages between tasks, first
   *   in, first out.
   * - @ref streams "Stream buffers": pass a stream of bytes between tasks.
   * - @ref timers "Timers": software timers that tasks poll for expiry.
   * - @ref devices "Devices": a common interface to device drivers.
   * - @ref filesystem "Filesystem": FAT32 files and directories on a block
   *   device.
   * - @ref console "Console": a UNIX-like command line for system diagnostics
   *   and the filesystem.
   * - @ref types "Basic types": the integer, pointer and result types of the
   *   syscalls.
   *
   * The settings in config.h decide how HeliOS is built. The device,
   * filesystem and console subsystems are built only when
   * CONFIG_ENABLE_IO_SUBSYSTEM is defined, and the console only when
   * CONFIG_ENABLE_CONSOLE is defined as well.
   *
   * @section intro_conventions Conventions
   * Every syscall is named x, then its subsystem, then what it does:
   * xTaskCreate(), xMemAlloc(), xQueueSend() and so on. Every syscall returns
   * a Return_t, ReturnOK or ReturnError, which the macros OK() and ERROR()
   * test. A syscall that returns memory, such as a statistics structure or a
   * copy of a queue message, allocates it from the heap, and the caller frees
   * it with xMemFree(). Kernel objects such as tasks and queues are freed with
   * their own delete syscall instead (see @ref memory).
   *
   * @section intro_structure Program structure
   * An application calls xSystemInit() first, creates its tasks and sets their
   * states, then calls xTaskStartScheduler(), which runs the tasks and
   * normally never returns:
   * @code
   * void blinkTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *   toggleLed();
   * }
   *
   * int main(void) {
   *   Task_t *blink = null;
   *
   *   if (OK(xSystemInit()) &&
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
   * An Arduino sketch does the same in setup(). As xTaskStartScheduler() does
   * not return, loop() is never reached, and the tasks do its work. The
   * sketches in examples/ are complete applications.
   * @code
   * #include <HeliOS.h>
   *
   * static int ledState = LOW;
   *
   * void blinkTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *   ledState = (LOW == ledState) ? HIGH : LOW;
   *   digitalWrite(LED_BUILTIN, ledState);
   * }
   *
   * void setup() {
   *   Task_t *blink = null;
   *
   *   pinMode(LED_BUILTIN, OUTPUT);
   *
   *   if (OK(xSystemInit()) &&
   *       OK(xTaskCreate(&blink, (const Byte_t *) "Blink", blinkTask, null)) &&
   *       OK(xTaskWait(blink)) && OK(xTaskChangePeriod(blink, 500))) {
   *     xTaskStartScheduler();
   *   }
   *
   *   xSystemHalt();
   * }
   *
   * void loop() {
   *   // Never reached: the scheduler runs the tasks instead.
   * }
   * @endcode
   *
   * A task is a function that does a little work and returns. HeliOS never
   * preempts a task, so a task that loops forever or waits in delay() keeps
   * every other task from running.
   *
   * @section intro_interrupts Interrupt handlers
   * Do not call syscalls from an interrupt handler. Apart from the memory
   * allocator (see @ref memory), the syscalls do not disable interrupts while
   * they change the kernel's data, so a handler that calls one can interrupt
   * a task in the middle of changing the same data and corrupt it. Instead,
   * have the handler record the event in a volatile variable, and have a task
   * check the variable each time it runs; a waiting task with a short period
   * (see xTaskWait()) checks it often and otherwise takes no time. A Byte_t is
   * one byte, so no processor can interrupt a read or write of one half-way:
   * @code
   * static volatile Byte_t pressed = 0x0u;
   *
   * void buttonInterrupt(void) {
   *   pressed = 0x1u;
   * }
   *
   * void buttonTask(Task_t *task_, TaskParm_t *parm_) {
   *   (void) task_;
   *   (void) parm_;
   *
   *   if (0x0u != pressed) {
   *     pressed = 0x0u;
   *     handlePress();
   *   }
   * }
   * @endcode
   *
   * A press that arrives while handlePress() runs is handled on the next run,
   * and several presses between two runs are handled once. The interrupt
   * routines some drivers provide, such as USART_TX_IRQHandler(), are not
   * syscalls: call them from the handler as the driver's documentation says.
   */


  /**
   * @defgroup system System
   * @brief Initialise and halt HeliOS, report failed assertions and get
   * information about the system
   */


  /**
   * @defgroup tasks Tasks and the scheduler
   * @brief Create tasks, decide when they run, notify them and run the
   * scheduler
   */


  /**
   * @defgroup memory Memory
   * @brief Allocate and free heap memory, and inspect both memory regions
   */


  /**
   * @defgroup queues Message queues
   * @brief Pass short messages between tasks, first in, first out
   */


  /**
   * @defgroup streams Stream buffers
   * @brief Pass a stream of bytes between tasks
   */


  /**
   * @defgroup timers Timers
   * @brief Software timers that tasks poll for expiry
   */


  /**
   * @defgroup devices Devices
   * @brief Register, initialise, configure and use device drivers
   */


  /**
   * @defgroup filesystem Filesystem
   * @brief FAT32 volumes, files and directories on a block device
   */


  /**
   * @defgroup console Console
   * @brief A UNIX-like command line on a character device
   */


  /**
   * @defgroup types Basic types
   * @brief The integer, pointer and result types of the syscalls
   *
   * The syscalls use these types rather than the plain C types. Byte_t,
   * HalfWord_t and Word_t are 8, 16 and 32 bits wide on every port, and so is
   * Ticks_t (32 bits). Size_t is the C library's size_t, and Return_t holds
   * ReturnOK or ReturnError.
   */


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
   * @ingroup tasks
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
     * @ingroup tasks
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
     * @ingroup tasks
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
     * @ingroup types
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
     * @ingroup tasks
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
     * @ingroup types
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
     * @ingroup types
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
     * @ingroup types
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
     * @ingroup types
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
     * @ingroup types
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
     * @ingroup types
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
     * @ingroup types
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
     * A valid task handle is one returned by xTaskCreate() and not yet passed
     * to xTaskDelete(). Every task syscall checks its handle: null, a handle of
     * another kind (for example a queue or timer) or a pointer to any other
     * memory is rejected with ReturnError, and nothing is changed. So is the
     * handle of a deleted task, until the kernel reuses its memory: a task
     * created later can be given the same address, and the old handle then
     * refers to the new task. Set a handle to null when its task is deleted,
     * and never use it again.
     *
     * @sa xTaskCreate()
     * @sa xTaskDelete()
     *
     * @ingroup tasks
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
     * A valid timer handle, a live timer, is one returned by xTimerCreate()
     * and not yet passed to xTimerDelete(). Every timer syscall checks its
     * handle: null, a handle of another kind (for example a queue or task) or
     * a pointer to any other memory is rejected with ReturnError, and nothing
     * is changed. So is the handle of a deleted timer, until the kernel reuses
     * its memory: a timer created later can be given the same address, and
     * the old handle then refers to the new timer. Set a handle to null when
     * its timer is deleted, and never use it again.
     *
     * @sa xTimerCreate()
     * @sa xTimerDelete()
     *
     * @ingroup timers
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
     * A valid queue handle is one returned by xQueueCreate() and not yet passed
     * to xQueueDelete(). Every queue syscall checks its handle: null, a handle
     * of another kind (for example a stream buffer, timer or task) or a pointer
     * to any other memory is rejected with ReturnError, and nothing is changed.
     * So is the handle of a deleted queue, until the kernel reuses its memory:
     * a queue created later can be given the same address, and the old handle
     * then refers to the new queue. Set a handle to null when its queue is
     * deleted, and never use it again.
     *
     * @sa xQueueCreate()
     * @sa xQueueDelete()
     *
     * @ingroup queues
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
     * A valid stream handle is one returned by xStreamCreate() and not yet
     * passed to xStreamDelete(). Every stream syscall checks its handle: null,
     * a handle of another kind (for example a queue, timer or task) or a
     * pointer to any other memory is rejected with ReturnError, and nothing is
     * changed. So is the handle of a deleted stream buffer, until the kernel
     * reuses its memory: a stream buffer created later can be given the same
     * address, and the old handle then refers to the new one. Set a handle to
     * null when its stream buffer is deleted, and never use it again.
     *
     * @sa xStreamCreate()
     * @sa xStreamDelete()
     *
     * @ingroup streams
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
     * Every filesystem syscall checks the handles it is given before it uses
     * them. A Volume_t must point to a block of kernel memory in use that
     * holds a volume still mounted. A File_t or Dir_t must point to a block of
     * kernel memory in use that holds an open file or directory handle, and
     * the volume it was opened on must still be mounted. Volume_t, File_t and
     * Dir_t are all void, so the compiler does not tell them apart, but each
     * handle carries its type: a handle of one type passed where another is
     * expected, a pointer to any other memory, or a released handle whose
     * memory now holds a handle of another type or another kernel object is
     * rejected with ReturnError, and nothing is changed.
     *
     * One case cannot be detected, as with Task_t and Queue_t: after a handle
     * is released, a new handle of the same type can be allocated at the same
     * address, and the old pointer then refers to the new handle. A Volume_t
     * from xFSMount() after xFSUnmount() often has the address the old one
     * had. Set a handle to null when it is released, and never pass it to a
     * syscall again.
     *
     * @sa xFSMount()
     * @sa xFSUnmount()
     * @sa File_t
     * @sa Dir_t
     *
     * @ingroup filesystem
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
     * and never reads or writes what it points to. xFSUnmount() also releases
     * the File_t handles open on the volume.
     *
     * Every file syscall checks its handle as Volume_t describes: a File_t
     * that was closed, one that xFSUnmount() released with its volume, and one
     * whose memory now holds another kind of object are rejected with
     * ReturnError. As with Task_t and Queue_t, a released File_t whose
     * address a later xFileOpen() reused refers to the new file.
     *
     * @sa xFileOpen()
     * @sa xFileClose()
     * @sa Volume_t
     *
     * @ingroup filesystem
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
     * syscalls and never reads or writes what it points to. xFSUnmount() also
     * releases the Dir_t handles open on the volume.
     *
     * Every directory syscall checks its handle as Volume_t describes: a Dir_t
     * that was closed, one that xFSUnmount() released with its volume, and one
     * whose memory now holds another kind of object are rejected with
     * ReturnError. As with Task_t and Queue_t, a released Dir_t whose
     * address a later xDirOpen() reused refers to the new handle.
     *
     * @sa xDirOpen()
     * @sa xDirClose()
     * @sa Volume_t
     *
     * @ingroup filesystem
     */
    typedef VOID_TYPE Dir_t;
  #endif /* ifndef DIR_T_ */


  #ifndef DIRENTRY_T_
    /** @cond INCLUDE_GUARD */
    #define DIRENTRY_T_
    /** @endcond */


    /**
     * @brief Data structure for a directory entry
     *
     * xDirRead() and xFileGetInfo() return the directory entry of a file or
     * directory in a DirEntry_t that they allocate from the heap. The caller
     * frees it with xMemFree(). It is a copy of the entry as it was on the
     * disk when the call read it, and does not change afterwards.
     *
     * The truth fields are nonzero for true and zero for false; test them with
     * if(entry->isDirectory), never with == true (see Base_t).
     *
     * @sa xDirRead()
     * @sa xFileGetInfo()
     *
     * @ingroup filesystem
     */
    typedef struct DirEntry_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The entry's 8.3 name as a NUL-terminated string: the base name of up
       * to 8 characters, then, if the name has an extension, a '.' and the
       * extension of up to 3 characters, without the padding spaces FAT
       * stores. At most 12 characters are used and the rest of the array is
       * zero. HeliOS stores names in uppercase (see xFileOpen()). For a
       * subdirectory, xDirRead() also returns the entries "." and "..". */
      Byte_t name[256];
      /** The size of the file in bytes, as stored in the directory entry. Zero
       * for a directory. While a handle is writing the file, the size does not
       * include writes that xFileSync() or xFileClose() has not yet
       * committed. */
      Word_t size;
      /** The first cluster of the file's or directory's data. Zero for an
       * empty file, and for the ".." entry of a directory in the root
       * directory. For information only: no syscall takes a cluster
       * number. */
      Word_t firstCluster;
      /** Nonzero if the entry is a directory (FAT attribute 0x10). */
      Base_t isDirectory;
      /** Nonzero if the entry has the read-only attribute (0x01). xFileOpen()
       * refuses to open such a file with FS_MODE_WRITE or FS_MODE_APPEND.
       * HeliOS never sets this attribute. */
      Base_t isReadOnly;
      /** Nonzero if the entry has the hidden attribute (0x02). HeliOS never
       * sets it, and xDirRead() lists hidden entries too. */
      Base_t isHidden;
      /** Nonzero if the entry has the system attribute (0x04). HeliOS never
       * sets it and otherwise ignores it. */
      Base_t isSystem;
    } DirEntry_t;
  #endif /* ifndef DIRENTRY_T_ */


  #ifndef VOLUMEINFO_T_
    /** @cond INCLUDE_GUARD */
    #define VOLUMEINFO_T_
    /** @endcond */


    /**
     * @brief Data structure for volume information
     *
     * xFSGetVolumeInfo() returns the geometry and free space of a mounted
     * volume in a VolumeInfo_t that it allocates from the heap. The caller
     * frees it with xMemFree(). The values are those at the time of the call.
     *
     * @sa xFSGetVolumeInfo()
     * @sa CONFIG_FS_VOL_INFO_CLUSTER_LIMIT
     *
     * @ingroup filesystem
     */
    typedef struct VolumeInfo_s {
      /** Set by the kernel to mark the structure as valid. Applications should
       * not use it. */
      Base_t valid;
      /** The number of data clusters on the volume, the root directory's
       * included: the sectors after the reserved sectors and the FATs,
       * divided by sectorsPerCluster. 188 on a volume formatted with the
       * default settings (see xFSFormat()). */
      Word_t totalClusters;
      /** The number of free clusters among the first
       * CONFIG_FS_VOL_INFO_CLUSTER_LIMIT (default 4096) data clusters. On a
       * volume with more clusters than that, the others are not counted, so
       * the value is too low. */
      Word_t freeClusters;
      /** totalClusters multiplied by bytesPerCluster, or 0xFFFFFFFF if the
       * product does not fit a Word_t: on a volume of 4 GiB or more, the value
       * stops at 0xFFFFFFFF instead of wrapping around. totalClusters and
       * bytesPerCluster are exact on any volume, so compute a larger size from
       * them (see xFSGetVolumeInfo()). */
      Word_t totalBytes;
      /** freeClusters multiplied by bytesPerCluster, or 0xFFFFFFFF if the
       * product does not fit a Word_t, like totalBytes. */
      Word_t freeBytes;
      /** The sector size in bytes, from the volume's boot sector: a power of
       * two from 512 to 4096. On a volume formatted by xFSFormat() it is
       * CONFIG_FS_FORMAT_BYTES_PER_SECTOR (default 512). */
      HalfWord_t bytesPerSector;
      /** The number of sectors per cluster, from the boot sector: a power of
       * two. On a volume formatted by xFSFormat() it is
       * CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER (default 8). */
      Byte_t sectorsPerCluster;
      /** The cluster size in bytes: bytesPerSector multiplied by
       * sectorsPerCluster (4096 with the default settings). */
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
     * @ingroup tasks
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
     * @ingroup tasks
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
     * @ingroup memory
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
     * @ingroup tasks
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
     * @ingroup queues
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
     * @ingroup system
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
   * @addtogroup devices
   *
   * A device driver gives a piece of hardware, or another driver, a common
   * interface. Each device has a 16-bit unique ID (UID), which the device
   * syscalls take as their first argument. An application registers a driver
   * with xDeviceRegisterDevice(), initializes the device with
   * xDeviceInitDevice(), configures it with xDeviceConfigDevice() if the
   * driver needs that, and then moves data with xDeviceWrite(),
   * xDeviceRead(), xDeviceSimpleWrite() and xDeviceSimpleRead().
   * xDeviceIsAvailable() tells whether a device can do I/O yet.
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
   * A driver may change its device's state, mode and available fields at any
   * time, for example in a callback. The four I/O syscalls refuse a device
   * that is not in DeviceStateRunning or whose mode does not allow the
   * transfer, and xDeviceIsAvailable() returns the available field. The kernel
   * never changes these fields after registration. Every driver should set
   * the available field once its device can do I/O (for example at the end
   * of init(), or when a configuration request succeeds) and clear it when it
   * no longer can, and say in its documentation when that is. A driver that
   * does I/O through another device should check that device with
   * xDeviceIsAvailable() before it marks itself available.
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
   * A failed callback must not leave a buffer allocated. Whatever it did to
   * the size, the syscall leaves the caller's size unchanged when the
   * callback fails.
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
   * @{
   */


  /**
   * @brief Register a device driver with HeliOS
   *
   * Calls the driver's self-register function once. That function adds one or
   * more devices to the kernel's device list by calling `__RegisterDevice__()`
   * (see Writing a driver in @ref devices). Each device is identified by a
   * 16-bit unique ID (UID), which the other device syscalls take as their
   * first argument. Registration calls none of the driver's callbacks, so
   * call xDeviceInitDevice() next.
   *
   * Registering and initializing the device MYDEV (UID 0x3000), whose
   * self-register function is shown in @ref devices, at startup:
   * @code
   * int main(void) {
   *   if (OK(xSystemInit()) &&
   *       OK(xDeviceRegisterDevice(MYDEV_self_register)) &&
   *       OK(xDeviceInitDevice(0x3000u))) {
   *     startApplication();
   *   }
   *
   *   xSystemHalt();
   *
   *   return 0;
   * }
   * @endcode
   *
   * A device that does its I/O through another device, such as CHARDEV0 or
   * BLOCKDEV, also needs a configuration request (xDeviceConfigDevice()) that
   * names that device before it is available. @ref console shows a complete
   * startup with CHARDEV0, and @ref filesystem one with BLOCKDEV.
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
  Return_t xDeviceRegisterDevice(Return_t (*device_self_register_)(void));


  /**
   * @brief Query a device's availability flag
   *
   * Returns the available field of the device with UID uid_. The kernel sets
   * the field to zero when the device is registered and never changes it;
   * only the device's driver does. A driver sets it once the device can do
   * I/O and clears it when it no longer can; when that is (after
   * initialization, after a configuration request, after a link comes up) is
   * up to the driver's author. It does not mean that data is waiting: a read
   * from an available device can still return no data. The drivers shipped
   * in drivers/ set it as follows:
   * - RAMDISK0: set by xDeviceInitDevice(). Before that it refuses I/O.
   * - BLOCKDEV: set when it accepts a BLOCK_CMD_CONFIG request, cleared by
   *   xDeviceInitDevice(). The request is refused unless the device it names
   *   is itself available.
   * - CHARDEV0: set when it accepts a CHAR_CMD_CONFIG request, cleared by
   *   xDeviceInitDevice(). The request is refused unless the device it names
   *   is itself available.
   * - USART_TX: set when it accepts a USART_CMD_INIT request, cleared by
   *   xDeviceInitDevice() and by a USART_CMD_INIT the HAL fails.
   *
   * The console prints nothing until CHARDEV0 is available, so a banner is
   * not lost when CHARDEV0 is configured after the scheduler starts.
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
   *                      reports as written. Unchanged if the call fails.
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
   *                      which may be zero. Unchanged if the call fails.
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
   * UID 0x0200, USART_TX in drivers/usart_stm32). A buffer size of zero asks
   * for CHARDEV0's default size (CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE and
   * CONFIG_CHAR_DEFAULT_TX_BUFFER_SIZE), and CHARDEV0 answers with the sizes
   * it chose. CharDeviceConfig_t and the CHAR_* constants are defined in
   * drivers/char/char_driver.h, not in HeliOS.h:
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
   *                        value, the call fails. Unchanged if the call
   *                        fails.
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


  /** @} */


  /**
   * @addtogroup memory
   *
   * HeliOS has two memory regions of CONFIG_MEMORY_REGION_SIZE bytes each
   * (default 512), set aside as static arrays when the program is built:
   * - the heap, from which xMemAlloc() allocates memory for the application,
   *   and from which syscalls allocate the results they return, such as the
   *   structures from xTaskGetTaskInfo() and xMemGetHeapStats() and the
   *   message copies from xQueueReceive();
   * - the kernel memory region, which holds tasks, queues and their messages,
   *   timers, stream buffers and, with CONFIG_ENABLE_IO_SUBSYSTEM, devices,
   *   filesystem handles and the buffers of device and filesystem operations.
   *   An application uses it only through the syscalls that create and delete
   *   those objects.
   *
   * Memory from xMemAlloc(), and memory a syscall returned, is freed with
   * xMemFree(). Kernel objects are freed with their own delete syscall, such
   * as xTaskDelete() or xQueueDelete(), never with xMemFree(). Both regions
   * check the header of each block, and a region that finds a corrupt header
   * stops allocating (see xMemAlloc()).
   *
   * @par Choosing the region size
   * The default of 512 bytes per region fits an Arduino Uno. It is enough for
   * a few tasks, queues and timers (on an AVR a task takes about 72 bytes of
   * kernel memory) but not for the filesystem (see Memory in
   * @ref filesystem). To find what an application needs, run it through its
   * busiest work and read minimumEverFreeBytesRemaining from
   * xMemGetKernelStats() and xMemGetHeapStats(): it is the least free memory
   * the region has had. CONFIG_MEMORY_REGION_SIZE sets the size of both
   * regions, so size it for the one that needs more.
   *
   * @par Interrupts
   * The allocator disables interrupts while it changes a region, so that an
   * allocation or a free is not interrupted half-way, and then restores the
   * interrupt state it found: a syscall made with interrupts disabled returns
   * with them still disabled. That holds for xMemAlloc() and xMemFree() and
   * for every syscall that allocates or frees memory in either region, such as
   * xTaskCreate() and xQueueSend(), on AVR, on Arm (the Arduino cores and the
   * CMSIS Cortex-M port) and on ESP8266. Other Arduino cores give HeliOS no
   * way to read the interrupt state, so there the allocator always enables
   * interrupts when it returns. On ESP32 it does not change them. Either way,
   * do not call syscalls from an interrupt handler (see @ref intro_interrupts
   * "Interrupt handlers").
   * @{
   */


  /**
   * @brief Allocate memory from the heap
   *
   * Allocates size_ bytes from the heap (see @ref memory) and returns their
   * address in *addr_. The memory is zeroed. Free it with xMemFree().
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
   * @note xMemAlloc() disables interrupts while it changes the heap and then
   * restores the interrupt state it found, on most ports; see Interrupts in
   * @ref memory.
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
   * @note xMemFree() disables interrupts while it changes the heap and then
   * restores the interrupt state it found, on most ports; see Interrupts in
   * @ref memory.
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


  /** @} */


  /**
   * @addtogroup queues
   *
   * A message queue passes short messages between tasks, first in, first
   * out. Each message is a copy of 1 to CONFIG_MESSAGE_VALUE_BYTES (default
   * 8) bytes, so the messages in one queue may have different sizes. A queue
   * holds at most the number of messages given to xQueueCreate(). Messages
   * are added with xQueueSend() and taken with xQueueReceive(), xQueuePeek()
   * and xQueueDropMessage(), and xQueueLockQueue() stops new messages for a
   * while. A stream buffer (@ref streams) passes bytes without message
   * boundaries instead.
   *
   * Each message is allocated from kernel memory when it is sent and freed
   * when it is received or dropped, so xQueueSend() can fail because kernel
   * memory is full even when the queue is below its limit. The copies that
   * xQueueReceive() and xQueuePeek() return come from the heap, and the
   * caller frees them with xMemFree().
   *
   * No queue syscall blocks; each one returns at once. HeliOS tasks are
   * co-operative and never preempt each other, so tasks can share a queue
   * without further locking. The queue syscalls do not disable interrupts
   * while they change a queue, so do not call them from an interrupt handler
   * (see @ref intro_interrupts "Interrupt handlers"). xQueueCreate() shows a
   * producer task and a consumer task sharing a queue.
   * @{
   */


  /**
   * @brief Create a message queue
   *
   * Creates an empty message queue in kernel memory and returns its handle.
   * The queue holds at most limit_ messages. Creating it allocates only the
   * queue itself: the limit reserves no memory (see @ref queues).
   *
   * A producer task and a consumer task sharing a queue:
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
   * invalid afterwards: set it to null, as in the example, and do not use it
   * again (see Queue_t). A locked queue can be deleted without unlocking it
   * first. Copies already returned by xQueuePeek() or xQueueReceive() are not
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
   *                   handle (see Queue_t).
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
   *                    Queue_t).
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
   *                    Queue_t).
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
   *                    Queue_t).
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
   *                    Queue_t).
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
   *                   Queue_t).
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
   *                      Queue_t).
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
   *                   Queue_t).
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
   *                      Queue_t).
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
   *                   Queue_t).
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
   *                   Queue_t).
   *
   * @return ReturnOK if the queue is now unlocked, including when it was not
   *         locked. ReturnError if queue_ is not a valid queue handle.
   *
   * @sa xQueueLockQueue()
   * @sa xQueueSend()
   */
  Return_t xQueueUnLockQueue(Queue_t *queue_);


  /** @} */


  /**
   * @addtogroup streams
   *
   * A stream buffer passes bytes between tasks. It is a byte buffer of fixed
   * size CONFIG_STREAM_BUFFER_BYTES (default 32). xStreamSend() adds one byte
   * at a time to the end, and xStreamReceive() takes every waiting byte at
   * once, oldest first, and leaves the stream empty. Bytes carry no message
   * boundaries: bytes sent by separate calls come back as one sequence, so add
   * your own framing if you need it. Use a message queue (@ref queues) to pass
   * separate messages.
   *
   * The whole buffer is allocated from kernel memory when the stream is
   * created, so xStreamSend() and xStreamReset() never allocate memory.
   * xStreamReceive() allocates its result from the heap, and the caller frees
   * it with xMemFree().
   *
   * No stream syscall blocks; each one returns at once. HeliOS tasks are
   * co-operative and never preempt each other, so tasks can share a stream
   * without further locking. The stream syscalls do not disable interrupts
   * while they change a stream, so do not call them from an interrupt handler
   * (see @ref intro_interrupts "Interrupt handlers"). xStreamCreate() shows a
   * producer task and a consumer task sharing a stream buffer.
   * @{
   */


  /**
   * @brief Create a stream buffer
   *
   * Creates an empty stream buffer in kernel memory and returns its handle.
   * The whole buffer of CONFIG_STREAM_BUFFER_BYTES (default 32) bytes is
   * allocated now (see @ref streams).
   *
   * A producer task and a consumer task sharing a stream buffer:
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
   * them, receive them first. The handle is invalid afterwards: set it to null,
   * as in the example, and do not use it again (see StreamBuffer_t). Buffers
   * already returned by xStreamReceive() are not affected; the caller still
   * frees them with xMemFree().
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
   *                    handle (see StreamBuffer_t).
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
   *                    StreamBuffer_t).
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
   *                     (see StreamBuffer_t). The stream is emptied even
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
   *                     (see StreamBuffer_t).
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
   *                    StreamBuffer_t). The stream is emptied even though the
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
   *                     (see StreamBuffer_t).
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
   *                     (see StreamBuffer_t).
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


  /** @} */


  /**
   * @addtogroup system
   *
   * xSystemInit() is the first syscall an application calls (see
   * @ref intro_structure "Program structure"). xSystemHalt() stops the system
   * for good, xSystemAssert() reports a failed assertion through
   * CONFIG_SYSTEM_ASSERT_BEHAVIOR, and xSystemGetSystemInfo() returns the
   * version of HeliOS and the number of tasks.
   * @{
   */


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


  /** @} */


  /**
   * @addtogroup tasks
   *
   * A task is a function, its callback, that the scheduler calls each time
   * the task runs. The scheduler passes it the task's handle (Task_t) and
   * the task parameter (TaskParm_t) given to xTaskCreate(). A new task is
   * suspended, and its state (TaskState_t) decides when it runs:
   * - xTaskResume() makes it a running task, run co-operatively: on each pass
   *   the scheduler runs the running task with the least total run time.
   * - xTaskWait() makes it a waiting task, run when it has a direct-to-task
   *   notification pending (xTaskNotifyGive()) or its timer period has passed
   *   (xTaskChangePeriod()).
   * - xTaskSuspend() suspends it again, so it does not run.
   *
   * xTaskStartScheduler() runs the tasks; its documentation describes how the
   * scheduler picks them. HeliOS never preempts a task: each callback runs
   * until it returns, so a task should do a little work and return. The task
   * watchdog (xTaskChangeWDPeriod()) suspends a task whose run took too long.
   *
   * Tasks are created and deleted only while the scheduler is not running:
   * before xTaskStartScheduler() or after it has returned (see
   * xTaskSuspendAll()). The other task syscalls may also be called from
   * tasks. xTaskGetTaskInfo(), xTaskGetAllTaskInfo() and the run-time
   * statistics syscalls report on the tasks, and Task_t describes which
   * handles the task syscalls accept.
   * @{
   */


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
   * the first xTaskStartScheduler() also creates the console task, which
   * takes an id too (see xConsoleInit()).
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
   * If CONFIG_ENABLE_CONSOLE is defined, the first call that does not return
   * ReturnError first calls xConsoleInit() and creates a task named "Console"
   * that runs the console (see CONFIG_CONSOLE_TASK_MODE). Later calls create
   * no other console task; if creating it failed, the next call tries again.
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


  /** @} */


  /**
   * @addtogroup timers
   *
   * A timer is a stopwatch with a period: once started, it reports when at
   * least that many ticks have passed. xTimerCreate() creates one.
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
   * the scheduler to be running. On the Arduino ports a tick is one
   * millisecond (the value of millis(), or of esp_timer_get_time() divided by
   * 1000 on ESP32), as it is on the POSIX build. On the CMSIS Cortex-M port a
   * tick is one SysTick interrupt.
   *
   * Each timer is allocated from the kernel memory region, which also holds
   * tasks, queues and other kernel objects. The kernel owns this memory: free
   * a timer with xTimerDelete(), not xMemFree().
   *
   * Timers are separate from the timer period of a waiting task
   * (xTaskChangePeriod()), which makes the scheduler run the task itself.
   * @{
   */


  /**
   * @brief Create a timer
   *
   * Allocates a timer with a period of period_ ticks from kernel memory and
   * returns its handle in *timer_. The new timer is stopped; call
   * xTimerStart() to start it. Timers may be created before the scheduler
   * starts or from a running task. @ref timers describes how timers work.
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
   *   if(ERROR(xTaskCreate(&lightTask, (const Byte_t *) "Light",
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


  /** @} */


  /**
   * @addtogroup filesystem
   *
   * The filesystem stores files and directories in a FAT32 volume. It reads
   * and writes the volume one sector at a time through the block device with
   * UID CONFIG_FS_BLOCK_DEVICE_UID (default 0x1000, BLOCKDEV). xFSFormat()
   * writes an empty volume and xFSMount() mounts one. Files are then opened
   * with xFileOpen() and directories with xDirOpen(); the paths of every
   * filesystem syscall follow the rules in xFileOpen(). Volume_t, File_t and
   * Dir_t describe the handles. The filesystem syscalls are built only when
   * CONFIG_ENABLE_IO_SUBSYSTEM is defined.
   *
   * The filesystem syscalls may be called before or after
   * xTaskStartScheduler(). Each one does all of its device I/O before it
   * returns, and no other task runs in the meantime.
   *
   * HeliOS keeps no cache, so file data is on the device when xFileWrite()
   * returns; only the file's size and first cluster wait for its directory
   * entry to be written (see xFileSync()).
   *
   * @par Setting up a volume
   * The block device driver BLOCKDEV (drivers/block, UID 0x1000) passes the
   * filesystem's sector requests on to an I/O driver such as the RAM disk
   * RAMDISK0 (drivers/ramdisk, UID 0x0100, CONFIG_RAMDISK_SIZE_BYTES bytes,
   * default 1 MB). Register and initialize both drivers, point BLOCKDEV at
   * the RAM disk with a BLOCK_CMD_CONFIG request whose block size is the
   * volume's sector size (CONFIG_FS_FORMAT_BYTES_PER_SECTOR, default 512),
   * format the volume with xFSFormat(), then mount it. A RAM disk is empty at
   * every start, so it is formatted every time; on a device that keeps its
   * data, call xFSMount() first and format only if it fails.
   * BlockDeviceConfig_t, BLOCK_CMD_CONFIG and BLOCK_PROTOCOL_RAW are defined
   * in drivers/block/block_driver.h, and RAMDISK0_self_register() is declared
   * in drivers/ramdisk/ramdisk_driver.h.
   * @code
   * #include "HeliOS.h"
   * #include "block_driver.h"
   * #include "ramdisk_driver.h"
   *
   * Return_t storageInit(Volume_t **volume_) {
   *   BlockDeviceConfig_t config;
   *   Size_t size = sizeof(config);
   *
   *   config.command = BLOCK_CMD_CONFIG;
   *   config.ioDriverUID = 0x0100u;
   *   config.protocol = BLOCK_PROTOCOL_RAW;
   *   config.blockSize = 0x200u;
   *   config.totalBlocks = CONFIG_RAMDISK_SIZE_BYTES / 0x200u;
   *
   *   if (OK(xDeviceRegisterDevice(RAMDISK0_self_register)) &&
   *       OK(xDeviceInitDevice(0x0100u)) &&
   *       OK(xDeviceRegisterDevice(BLOCKDEV_self_register)) &&
   *       OK(xDeviceInitDevice(0x1000u)) &&
   *       OK(xDeviceConfigDevice(0x1000u, &size, (Addr_t *) &config)) &&
   *       OK(xFSFormat((const Byte_t *) "HELIOS     ")) &&
   *       OK(xFSMount(volume_))) {
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @par Memory
   * The filesystem needs much more memory than the default
   * CONFIG_MEMORY_REGION_SIZE of 512 bytes per region allows. With 512 bytes
   * neither xFSFormat() nor xFSMount() can allocate a sector buffer, and with
   * 1 KB xFSFormat() still fails for lack of kernel memory. On the POSIX
   * build, a 64-bit host, a short session (format, mount, create a directory,
   * write and read back a 1000-byte file, list the directory, get the volume
   * information, unmount) needed about 1.5 KB of kernel memory at most, and
   * about 300 bytes of heap. Allow at least 0x800 (2 KB) for the filesystem,
   * plus room for the application's own tasks and objects. Each mounted
   * Volume_t and each open File_t and Dir_t keeps a little kernel memory
   * until it is unmounted or closed. In the heap, each DirEntry_t that
   * xDirRead() or xFileGetInfo() returns takes about 270 bytes, because its
   * name field is 256 bytes long, so free each entry before reading the next.
   * Check the real need with xMemGetKernelStats() and xMemGetHeapStats() (see
   * Choosing the region size in @ref memory).
   * @{
   */


  /**
   * @brief Format the filesystem's block device with an empty FAT32 volume
   *
   * Writes a new, empty FAT32 volume to the block device with UID
   * CONFIG_FS_BLOCK_DEVICE_UID (default 0x1000, BLOCKDEV). Everything that
   * was on the volume is lost. The device must already be registered,
   * initialized and configured; Setting up a volume in @ref filesystem shows
   * the whole setup. Mount the
   * new volume with xFSMount().
   *
   * The layout comes from config.h, not from the device. The volume has
   * CONFIG_FAT_DEFAULT_TOTAL_SECTORS sectors (default 2048) of
   * CONFIG_FS_FORMAT_BYTES_PER_SECTOR bytes (default 512), with
   * CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER sectors per cluster (default 8),
   * CONFIG_FS_FORMAT_RESERVED_SECTORS reserved sectors (default 32),
   * CONFIG_FS_FORMAT_NUM_FATS FATs (default 2) of
   * CONFIG_FS_FORMAT_SECTORS_PER_FAT sectors each (default 256), the root
   * directory in cluster CONFIG_FS_FORMAT_ROOT_CLUSTER (default 2) and the
   * serial number CONFIG_FAT_DEFAULT_VOLUME_ID.
   *
   * Before it writes anything, xFSFormat() checks the settings and the device,
   * and refuses to format if:
   * - a volume on the device is mounted. Unmount it with xFSUnmount() first;
   *   its files stay as they are until then.
   * - the sector size is not a power of two from 512 to 4096, the number of
   *   sectors per cluster is not a power of two from 1 to 128, a cluster
   *   would be larger than 32 KiB (32768 bytes), there are fewer than 8 or
   *   more than 65535 reserved sectors (the backup FSInfo sector is sector
   *   7), or the number of FATs is not from 1 to 255.
   * - the settings do not describe a volume that xFSMount() accepts (see its
   *   checks): for example, the FATs leave no room for a cluster, a FAT is
   *   too small to have an entry for every cluster, or the root directory's
   *   cluster is not on the volume.
   * - the device does not answer a BLOCK_CMD_GET_INFO request (see
   *   BlockDeviceInfo_t in drivers/block/block_driver.h), its block size is
   *   not the sector size, or it has fewer than
   *   CONFIG_FAT_DEFAULT_TOTAL_SECTORS blocks. A larger device is fine: the
   *   blocks after the volume are left alone.
   *
   * A refused format writes nothing to the device.
   *
   * xFSFormat() writes the boot sector (sector 0) and its backup (sector 6),
   * the FSInfo sector (sector 1, free count unknown) and its backup (sector
   * 7), zeroes every FAT and the root directory's cluster, and marks that
   * cluster as used. It does not erase the rest of the data area: old data
   * stays on the device, but no file refers to it.
   *
   * With the default settings the volume has 188 clusters of 4096 bytes,
   * 770048 bytes in all for files and directories. The FAT32 specification
   * requires at least 65525 clusters, so such a small volume is FAT32 in
   * layout only: operating systems that follow the specification, Windows
   * among them, will not recognize it as FAT32.
   *
   * @param[in] volumeLabel_ The volume label. xFSFormat() copies exactly 11
   *                         bytes from it into the boot sector without
   *                         checking them, so pad a shorter label with
   *                         spaces, for example
   *                         (const Byte_t *) "DATA       ". HeliOS never
   *                         reads the label back.
   *
   * @return ReturnOK if the whole volume was written. ReturnError if
   *         volumeLabel_ is null, the format is refused for one of the
   *         reasons above (for example because no device has the UID
   *         CONFIG_FS_BLOCK_DEVICE_UID or it has not been configured), or
   *         kernel memory for a sector buffer or the device query could not
   *         be allocated; in each of these cases nothing is written. Also
   *         ReturnError if a write to the device failed, after which the
   *         device may hold a partly written volume.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFSMount()
   * @sa xFSUnmount()
   * @sa CONFIG_FS_BLOCK_DEVICE_UID
   * @sa CONFIG_FAT_DEFAULT_TOTAL_SECTORS
   */
  Return_t xFSFormat(const Byte_t *volumeLabel_);


  /**
   * @brief Mount the FAT32 volume on the filesystem's block device
   *
   * Reads and checks the boot sector of the block device with UID
   * CONFIG_FS_BLOCK_DEVICE_UID (default 0x1000, BLOCKDEV) and returns a
   * Volume_t handle, which the other filesystem syscalls take. The handle is
   * allocated from kernel memory and stays valid until xFSUnmount() frees
   * it. Mounting writes nothing to the device.
   *
   * Every mount uses the same device and xFSMount() refuses a device that is
   * already mounted, so only one volume can be mounted at a time. Setting up
   * a volume in @ref filesystem shows how to prepare the device, format it
   * and mount it.
   *
   * xFSMount() accepts the volume only if the boot sector ends with the
   * signature 0x55AA; the sector size is a power of two from 512 to 4096; the
   * number of sectors per cluster is a nonzero power of two; the numbers of
   * reserved sectors, of FATs and of sectors per FAT are nonzero; the
   * FAT12/FAT16 fields (root entry count and 16-bit FAT size) are zero; the
   * data area fits in the volume and holds at least one cluster; each FAT has
   * an entry for every cluster; and the root directory's cluster is on the
   * volume. It does not check that the device is as large as the volume.
   *
   * @param[out] volume_ Receives the volume handle. Not changed if the call
   *                     fails.
   *
   * @return ReturnOK if the volume was mounted. ReturnError if volume_ is
   *         null, the device is already mounted, kernel memory for the handle
   *         could not be allocated, the boot sector could not be read (for
   *         example because no device has the UID CONFIG_FS_BLOCK_DEVICE_UID
   *         or it has not been configured), or the boot sector fails the
   *         checks above. A failed mount allocates nothing and leaves the
   *         device mountable.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFSUnmount()
   * @sa xFSFormat()
   * @sa xFileOpen()
   * @sa xDeviceRegisterDevice()
   * @sa CONFIG_FS_BLOCK_DEVICE_UID
   */
  Return_t xFSMount(Volume_t **volume_);


  /**
   * @brief Unmount a mounted volume
   *
   * Ends every file still open on the volume as xFileClose() would: writes
   * the directory entry of each file whose handle has changes not yet
   * committed, then frees the handle. Then it frees the Dir_t handles still
   * open on the volume and the Volume_t, and the device can be mounted
   * again. File data reaches the device in xFileWrite() and xFileTruncate()
   * themselves, so these directory entries are all that is left to write;
   * with no file open, unmounting writes nothing.
   *
   * After the call the volume handle and the file and directory handles that
   * were open on it are freed and must not be used again. Every syscall
   * given one of them, xFileClose(), xDirClose() and a second xFSUnmount()
   * included, returns ReturnError and changes nothing, unless a later call
   * put a new handle of the same type at the same address (see Volume_t).
   *
   * Unmounting before the device is switched off. The handle is not used
   * again whatever the result, because a failed directory-entry write still
   * unmounts the volume:
   * @code
   * Volume_t *volume = null;
   *
   * Return_t storageShutdown(void) {
   *   Return_t ret = xFSUnmount(volume);
   *
   *   volume = null;
   *
   *   return ret;
   * }
   * @endcode
   *
   * @param[in] volume_ A handle returned by xFSMount() and not yet unmounted.
   *
   * @return ReturnOK if the volume was unmounted and every pending directory
   *         entry written. ReturnError if volume_ is null or not a mounted
   *         volume, in which case nothing is done; or if writing a directory
   *         entry failed, in which case the volume is unmounted and the
   *         handles freed all the same, but that file's size on the disk is
   *         out of date.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFSMount()
   * @sa xFileClose()
   * @sa xDirClose()
   */
  Return_t xFSUnmount(Volume_t *volume_);


  /**
   * @brief Get the geometry and free space of a mounted volume
   *
   * Counts the free clusters in the FAT and returns the count, with the
   * volume's geometry, in a VolumeInfo_t allocated from the heap. The caller
   * frees it with xMemFree(). VolumeInfo_t describes the fields. The count
   * reads one FAT sector for every 128 clusters (with 512-byte sectors) and
   * covers at most the first CONFIG_FS_VOL_INFO_CLUSTER_LIMIT (default 4096)
   * clusters, so on a larger volume the free space it reports is too low.
   * Nothing is written to the device.
   *
   * The cluster counts and the cluster size are exact on any FAT32 volume.
   * The byte counts totalBytes and freeBytes are exact up to 0xFFFFFFFF bytes
   * (4 GiB less one byte); a larger count stops at 0xFFFFFFFF. HeliOS has no
   * 64-bit type, so compute larger sizes from the clusters, for example in
   * KiB as below. The cluster size is a power of two of at least 512 bytes,
   * and the KiB counts fit a Word_t on any volume of less than 4 TiB.
   * @code
   * Word_t clustersToKiB(Word_t clusters_, Word_t bytesPerCluster_) {
   *   if (bytesPerCluster_ < 0x400u) {
   *     return clusters_ / (0x400u / bytesPerCluster_);
   *   }
   *
   *   return clusters_ * (bytesPerCluster_ / 0x400u);
   * }
   *
   * void printFreeSpace(const Volume_t *volume_) {
   *   VolumeInfo_t *info = null;
   *
   *   if (OK(xFSGetVolumeInfo(volume_, &info))) {
   *     printf("%lu of %lu KiB free\n",
   *            (unsigned long) clustersToKiB(info->freeClusters,
   *                                          info->bytesPerCluster),
   *            (unsigned long) clustersToKiB(info->totalClusters,
   *                                          info->bytesPerCluster));
   *     xMemFree(info);
   *   }
   * }
   * @endcode
   *
   * @param[in]  volume_ A mounted volume.
   * @param[out] info_   Receives the address of the VolumeInfo_t. Not changed
   *                     if the call fails.
   *
   * @return ReturnOK if *info_ was set. ReturnError if volume_ is null or not
   *         a mounted volume, info_ is null, a FAT sector could not be read,
   *         or the heap had no room for the VolumeInfo_t.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa VolumeInfo_t
   * @sa CONFIG_FS_VOL_INFO_CLUSTER_LIMIT
   */
  Return_t xFSGetVolumeInfo(const Volume_t *volume_, VolumeInfo_t **info_);


  /**
   * @brief Open a file
   *
   * Opens the file at path_ on a mounted volume and returns a File_t handle,
   * which the other file syscalls take. The handle is allocated from kernel
   * memory, so the number of open files is limited only by that memory.
   * Close it with xFileClose(). The position starts at 0, or at the end of
   * the file with FS_MODE_APPEND.
   *
   * @par Open modes
   * mode_ is one or more of these flags, combined with |. Zero, or any other
   * bit, is refused.
   * - FS_MODE_READ (0x01): xFileRead() is allowed.
   * - FS_MODE_WRITE (0x02): xFileWrite() and xFileTruncate() are allowed;
   *   writes go to the position. Unless FS_MODE_READ or FS_MODE_APPEND is
   *   also given, an existing file is truncated to zero bytes at once, when
   *   it is opened.
   * - FS_MODE_APPEND (0x04): xFileWrite() and xFileTruncate() are allowed;
   *   every write goes to the end of the file, wherever the position is. The
   *   file is not truncated.
   * - FS_MODE_CREATE (0x08): a file that does not exist is created, empty,
   *   and its directory entry is written at once (with the archive attribute
   *   and no date or time; HeliOS has no clock). For a file that exists the
   *   flag changes nothing. Without it, opening a missing file fails.
   *
   * The usual combinations:
   * - FS_MODE_READ: read an existing file.
   * - FS_MODE_WRITE | FS_MODE_CREATE: replace the file's content, creating
   *   the file if needed.
   * - FS_MODE_READ | FS_MODE_WRITE: read and overwrite in place, without
   *   truncating.
   * - FS_MODE_APPEND | FS_MODE_CREATE: add to the end, for example of a log.
   * - FS_MODE_READ | FS_MODE_APPEND: read anywhere and add to the end.
   *
   * FS_MODE_WRITE | FS_MODE_APPEND behaves as FS_MODE_APPEND. FS_MODE_CREATE
   * alone creates the file, but the handle can neither read nor write.
   *
   * @par Opening a file more than once
   * A file can be open through many handles that only read, or through one
   * handle that writes. A handle opened with FS_MODE_WRITE or FS_MODE_APPEND
   * needs the file to itself: xFileOpen() refuses it while another handle has
   * the file open, and refuses any other handle while it has the file open.
   * Handles without those flags can share a file, each with its own
   * position. The rule holds however the path is spelled. xFileUnlink() and
   * xFileRename() refuse a file that has any handle open. A file with the
   * read-only attribute (see DirEntry_t) cannot be opened with FS_MODE_WRITE
   * or FS_MODE_APPEND.
   *
   * @par Paths and names
   * These rules hold for the path of every filesystem syscall.
   * - A path is a NUL-terminated string of 1 to CONFIG_FS_MAX_PATH_LENGTH
   *   (default 255) characters, not counting the NUL. A longer path is
   *   refused; at most CONFIG_FS_MAX_PATH_LENGTH + 1 bytes of it are read.
   * - Components are separated by '/'. A leading '/' is optional, because
   *   every path starts at the root directory: "/LOGS/A.TXT" and "LOGS/A.TXT"
   *   name the same file. There is no current directory. "/" alone is the
   *   root directory.
   * - An empty component, as in "LOGS//A.TXT", is refused, and so are the
   *   components "." and "..".
   * - Every component but the last must name an existing directory.
   * - Each component is an 8.3 name: a base name of 1 to 8 characters,
   *   optionally followed by '.' and an extension of 1 to 3 characters. A
   *   name with more than one '.', or with a '.' at its start or end, is
   *   refused. There are no long file names: a longer name is refused, not
   *   shortened.
   * - A name may contain any byte above 0x20 except 0x7F (DEL), the double
   *   quote and the characters * + , / : ; < = > ? [ \ ] |. Spaces and
   *   control characters are refused, and a name cannot start with the byte
   *   0xE5.
   * - Lowercase ASCII letters are stored as uppercase, so names are not case
   *   sensitive: "log.txt" and "LOG.TXT" are the same file, and xDirRead()
   *   returns its name as "LOG.TXT".
   *
   * xFileOpen() also refuses the root directory, any other directory, and a
   * path that ends in '/'.
   *
   * @code
   * Return_t appendLog(Volume_t *volume_, const Byte_t *line_, Size_t size_) {
   *   File_t *file = null;
   *   Return_t ret = ReturnError;
   *
   *   if (OK(xFileOpen(&file, volume_, (const Byte_t *) "/LOGS/EVENTS.TXT",
   *                    FS_MODE_APPEND | FS_MODE_CREATE))) {
   *     if (OK(xFileWrite(file, size_, line_))) {
   *       ret = ReturnOK;
   *     }
   *
   *     if (ERROR(xFileClose(file))) {
   *       ret = ReturnError;
   *     }
   *   }
   *
   *   return ret;
   * }
   * @endcode
   *
   * @param[out] file_   Receives the file handle. Not changed if the call
   *                     fails.
   * @param[in]  volume_ A mounted volume.
   * @param[in]  path_   The path of the file, following the rules above.
   * @param[in]  mode_   The open mode: FS_MODE_* flags combined with |.
   *
   * @return ReturnOK if the file was opened. ReturnError if file_ is null;
   *         volume_ is null or not a mounted volume; mode_ is zero or has a
   *         bit other than the four flags; path_ is null, breaks the rules
   *         above, ends in '/', or names the root or another directory; the
   *         file does not exist and FS_MODE_CREATE is not given, or its
   *         parent directory does not exist; the file has the read-only
   *         attribute and mode_ has FS_MODE_WRITE or FS_MODE_APPEND; the file
   *         is open and the rule above forbids another handle; kernel memory
   *         for the handle could not be allocated; or creating or truncating
   *         the file failed (the directory needed a new cluster and the
   *         volume is full, or a device read or write failed).
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileClose()
   * @sa xFileRead()
   * @sa xFileWrite()
   * @sa xFSMount()
   * @sa CONFIG_FS_MAX_PATH_LENGTH
   */
  Return_t xFileOpen(File_t **file_, Volume_t *volume_, const Byte_t *path_, const Byte_t mode_);


  /**
   * @brief Close a file
   *
   * Writes the file's directory entry if the handle has changes it has not
   * yet committed (the new size and first cluster after xFileWrite(), for
   * example), then frees the handle. The file's data is already on the
   * device. A handle that changed nothing writes nothing. The handle is freed
   * even if writing the entry fails, so do not use it again after the call
   * either way. xFileOpen() shows an example.
   *
   * @param[in] file_ A handle returned by xFileOpen() and not yet closed.
   *
   * @return ReturnOK if the handle was closed and its directory entry, if
   *         needed, written. ReturnError if file_ is not an open handle (for
   *         example null, already closed, or ended by xFSUnmount()), in which
   *         case nothing is done; or if writing the directory entry failed,
   *         in which case the handle is freed all the same but the file's
   *         size on the disk is out of date.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileOpen()
   * @sa xFileSync()
   * @sa xFSUnmount()
   */
  Return_t xFileClose(File_t *file_);


  /**
   * @brief Read bytes from a file
   *
   * Reads up to size_ bytes from the file, starting at the position, into a
   * new buffer allocated from the heap, and moves the position past them.
   * The caller frees the buffer with xMemFree(). The handle must have been
   * opened with FS_MODE_READ.
   *
   * The buffer holds exactly the smaller of size_ and the number of bytes
   * from the position to the end of the file, so near the end it is shorter
   * than size_. xFileRead() does not return that count: get it with
   * xMemGetSize() on the buffer, or from xFileTell() before and after the
   * call. At or past the end of the file, and when size_ is zero, the call
   * returns ReturnOK, sets *data_ to null, allocates nothing and leaves the
   * position as it is.
   *
   * @code
   * Return_t printFile(Volume_t *volume_, const Byte_t *path_) {
   *   File_t *file = null;
   *   Byte_t *data = null;
   *   Size_t count = 0x0u;
   *   Base_t done = 0x0u;
   *   Return_t ret = ReturnOK;
   *
   *   if (ERROR(xFileOpen(&file, volume_, path_, FS_MODE_READ))) {
   *     return ReturnError;
   *   }
   *
   *   while (!done) {
   *     if (ERROR(xFileRead(file, 0x40u, &data))) {
   *       ret = ReturnError;
   *       done = 0x1u;
   *     } else if (null == data) {
   *       done = 0x1u;
   *     } else {
   *       if (OK(xMemGetSize(data, &count))) {
   *         printf("%.*s", (int) count, (const char *) data);
   *       }
   *
   *       xMemFree(data);
   *     }
   *   }
   *
   *   xFileClose(file);
   *
   *   return ret;
   * }
   * @endcode
   *
   * @param[in]  file_ An open handle with FS_MODE_READ.
   * @param[in]  size_ The largest number of bytes to read.
   * @param[out] data_ Receives the address of the heap buffer, or null if no
   *                   bytes were read. Not changed if the call fails.
   *
   * @return ReturnOK if *data_ was set. ReturnError if file_ is not an open
   *         handle or was opened without FS_MODE_READ, data_ is null, the
   *         heap had no room for the buffer, or a device read failed. The
   *         position is unchanged then, and no buffer is left allocated.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileWrite()
   * @sa xFileSeek()
   * @sa xFileEOF()
   * @sa xMemGetSize()
   * @sa xMemFree()
   */
  Return_t xFileRead(File_t *file_, const Size_t size_, Byte_t **data_);


  /**
   * @brief Write bytes to a file
   *
   * Writes size_ bytes from data_ to the file at the position, or at the end
   * of the file if the handle was opened with FS_MODE_APPEND, and moves the
   * position past them. The handle must have been opened with FS_MODE_WRITE
   * or FS_MODE_APPEND. The file grows if the write goes past its end. If the
   * position is past the end (see xFileSeek()), the gap is filled with zeros.
   * data_ is only read, and the caller keeps it.
   *
   * The data is on the device when the call returns; HeliOS keeps no cache.
   * Clusters are allocated as they are needed, from the first
   * CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS (default 65536) clusters of the
   * volume. The file's new size, and the first cluster of a file that was
   * empty, reach its directory entry only when xFileSync(), xFileClose(),
   * xFileTruncate() or xFSUnmount() writes the entry; xFileGetSize() reports
   * the new size at once. Until then the disk holds the old size: after a
   * reset the new bytes past it are lost and their clusters stay allocated.
   *
   * Every cluster the write needs is allocated before any data is written,
   * so on a volume with too few free clusters the call fails and changes
   * nothing. If a device write fails part-way, the file's size and the
   * position stay as they were, but bytes within the old size may already
   * have been overwritten.
   *
   * @code
   * Return_t saveSettings(Volume_t *volume_, const Settings_t *settings_) {
   *   File_t *file = null;
   *   Return_t ret = ReturnError;
   *
   *   if (OK(xFileOpen(&file, volume_, (const Byte_t *) "/SETTINGS.BIN",
   *                    FS_MODE_WRITE | FS_MODE_CREATE))) {
   *     if (OK(xFileWrite(file, sizeof(*settings_),
   *                       (const Byte_t *) settings_))) {
   *       ret = ReturnOK;
   *     }
   *
   *     if (ERROR(xFileClose(file))) {
   *       ret = ReturnError;
   *     }
   *   }
   *
   *   return ret;
   * }
   * @endcode
   *
   * @param[in] file_ An open handle with FS_MODE_WRITE or FS_MODE_APPEND.
   * @param[in] size_ The number of bytes to write. Zero writes nothing and
   *                  returns ReturnOK.
   * @param[in] data_ The bytes to write. Must not be null, even when size_ is
   *                  zero.
   *
   * @return ReturnOK if all size_ bytes were written. ReturnError if file_ is
   *         not an open handle or was opened without FS_MODE_WRITE and
   *         FS_MODE_APPEND, data_ is null, the file would become larger than
   *         0xFFFFFFFF bytes, the volume has too few free clusters, or a
   *         device read or write failed.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileRead()
   * @sa xFileSync()
   * @sa xFileSeek()
   * @sa xFileTruncate()
   * @sa xFSGetVolumeInfo()
   */
  Return_t xFileWrite(File_t *file_, const Size_t size_, const Byte_t *data_);


  /**
   * @brief Set the position of a file
   *
   * Sets the position at which the next xFileRead() or xFileWrite() starts.
   * origin_ says what offset_ counts from:
   * - FS_SEEK_SET (0x00): the start of the file; offset_ is the new position.
   * - FS_SEEK_CUR (0x01): the current position.
   * - FS_SEEK_END (0x02): the end of the file, that is its size.
   *
   * offset_ is a Word_t. With FS_SEEK_CUR and FS_SEEK_END it is read as a
   * 32-bit two's complement number, so a value with the top bit set moves
   * backwards: pass (Word_t) -10 to move back 10 bytes. A forward move from
   * those origins is at most 0x7FFFFFFF bytes.
   *
   * The position may be set past the end of the file; that does not change
   * the size. A read there returns no data, and a write there fills the gap
   * with zeros (see xFileWrite()). A position before the start of the file,
   * or past 0xFFFFFFFF, is refused. With FS_MODE_APPEND the position affects
   * only reads, because every write goes to the end. Seeking works whatever
   * the open mode, and does not use the device.
   *
   * Reading the last 8 bytes of a file; the seek fails if the file is
   * shorter:
   * @code
   * Return_t readTrailer(File_t *file_, Byte_t **trailer_) {
   *   if (OK(xFileSeek(file_, (Word_t) -8, FS_SEEK_END))) {
   *     return xFileRead(file_, 0x8u, trailer_);
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in] file_   An open handle.
   * @param[in] offset_ The offset in bytes, as described above.
   * @param[in] origin_ FS_SEEK_SET, FS_SEEK_CUR or FS_SEEK_END.
   *
   * @return ReturnOK if the position was set. ReturnError if file_ is not an
   *         open handle, origin_ is not one of the three origins, or the new
   *         position would be before the start of the file or past
   *         0xFFFFFFFF; the position is unchanged then.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileTell()
   * @sa xFileRead()
   * @sa xFileWrite()
   * @sa xFileEOF()
   */
  Return_t xFileSeek(File_t *file_, const Word_t offset_, const Byte_t origin_);


  /**
   * @brief Get the position of a file
   *
   * Stores the handle's position, the number of bytes from the start of the
   * file at which the next read or write starts, in *position_. xFileRead(),
   * xFileWrite(), xFileSeek() and xFileTruncate() move it. After xFileSeek()
   * it may be past the end of the file. With FS_MODE_APPEND it starts at the
   * file's size.
   *
   * Working out how many bytes are left to read:
   * @code
   * Return_t bytesLeft(const File_t *file_, Word_t *left_) {
   *   Word_t position = 0x0u;
   *   Word_t size = 0x0u;
   *
   *   if (OK(xFileTell(file_, &position)) && OK(xFileGetSize(file_, &size))) {
   *     *left_ = (position < size) ? (size - position) : 0x0u;
   *
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in]  file_     An open handle.
   * @param[out] position_ Receives the position. Not changed if the call
   *                       fails.
   *
   * @return ReturnOK if *position_ was set. ReturnError if file_ is not an
   *         open handle or position_ is null.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileSeek()
   * @sa xFileGetSize()
   */
  Return_t xFileTell(const File_t *file_, Word_t *position_);


  /**
   * @brief Get the size of a file
   *
   * Stores the file's size in bytes in *size_. The size includes every write
   * through the handle, even one whose new size has not yet been committed to
   * the directory entry (see xFileSync()). xFileSeek() does not change it.
   * While a handle writes a file no other handle can have it open (see
   * xFileOpen()), so the size is always current.
   *
   * Reading a whole file into one heap buffer; on a target where Size_t is
   * 16 bits, the file must be smaller than 64 KB:
   * @code
   * Return_t readWholeFile(File_t *file_, Byte_t **data_) {
   *   Word_t size = 0x0u;
   *
   *   if (OK(xFileGetSize(file_, &size)) &&
   *       (size == (Word_t) (Size_t) size) &&
   *       OK(xFileSeek(file_, 0x0u, FS_SEEK_SET))) {
   *     return xFileRead(file_, (Size_t) size, data_);
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in]  file_ An open handle.
   * @param[out] size_ Receives the size in bytes. Not changed if the call
   *                   fails.
   *
   * @return ReturnOK if *size_ was set. ReturnError if file_ is not an open
   *         handle or size_ is null.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileTell()
   * @sa xFileTruncate()
   * @sa xFileGetInfo()
   */
  Return_t xFileGetSize(const File_t *file_, Word_t *size_);


  /**
   * @brief Commit a file's size to its directory entry
   *
   * xFileWrite() puts the data on the device at once, but the file's size
   * and first cluster reach its directory entry only when the entry is
   * written. xFileSync() writes the entry now, if the handle has changes not
   * yet committed, so that the file on the disk is complete even if the
   * system is reset before xFileClose(). With nothing to commit, for example
   * on a handle that only reads, it writes nothing. The handle stays open.
   *
   * @code
   * Return_t logLine(File_t *log_, const Byte_t *line_, Size_t size_) {
   *   if (OK(xFileWrite(log_, size_, line_)) && OK(xFileSync(log_))) {
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in] file_ An open handle.
   *
   * @return ReturnOK if the directory entry was written or there was nothing
   *         to commit. ReturnError if file_ is not an open handle, or the
   *         directory entry could not be written; the changes then stay
   *         pending, and the next xFileSync() or xFileClose() tries again.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileWrite()
   * @sa xFileClose()
   */
  Return_t xFileSync(File_t *file_);


  /**
   * @brief Set the size of a file
   *
   * Makes the file size_ bytes long. The handle must have been opened with
   * FS_MODE_WRITE or FS_MODE_APPEND.
   * - Shrinking writes the new size to the directory entry first, then frees
   *   the clusters past the new end. Truncating to zero frees them all.
   * - Growing allocates the clusters needed and fills the new bytes with
   *   zeros. On a volume with too few free clusters the call fails and the
   *   file is unchanged.
   * - Keeping the size changes no data.
   *
   * The directory entry holds the new size when the call returns, so no
   * xFileSync() is needed; a change still pending from earlier writes is
   * committed with it. A position past the new end is moved to the new end;
   * a position within it is kept.
   *
   * @code
   * Return_t restartLog(File_t *log_) {
   *   if (OK(xFileTruncate(log_, 0x0u)) &&
   *       OK(xFileWrite(log_, 0x6u, (const Byte_t *) "START\n"))) {
   *     return ReturnOK;
   *   }
   *
   *   return ReturnError;
   * }
   * @endcode
   *
   * @param[in] file_ An open handle with FS_MODE_WRITE or FS_MODE_APPEND.
   * @param[in] size_ The new size in bytes.
   *
   * @return ReturnOK if the file has the new size, both on the device and in
   *         its directory entry. ReturnError if file_ is not an open handle or
   *         was opened without FS_MODE_WRITE and FS_MODE_APPEND, the volume
   *         has too few free clusters to grow the file, or a device read or
   *         write failed. After a device failure the file may be left partly
   *         changed.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xFileGetSize()
   * @sa xFileWrite()
   * @sa xFileSync()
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
   * xFSUnmount() releases the directory handles still open on the volume,
   * after which every directory syscall rejects them, xDirClose() included.
   *
   * @warning xDirRemove() removes a directory even while a handle has it
   * open, and a later xDirRead() on that handle reads freed clusters that new
   * files may already use. Close such handles before removing the directory.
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
   * Releases a handle from xDirOpen(). Closing reads nothing from the disk.
   * The handle must not be used again: a second xDirClose(), or closing a
   * handle that xFSUnmount() already released, returns ReturnError and
   * changes nothing, unless a later xDirOpen() put a new handle at the same
   * address (see Dir_t). See xDirOpen() for an example.
   *
   * @param[in] dir_ A handle from xDirOpen() that is still open.
   *
   * @return ReturnOK if the handle was released. ReturnError if dir_ is null
   *         or not an open directory handle (already closed, released by
   *         xFSUnmount(), or not a Dir_t).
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
   * @warning xDirRemove() does not look for Dir_t handles, so the directory
   * is deleted even while a Dir_t has it open. Close such handles first:
   * reading one afterwards reads freed clusters that new files may already
   * use.
   *
   * @note Requires CONFIG_ENABLE_IO_SUBSYSTEM.
   *
   * @sa xDirMake()
   * @sa xFileUnlink()
   */
  Return_t xDirRemove(Volume_t *volume_, const Byte_t *path_);


  /** @} */


  #if defined(CONFIG_ENABLE_CONSOLE)


    /**
     * @addtogroup console
     *
     * The console is a UNIX-like command line on a character device, for
     * system diagnostics and the filesystem. It is built when
     * CONFIG_ENABLE_CONSOLE is defined, together with
     * CONFIG_ENABLE_IO_SUBSYSTEM. The scheduler then runs it as a task named
     * "Console" (see xConsoleInit()), so the application only sets up the
     * character device.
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
     * read or write with any other). CHARDEV0 refuses the request unless that
     * I/O device is available (see xDeviceIsAvailable()), so set the I/O
     * device up first. The console waits for CHARDEV0 to be available, which
     * it is once the request succeeds, so it does not matter whether that
     * happens before or after the scheduler starts. For the filesystem
     * commands, also set up the block device as shown in Setting up a volume
     * in @ref filesystem.
     *
     * The console reads with CHAR_IO_MODE_NONBLOCKING, so a run with no input
     * waiting returns at once, and writes with CHAR_IO_MODE_INTERRUPT, falling
     * back to CHAR_IO_MODE_BLOCKING if that write fails.
     *
     * @par Connecting
     * Each time it runs, the task looks for the device in DeviceStateRunning
     * with its available field set.
     * - If the device is missing, not running or not available, the task does
     *   nothing else. If the console was connected, it disconnects: it
     *   discards a partly typed line and unmounts its volume. The working
     *   directory and the echo setting are kept.
     * - If the device is running and available and the console was not
     *   connected (the first run, after xConsoleInit(), or after the device
     *   stopped running or being available), the console connects: it prints
     *   the banner (the HeliOS logo, "HeliOS Embedded Operating System", the
     *   version OS_VERSION_STRING, and the copyright and license lines),
     *   mounts the filesystem with xFSMount(),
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
     * case. ls shows names as stored, in upper case; pwd shows the working
     * directory as it was typed.
     *
     * Starting the console on CHARDEV0 over USART_TX, next to an application
     * task. USART_TX receives by interrupt, and in CHAR_IO_MODE_INTERRUPT
     * (which the console uses for output) queues what it is given in its own
     * transmit buffer of USART_TX_BUFFER_SIZE bytes and sends it from the
     * interrupt, so the USART's interrupt handler must call
     * USART_TX_IRQHandler(). In CHAR_IO_MODE_DMA it sends the queue by DMA if
     * the application's HAL_UART_MspInit() linked a DMA channel to the UART
     * handle's hdmatx, and by interrupt otherwise:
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
     * @{
     */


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
     *   time vConsoleTask() runs and finds the device running and available,
     *   it prints the banner, mounts the filesystem again and prints the
     *   prompt.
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
     * @ref console describes how to set the console up, how it connects to
     * its character device, and its commands.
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


    /** @} */


  #endif /* if defined(CONFIG_ENABLE_CONSOLE) */

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */

#endif /* ifndef HELIOS_H_ */