/*UNCRUSTIFY-OFF*/
/**
 * @file config.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source for build configuration
 * 
 * @copyright
 * (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *  
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *  
 * 
 */
/*UNCRUSTIFY-ON*/
#ifndef CONFIG_H_
  #define CONFIG_H_


/* The following configurable settings may be changed by the end-user to
 * customize the HeliOS kernel for their specific application. */
/**
 * @brief Define to enable the Arduino API C++ interface
 *
 * Because the HeliOS kernel is written in C, the Arduino API cannot be called
 * directly from the kernel. For example, assertions are unable to be written to
 * the serial bus in applications using the Arduino platform/tool-chain. The
 * CONFIG_ENABLE_ARDUINO_CPP_INTERFACE builds the included arduino.cpp file to
 * allow the kernel to call the Arduino API through wrapper functions such as
 * __ArduinoAssert__(). The arduino.cpp file can be found in the
 * /extras directory. It must be copied into the /src directory to be built.
 *
 * @note This setting is only relevant when building HeliOS for Arduino-based
 * platforms. For other platforms, this setting should remain undefined.
 *
 * @note When enabled, ensure arduino.cpp is present in the /src directory to
 * avoid linker errors.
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
 * When enabled, the kernel will invoke assertion checks at critical points to
 * verify system integrity and catch programming errors. This adds runtime
 * overhead but is invaluable for debugging.
 *
 * @note For production builds, consider disabling this setting to reduce code
 * size and improve performance.
 *
 * @note Requires CONFIG_SYSTEM_ASSERT_BEHAVIOR to be defined to specify the
 * assertion handler behavior.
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
 * Common implementations include writing to a serial port, toggling an LED,
 * writing to a log file, or entering an infinite loop for debugger attachment.
 *
 * @note In order to use the __ArduinoAssert__() functionality, the
 * CONFIG_ENABLE_ARDUINO_CPP_INTERFACE setting must be enabled.
 *
 * @note This setting has no effect unless CONFIG_ENABLE_SYSTEM_ASSERT is also
 * defined.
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
 * message queues. Each message in a queue will allocate this amount of memory
 * for its value field. Consider the trade-off between message capacity and
 * memory efficiency when setting this value.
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
 * notifications. Direct-to-task notifications are a lightweight alternative to
 * message queues for simple inter-task communication. Each task that can
 * receive notifications will allocate this amount of memory for its
 * notification value.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 bytes).
 *
 * @note Direct-to-task notifications are faster than message queues but limited
 * to one pending notification per task.
 *
 * @sa TaskNotification_t
 * @sa xTaskNotify()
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
 * This value determines the maximum length of task names including the null
 * terminator. Each task in the system will allocate this amount of memory for
 * its name string. Task names are useful for debugging and identifying tasks
 * during runtime inspection.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 bytes).
 *
 * @note Task names longer than CONFIG_TASK_NAME_BYTES - 1 characters will be
 * truncated to fit, with the last byte reserved for the null terminator.
 *
 * @note Setting this value too small may make task names difficult to read in
 * debugging output. Setting it too large wastes memory on each task.
 *
 * @sa TaskInfo_t
 * @sa xTaskCreate()
 *
 */
  #if !defined(CONFIG_TASK_NAME_BYTES)
    #define CONFIG_TASK_NAME_BYTES 0x8u /* 8 */
  #endif /* if !defined(CONFIG_TASK_NAME_BYTES) */


/**
 * @brief Define the memory region size in bytes for all memory regions
 *
 * The heap memory region is used by tasks, whereas the kernel memory region is
 * used solely by the kernel for kernel objects. CONFIG_MEMORY_REGION_SIZE
 * allows the end-user to define the size, in bytes, of each memory region (heap
 * and kernel). The size of all memory regions needs to be adjusted to fit the
 * memory requirements of the end-user's application.
 *
 * The memory implementation uses variable-sized blocks with headers, allowing
 * efficient allocation of different sized objects without fixed block overhead.
 * Each allocation includes a BlockHeader_t structure (typically 16-24 bytes
 * depending on architecture) for metadata and integrity checking.
 *
 * @par Memory Usage:
 * Since HeliOS maintains two separate memory regions (heap and kernel), the
 * total system memory usage is:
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
 * left for the stack. On an AVR, each task takes about 64 bytes of the kernel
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
 * packing but increases fragmentation overhead.
 *
 * @note This value should be at least as large as the smallest typical
 * allocation size in your application.
 *
 * @sa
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
 * Setting CONFIG_MEMORY_ALIGNMENT specifies the byte alignment requirement for
 * memory addresses returned by xMemAlloc(). This is critical for architectures
 * that require aligned memory access (ARM, RISC-V, MIPS, etc.) and for
 * optimizing cache performance.
 *
 * Common alignment requirements:
 * - 4 bytes: Minimum for 32-bit architectures
 * - 8 bytes: Standard for 64-bit architectures and double precision floats
 * - 16 bytes: Required for SIMD operations (SSE, NEON, etc.)
 *
 * The alignment must be a power of 2. The default value is 8 bytes, which
 * provides compatibility with most data types on both 32-bit and 64-bit
 * systems.
 *
 * @par Performance Impact:
 * Proper alignment can significantly improve memory access performance by:
 * - Avoiding unaligned access penalties (2-3x slower on some architectures)
 * - Preventing bus errors on strict alignment architectures
 * - Improving cache line utilization
 * - Enabling compiler vectorization optimizations
 *
 * @note On architectures with strict alignment requirements (e.g., ARM
 * Cortex-M0), misaligned access will cause a hard fault. Always use at least
 * 4-byte alignment.
 *
 * @warning The alignment value must be a power of 2 (4, 8, 16, etc.)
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
 * are too small to be useful. Attempts to create queues with a limit smaller
 * than this value will result in the queue being created with this minimum
 * limit instead.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x5u for 5 messages).
 *
 * @note Each message in a queue consumes CONFIG_MESSAGE_VALUE_BYTES of memory,
 * so larger minimum limits increase the minimum memory cost per queue.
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
 * xStreamSend(). The default value is 32 bytes.
 *
 * Stream buffers provide a byte-oriented data transfer mechanism, suitable for
 * streaming data between tasks or from interrupt handlers to tasks. Unlike
 * message queues which handle discrete messages, stream buffers handle
 * continuous byte streams.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x20u for 32 bytes).
 *
 * @note Each stream buffer instance will allocate this amount of memory for its
 * internal buffer storage.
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
 * feature. The default is enabled.
 *
 * Task watchdog timers provide a mechanism to detect and respond to tasks that
 * have stopped executing or become unresponsive. When enabled, tasks can be
 * monitored to ensure they execute within expected time bounds. This is
 * particularly useful for safety-critical applications or systems that require
 * high reliability.
 *
 * @note Enabling watchdog timers adds a small amount of runtime overhead for
 * timer management and checking.
 *
 * @note When disabled (by not defining this macro), watchdog timer functions
 * will not be available, reducing code size and eliminating the associated
 * overhead.
 *
 * @note To disable this feature, comment out or remove the definition of
 * CONFIG_TASK_WD_TIMER_ENABLE.
 *
 * @sa xTaskStartWatchdog()
 * @sa xTaskResetWatchdog()
 * @sa xTaskStopWatchdog()
 *
 */
  #if !defined(CONFIG_TASK_WD_TIMER_ENABLE)
    #define CONFIG_TASK_WD_TIMER_ENABLE
  #endif /* if !defined(CONFIG_TASK_WD_TIMER_ENABLE) */


/**
 * @brief Define the length of a device driver name
 *
 * Setting CONFIG_DEVICE_NAME_BYTES will define the length of a device driver
 * name. The name of device drivers should be exactly this length. There really
 * isn't a reason to change this and doing so may break existing device drivers.
 * The default length is 8 bytes.
 *
 * Device driver names are used to identify and access device drivers within the
 * system. This value determines the maximum length of these names including the
 * null terminator.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 bytes).
 *
 * @warning Changing this value may cause compatibility issues with existing
 * device drivers that expect the standard 8-byte name length. Only modify this
 * setting if you are also updating all device drivers in your system.
 *
 * @warning Device driver names in the HeliOS ecosystem are standardized to 8
 * bytes. Changing this value may break third-party or built-in drivers.
 *
 * @note It is strongly recommended to keep this value at its default of 8 bytes
 * unless you have a specific requirement and are maintaining all device drivers
 * yourself.
 *
 */
  #if !defined(CONFIG_DEVICE_NAME_BYTES)
    #define CONFIG_DEVICE_NAME_BYTES 0x8u /* 8 */
  #endif /* if !defined(CONFIG_DEVICE_NAME_BYTES) */


/**
 * @brief Enable the I/O subsystem (device drivers, filesystem, console)
 *
 * Defining CONFIG_ENABLE_IO_SUBSYSTEM will enable the complete I/O subsystem
 * including device driver framework (device.c), filesystem support (fs.c), and
 * console functionality (console.c). When disabled, these components are
 * excluded from the build, reducing code size and memory footprint. The default
 * is disabled.
 *
 * The I/O subsystem provides:
 * - Device driver framework for block and character devices
 * - FAT32 filesystem support for persistent storage
 * - Interactive console with shell commands
 *
 * @note This is a master switch for the entire I/O subsystem. When disabled,
 * individual I/O features (CONFIG_ENABLE_CONSOLE, CONFIG_FS_BLOCK_DEVICE_UID,
 * etc.) have no effect.
 *
 * @note Disabling this setting can significantly reduce code size for
 * applications that don't require device I/O, filesystem, or console features.
 *
 * @note To enable this feature, define CONFIG_ENABLE_IO_SUBSYSTEM in your build
 * configuration or uncomment the definition below.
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
 * @brief Define the block device UID for filesystem operations
 *
 * Setting CONFIG_FS_BLOCK_DEVICE_UID specifies which block device the
 * filesystem will use for all operations. This UID must match a registered
 * block device driver in the system. The default is 0x1000u (BLOCKDEV).
 *
 * The filesystem uses this device for mounting, formatting, reading, and
 * writing file data. The block device must be properly initialized and
 * configured before filesystem operations can succeed.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x1000u).
 *
 * @note The block device must be registered and initialized before calling
 * xFSMount() or xFSFormat().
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
 * bytes. The RAM disk provides a volatile block storage device useful for
 * testing filesystem operations without physical storage hardware. The
 * default is 0x100000u (1 MB).
 *
 * @note The RAM disk size directly impacts RAM usage - a 1 MB RAM disk
 * consumes 1 MB of static memory. Adjust this value based on available RAM.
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
 * When enabled, a console task will automatically start when the scheduler
 * begins, providing a UNIX-like command-line interface over a character device.
 * The default is disabled.
 *
 * The console provides interactive access to system diagnostics, filesystem
 * operations, task management, and memory statistics through a minimal shell.
 *
 * @note Enabling the console requires CONFIG_ENABLE_IO_SUBSYSTEM to be defined
 * as the console is part of the I/O subsystem.
 *
 * @note Enabling the console requires a properly configured character device
 * driver as specified by CONFIG_CHAR_DEVICE_UID.
 *
 * @note The console task will only start after xStartScheduler() is called.
 *
 * @note To disable this feature, comment out or remove the definition of
 * CONFIG_ENABLE_CONSOLE.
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
 * device driver in the system. The default is 0x2000u (CHARDEV0).
 *
 * The console requires a bidirectional character device, typically a UART,
 * USART, or USB CDC virtual COM port, to communicate with the user.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2000u).
 *
 * @note The character device must be registered and initialized before the
 * scheduler starts for the console to function properly.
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
 * - 0: Continuous mode - task runs every scheduler iteration
 * - 1: Event-driven mode - task runs on timer events only
 *
 * The default is 1 (event-driven) to reduce CPU usage when the console is idle.
 *
 * @note The value should be 0 or 1.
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
 * 50ms, providing responsive interactive performance while minimizing CPU
 * overhead. The default is 50 milliseconds.
 *
 * This value represents the polling interval for checking user input. Lower
 * values provide more responsive input but increase CPU usage. Higher values
 * reduce overhead but may make the console feel sluggish.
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
 * This buffer size limits the total input line. Commands exceeding this length
 * will be rejected or truncated. Consider increasing this value for scripts or
 * commands with long file paths.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x50u for 80 characters).
 *
 * @note Larger values increase RAM usage for the input buffer.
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
 * terminal use.
 *
 * Echo allows users to see what they are typing. This is standard behavior for
 * interactive terminals but may be undesirable for password entry or automated
 * input.
 *
 * @note This setting only defines the initial/default state. Echo can be
 * toggled on and off through console commands during runtime.
 *
 * @note This setting only has effect when CONFIG_ENABLE_CONSOLE is defined.
 *
 * @note To disable echo by default, comment out or remove the definition of
 * CONFIG_CONSOLE_ECHO_ENABLED.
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
 * prompt. The default is "$" to match UNIX shell conventions.
 *
 * The prompt is displayed after the console banner and after each command
 * completes, indicating the console is ready for input.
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

  #if !defined(CONFIG_FS_MAX_PATH_LENGTH)
    #define CONFIG_FS_MAX_PATH_LENGTH 0xFFu /* 255 characters */
  #endif /* if !defined(CONFIG_FS_MAX_PATH_LENGTH) */


/**
 * @brief Define the default RX buffer size for character devices
 *
 * Setting CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE specifies the default receive
 * buffer size for character devices (UART, USART, etc.) when no custom buffer
 * size is specified during device initialization. The default is 256 bytes.
 *
 * This buffer holds incoming data from the character device until it can be
 * read by the application. Larger buffers reduce the risk of data loss during
 * burst transfers but consume more RAM.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note Each character device instance allocates this amount of memory for its
 * receive buffer.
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
 * buffer size for character devices (UART, USART, etc.) when no custom buffer
 * size is specified during device initialization. The default is 256 bytes.
 *
 * This buffer holds outgoing data to be transmitted by the character device.
 * Larger buffers allow more data to be queued for transmission but consume
 * more RAM.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note Each character device instance allocates this amount of memory for its
 * transmit buffer.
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
 * Setting CONFIG_FAT_MAX_PATH_COMPONENT specifies the maximum length of a
 * single path component (directory or filename) during FAT filesystem path
 * parsing operations. The default is 256 bytes.
 *
 * This buffer is used internally when parsing and extracting individual
 * components from full file paths. It must be large enough to accommodate the
 * longest expected directory or filename.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note This is separate from CONFIG_FS_MAX_PATH_LENGTH which limits the
 * entire path string length.
 *
 * @sa CONFIG_FS_MAX_PATH_LENGTH
 * @sa CONFIG_FS_PATH_BUFFER_SIZE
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
 * bytes, sufficient for formatting 64-bit integers in decimal or hexadecimal.
 *
 * This buffer is used temporarily during number-to-string conversion for
 * console output.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x10 for 16 bytes).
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
 * sufficient for single character echo plus null terminator.
 *
 * This buffer is used when echoing user input back to the terminal.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2 for 2 bytes).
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
 * Setting CONFIG_CONSOLE_CHAR_BUFFER_SIZE specifies the internal buffer size
 * for single character operations in the console. The default is 2 bytes,
 * sufficient for a single character plus null terminator.
 *
 * This buffer is used for temporary character storage during console
 * operations.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2 for 2 bytes).
 *
 * @note This is an internal working buffer; most applications should not need
 * to change this value.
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
 * Setting CONFIG_FS_PATH_BUFFER_SIZE specifies the size of internal path
 * buffers used during filesystem operations. The default is 256 bytes.
 *
 * This buffer is allocated on the stack during certain filesystem operations
 * for path manipulation and processing.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note This should typically match or exceed CONFIG_FS_MAX_PATH_LENGTH to
 * ensure all valid paths can be processed.
 *
 * @sa CONFIG_FS_MAX_PATH_LENGTH
 * @sa CONFIG_FAT_MAX_PATH_COMPONENT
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
 * The cat command reads files in chunks of this size and outputs them to the
 * console. Larger buffers reduce the number of read operations for large files
 * but consume more stack space.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 bytes).
 *
 * @note This buffer is allocated on the stack when the cat command executes.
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
 * Setting CONFIG_FS_MAX_PATH_COPY_LENGTH specifies the maximum number of
 * characters that will be copied when storing file paths in file structures.
 * The default is 255 bytes.
 *
 * This limit prevents buffer overruns when copying path strings into fixed-
 * size buffers within file control structures.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0xFFu for 255 bytes).
 *
 * @note This should be less than or equal to CONFIG_FS_MAX_PATH_LENGTH.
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
 * infinite loops on improperly terminated strings.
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
 * Setting CONFIG_CONSOLE_HEX_OUTPUT_MIN_BUFFER specifies the minimum buffer
 * size required for hexadecimal number formatting in console output. The
 * default is 3 bytes.
 *
 * This accommodates a two-digit hex value plus null terminator (e.g., "FF\0").
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x3u for 3 bytes).
 *
 * @note This is an internal constant; most applications should not need to
 * change this value.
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
 * Setting CONFIG_FAT_MAX_MOUNTED_VOLUMES specifies the maximum number of
 * FAT volumes that can be mounted simultaneously. The default is 8.
 *
 * This value determines the size of static arrays used for volume tracking.
 * Most embedded systems need only 1-2 mounted volumes. Reducing this value
 * saves significant RAM in memory-constrained systems.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 volumes).
 *
 * @note Each volume tracking structure consumes memory, so set this to the
 * minimum required for your application.
 *
 * @sa xFSMount()
 * @sa xFSUnmount()
 *
 */
  #if !defined(CONFIG_FAT_MAX_MOUNTED_VOLUMES)
    #define CONFIG_FAT_MAX_MOUNTED_VOLUMES 0x8u /* 8 volumes */
  #endif /* if !defined(CONFIG_FAT_MAX_MOUNTED_VOLUMES) */


/**
 * @brief Define the maximum number of clusters to search for free space
 *
 * Setting CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS limits the number of clusters
 * searched when looking for free space on a FAT filesystem. The default is
 * 65536 (0x10000) clusters.
 *
 * This limit prevents timeout on large filesystems by capping the search
 * range. Should be tunable based on filesystem size, performance needs, and
 * real-time constraints.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x10000u for 65536 clusters).
 *
 * @note Larger values provide more thorough free space search but may cause
 * longer allocation times. Smaller values improve responsiveness but may fail
 * to find free space on fragmented filesystems.
 *
 * @sa __FindFreeCluster()
 *
 */
  #if !defined(CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS)
    #define CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS 0x10000u /* 65536 clusters */
  #endif /* if !defined(CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS) */


/**
 * @brief Define the default sector size for storage devices
 *
 * Setting CONFIG_DEFAULT_SECTOR_SIZE specifies the sector size used by block
 * devices, FAT filesystem, and filesystem operations. The default is 512 bytes
 * (0x200u), which is traditional for most storage devices.
 *
 * While 512 bytes is the traditional standard, modern storage devices (SD
 * cards, SSDs, eMMC) often use 4096-byte sectors. This should be configurable
 * to match physical device characteristics.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x200u for 512 bytes, 0x1000u for 4096 bytes).
 *
 * @warning This value MUST match the actual hardware block device sector size
 * for correct operation. Mismatch causes data corruption and filesystem errors.
 *
 * @note This consolidates FAT_DEFAULT_SECTOR_SIZE, FS_DEFAULT_SECTOR_SIZE, and
 * BLOCK_DEFAULT_SECTOR_SIZE into a single configuration value.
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
 * Setting CONFIG_FS_FORMAT_BYTES_PER_SECTOR specifies the sector size to use
 * when formatting a new FAT filesystem. The default is 512 bytes (0x200u).
 *
 * This parameter controls the sector size written to the boot sector during
 * filesystem format operations. It should typically match
 * CONFIG_DEFAULT_SECTOR_SIZE.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x200u for 512 bytes).
 *
 * @note This is a format-time parameter and does not affect mounted
 * filesystems.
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
 * Setting CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER specifies how many sectors
 * make up one cluster when formatting a new FAT filesystem. The default is 8
 * sectors.
 *
 * With 512-byte sectors, 8 sectors per cluster = 4KB clusters. Cluster size
 * affects storage efficiency and FAT table size. Small clusters reduce wasted
 * space but increase FAT size; large clusters reduce FAT size but waste more
 * space on small files.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x8u for 8 sectors).
 *
 * @note This is a format-time parameter. Adjust based on typical file sizes
 * and storage device size.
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
 * sectors (including the boot sector) when formatting a new FAT filesystem.
 * The default is 32 sectors (0x20u).
 *
 * Reserved sectors appear before the FAT tables and include the boot sector,
 * FSInfo sector, and backup boot sector. FAT32 typically uses 32 reserved
 * sectors.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x20u for 32 sectors).
 *
 * @note This is a format-time parameter following FAT32 specifications.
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
 * Setting CONFIG_FS_FORMAT_NUM_FATS specifies how many copies of the File
 * Allocation Table to create when formatting. The default is 2.
 *
 * Multiple FAT copies provide redundancy for data recovery if one copy becomes
 * corrupted. Standard practice is 2 copies, though 1 copy saves space at the
 * cost of reliability.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2u for 2 FAT copies).
 *
 * @note This is a format-time parameter. More copies increase reliability but
 * consume more storage space.
 *
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_NUM_FATS)
    #define CONFIG_FS_FORMAT_NUM_FATS 0x2u /* 2 FAT copies */
  #endif /* if !defined(CONFIG_FS_FORMAT_NUM_FATS) */


/**
 * @brief Define the sectors per FAT for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_SECTORS_PER_FAT specifies the size of each File
 * Allocation Table in sectors when formatting. The default is 256 sectors
 * (0x100u).
 *
 * The FAT size must be large enough to contain entries for all clusters on the
 * volume. This value should be calculated based on total volume size and
 * cluster size.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x100u for 256 sectors).
 *
 * @note This is a format-time parameter. Must be large enough for the number
 * of clusters on the volume.
 *
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_SECTORS_PER_FAT)
    #define CONFIG_FS_FORMAT_SECTORS_PER_FAT 0x100u /* 256 sectors */
  #endif /* if !defined(CONFIG_FS_FORMAT_SECTORS_PER_FAT) */


/**
 * @brief Define the root directory cluster for filesystem formatting
 *
 * Setting CONFIG_FS_FORMAT_ROOT_CLUSTER specifies the cluster number where the
 * root directory starts when formatting a new FAT32 filesystem. The default is
 * cluster 2 (0x2u).
 *
 * In FAT32, the root directory is not in a fixed location but is stored in the
 * data area starting at this cluster. Cluster 2 is the first valid data
 * cluster and is standard for the root directory.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x2u for cluster 2).
 *
 * @note This is a format-time parameter following FAT32 specifications.
 *
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FS_FORMAT_ROOT_CLUSTER)
    #define CONFIG_FS_FORMAT_ROOT_CLUSTER 0x2u /* Cluster 2 */
  #endif /* if !defined(CONFIG_FS_FORMAT_ROOT_CLUSTER) */


/**
 * @brief Define the total number of sectors for default filesystem
 *
 * Setting CONFIG_FAT_DEFAULT_TOTAL_SECTORS specifies the total size of the
 * filesystem in sectors when formatting with default parameters. The default
 * is 2048 sectors (0x800u), which equals 1MB with 512-byte sectors.
 *
 * This parameter determines the overall size of the formatted filesystem. The
 * value must not exceed the physical storage device capacity.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x800u for 2048 sectors).
 *
 * @note With 512-byte sectors, 0x800u = 2048 sectors = 1MB total size.
 *
 * @sa xFSFormat()
 *
 */
  #if !defined(CONFIG_FAT_DEFAULT_TOTAL_SECTORS)
    #define CONFIG_FAT_DEFAULT_TOTAL_SECTORS 0x800u /* 2048 sectors (1MB) */
  #endif /* if !defined(CONFIG_FAT_DEFAULT_TOTAL_SECTORS) */


/**
 * @brief Define the default volume ID for filesystem formatting
 *
 * Setting CONFIG_FAT_DEFAULT_VOLUME_ID specifies the 32-bit volume serial
 * number assigned when formatting a new filesystem. The default is 0x12345678u.
 *
 * The volume ID is a unique identifier for the filesystem volume. It is
 * typically generated randomly or from a timestamp, but this default value is
 * used for deterministic formatting.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x12345678u).
 *
 * @note This is a format-time parameter. Can be any 32-bit value.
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
 * Setting CONFIG_FS_VOL_INFO_CLUSTER_LIMIT specifies the maximum number of
 * clusters to scan when gathering volume information such as free space. The
 * default is 4096 clusters (0x1000u).
 *
 * This limit prevents volume information operations from blocking for extended
 * periods on large filesystems. Larger filesystems may need higher limits for
 * accurate free space reporting; time-constrained systems may want lower
 * limits.
 *
 * @note The value should be set as a hexadecimal constant with the 'u' suffix
 * (e.g., 0x1000u for 4096 clusters).
 *
 * @note This is a trade-off between accuracy and execution time for volume
 * information queries.
 *
 * @sa xFSGetVolumeInfo()
 *
 */
  #if !defined(CONFIG_FS_VOL_INFO_CLUSTER_LIMIT)
    #define CONFIG_FS_VOL_INFO_CLUSTER_LIMIT 0x1000u /* 4096 clusters */
  #endif /* if !defined(CONFIG_FS_VOL_INFO_CLUSTER_LIMIT) */

#endif /* ifndef CONFIG_H_ */