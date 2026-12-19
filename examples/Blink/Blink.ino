/*UNCRUSTIFY-OFF*/
/**
 * @file Blink.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Blink the built-in LED from a HeliOS task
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
 * Blink
 *
 * The first HeliOS sketch: a task blinks the built-in LED twice a second.
 *
 * The classic Arduino Blink calls delay(), which stops the board for the
 * whole second. Here a task does one step of work, toggling the LED, and
 * returns at once. HeliOS calls it again when its period has passed. The
 * board is idle in between, free for other tasks, which the other examples
 * add.
 *
 * What it shows:
 *   - starting HeliOS with xSystemInit()
 *   - creating a task with xTaskCreate()
 *   - running a task on a schedule with xTaskWait() and xTaskChangePeriod()
 *   - handing the board to HeliOS with xTaskStartScheduler()
 *
 * Hardware: none. It uses the built-in LED.
 */
#include <Arduino.h>
#include <HeliOS.h>


#if !defined(LED_BUILTIN)
  #define LED_BUILTIN 13
#endif /* if !defined(LED_BUILTIN) */

/* On Arduino boards a HeliOS tick is one millisecond. */
#define BLINK_PERIOD_MS 500


static int ledState = LOW;


/*
 * A task is a function that HeliOS calls. Its first parameter is the task's
 * own handle and its second the parameter given to xTaskCreate(). This task
 * uses neither, so they are left unnamed.
 *
 * A task must do a little work and return. It must never loop forever or
 * call delay(): while it runs, no other task can.
 */
void blinkTask(Task_t *, TaskParm_t *) {
  ledState = (LOW == ledState) ? HIGH : LOW;
  digitalWrite(LED_BUILTIN, ledState);
}


void setup() {
  Task_t *blink = null;


  pinMode(LED_BUILTIN, OUTPUT);

  /* Every syscall returns ReturnOK or ReturnError, which OK() and ERROR()
   * test. If HeliOS cannot start, there is nothing sensible left to do, so
   * the sketch stops with xSystemHalt(). */
  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  /* A task's name is for finding and listing the task. HeliOS keeps up to
   * CONFIG_TASK_NAME_BYTES (8) characters of it. */
  if(ERROR(xTaskCreate(&blink, (const Byte_t *) "Blink", blinkTask, null))) {
    xSystemHalt();
  }

  /* A waiting task runs only when it has something to do. This one has a
   * period, so HeliOS runs it each time the period passes. */
  if(ERROR(xTaskWait(blink))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(blink, BLINK_PERIOD_MS))) {
    xSystemHalt();
  }

  /* Hand the board to HeliOS. The scheduler runs the tasks from now on and
   * does not return. */
  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
