/*UNCRUSTIFY-OFF*/
/**
 * @file TaskMonitor.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Print a live table of tasks and memory use
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/

/*
 * TaskMonitor
 *
 * A monitor task prints a report every five seconds: the HeliOS version,
 * every task with its state and how much time it has used, and the free
 * memory in HeliOS's two memory regions. Three small tasks give it
 * something to watch. Copy the monitor task into your own sketch to see
 * what your tasks are doing and how much memory they leave.
 *
 * HeliOS keeps its own memory in two regions of CONFIG_MEMORY_REGION_SIZE
 * bytes: the heap, for xMemAlloc() and for the copies that syscalls hand
 * back, and the kernel region, for tasks, queues, timers and other kernel
 * objects. The report shows how much of each is free, and the least that
 * has ever been free, which shows how close the sketch has come to running
 * out.
 *
 * What it shows:
 *   - xSystemGetSystemInfo(), xTaskGetAllTaskInfo(), xMemGetHeapStats() and
 *     xMemGetKernelStats()
 *   - freeing what these syscalls hand back with xMemFree()
 *
 * Hardware: none. Open the serial monitor at 115200 baud.
 */
#include <Arduino.h>
#include <HeliOS.h>
#include <string.h>


#if !defined(LED_BUILTIN)
  #define LED_BUILTIN 13
#endif /* if !defined(LED_BUILTIN) */

#define REPORT_PERIOD_MS 5000


/* Print a fixed-width field, padded with spaces on the right */
static void printPadded(const char *text, size_t width) {
  size_t length = strlen(text);


  Serial.print(text);

  while(length < width) {
    Serial.print(' ');
    length++;
  }
}


/* Print a number right-aligned in a fixed-width field */
static void printNumber(unsigned long value, size_t width) {
  unsigned long rest = value;
  size_t length = 1;


  while(rest >= 10) {
    rest /= 10;
    length++;
  }

  while(length < width) {
    Serial.print(' ');
    length++;
  }

  Serial.print(value);
}


static const char *stateName(TaskState_t state) {
  if(TaskStateRunning == state) {
    return("running");
  }

  if(TaskStateWaiting == state) {
    return("waiting");
  }

  return("suspended");
}


static void printSystem(void) {
  SystemInfo_t *info = null;
  size_t i;


  if(ERROR(xSystemGetSystemInfo(&info))) {
    return;
  }

  /* The product name has no terminating zero, so print it byte by byte */
  for(i = 0; i < OS_PRODUCT_NAME_SIZE; i++) {
    Serial.print((char) info->productName[i]);
  }

  Serial.print(' ');
  Serial.print(info->majorVersion);
  Serial.print('.');
  Serial.print(info->minorVersion);
  Serial.print('.');
  Serial.print(info->patchVersion);
  Serial.print(F(", up "));
  Serial.print(millis() / 1000UL);
  Serial.println(F(" s"));
  xMemFree(info);
}


static void printTasks(void) {
  TaskInfo_t *tasks = null;
  Base_t count = 0;
  Base_t i;
  size_t j;


  /* One call returns an array with an entry for every task */
  if(ERROR(xTaskGetAllTaskInfo(&tasks, &count))) {
    return;
  }

  Serial.println(F("  ID  Name      State      Last ms  Total ms"));

  for(i = 0; i < count; i++) {
    printNumber(tasks[i].id, 4);
    Serial.print(F("  "));

    /* A task name fills CONFIG_TASK_NAME_BYTES bytes: a shorter name is
     * padded with zero bytes, which are printed as spaces to keep the
     * columns, and a name that fills the field has no terminating zero */
    for(j = 0; j < CONFIG_TASK_NAME_BYTES; j++) {
      Serial.print((0x0u == tasks[i].name[j]) ? ' ' : (char) tasks[i].name[j]);
    }

    Serial.print(F("  "));
    printPadded(stateName(tasks[i].state), 9);
    printNumber(tasks[i].lastRunTime, 9);
    printNumber(tasks[i].totalRunTime, 10);
    Serial.println();
  }

  xMemFree(tasks);
}


static void printRegion(const char *name, Return_t (*getStats)(MemoryRegionStats_t **)) {
  MemoryRegionStats_t *stats = null;


  if(ERROR(getStats(&stats))) {
    return;
  }

  Serial.print(name);
  Serial.print(stats->availableSpaceInBytes);
  Serial.print(F(" of "));
  Serial.print((unsigned long) CONFIG_MEMORY_REGION_SIZE);
  Serial.print(F(" bytes free, largest block "));
  Serial.print(stats->largestFreeEntryInBytes);
  Serial.print(F(", least ever free "));
  Serial.println(stats->minimumEverFreeBytesRemaining);
  xMemFree(stats);
}


void monitorTaskMain(Task_t *, TaskParm_t *) {
  Serial.println();
  printSystem();
  printTasks();

  /* The heap stats are taken while they are in use, so the heap shows a
   * little less free than the sketch alone leaves */
  printRegion("Heap:   ", xMemGetHeapStats);
  printRegion("Kernel: ", xMemGetKernelStats);
}


/* Three tasks to watch */


void blinkTaskMain(Task_t *, TaskParm_t *) {
  static int ledState = LOW;


  ledState = (LOW == ledState) ? HIGH : LOW;
  digitalWrite(LED_BUILTIN, ledState);
}


void busyTaskMain(Task_t *, TaskParm_t *) {
  /* A cooperative task that does a little arithmetic each time it runs */
  static volatile unsigned long counter = 0;
  unsigned char i;


  for(i = 0; i < 100; i++) {
    counter += i;
  }
}


void sleeperTaskMain(Task_t *, TaskParm_t *) {
  /* Suspended, so it never runs; it shows up in the table all the same */
}


static Task_t *createTask(const char *name, void (*main)(Task_t *, TaskParm_t *)) {
  Task_t *task = null;


  if(ERROR(xTaskCreate(&task, (const Byte_t *) name, main, null))) {
    xSystemHalt();
  }

  return(task);
}


void setup() {
  Task_t *task = null;


  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);

  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  task = createTask("Monitor", monitorTaskMain);

  if(ERROR(xTaskWait(task)) || ERROR(xTaskChangePeriod(task, REPORT_PERIOD_MS))) {
    xSystemHalt();
  }

  task = createTask("Blink", blinkTaskMain);

  if(ERROR(xTaskWait(task)) || ERROR(xTaskChangePeriod(task, 500))) {
    xSystemHalt();
  }

  task = createTask("Busy", busyTaskMain);

  if(ERROR(xTaskResume(task))) {
    xSystemHalt();
  }

  /* A new task is suspended until it is told to wait or resume */
  createTask("Sleeper", sleeperTaskMain);

  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
