/*UNCRUSTIFY-OFF*/
/**
 * @file config.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source for build configuration
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef CONFIG_H_
  #define CONFIG_H_


/* The following configurable settings may be changed by the end-user to
 * customize the HeliOS kernel for their specific application. A setting must be
 * visible when the kernel sources are compiled: change it in this file or pass
 * it to the compiler (for example -DCONFIG_MEMORY_REGION_SIZE=0x1000u). A
 * #define in an Arduino sketch does not reach the library sources. Settings
 * this file defines inside #if !defined() can be overridden from the compiler
 * command line; the on/off settings that are on by default
 * (CONFIG_TASK_WD_TIMER_ENABLE and CONFIG_CONSOLE_ECHO_ENABLED) can only be
 * turned off by removing their definition from this file. */
/**
 * @brief Define to enable the Arduino API C++ interface
 *
 * Because the HeliOS kernel is written in C, the Arduino API cannot be called
 * directly from the kernel. For example, assertions are unable to be written
 * to the serial bus in applications using the Arduino platform/tool-chain.
 * Defining CONFIG_ENABLE_ARDUINO_CPP_INTERFACE builds the arduino.cpp file,
 * which defines the C-callable wrapper `__ArduinoAssert__(file, line)`. It
 * prints "kernel: assert at FILE:LINE" with Serial.println(), so the sketch
 * must call Serial.begin(). The arduino.cpp file can be found in the /extras
 * directory. It must be copied into the /src directory to be built. Not
 * defined by default.
 *
 * @note This setting is only relevant when building HeliOS for Arduino-based
 * platforms. For other platforms, this setting should remain undefined.
 *
 * @note If CONFIG_SYSTEM_ASSERT_BEHAVIOR calls `__ArduinoAssert__()` and
 * arduino.cpp is not in the /src directory, the link fails.
 *
 * @sa CONFIG_SYSTEM_ASSERT_BEHAVIOR
 *
 */
  #if defined(DOXYGEN)
    #if !defined(CONFIG_ENABLE_ARDUINO_CPP_INTERFACE)
      #define CONFIG_ENABLE_ARDUINO_CPP_INTERFACE
    #endif /* if !defined(CONFIG_ENABLE_ARDUINO_CPP_INTERFACE) */
  #endif /* if defined(DOXYGEN) */


/**
 * @brief Define to enable system assertions
 *
 * The CONFIG_ENABLE_SYSTEM_ASSERT setting allows the end-user to enable system
 * assertions in HeliOS. Once enabled, the end-user must also define
 * CONFIG_SYSTEM_ASSERT_BEHAVIOR for there to be an effect. By default, the
 * CONFIG_ENABLE_SYSTEM_ASSERT setting is not defined.
 *
 * When enabled, every failure branch in the kernel calls xSystemAssert() with
 * `__FILE__` and `__LINE__` before the syscall returns ReturnError. That includes ordinary failures reported to the application,
 * such as an invalid argument or receiving from an empty queue, so an
 * assertion marks where a call failed, not necessarily a kernel fault. The
 * kernel carries on after the assertion; it does not halt.
 *
 * @note For production builds, consider disabling this setting to reduce code
 * size and improve performance.
 *
 * @note Without CONFIG_SYSTEM_ASSERT_BEHAVIOR, xSystemAssert() does nothing,
 * so this setting then has no visible effect.
 *
 * @sa CONFIG_SYSTEM_ASSERT_BEHAVIOR
 * @sa CONFIG_ENABLE_ARDUINO_CPP_INTERFACE
 *
 */
  #if defined(DOXYGEN)
    #if !defined(CONFIG_ENABLE_SYSTEM_ASSERT)
      #define CONFIG_ENABLE_SYSTEM_ASSERT
    #endif /* if !defined(CONFIG_ENABLE_SYSTEM_ASSERT) */
  #endif /* if defined(DOXYGEN) */


/**
 * @brief Define the system assertion behavior
 *
 * The CONFIG_SYSTEM_ASSERT_BEHAVIOR setting allows the end-user to specify the
 * behavior (code) of the assertion which is called when
 * CONFIG_ENABLE_SYSTEM_ASSERT is defined. Typically some sort of output is
 * generated over a serial or other interface. By default the
 * CONFIG_SYSTEM_ASSERT_BEHAVIOR is not defined.
 *
 * This macro-function receives two parameters:
 * - @p f - The filename (const char*) where the assertion occurred
 * - @p l - The line number (int) where the assertion occurred
 *
 * xSystemAssert() expands this macro whenever it is defined, whether the
 * kernel or the application called xSystemAssert(). CONFIG_ENABLE_SYSTEM_ASSERT
 * only decides whether the kernel itself calls xSystemAssert() on its failure
 * branches. The expansion is compiled inside src/sys.c, so any function it
 * calls must be declared there.
 *
 * Common implementations include writing to a serial port, toggling an LED,
 * writing to a log file, or entering an infinite loop for debugger attachment.
 *
 * @note In order to use the `__ArduinoAssert__()` functionality, the
 * CONFIG_ENABLE_ARDUINO_CPP_INTERFACE setting must be enabled; src/sys.h then
 * declares `__ArduinoAssert__()`.
 *
 * @sa CONFIG_ENABLE_SYSTEM_ASSERT
 * @sa CONFIG_ENABLE_ARDUINO_CPP_INTERFACE
 *
 * @par Example (Arduino):
 * @code {.c}
 * #define CONFIG_SYSTEM_ASSERT_BEHAVIOR(f, l) __ArduinoAssert__(f, l)
 * @endcode
 *
 */
  #if defined(DOXYGEN)
    #if !defined(CONFIG_SYSTEM_ASSERT_BEHAVIOR)
      #define CONFIG_SYSTEM_ASSERT_BEHAVIOR(f, l) __ArduinoAssert__(f, l)
    #endif /* if !defined(CONFIG_SYSTEM_ASSERT_BEHAVIOR) */
  #endif /* if defined(DOXYGEN) */


/**
 * @brief Define the size in bytes of the message queue message value
 *
 * Setting the CONFIG_MESSAGE_VALUE_BYTES allows the end-user to define the size
 * of the message queue message value. The larger the size of the message value,
 * the greater impact there will be on system performance and memory usage. The
 * default size is 8 bytes.
 *
 * This value determines the maximum payload size that can be sent through
 * message queues: xQueueSend() accepts 1 to CONFIG_MESSAGE_VALUE_BYTES bytes.
 * Each message waiting in a queue is a kernel memory allocation whose value
 * field is always this size, whatever the message length, and the
 * QueueMessage_t that xQueuePeek() and xQueueReceive() allocate from the heap
 * holds a value field of the same size. The largest usable value is 255,
 * because message lengths are Base_t. Consider the trade-off between message
 * capacity and memory efficiency when setting this value.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 bytes).
 *
 * @note Smaller values conserve memory but limit the data that can be passed in
 * a single message. Larger values increase flexibility but consume more memory
 * per message.
 *
 * @sa QueueMessage_t
 * @sa xQueueSend()
 * @sa xQueueReceive()
 *
 */
  #if !defined(CONFIG_MESSAGE_VALUE_BYTES)
    #define CONFIG_MESSAGE_VALUE_BYTES 0x8u /* 8 */
  #endif /* if !defined(CONFIG_MESSAGE_VALUE_BYTES) */


/**
 * @brief Define the size in bytes of the direct to task notification value
 *
 * Setting the CONFIG_NOTIFICATION_VALUE_BYTES allows the end-user to define the
 * size of the direct to task notification value. The larger the size of the
 * notification value, the greater impact there will be on system performance
 * and memory usage. The default size is 8 bytes.
 *
 * This value determines the maximum payload size for direct-to-task
 * notifications: xTaskNotifyGive() accepts 0 to CONFIG_NOTIFICATION_VALUE_BYTES
 * bytes. Direct-to-task notifications are a lightweight alternative to message
 * queues for simple inter-task communication. Every task holds a notification
 * buffer of this size in its kernel memory, whether or not it ever receives a
 * notification, and the TaskNotification_t that xTaskNotifyTake() allocates
 * from the heap holds a buffer of the same size. The largest usable value is
 * 255, because notification lengths are Base_t.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 bytes).
 *
 * @note A task holds at most one pending notification; xTaskNotifyGive()
 * replaces a notification that has not been taken yet.
 *
 * @sa TaskNotification_t
 * @sa xTaskNotifyGive()
 * @sa xTaskNotifyTake()
 *
 */
  #if !defined(CONFIG_NOTIFICATION_VALUE_BYTES)
    #define CONFIG_NOTIFICATION_VALUE_BYTES 0x8u /* 8 */
  #endif /* if !defined(CONFIG_NOTIFICATION_VALUE_BYTES) */


/**
 * @brief Define the size in bytes of the task name
 *
 * Setting the CONFIG_TASK_NAME_BYTES allows the end-user to define the size of
 * the task name. The larger the size of the task name, the greater impact there
 * will be on system performance and memory usage. The default size is 8 bytes.
 *
 * Every task stores its name in a field of exactly this many bytes, and
 * TaskInfo_t and the buffer xTaskGetName() returns have the same size. The
 * stored name is the name passed to xTaskCreate() up to its first null byte,
 * or its first CONFIG_TASK_NAME_BYTES bytes if it has no null byte before
 * then, so a longer name is cut. The rest of the field is filled with zero
 * bytes, so a name that fills the field is not null-terminated. Spaces and
 * letter case are significant. xTaskGetHandleByName() compares names the same
 * way. Task names are useful for debugging and identifying tasks during
 * runtime inspection.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 bytes).
 *
 * @note Print a task name with an explicit length (for example printf with
 * "%.*s"), since it need not end with a null byte.
 *
 * @note Setting this value too small may make task names difficult to read in
 * debugging output. Setting it too large wastes memory on each task.
 *
 * @sa TaskInfo_t
 * @sa xTaskCreate()
 * @sa xTaskGetHandleByName()
 *
 */
  #if !defined(CONFIG_TASK_NAME_BYTES)
    #define CONFIG_TASK_NAME_BYTES 0x8u /* 8 */
  #endif /* if !defined(CONFIG_TASK_NAME_BYTES) */


/**
 * @brief Define the memory region size in bytes for all memory regions
 *
 * The heap memory region serves xMemAlloc() and the buffers that syscalls
 * return to the application (which the application frees with xMemFree()),
 * whereas the kernel memory region is used solely by the kernel for kernel
 * objects such as tasks, queues and their messages, timers, stream buffers and
 * devices. CONFIG_MEMORY_REGION_SIZE allows the end-user to define the size, in
 * bytes, of each memory region (heap and kernel). The size of all memory
 * regions needs to be adjusted to fit the memory requirements of the end-user's
 * application.
 *
 * The memory implementation uses variable-sized blocks. Each allocation is
 * rounded up to a multiple of CONFIG_MEMORY_ALIGNMENT and preceded by a block
 * header used for metadata and integrity checking. With the default 8-byte
 * alignment the header takes 16 bytes on AVR and 32-bit targets and 24 bytes
 * on 64-bit hosts.
 *
 * @par Memory Usage:
 * Since HeliOS maintains two separate memory regions (heap and kernel), the
 * two regions take this much static RAM, plus a few bytes of bookkeeping each:
 * Total system memory = 2 * CONFIG_MEMORY_REGION_SIZE
 *
 * @par Tuning Guidelines:
 * - Arduino Uno and other ATmega328P boards (2KB RAM): 0x200 (512 bytes)
 * - Embedded systems with limited RAM: 0x400 - 0x1000 (1KB - 4KB)
 * - Arduino AVR (Mega 2560, 8KB RAM): 0x800 - 0x1000 (2KB - 4KB)
 * - Small microcontrollers: 0x1000 - 0x4000 (4KB - 16KB)
 * - Medium embedded systems: 0x4000 - 0x10000 (16KB - 64KB)
 * - Larger embedded systems: 0x10000 - 0x40000 (64KB - 256KB)
 * - Systems with external RAM: 0x40000+ (256KB+)
 *
 * The default value is 0x200 (512 bytes), the same as the HeliOS 0.4.x
 * default, so that both regions together (1KB) fit on an Arduino Uno with room
 * left for the stack. On an AVR, each task takes about 72 bytes of the kernel
 * region. Boards with more RAM should raise this value; the filesystem needs
 * much more. For development and testing on systems with more RAM, a larger
 * value like 0x10000 (64KB) is recommended.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x200u for 512 bytes, 0x10000u for 64KB).
 *
 * @warning Reducing this value below the minimum requirements of your
 * application will lead to memory allocation failures.
 *
 * @note Increasing this value will increase the memory footprint of HeliOS,
 * which may be limited on resource-constrained systems.
 *
 * @note This value affects both heap and kernel memory regions equally.
 *
 * @sa CONFIG_MEMORY_MINIMUM_BLOCK_SIZE
 * @sa xMemAlloc()
 * @sa xMemFree()
 *
 */
  #if !defined(CONFIG_MEMORY_REGION_SIZE)
    #define CONFIG_MEMORY_REGION_SIZE 0x200u /* 512 bytes default (1KB total) */
  #endif /* if !defined(CONFIG_MEMORY_REGION_SIZE) */


/**
 * @brief Define the minimum block size to prevent fragmentation
 *
 * Setting CONFIG_MEMORY_MINIMUM_BLOCK_SIZE determines the smallest memory
 * fragment that will be created during block splitting. When allocating memory,
 * if the remaining space after allocation would be smaller than this threshold
 * plus the block header size, the entire block is allocated instead of being
 * split. This prevents the creation of tiny, unusable memory fragments that
 * increase fragmentation and reduce allocator efficiency.
 *
 * The default value is 32 bytes, which provides a good balance between memory
 * utilization and fragmentation prevention. Increasing this value reduces
 * fragmentation but may waste more memory. Decreasing it allows tighter memory
 * packing but increases fragmentation overhead. When a block is not split, the
 * extra bytes stay with the allocation unused; xMemGetUsed() and xMemGetSize()
 * still report the number of bytes requested.
 *
 * @note This value should be at least as large as the smallest typical
 * allocation size in your application.
 *
 * @note The build fails with an error if CONFIG_MEMORY_MINIMUM_BLOCK_SIZE plus
 * CONFIG_MEMORY_ALIGNMENT exceeds 0xFF00.
 *
 * @sa CONFIG_MEMORY_ALIGNMENT
 * @sa xMemAlloc()
 * @sa xMemFree()
 *
 */
  #if !defined(CONFIG_MEMORY_MINIMUM_BLOCK_SIZE)
    #define CONFIG_MEMORY_MINIMUM_BLOCK_SIZE 0x20u /* 32 bytes */
  #endif /* if !defined(CONFIG_MEMORY_MINIMUM_BLOCK_SIZE) */


/**
 * @brief Define memory alignment requirement for allocated memory
 *
 * Setting CONFIG_MEMORY_ALIGNMENT specifies the byte alignment of every block
 * in both memory regions, and so of the memory addresses returned by
 * xMemAlloc() and of the kernel's own objects. Every allocation size and the
 * block header are rounded up to a multiple of it. This is critical for
 * architectures that require aligned memory access (ARM, RISC-V, MIPS, etc.).
 *
 * Common alignment requirements:
 * - 4 bytes: Minimum for 32-bit architectures
 * - 8 bytes: Standard for 64-bit architectures and double precision floats
 * - 16 bytes: Required for SIMD operations (SSE, NEON, etc.)
 *
 * The alignment must be a power of 2. The default value is 8 bytes, which
 * provides compatibility with most data types on both 32-bit and 64-bit
 * systems. A larger value wastes more memory per allocation; on AVR, which
 * needs no alignment, a smaller value (down to 1) saves memory.
 *
 * @note On architectures with strict alignment requirements (e.g., ARM
 * Cortex-M0), misaligned access will cause a hard fault. There, use at least
 * 4-byte alignment.
 *
 * @warning The alignment value must be a non-zero power of 2 (1, 2, 4, 8, 16,
 * etc.). With GCC or Clang another value fails to compile; with other compilers
 * xSystemInit() returns ReturnError.
 *
 * @note HeliOS aligns its two memory regions to this value with the GCC and
 * Clang aligned attribute. With a compiler that supports neither, the linker
 * may place a region off this boundary, and xSystemInit() then fails.
 *
 * @sa xMemAlloc()
 * @sa CONFIG_MEMORY_MINIMUM_BLOCK_SIZE
 *
 */
  #if !defined(CONFIG_MEMORY_ALIGNMENT)
    #define CONFIG_MEMORY_ALIGNMENT 0x8u /* 8-byte alignment */
  #endif /* if !defined(CONFIG_MEMORY_ALIGNMENT) */


/**
 * @brief Define the minimum value for a message queue limit
 *
 * Setting the CONFIG_QUEUE_MINIMUM_LIMIT allows the end-user to define the
 * MINIMUM length limit a message queue can be created with using
 * xQueueCreate(). When a message queue length equals its limit, the message
 * queue will be considered full and return true when xQueueIsQueueFull() is
 * called. A full queue will also not accept messages from xQueueSend(). The
 * default value is 5.
 *
 * This setting enforces a minimum queue depth to prevent creating queues that
 * are too small to be useful. xQueueCreate() rejects a limit smaller than this
 * value with ReturnError; it does not round the limit up. The largest limit is
 * 255, because queue limits are Base_t.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x5u for 5 messages).
 *
 * @note The limit reserves no memory. Each message is allocated from kernel
 * memory when it is sent and freed when it is received or dropped, so the
 * memory a queue uses depends on how many messages are waiting in it.
 *
 * @sa xQueueIsQueueFull()
 * @sa xQueueSend()
 * @sa xQueueCreate()
 * @sa CONFIG_MESSAGE_VALUE_BYTES
 *
 */
  #if !defined(CONFIG_QUEUE_MINIMUM_LIMIT)
    #define CONFIG_QUEUE_MINIMUM_LIMIT 0x5u /* 5 */
  #endif /* if !defined(CONFIG_QUEUE_MINIMUM_LIMIT) */


/**
 * @brief Define the length of the stream buffer
 *
 * Setting CONFIG_STREAM_BUFFER_BYTES will define the length of stream buffers
 * created by xStreamCreate(). When the length of the stream buffer reaches this
 * value, it is considered full and can no longer be written to by calling
 * xStreamSend(). The default value is 32 bytes. The largest usable value is
 * 0xFFFF, because stream lengths are HalfWord_t.
 *
 * Stream buffers provide a byte-oriented data transfer mechanism, suitable for
 * streaming data between tasks. Unlike message queues which handle discrete
 * messages, stream buffers handle continuous byte streams.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x20u for 32 bytes).
 *
 * @note Each stream buffer allocates this many bytes of kernel memory for its
 * buffer when xStreamCreate() creates it. xStreamReceive() returns up to this
 * many bytes in one buffer allocated from the heap.
 *
 * @note Stream buffers are ideal for serial port data, sensor readings, or any
 * continuous data flow where message boundaries are not important.
 *
 * @sa xStreamCreate()
 * @sa xStreamSend()
 * @sa xStreamReceive()
 *
 */
  #if !defined(CONFIG_STREAM_BUFFER_BYTES)
    #define CONFIG_STREAM_BUFFER_BYTES 0x20u /* 32 */
  #endif /* if !defined(CONFIG_STREAM_BUFFER_BYTES) */


/**
 * @brief Enable task watchdog timers
 *
 * Defining CONFIG_TASK_WD_TIMER_ENABLE will enable the task watchdog timer
 * feature. This file defines it unconditionally, so it is on by default and
 * can only be turned off by removing its definition here, not from the
 * compiler command line.
 *
 * Each task then has a watchdog period, set with xTaskChangeWDPeriod() and
 * read with xTaskGetWDPeriod(); it starts at zero, which disables the check.
 * After each run of a task whose watchdog period is non-zero, the scheduler
 * compares how long that run took with the period, and if the run took longer
 * it suspends the task (TaskStateSuspended) until the application resumes it
 * with xTaskResume() or xTaskWait(). The watchdog cannot interrupt a run: a
 * task that never returns from its callback stalls the scheduler regardless.
 *
 * @note Enabling watchdog timers adds a Ticks_t to every task and a comparison
 * after every task run.
 *
 * @note When disabled, xTaskChangeWDPeriod() and xTaskGetWDPeriod() still exist
 * but always return ReturnError.
 *
 * @note To disable this feature, comment out or remove the definition of
 * CONFIG_TASK_WD_TIMER_ENABLE below.
 *
 * @sa xTaskChangeWDPeriod()
 * @sa xTaskGetWDPeriod()
 *
 */
  #if !defined(CONFIG_TASK_WD_TIMER_ENABLE)
    #define CONFIG_TASK_WD_TIMER_ENABLE
  #endif /* if !defined(CONFIG_TASK_WD_TIMER_ENABLE) */


/**
 * @brief Define to call an application idle hook from the scheduler
 *
 * Defining CONFIG_ENABLE_IDLE_HOOK makes the scheduler call
 * vApplicationIdleHook() at the end of each pass in which it ran no task in
 * the running state (TaskStateRunning). Waiting tasks whose timer expired or
 * that had a notification may still have run during that pass. Not defined by
 * default.
 *
 * When this setting is defined, the application must define the hook, or the
 * link fails:
 * @code {.c}
 * Word_t idlePasses = 0x0u;
 *
 * void vApplicationIdleHook(void) {
 *   idlePasses++;
 * }
 * @endcode
 *
 * @note HeliOS.h does not declare vApplicationIdleHook(). The kernel calls it
 * with C linkage, so in C++ code such as an Arduino sketch define it inside
 * extern "C" { ... }.
 *
 * @note The hook runs inside the scheduler loop; keep it short, because no task
 * runs until it returns.
 *
 * @sa xTaskStartScheduler()
 *
 */
  #if defined(DOXYGEN)
    #if !defined(CONFIG_ENABLE_IDLE_HOOK)
      #define CONFIG_ENABLE_IDLE_HOOK
    #endif /* if !defined(CONFIG_ENABLE_IDLE_HOOK) */
  #endif /* if defined(DOXYGEN) */


/**
 * @brief Define the length of a device driver name
 *
 * Setting CONFIG_DEVICE_NAME_BYTES will define the length of a device driver
 * name. The default length is 8 bytes, and the drivers in drivers/ use names of
 * exactly 8 characters (for example CHARDEV0 and BLOCKDEV).
 *
 * Every device stores the name its driver passes to `__RegisterDevice__()` in
 * a field of exactly this many bytes: the name up to its first null byte, or
 * its first CONFIG_DEVICE_NAME_BYTES bytes if it has no null byte before then,
 * so a longer name is cut. The rest of the field is filled with zero bytes, so
 * a name that fills the field is not null-terminated. The kernel stores the
 * name for identification only; it finds devices by their UID, never by name.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 bytes).
 *
 * @note Changing this value does not break drivers: a smaller value cuts their
 * names and a larger one pads them with zero bytes.
 *
 * @sa xDeviceRegisterDevice()
 *
 */
  #if !defined(CONFIG_DEVICE_NAME_BYTES)
    #define CONFIG_DEVICE_NAME_BYTES 0x8u /* 8 */
  #endif /* if !defined(CONFIG_DEVICE_NAME_BYTES) */


/**
 * @brief Enable the I/O subsystem (device drivers, filesystem, console)
 *
 * Defining CONFIG_ENABLE_IO_SUBSYSTEM will enable the complete I/O subsystem
 * including device driver framework (device.c), filesystem support (fs.c and
 * fat.c), and console functionality (console.c). When disabled, these
 * components are excluded from the build, reducing code size and memory
 * footprint. The default is disabled.
 *
 * The I/O subsystem provides:
 * - Device driver framework for block and character devices
 * - FAT32 filesystem support for persistent storage
 * - Interactive console with shell commands
 *
 * @note This is a master switch for the entire I/O subsystem. HeliOS.h declares
 * the device and filesystem syscalls in every build, but without this setting
 * they are not built, so a call to one of them fails to link. Without it the
 * other I/O settings, such as CONFIG_FS_BLOCK_DEVICE_UID, have no effect, and
 * defining CONFIG_ENABLE_CONSOLE breaks the build.
 *
 * @note The device drivers in drivers/ are not part of src/; add the ones you
 * use to your build.
 *
 * @note Disabling this setting can significantly reduce code size for
 * applications that don't require device I/O, filesystem, or console features.
 *
 * @note To enable this feature, define CONFIG_ENABLE_IO_SUBSYSTEM in your build
 * configuration (for example -DCONFIG_ENABLE_IO_SUBSYSTEM) or add a definition
 * of it to this file. The block below defines it only for the documentation.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 * @sa CONFIG_DEVICE_NAME_BYTES
 * @sa CONFIG_FS_BLOCK_DEVICE_UID
 *
 */
  #if defined(DOXYGEN)
    #if !defined(CONFIG_ENABLE_IO_SUBSYSTEM)
      #define CONFIG_ENABLE_IO_SUBSYSTEM
    #endif /* if !defined(CONFIG_ENABLE_IO_SUBSYSTEM) */
  #endif /* if defined(DOXYGEN) */


/**
 * @brief Define the UID of the block device that holds the filesystem
 *
 * Setting CONFIG_FS_BLOCK_DEVICE_UID specifies the UID of the device that
 * xFSFormat() formats and xFSMount() mounts, and so the device every other
 * filesystem syscall uses. The default is 0x1000u, the UID of the block
 * device driver BLOCKDEV (drivers/block). Because every mount uses this one
 * device, only one volume can be mounted at a time.
 *
 * The filesystem reads and writes the volume one sector at a time: for each
 * sector it sends the device a BLOCK_CMD_SET_ADDRESS configuration request
 * (a BlockDeviceCommand_t, defined in src/types.h) and then reads or writes
 * one block. The device must handle that request as BLOCKDEV does, and its
 * block size must equal the volume's sector size. It must be registered,
 * initialized and configured before xFSFormat() or xFSMount() is called;
 * xFSMount() shows the setup with BLOCKDEV and the RAM disk RAMDISK0.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x1000u).
 *
 * @note This setting only has effect when CONFIG_ENABLE_IO_SUBSYSTEM is
 * defined.
 *
 * @sa xFSMount()
 * @sa xFSFormat()
 * @sa CONFIG_ENABLE_IO_SUBSYSTEM
 *
 */
  #if !defined(CONFIG_FS_BLOCK_DEVICE_UID)
    #define CONFIG_FS_BLOCK_DEVICE_UID 0x1000u /* BLOCKDEV */
  #endif /* if !defined(CONFIG_FS_BLOCK_DEVICE_UID) */


/**
 * @brief Define the RAM disk size in bytes
 *
 * Setting CONFIG_RAMDISK_SIZE_BYTES specifies the size of the RAM disk in
 * bytes. The RAM disk driver RAMDISK0 (drivers/ramdisk, UID 0x0100) provides a
 * volatile block storage device useful for testing filesystem operations
 * without physical storage hardware. The default is 0x100000u (1 MB).
 *
 * @note The RAM disk is a static array of this size inside the driver, separate
 * from the HeliOS memory regions, so a 1 MB RAM disk consumes 1 MB of static
 * memory. It takes memory only when the RAMDISK0 driver is built. Adjust this
 * value based on available RAM; the default is too large for most
 * microcontrollers.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100000u for 1 MB, 0x200000u for 2 MB).
 *
 * @note This setting only affects the RAM disk driver. Physical block devices
 * have their size determined by the hardware.
 *
 * @sa CONFIG_FS_BLOCK_DEVICE_UID
 *
 */
  #if !defined(CONFIG_RAMDISK_SIZE_BYTES)
    #define CONFIG_RAMDISK_SIZE_BYTES 0x100000u /* 1 MB */
  #endif /* if !defined(CONFIG_RAMDISK_SIZE_BYTES) */


/**
 * @brief Enable the console subsystem
 *
 * Defining CONFIG_ENABLE_CONSOLE will enable the interactive console feature.
 * The first xTaskStartScheduler() call that starts the scheduler calls
 * xConsoleInit() and creates a task named "Console" that runs vConsoleTask(),
 * providing a UNIX-like command-line interface over a character device. The
 * default is disabled.
 *
 * The console provides a minimal shell with the commands help, version,
 * tasks, mem, clear, echo, ls, cd, pwd, cat, mv, rm and mkdir. When it finds
 * its character device running and available (at first, again after the
 * device stopped running or being available, and again after a call to
 * xConsoleInit()), it prints a banner, tries to mount the filesystem with
 * xFSMount(), and prints the prompt.
 *
 * @note Enabling the console requires CONFIG_ENABLE_IO_SUBSYSTEM to be defined
 * as the console is part of the I/O subsystem; without it the build fails.
 *
 * @note Enabling the console requires a properly configured character device
 * driver as specified by CONFIG_CHAR_DEVICE_UID.
 *
 * @note The console task is an ordinary task: it counts in
 * xTaskGetNumberOfTasks() and against the limit on xTaskCreate() calls.
 * xTaskStartScheduler() still needs at least one task created by the
 * application.
 *
 * @note To enable this feature, define CONFIG_ENABLE_CONSOLE in your build
 * configuration or add a definition of it to this file. The block below defines
 * it only for the documentation.
 *
 * @sa CONFIG_ENABLE_IO_SUBSYSTEM
 * @sa CONFIG_CHAR_DEVICE_UID
 * @sa CONFIG_CONSOLE_TASK_MODE
 *
 */
  #if defined(DOXYGEN)
    #if !defined(CONFIG_ENABLE_CONSOLE)
      #define CONFIG_ENABLE_CONSOLE
    #endif /* if !defined(CONFIG_ENABLE_CONSOLE) */
  #endif /* if defined(DOXYGEN) */


/**
 * @brief Define the character device UID for console operations
 *
 * Setting CONFIG_CHAR_DEVICE_UID specifies which character device the console
 * will use for input and output. This UID must match a registered character
 * device driver in the system. The default is 0x2000u (CHARDEV0, in
 * drivers/char).
 *
 * The console requires a bidirectional character device, typically a UART,
 * USART, or USB CDC virtual COM port, to communicate with the user. It calls
 * the device's driver directly and sends it CHARDEV0's CHAR_CMD_SET_PARAMS
 * requests, so the device must be CHARDEV0 or a driver that accepts the same
 * requests.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2000u).
 *
 * @note The character device must be registered, initialized and configured
 * (for CHARDEV0, with a CHAR_CMD_CONFIG request through xDeviceConfigDevice()
 * whose protocol is CHAR_PROTOCOL_RAW; CHARDEV0 refuses to read or write in
 * any other protocol). The console task looks the device up each time it runs
 * and does nothing until it finds it in DeviceStateRunning with its available
 * field set (see xDeviceIsAvailable()). CHARDEV0 sets that field when its
 * CHAR_CMD_CONFIG request succeeds, so it can be configured before or after
 * xTaskStartScheduler() without losing the banner. CHARDEV0 refuses the
 * request until the I/O device it names is available.
 *
 * @note This setting only has effect when CONFIG_ENABLE_CONSOLE is defined.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 *
 */
  #if !defined(CONFIG_CHAR_DEVICE_UID)
    #define CONFIG_CHAR_DEVICE_UID 0x2000u /* CHARDEV0 */
  #endif /* if !defined(CONFIG_CHAR_DEVICE_UID) */


/**
 * @brief Define the console task scheduling mode
 *
 * Setting CONFIG_CONSOLE_TASK_MODE specifies whether the console task runs
 * continuously with normal task scheduling or event-driven via a timer. Valid
 * values:
 * - 0: Continuous mode - the task is in the running state and is scheduled like
 *   any other running task
 * - 1: Event-driven mode - the task is in the waiting state and runs each time
 *   its timer period, CONFIG_CONSOLE_TIMER_PERIOD_MS, elapses
 *
 * The default is 1 (event-driven) to reduce CPU usage when the console is idle.
 * Each run of the console task reads at most one character.
 *
 * @note The value should be 0 or 1; any non-zero value selects event-driven
 * mode.
 *
 * @note In event-driven mode, the timer period is set by
 * CONFIG_CONSOLE_TIMER_PERIOD_MS.
 *
 * @note This setting only has effect when CONFIG_ENABLE_CONSOLE is defined.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 * @sa CONFIG_CONSOLE_TIMER_PERIOD_MS
 *
 */
  #if !defined(CONFIG_CONSOLE_TASK_MODE)
    #define CONFIG_CONSOLE_TASK_MODE 0x1u /* 1 - event-driven */
  #endif /* if !defined(CONFIG_CONSOLE_TASK_MODE) */


/**
 * @brief Define the console timer period in milliseconds
 *
 * Setting CONFIG_CONSOLE_TIMER_PERIOD_MS specifies how often the console task
 * runs when in event-driven mode (CONFIG_CONSOLE_TASK_MODE = 1). The default is
 * 50 milliseconds, providing responsive interactive performance while
 * minimizing CPU overhead. The value is passed to xTaskChangePeriod(), so it is
 * in scheduler ticks; a tick is one millisecond on the Arduino and POSIX ports.
 * It must not be zero: a waiting task with a zero period never runs on its
 * timer.
 *
 * This value represents the polling interval for checking user input. Lower
 * values provide more responsive input but increase CPU usage. Higher values
 * reduce overhead but may make the console feel sluggish. The console reads at
 * most one character per run, so at the default it takes in at most 20
 * characters per second; faster input must be buffered by the device driver.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x32u for 50 milliseconds).
 *
 * @note This setting only has effect when CONFIG_ENABLE_CONSOLE is defined and
 * CONFIG_CONSOLE_TASK_MODE is set to 1 (event-driven).
 *
 * @note Typical values range from 10ms (very responsive) to 100ms (low
 * overhead).
 *
 * @sa CONFIG_ENABLE_CONSOLE
 * @sa CONFIG_CONSOLE_TASK_MODE
 *
 */
  #if !defined(CONFIG_CONSOLE_TIMER_PERIOD_MS)
    #define CONFIG_CONSOLE_TIMER_PERIOD_MS 0x32u /* 50 milliseconds */
  #endif /* if !defined(CONFIG_CONSOLE_TIMER_PERIOD_MS) */


/**
 * @brief Define the maximum command line length
 *
 * Setting CONFIG_CONSOLE_MAX_COMMAND_LENGTH specifies the maximum number of
 * characters that can be entered in a single command line, including arguments.
 * The default is 80 characters, matching traditional terminal line lengths.
 *
 * The console keeps the line in a buffer of CONFIG_CONSOLE_MAX_COMMAND_LENGTH +
 * 1 bytes, so a line of exactly this many characters is kept whole. Printable
 * characters typed after the line is full are ignored: they are neither stored
 * nor echoed. Consider increasing this value for scripts or commands with long
 * file paths.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x50u for 80 characters).
 *
 * @note Larger values increase RAM usage for the input buffer, which is static.
 *
 * @note This setting only has effect when CONFIG_ENABLE_CONSOLE is defined.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 *
 */
  #if !defined(CONFIG_CONSOLE_MAX_COMMAND_LENGTH)
    #define CONFIG_CONSOLE_MAX_COMMAND_LENGTH 0x50u /* 80 characters */
  #endif /* if !defined(CONFIG_CONSOLE_MAX_COMMAND_LENGTH) */


/**
 * @brief Enable character echo by default
 *
 * Defining CONFIG_CONSOLE_ECHO_ENABLED will cause the console to echo typed
 * characters back to the user terminal by default. This can be toggled at
 * runtime through the console. The default is enabled for typical interactive
 * terminal use. This file defines it unconditionally, so it can only be turned
 * off by removing its definition here.
 *
 * Echo allows users to see what they are typing. This is standard behavior for
 * interactive terminals but may be undesirable for password entry or automated
 * input.
 *
 * @note This setting only defines the initial/default state, which
 * xConsoleInit() restores. The console command "echo" with no arguments
 * toggles echo during runtime; with arguments it prints them.
 *
 * @note This setting only has effect when CONFIG_ENABLE_CONSOLE is defined.
 *
 * @note To disable echo by default, comment out or remove the definition of
 * CONFIG_CONSOLE_ECHO_ENABLED below.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 *
 */
  #if !defined(CONFIG_CONSOLE_ECHO_ENABLED)
    #define CONFIG_CONSOLE_ECHO_ENABLED
  #endif /* if !defined(CONFIG_CONSOLE_ECHO_ENABLED) */


/**
 * @brief Define the console command prompt
 *
 * Setting CONFIG_CONSOLE_PROMPT specifies the string displayed as the command
 * prompt. The default is "$ " (a dollar sign and a space) to match UNIX shell
 * conventions.
 *
 * The prompt is displayed after the console banner and after each line the
 * user enters (including an empty one), indicating the console is ready for
 * input.
 *
 * @note The value should be a string literal (e.g., "$ " or "HeliOS> ").
 *
 * @note Keep the prompt short to conserve screen space and bandwidth.
 *
 * @note This setting only has effect when CONFIG_ENABLE_CONSOLE is defined.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 *
 */
  #if !defined(CONFIG_CONSOLE_PROMPT)
    #define CONFIG_CONSOLE_PROMPT "$ "
  #endif /* if !defined(CONFIG_CONSOLE_PROMPT) */


/**
 * @brief Define the maximum length of a filesystem path
 *
 * Setting CONFIG_FS_MAX_PATH_LENGTH specifies the longest path, in
 * characters and not counting the terminating NUL, that the filesystem
 * syscalls accept. They refuse a longer path with ReturnError, and read at
 * most CONFIG_FS_MAX_PATH_LENGTH + 1 bytes of it. The default is 0xFFu (255
 * characters). xFileOpen() describes the rules for paths.
 *
 * The console (CONFIG_ENABLE_CONSOLE) also uses this value as the size of its
 * path buffers, the NUL included, so the paths it builds are at most
 * CONFIG_FS_MAX_PATH_LENGTH - 1 characters long; what the user types is also
 * limited by CONFIG_CONSOLE_MAX_COMMAND_LENGTH. Its current directory is a
 * static buffer of this size.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0xFFu for 255 characters).
 *
 * @note This setting only has effect when CONFIG_ENABLE_IO_SUBSYSTEM is
 * defined.
 *
 * @sa xFileOpen()
 * @sa CONFIG_ENABLE_CONSOLE
 *
 */
  #if !defined(CONFIG_FS_MAX_PATH_LENGTH)
    #define CONFIG_FS_MAX_PATH_LENGTH 0xFFu /* 255 characters */
  #endif /* if !defined(CONFIG_FS_MAX_PATH_LENGTH) */


/**
 * @brief Define the default RX buffer size for character devices
 *
 * Setting CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE specifies the default receive
 * buffer size of the character device driver CHARDEV0 (drivers/char). It is
 * used when the CHAR_CMD_CONFIG request sent with xDeviceConfigDevice() has an
 * rxBufferSize of zero, and the size chosen is written back to the request.
 * The default is 256 bytes; the largest usable value is 0xFFFF, because
 * buffer sizes are HalfWord_t.
 *
 * This buffer holds incoming data from the character device until it can be
 * read by the application. Larger buffers reduce the risk of data loss during
 * burst transfers but consume more RAM.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note CHARDEV0 allocates the receive buffer from kernel memory only in cooked
 * line mode (CHAR_LINE_COOKED); in raw mode it only records the size.
 *
 * @sa CONFIG_CHAR_DEFAULT_TX_BUFFER_SIZE
 *
 */
  #if !defined(CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE)
    #define CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE 0x100u /* 256 bytes */
  #endif /* if !defined(CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE) */


/**
 * @brief Define the default TX buffer size for character devices
 *
 * Setting CONFIG_CHAR_DEFAULT_TX_BUFFER_SIZE specifies the default transmit
 * buffer size of the character device driver CHARDEV0 (drivers/char). It is
 * used when the CHAR_CMD_CONFIG request sent with xDeviceConfigDevice() has a
 * txBufferSize of zero, and the size chosen is written back to the request.
 * The default is 256 bytes; the largest usable value is 0xFFFF, because
 * buffer sizes are HalfWord_t.
 *
 * This buffer holds outgoing data to be transmitted by the character device.
 * Larger buffers allow more data to be queued for transmission but consume
 * more RAM.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note CHARDEV0 allocates the transmit buffer from kernel memory only in
 * cooked line mode (CHAR_LINE_COOKED); in raw mode it only records the size.
 *
 * @sa CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE
 *
 */
  #if !defined(CONFIG_CHAR_DEFAULT_TX_BUFFER_SIZE)
    #define CONFIG_CHAR_DEFAULT_TX_BUFFER_SIZE 0x100u /* 256 bytes */
  #endif /* if !defined(CONFIG_CHAR_DEFAULT_TX_BUFFER_SIZE) */


/**
 * @brief Define the maximum FAT path component length
 *
 * Setting CONFIG_FAT_MAX_PATH_COMPONENT was meant to specify the maximum
 * length of a single path component (a directory or file name). The default
 * is 256 bytes.
 *
 * @note HeliOS does not use this setting; changing it has no effect. Every
 * path component is an 8.3 name of at most 12 characters (see xFileOpen()),
 * and CONFIG_FS_MAX_PATH_LENGTH limits the whole path.
 *
 * @sa CONFIG_FS_MAX_PATH_LENGTH
 *
 */
  #if !defined(CONFIG_FAT_MAX_PATH_COMPONENT)
    #define CONFIG_FAT_MAX_PATH_COMPONENT 0x100u /* 256 bytes */
  #endif /* if !defined(CONFIG_FAT_MAX_PATH_COMPONENT) */


/**
 * @brief Define the console numeric buffer size
 *
 * Setting CONFIG_CONSOLE_NUM_BUFFER_SIZE specifies the internal buffer size
 * for numeric string formatting operations in the console. The default is 16
 * bytes. The console prints numbers (task IDs, run times, memory statistics)
 * as 32-bit hexadecimal values such as 0x1F4, which need at most 11 bytes: the
 * "0x" prefix, eight digits and a null byte.
 *
 * This buffer is a local array used during number-to-string conversion for
 * console output. With a smaller buffer the leading digits are lost, and below
 * 3 bytes nothing is printed.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x10u for 16 bytes).
 *
 * @note This is an internal working buffer; most applications should not need
 * to change this value.
 *
 * @sa CONFIG_CONSOLE_ECHO_BUFFER_SIZE
 * @sa CONFIG_CONSOLE_CHAR_BUFFER_SIZE
 *
 */
  #if !defined(CONFIG_CONSOLE_NUM_BUFFER_SIZE)
    #define CONFIG_CONSOLE_NUM_BUFFER_SIZE 0x10 /* 16 bytes */
  #endif /* if !defined(CONFIG_CONSOLE_NUM_BUFFER_SIZE) */


/**
 * @brief Define the console echo buffer size
 *
 * Setting CONFIG_CONSOLE_ECHO_BUFFER_SIZE specifies the internal buffer size
 * for character echo operations in the console. The default is 2 bytes,
 * sufficient for single character echo plus null terminator. It must be at
 * least 2.
 *
 * This buffer is a local array used when echoing user input back to the
 * terminal and when the cat command prints a file one character at a time.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2u for 2 bytes).
 *
 * @note This is an internal working buffer; most applications should not need
 * to change this value.
 *
 * @sa CONFIG_CONSOLE_NUM_BUFFER_SIZE
 * @sa CONFIG_CONSOLE_CHAR_BUFFER_SIZE
 *
 */
  #if !defined(CONFIG_CONSOLE_ECHO_BUFFER_SIZE)
    #define CONFIG_CONSOLE_ECHO_BUFFER_SIZE 0x2 /* 2 bytes */
  #endif /* if !defined(CONFIG_CONSOLE_ECHO_BUFFER_SIZE) */


/**
 * @brief Define the console character buffer size
 *
 * Setting CONFIG_CONSOLE_CHAR_BUFFER_SIZE was meant to specify the internal
 * buffer size for single character operations in the console. The default is
 * 2 bytes.
 *
 * @note HeliOS does not use this setting; changing it has no effect.
 *
 * @sa CONFIG_CONSOLE_NUM_BUFFER_SIZE
 * @sa CONFIG_CONSOLE_ECHO_BUFFER_SIZE
 *
 */
  #if !defined(CONFIG_CONSOLE_CHAR_BUFFER_SIZE)
    #define CONFIG_CONSOLE_CHAR_BUFFER_SIZE 0x2 /* 2 bytes */
  #endif /* if !defined(CONFIG_CONSOLE_CHAR_BUFFER_SIZE) */


/**
 * @brief Define the filesystem path buffer size
 *
 * Setting CONFIG_FS_PATH_BUFFER_SIZE was meant to specify the size of the
 * stack buffers into which the filesystem copied paths. The default is 256
 * bytes.
 *
 * @note HeliOS does not use this setting; changing it has no effect. The
 * filesystem reads each path in place and copies none, and
 * CONFIG_FS_MAX_PATH_LENGTH limits the path's length.
 *
 * @sa CONFIG_FS_MAX_PATH_LENGTH
 *
 */
  #if !defined(CONFIG_FS_PATH_BUFFER_SIZE)
    #define CONFIG_FS_PATH_BUFFER_SIZE 0x100u /* 256 bytes */
  #endif /* if !defined(CONFIG_FS_PATH_BUFFER_SIZE) */


/**
 * @brief Define the console cat command buffer size
 *
 * Setting CONFIG_CONSOLE_CAT_BUFFER_SIZE specifies the size of the buffer used
 * by the console 'cat' command for reading file contents. The default is 256
 * bytes.
 *
 * The cat command reads files in chunks of at most this size and outputs them
 * to the console. Larger buffers reduce the number of read operations for large
 * files but need more free heap.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note Each chunk is read with xFileRead(), which allocates it from the heap;
 * cat frees it before reading the next one.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 *
 */
  #if !defined(CONFIG_CONSOLE_CAT_BUFFER_SIZE)
    #define CONFIG_CONSOLE_CAT_BUFFER_SIZE 0x100u /* 256 bytes */
  #endif /* if !defined(CONFIG_CONSOLE_CAT_BUFFER_SIZE) */


/**
 * @brief Define the maximum file path length for operations
 *
 * Setting CONFIG_FS_MAX_PATH_COPY_LENGTH was meant to specify the maximum
 * number of characters of a path stored in an open file's handle. The
 * default is 255 bytes.
 *
 * @note HeliOS does not use this setting; changing it has no effect. File
 * handles do not store their path.
 *
 * @sa CONFIG_FS_MAX_PATH_LENGTH
 *
 */
  #if !defined(CONFIG_FS_MAX_PATH_COPY_LENGTH)
    #define CONFIG_FS_MAX_PATH_COPY_LENGTH 0xFFu /* 255 bytes */
  #endif /* if !defined(CONFIG_FS_MAX_PATH_COPY_LENGTH) */


/**
 * @brief Define the maximum console string length
 *
 * Setting CONFIG_CONSOLE_MAX_STRING_LENGTH specifies the maximum length of
 * strings that can be processed by console write operations. The default is
 * 65535 bytes (64 KB).
 *
 * This value provides an upper bound for string length calculations to prevent
 * infinite loops on improperly terminated strings: the console writes at most
 * this many bytes of a string. CHARDEV0 takes at most 0xFFFF bytes per write,
 * so with a larger value a longer string is not written at all.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0xFFFFu for 65535 bytes).
 *
 * @note This is a safety limit; normal console output should be much shorter.
 *
 * @sa CONFIG_ENABLE_CONSOLE
 *
 */
  #if !defined(CONFIG_CONSOLE_MAX_STRING_LENGTH)
    #define CONFIG_CONSOLE_MAX_STRING_LENGTH 0xFFFFu /* 65535 bytes */
  #endif /* if !defined(CONFIG_CONSOLE_MAX_STRING_LENGTH) */


/**
 * @brief Define the minimum buffer size for hex output
 *
 * Setting CONFIG_CONSOLE_HEX_OUTPUT_MIN_BUFFER was meant to specify the
 * minimum buffer size required for hexadecimal number formatting in console
 * output. The default is 3 bytes.
 *
 * @note HeliOS does not use this setting; changing it has no effect. The
 * console's number formatter has its own fixed minimum of 3 bytes (see
 * CONFIG_CONSOLE_NUM_BUFFER_SIZE).
 *
 * @sa CONFIG_CONSOLE_NUM_BUFFER_SIZE
 *
 */
  #if !defined(CONFIG_CONSOLE_HEX_OUTPUT_MIN_BUFFER)
    #define CONFIG_CONSOLE_HEX_OUTPUT_MIN_BUFFER 0x3u /* 3 bytes */
  #endif /* if !defined(CONFIG_CONSOLE_HEX_OUTPUT_MIN_BUFFER) */


/**
 * @brief Define the maximum number of mounted volumes
 *
 * Setting CONFIG_FAT_MAX_MOUNTED_VOLUMES specifies the number of entries in
 * the static table in which the filesystem records the UIDs of the block
 * devices that are mounted. The default is 8. It must be at least 1.
 *
 * Every volume is mounted from the one device CONFIG_FS_BLOCK_DEVICE_UID, and
 * xFSMount() refuses a device that is already mounted, so at most one entry
 * is ever used and only one volume can be mounted at a time, whatever this
 * value. Each entry above the first only costs two bytes of RAM.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x1u for 1 volume).
 *
 * @sa xFSMount()
 * @sa xFSUnmount()
 * @sa CONFIG_FS_BLOCK_DEVICE_UID
 *
 */
  #if !defined(CONFIG_FAT_MAX_MOUNTED_VOLUMES)
    #define CONFIG_FAT_MAX_MOUNTED_VOLUMES 0x8u /* 8 volumes */
  #endif /* if !defined(CONFIG_FAT_MAX_MOUNTED_VOLUMES) */


/**
 * @brief Define the number of clusters searched for free space
 *
 * Setting CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS limits the clusters the
 * filesystem allocates to the first CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS data
 * clusters of the volume. The default is 65536 (0x10000) clusters.
 *
 * Whenever the filesystem needs a new cluster, for file data or to create or
 * grow a directory, it reads the FAT from a starting cluster onwards,
 * wrapping around, until it finds a free cluster, but it searches only these
 * clusters. On a volume with more clusters the others are never used: once
 * the searched ones are full, allocations fail although the volume still has
 * free space. A search that finds nothing reads one FAT sector for every 128
 * clusters (with 512-byte sectors), so a lower value bounds the time an
 * allocation can take on a nearly full volume. The default volume written by
 * xFSFormat() has only 188 clusters, so the limit does not affect it.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x10000u for 65536 clusters).
 *
 * @sa xFileWrite()
 * @sa CONFIG_FS_VOL_INFO_CLUSTER_LIMIT
 *
 */
  #if !defined(CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS)
    #define CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS 0x10000u /* 65536 clusters */
  #endif /* if !defined(CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS) */


/**
 * @brief Define the default sector size for storage devices
 *
 * Setting CONFIG_DEFAULT_SECTOR_SIZE specifies the default sector size. The
 * default is 512 bytes (0x200u), which is traditional for most storage
 * devices. It is used in two places:
 * - The block device driver BLOCKDEV (drivers/block) uses it as its block size
 *   after xDeviceInitDevice(), until a BLOCK_CMD_CONFIG request sets the real
 *   block size.
 * - xFSMount() uses it as the volume's sector size until it has read the boot
 *   sector, which then gives the sector size.
 *
 * While 512 bytes is the traditional standard, modern storage devices (SD
 * cards, SSDs, eMMC) often use 4096-byte sectors.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x200u for 512 bytes, 0x1000u for 4096 bytes).
 *
 * @sa CONFIG_FS_FORMAT_BYTES_PER_SECTOR
 *
 */
  #if !defined(CONFIG_DEFAULT_SECTOR_SIZE)
    #define CONFIG_DEFAULT_SECTOR_SIZE 0x200u /* 512 bytes */
  #endif /* if !defined(CONFIG_DEFAULT_SECTOR_SIZE) */


/**
 * @brief Define the bytes per sector for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_BYTES_PER_SECTOR specifies the sector size of the
 * volume that xFSFormat() writes. The default is 512 bytes (0x200u).
 *
 * It must be a power of two from 512 to 4096 and equal the block size of the
 * device CONFIG_FS_BLOCK_DEVICE_UID (for BLOCKDEV, the blockSize of its
 * BLOCK_CMD_CONFIG request), or xFSFormat() refuses to format. A mounted
 * volume uses the sector size recorded in its boot sector, not this
 * setting.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x200u for 512 bytes).
 *
 * @sa CONFIG_DEFAULT_SECTOR_SIZE
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_BYTES_PER_SECTOR)
    #define CONFIG_FS_FORMAT_BYTES_PER_SECTOR 0x200u /* 512 bytes */
  #endif /* if !defined(CONFIG_FS_FORMAT_BYTES_PER_SECTOR) */


/**
 * @brief Define the sectors per cluster for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER specifies the number of
 * sectors per cluster of the volume that xFSFormat() writes. The default is
 * 8 sectors, which with 512-byte sectors makes 4096-byte clusters.
 *
 * It must be a power of two from 1 to 128, and a cluster (this value times
 * CONFIG_FS_FORMAT_BYTES_PER_SECTOR) must not be larger than 32 KiB, or
 * xFSFormat() refuses to format. Space is allocated in clusters: a file that is not empty takes at least one
 * cluster, and so does every directory. Smaller clusters waste less space on
 * small files, but give the volume more clusters, which need larger FATs
 * (see CONFIG_FS_FORMAT_SECTORS_PER_FAT).
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 sectors).
 *
 * @sa CONFIG_FS_FORMAT_BYTES_PER_SECTOR
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER)
    #define CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER 0x8u /* 8 sectors */
  #endif /* if !defined(CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER) */


/**
 * @brief Define the number of reserved sectors for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_RESERVED_SECTORS specifies the number of reserved
 * sectors, the boot sector included, at the start of the volume that
 * xFSFormat() writes; the FATs follow them. The default is 32 sectors
 * (0x20u), the usual value for FAT32.
 *
 * xFSFormat() writes the boot sector to sector 0, the FSInfo sector to
 * sector 1 and their backups to sectors 6 and 7, and leaves the other
 * reserved sectors as they are. The value must be from 8 to 65535, or
 * xFSFormat() refuses to format: with fewer, the FATs would overwrite the
 * backups.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x20u for 32 sectors).
 *
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_RESERVED_SECTORS)
    #define CONFIG_FS_FORMAT_RESERVED_SECTORS 0x20u /* 32 sectors */
  #endif /* if !defined(CONFIG_FS_FORMAT_RESERVED_SECTORS) */


/**
 * @brief Define the number of FAT copies for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_NUM_FATS specifies the number of copies of the
 * File Allocation Table on the volume that xFSFormat() writes. The default is
 * 2, the usual value.
 *
 * The filesystem writes every change to all copies and reads only the first.
 * A second copy lets a repair tool on another system recover from a damaged
 * first copy, but every copy takes CONFIG_FS_FORMAT_SECTORS_PER_FAT sectors
 * and adds a sector write to every change of the FAT. It must be from 1 to
 * 255, or xFSFormat() refuses to format.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2u for 2 FAT copies).
 *
 * @sa CONFIG_FS_FORMAT_SECTORS_PER_FAT
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_NUM_FATS)
    #define CONFIG_FS_FORMAT_NUM_FATS 0x2u /* 2 FAT copies */
  #endif /* if !defined(CONFIG_FS_FORMAT_NUM_FATS) */


/**
 * @brief Define the sectors per FAT for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_SECTORS_PER_FAT specifies the size in sectors of
 * each FAT on the volume that xFSFormat() writes. The default is 256 sectors
 * (0x100u).
 *
 * xFSFormat() does not compute it. Each FAT needs a 4-byte entry for every
 * cluster plus two, and it must be smaller than the sectors after the
 * reserved ones divided by CONFIG_FS_FORMAT_NUM_FATS; otherwise xFSFormat()
 * refuses to format. The clusters are the sectors left after the reserved
 * sectors and the FATs, divided by CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER, so a
 * larger FAT leaves fewer clusters. The default is far more than the default
 * volume needs: its two FATs take 512 of its 2048 sectors and have room for
 * 32768 clusters, but the volume has 188. With the other settings at their
 * defaults, 2 sectors per FAT would be enough and would leave 251 clusters.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 sectors).
 *
 * @sa CONFIG_FS_FORMAT_NUM_FATS
 * @sa CONFIG_FAT_DEFAULT_TOTAL_SECTORS
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_SECTORS_PER_FAT)
    #define CONFIG_FS_FORMAT_SECTORS_PER_FAT 0x100u /* 256 sectors */
  #endif /* if !defined(CONFIG_FS_FORMAT_SECTORS_PER_FAT) */


/**
 * @brief Define the root directory cluster for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_ROOT_CLUSTER specifies the cluster that holds the
 * root directory of the volume that xFSFormat() writes. The default is
 * cluster 2 (0x2u), the first data cluster and the usual choice.
 *
 * It must be a cluster of the volume, from 2 to the number of clusters plus
 * 1, or xFSFormat() refuses to format. The root directory starts as one
 * cluster and grows like any other directory.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2u for cluster 2).
 *
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_ROOT_CLUSTER)
    #define CONFIG_FS_FORMAT_ROOT_CLUSTER 0x2u /* Cluster 2 */
  #endif /* if !defined(CONFIG_FS_FORMAT_ROOT_CLUSTER) */


/**
 * @brief Define the total number of sectors of a formatted volume
 *
 * Setting CONFIG_FAT_DEFAULT_TOTAL_SECTORS specifies the size in sectors of
 * the volume that xFSFormat() writes. The default is 2048 sectors (0x800u),
 * 1 MB with 512-byte sectors, the size of the default RAM disk
 * (CONFIG_RAMDISK_SIZE_BYTES).
 *
 * xFSFormat() asks the device CONFIG_FS_BLOCK_DEVICE_UID for its number of
 * blocks and refuses to format if the value is larger. A smaller value is
 * allowed; the blocks after the volume are left alone.
 *
 * With the default settings the volume has 188 clusters of 4096 bytes. The
 * FAT32 specification requires at least 65525 clusters, so the volume is
 * FAT32 in layout only: operating systems that follow the specification,
 * Windows among them, will not recognize it as FAT32.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x800u for 2048 sectors).
 *
 * @sa xFSFormat()
 * @sa CONFIG_FS_FORMAT_SECTORS_PER_FAT
 *
 */
  #if !defined(CONFIG_FAT_DEFAULT_TOTAL_SECTORS)
    #define CONFIG_FAT_DEFAULT_TOTAL_SECTORS 0x800u /* 2048 sectors (1MB) */
  #endif /* if !defined(CONFIG_FAT_DEFAULT_TOTAL_SECTORS) */


/**
 * @brief Define the volume serial number for filesystem formatting
 *
 * Setting CONFIG_FAT_DEFAULT_VOLUME_ID specifies the 32-bit volume serial
 * number that xFSFormat() writes to the boot sector. The default is
 * 0x12345678u. Every volume xFSFormat() writes gets the same number. Other
 * systems may use it to tell volumes apart; HeliOS never reads it.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x12345678u). Any 32-bit value is allowed.
 *
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FAT_DEFAULT_VOLUME_ID)
    #define CONFIG_FAT_DEFAULT_VOLUME_ID 0x12345678u /* Default volume ID */
  #endif /* if !defined(CONFIG_FAT_DEFAULT_VOLUME_ID) */


/**
 * @brief Define the cluster limit for filesystem volume info operations
 *
 * Setting CONFIG_FS_VOL_INFO_CLUSTER_LIMIT specifies how many data clusters,
 * counting from the first, xFSGetVolumeInfo() examines when it counts the
 * free clusters. The default is 4096 clusters (0x1000u).
 *
 * The count reads one FAT sector for every 128 clusters (with 512-byte
 * sectors), so the limit bounds the time xFSGetVolumeInfo() takes. On a
 * volume with more clusters than the limit, the clusters after it are not
 * counted, so freeClusters and freeBytes in VolumeInfo_t are too low;
 * totalClusters is not affected. The default volume written by xFSFormat()
 * has 188 clusters, so its count is exact.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x1000u for 4096 clusters).
 *
 * @sa xFSGetVolumeInfo()
 * @sa VolumeInfo_t
 *
 */
  #if !defined(CONFIG_FS_VOL_INFO_CLUSTER_LIMIT)
    #define CONFIG_FS_VOL_INFO_CLUSTER_LIMIT 0x1000u /* 4096 clusters */
  #endif /* if !defined(CONFIG_FS_VOL_INFO_CLUSTER_LIMIT) */

#endif /* ifndef CONFIG_H_ */