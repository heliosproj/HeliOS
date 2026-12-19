/*UNCRUSTIFY-OFF*/
/**
 * @file BackgroundWork.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Run a long computation without stopping everything else
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
/*UNCRUSTIFY-ON*/

/*
 * BackgroundWork
 *
 * A long job, here counting the prime numbers below LIMIT, runs in the
 * background while an LED keeps blinking on time and a progress report is
 * printed every second.
 *
 * The trick is to cut the job into small steps. The prime task checks one
 * number each time it runs and then returns. It is a cooperative task: it
 * is not waiting for anything, so HeliOS runs it whenever no other task is
 * due. The blink and progress tasks are waiting tasks with periods; when
 * their time comes, HeliOS runs them between two steps of the job. Once the
 * job is done, the prime task suspends itself and stops using any time.
 *
 * What it shows:
 *   - cooperative tasks (xTaskResume()) and waiting tasks (xTaskWait()) side
 *     by side
 *   - breaking long work into short steps so other tasks stay responsive
 *   - a task suspending itself with xTaskSuspend()
 *
 * Hardware: none. It uses the built-in LED. Open the serial monitor at
 * 115200 baud.
 */
#include <Arduino.h>
#include <HeliOS.h>


#if !defined(LED_BUILTIN)
  #define LED_BUILTIN 13
#endif /* if !defined(LED_BUILTIN) */

#define LIMIT 100000UL
#define BLINK_PERIOD_MS 250
#define PROGRESS_PERIOD_MS 1000


static unsigned long candidate = 2;
static unsigned long primesFound = 0;
static unsigned long startedAt = 0;
static bool finished = false;


static bool isPrime(unsigned long n) {
  unsigned long divisor;


  if(n < 4) {
    return(n >= 2);
  }

  if(0 == (n % 2)) {
    return(false);
  }

  for(divisor = 3; (divisor * divisor) <= n; divisor += 2) {
    if(0 == (n % divisor)) {
      return(false);
    }
  }

  return(true);
}


/* One step of the job: check one number, then return */
void primeTaskMain(Task_t *task_, TaskParm_t *) {
  if(isPrime(candidate)) {
    primesFound++;
  }

  candidate++;

  if(candidate >= LIMIT) {
    finished = true;
    Serial.print(F("Done: "));
    Serial.print(primesFound);
    Serial.print(F(" primes below "));
    Serial.print(LIMIT);
    Serial.print(F(", in "));
    Serial.print((millis() - startedAt) / 1000UL);
    Serial.println(F(" s"));

    /* Nothing left to do: stop being scheduled */
    xTaskSuspend(task_);
  }
}


void progressTaskMain(Task_t *task_, TaskParm_t *) {
  if(finished) {
    xTaskSuspend(task_);

    return;
  }

  Serial.print(F("Checked up to "));
  Serial.print(candidate);
  Serial.print(F(", found "));
  Serial.print(primesFound);
  Serial.println(F(" primes"));
}


void blinkTaskMain(Task_t *, TaskParm_t *) {
  static int ledState = LOW;


  ledState = (LOW == ledState) ? HIGH : LOW;
  digitalWrite(LED_BUILTIN, ledState);
}


/* Create a task that waits and runs every periodMs milliseconds */
static void createPeriodicTask(const char *name, void (*main)(Task_t *, TaskParm_t *), Ticks_t periodMs) {
  Task_t *task = null;


  if(ERROR(xTaskCreate(&task, (const Byte_t *) name, main, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(task))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(task, periodMs))) {
    xSystemHalt();
  }
}


void setup() {
  Task_t *primeTask = null;


  Serial.begin(115200);
  pinMode(LED_BUILTIN, OUTPUT);

  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&primeTask, (const Byte_t *) "Primes  ", primeTaskMain, null))) {
    xSystemHalt();
  }

  /* A resumed task is cooperative: it runs whenever no waiting task is due */
  if(ERROR(xTaskResume(primeTask))) {
    xSystemHalt();
  }

  createPeriodicTask("Blink   ", blinkTaskMain, BLINK_PERIOD_MS);
  createPeriodicTask("Progress", progressTaskMain, PROGRESS_PERIOD_MS);

  startedAt = millis();
  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
