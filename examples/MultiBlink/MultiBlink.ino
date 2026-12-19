/*UNCRUSTIFY-OFF*/
/**
 * @file MultiBlink.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Blink three LEDs at three different rates
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
/*UNCRUSTIFY-ON*/

/*
 * MultiBlink
 *
 * Three LEDs blink at three unrelated rates. Without an operating system this
 * takes a millis() timestamp and an if-statement for every LED. With HeliOS
 * each LED gets its own task and its own period, and one task function serves
 * all three: each task is given a different LED to work on.
 *
 * What it shows:
 *   - several tasks running independently
 *   - one task function shared by several tasks
 *   - passing a parameter to a task, and reading it back in the task
 *
 * Hardware: the built-in LED, plus two LEDs, each through a resistor (220 to
 * 1k ohm) to ground, on the pins below. Change the pins to suit your board.
 */
#include <Arduino.h>
#include <HeliOS.h>


#if !defined(LED_BUILTIN)
  #define LED_BUILTIN 13
#endif /* if !defined(LED_BUILTIN) */

#if defined(ARDUINO_ARCH_ESP8266)
  /* GPIO 12 and 14 are D6 and D5 on a NodeMCU or Wemos D1 mini */
  #define LED_A_PIN 12
  #define LED_B_PIN 14
#else /* if defined(ARDUINO_ARCH_ESP8266) */
  #define LED_A_PIN 5
  #define LED_B_PIN 6
#endif /* if defined(ARDUINO_ARCH_ESP8266) */


/* Everything one task needs to know about its LED. */
struct Led {
  const char *name;  /* Task name: exactly 8 characters */
  uint8_t pin;
  Ticks_t periodMs;  /* Time between toggles */
  int state;
};


/* The LEDs live in a global array, not in setup(), so that they outlive
 * setup(). A task parameter must stay valid for as long as the task runs. */
static Led leds[] = {
  { "Slow    ", LED_BUILTIN, 1000, LOW },
  { "Medium  ", LED_A_PIN, 333, LOW },
  { "Fast    ", LED_B_PIN, 125, LOW }
};

#define LED_COUNT (sizeof(leds) / sizeof(leds[0]))


/* The same function runs for all three tasks. HeliOS passes each task the
 * parameter it was created with, here a pointer to its own Led. */
void ledTask(Task_t *, TaskParm_t *parm_) {
  Led *led = (Led *) parm_;


  led->state = (LOW == led->state) ? HIGH : LOW;
  digitalWrite(led->pin, led->state);
}


void setup() {
  Task_t *task = null;
  size_t i;


  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  for(i = 0; i < LED_COUNT; i++) {
    pinMode(leds[i].pin, OUTPUT);

    if(ERROR(xTaskCreate(&task, (const Byte_t *) leds[i].name, ledTask, (TaskParm_t *) &leds[i]))) {
      xSystemHalt();
    }

    if(ERROR(xTaskWait(task))) {
      xSystemHalt();
    }

    if(ERROR(xTaskChangePeriod(task, leds[i].periodMs))) {
      xSystemHalt();
    }
  }

  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
