/*UNCRUSTIFY-OFF*/
/**
 * @file SerialCommands.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Control a blinking LED with commands typed in the serial monitor
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
/*UNCRUSTIFY-ON*/

/*
 * SerialCommands
 *
 * Type commands in the serial monitor to control the built-in LED:
 *
 *   on          LED on
 *   off         LED off
 *   blink       blink at the current rate
 *   blink 100   blink, toggling every 100 milliseconds (20 to 10000)
 *   status      show what the LED is doing
 *   help        list the commands
 *
 * Three tasks share the work. The reader task collects the characters that
 * arrive on the serial port into a stream buffer, a small byte buffer that
 * one task fills and another empties. At the end of a line it notifies the
 * command task, which takes the whole line out of the stream buffer and
 * carries out the command. The blink task toggles the LED on its period;
 * the command task suspends it, resumes it and changes its period.
 *
 * What it shows:
 *   - collecting bytes in a stream buffer with xStreamSend(), and taking
 *     them all at once with xStreamReceive()
 *   - waking one task from another with a notification
 *   - finding a task by its name with xTaskGetHandleByName()
 *   - controlling one task from another with xTaskSuspend(), xTaskWait()
 *     and xTaskChangePeriod()
 *
 * Hardware: none. Open the serial monitor at 115200 baud, and set it to
 * send a newline (or carriage return) at the end of each line.
 */
#include <Arduino.h>
#include <HeliOS.h>
#include <string.h>
#include <stdlib.h>


#if !defined(LED_BUILTIN)
  #define LED_BUILTIN 13
#endif /* if !defined(LED_BUILTIN) */

#define READER_PERIOD_MS 10
#define MIN_BLINK_MS 20
#define MAX_BLINK_MS 10000

/* A command line, without its newline, must fit in the stream buffer:
 * CONFIG_STREAM_BUFFER_BYTES, 32 bytes by default. */
#define LINE_BYTES CONFIG_STREAM_BUFFER_BYTES


static StreamBuffer_t *line = null;
static Task_t *commandTask = null;
static bool overflowed = false;
static int ledState = LOW;
static Ticks_t blinkPeriod = 500;


void readerTaskMain(Task_t *, TaskParm_t *) {
  Base_t full = false;
  Byte_t note[CONFIG_NOTIFICATION_VALUE_BYTES] = { 'L' };
  int c;


  while(0 < Serial.available()) {
    c = Serial.read();

    if(('\r' == c) || ('\n' == c)) {
      Base_t empty = true;


      if(overflowed) {
        Serial.println(F("Error: line too long"));
        xStreamReset(line);
        overflowed = false;
      } else if(OK(xStreamIsEmpty(line, &empty)) && !empty) {
        /* A whole line is ready. Wake the command task and stop reading,
         * so the next line can't run into this one before the command
         * task has taken it. */
        xTaskNotifyGive(commandTask, 1, note);

        return;
      }
    } else if(OK(xStreamIsFull(line, &full)) && full) {
      /* Too long: drop the rest of the line, then report it at its end */
      overflowed = true;
    } else {
      xStreamSend(line, (Byte_t) c);
    }
  }
}


static void printStatus(Task_t *blinkTask) {
  TaskState_t state = TaskStateSuspended;


  xTaskGetTaskState(blinkTask, &state);

  if(TaskStateSuspended == state) {
    Serial.println((HIGH == ledState) ? F("LED is on") : F("LED is off"));
  } else {
    Serial.print(F("LED is blinking every "));
    Serial.print((unsigned long) blinkPeriod);
    Serial.println(F(" ms"));
  }
}


static void setLed(Task_t *blinkTask, int state) {
  xTaskSuspend(blinkTask);
  ledState = state;
  digitalWrite(LED_BUILTIN, ledState);
}


static void runCommand(char *command) {
  char *argument = strchr(command, ' ');
  Task_t *blinkTask = null;
  long period;


  /* Any task can find another by its name, so the blink task's handle needs
   * no global variable */
  if(ERROR(xTaskGetHandleByName(&blinkTask, (const Byte_t *) "Blink   "))) {
    Serial.println(F("Error: no blink task"));

    return;
  }

  /* Split "blink 100" into the command and its argument */
  if(null != argument) {
    *argument = '\0';
    argument++;
  }

  if(0 == strcmp(command, "on")) {
    setLed(blinkTask, HIGH);
  } else if(0 == strcmp(command, "off")) {
    setLed(blinkTask, LOW);
  } else if(0 == strcmp(command, "blink")) {
    if(null != argument) {
      period = atol(argument);

      if((MIN_BLINK_MS > period) || (MAX_BLINK_MS < period)) {
        Serial.println(F("Error: the period must be 20 to 10000 ms"));

        return;
      }

      blinkPeriod = (Ticks_t) period;
    }

    xTaskChangePeriod(blinkTask, blinkPeriod);
    xTaskWait(blinkTask);
  } else if(0 == strcmp(command, "status")) {
    /* Nothing to do; the status is printed below */
  } else if(0 == strcmp(command, "help")) {
    Serial.println(F("Commands: on, off, blink, blink <ms>, status, help"));

    return;
  } else {
    Serial.print(F("Unknown command: "));
    Serial.println(command);

    return;
  }

  printStatus(blinkTask);
}


void commandTaskMain(Task_t *task_, TaskParm_t *) {
  HalfWord_t length = 0;
  Byte_t *bytes = null;
  char command[LINE_BYTES + 1];


  /* Clear the notification that woke this task: it only means "a line is
   * ready", so there is nothing in it to read */
  xTaskNotifyStateClear(task_);

  /* xStreamReceive() empties the stream buffer into a new copy, which must
   * be freed with xMemFree(). An empty stream gives a length of zero and no
   * copy. */
  if(ERROR(xStreamReceive(line, &length, &bytes)) || (0 == length)) {
    return;
  }

  memcpy(command, bytes, length);
  command[length] = '\0';
  xMemFree(bytes);

  Serial.print(F("> "));
  Serial.println(command);
  runCommand(command);
}


void blinkTaskMain(Task_t *, TaskParm_t *) {
  ledState = (LOW == ledState) ? HIGH : LOW;
  digitalWrite(LED_BUILTIN, ledState);
}


void setup() {
  Task_t *reader = null;
  Task_t *blinkTask = null;


  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);

  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  if(ERROR(xStreamCreate(&line))) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&reader, (const Byte_t *) "Reader  ", readerTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(reader))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(reader, READER_PERIOD_MS))) {
    xSystemHalt();
  }

  /* The command task waits with no period, so it runs only when the reader
   * task notifies it */
  if(ERROR(xTaskCreate(&commandTask, (const Byte_t *) "Command ", commandTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(commandTask))) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&blinkTask, (const Byte_t *) "Blink   ", blinkTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(blinkTask, blinkPeriod))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(blinkTask))) {
    xSystemHalt();
  }

  Serial.println(F("Type help for a list of commands"));
  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
