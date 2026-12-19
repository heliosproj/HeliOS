/*UNCRUSTIFY-OFF*/
/**
 * @file AutoOffLight.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Turn a light on with a button and off again with a timer
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
/*UNCRUSTIFY-ON*/

/*
 * AutoOffLight
 *
 * Like a stairwell light or a display backlight: a press of the button
 * turns the light on, and it turns itself off ON_TIME_MS after the last
 * press. Each press while the light is on starts the time again.
 *
 * A HeliOS timer does the timekeeping. A timer is a stopwatch: once
 * started, it reports when its period has passed. Nothing runs when it
 * does, so the light task checks it each time it runs.
 *
 * What it shows:
 *   - creating a timer with xTimerCreate()
 *   - starting, restarting and stopping it with xTimerStart(), xTimerReset()
 *     and xTimerStop()
 *   - checking it with xTimerIsTimerActive() and xTimerHasTimerExpired()
 *
 * Hardware: a push button between BUTTON_PIN and ground (the internal
 * pull-up resistor is used, so no resistor is needed). The light is the
 * built-in LED. Open the serial monitor at 115200 baud to see what happens.
 */
#include <Arduino.h>
#include <HeliOS.h>


#if !defined(LED_BUILTIN)
  #define LED_BUILTIN 13
#endif /* if !defined(LED_BUILTIN) */

#if defined(ARDUINO_ARCH_ESP8266)
  #define BUTTON_PIN 4 /* D2 on a NodeMCU or Wemos D1 mini */
#else /* if defined(ARDUINO_ARCH_ESP8266) */
  #define BUTTON_PIN 2
#endif /* if defined(ARDUINO_ARCH_ESP8266) */

#define ON_TIME_MS 10000    /* How long the light stays on after a press */
#define CHECK_PERIOD_MS 20  /* How often the light task runs */
#define DEBOUNCE_MS 50      /* Ignore bounces for this long after a change */


static Timer_t *offTimer = null;


/* Returns true once for each press of the button. After the button changes,
 * further changes are ignored for DEBOUNCE_MS, which hides contact bounce. */
static bool buttonPressed(void) {
  static int lastState = HIGH;
  static unsigned long changedAt = 0;
  int state = digitalRead(BUTTON_PIN);
  unsigned long now = millis();


  if((state == lastState) || ((now - changedAt) < DEBOUNCE_MS)) {
    return(false);
  }

  lastState = state;
  changedAt = now;

  /* The pin reads LOW while the button is held */
  return(LOW == state);
}


void lightTaskMain(Task_t *, TaskParm_t *) {
  Base_t active = false;
  Base_t expired = false;


  if(ERROR(xTimerIsTimerActive(offTimer, &active))) {
    return;
  }

  if(buttonPressed()) {
    if(active) {
      /* Already on: start the time again */
      xTimerReset(offTimer);
      Serial.println(F("Pressed again: the light stays on"));
    } else {
      xTimerStart(offTimer);
      digitalWrite(LED_BUILTIN, HIGH);
      Serial.println(F("Light on"));
    }
  } else if(active && OK(xTimerHasTimerExpired(offTimer, &expired)) && expired) {
    xTimerStop(offTimer);
    digitalWrite(LED_BUILTIN, LOW);
    Serial.println(F("Light off"));
  }
}


void setup() {
  Task_t *lightTask = null;


  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  /* A new timer is stopped; it starts when the button is first pressed */
  if(ERROR(xTimerCreate(&offTimer, ON_TIME_MS))) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&lightTask, (const Byte_t *) "Light   ", lightTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(lightTask))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(lightTask, CHECK_PERIOD_MS))) {
    xSystemHalt();
  }

  Serial.println(F("Press the button to turn the light on"));
  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
