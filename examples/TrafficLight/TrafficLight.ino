/*UNCRUSTIFY-OFF*/
/**
 * @file TrafficLight.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief A traffic light with a pedestrian crossing button
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
/*UNCRUSTIFY-ON*/

/*
 * TrafficLight
 *
 * A traffic light cycles green, yellow, red. While it is red, the built-in
 * LED, the "walk" light, is on. A pedestrian who presses the button gets
 * the walk light sooner: green is cut short, though cars always get at least
 * MIN_GREEN_MS of green.
 *
 * The controller task is a state machine whose period is the length of the
 * current light. Each time the period passes it moves to the next light and
 * sets its own period to that light's length. The button task notifies the
 * controller when the button is pressed, which wakes it early; if the light
 * is green, it shortens its own period to MIN_GREEN_MS.
 *
 * What it shows:
 *   - a task that changes its own period with xTaskChangePeriod() and
 *     restarts it with xTaskResetTimer()
 *   - a task that runs both on its period and when notified, and tells the
 *     two apart with xTaskNotificationIsWaiting()
 *
 * Hardware: red, yellow and green LEDs, each through a resistor (220 to 1k
 * ohm) to ground, on the pins below, and a push button between BUTTON_PIN
 * and ground. Change the pins to suit your board.
 */
#include <Arduino.h>
#include <HeliOS.h>


#if !defined(LED_BUILTIN)
  #define LED_BUILTIN 13
#endif /* if !defined(LED_BUILTIN) */

#if defined(ARDUINO_ARCH_ESP8266)
  /* D6, D7, D5 and D2 on a NodeMCU or Wemos D1 mini */
  #define RED_PIN 12
  #define YELLOW_PIN 13
  #define GREEN_PIN 14
  #define BUTTON_PIN 4
#else /* if defined(ARDUINO_ARCH_ESP8266) */
  #define RED_PIN 5
  #define YELLOW_PIN 6
  #define GREEN_PIN 7
  #define BUTTON_PIN 2
#endif /* if defined(ARDUINO_ARCH_ESP8266) */

#define WALK_PIN LED_BUILTIN

#define GREEN_MS 8000
#define MIN_GREEN_MS 2000
#define YELLOW_MS 2000
#define RED_MS 5000
#define BUTTON_PERIOD_MS 20


enum Light {
  GREEN,
  YELLOW,
  RED
};


static Light light = GREEN;
static Task_t *controller = null;


/* Show a light and run the controller again when it is due to change */
static void showLight(Task_t *task_, Light newLight) {
  Ticks_t duration = GREEN_MS;


  light = newLight;
  digitalWrite(GREEN_PIN, (GREEN == light) ? HIGH : LOW);
  digitalWrite(YELLOW_PIN, (YELLOW == light) ? HIGH : LOW);
  digitalWrite(RED_PIN, (RED == light) ? HIGH : LOW);
  digitalWrite(WALK_PIN, (RED == light) ? HIGH : LOW);

  if(YELLOW == light) {
    duration = YELLOW_MS;
  } else if(RED == light) {
    duration = RED_MS;
  }

  xTaskChangePeriod(task_, duration);

  /* Count the period from now, not from the controller's last run */
  xTaskResetTimer(task_);
}


void controllerTaskMain(Task_t *task_, TaskParm_t *) {
  Base_t notified = false;


  if(OK(xTaskNotificationIsWaiting(task_, &notified)) && notified) {
    /* Woken by the button. A notification stays until it is taken or
     * cleared, and until then the task keeps running, so clear it. */
    xTaskNotifyStateClear(task_);

    /* Cut the green short. The timer still counts from the start of the
     * green, so if MIN_GREEN_MS has already passed the light changes on the
     * next pass of the scheduler. */
    if(GREEN == light) {
      xTaskChangePeriod(task_, MIN_GREEN_MS);
    }

    return;
  }

  /* Woken by the period: the current light is over */
  if(GREEN == light) {
    showLight(task_, YELLOW);
  } else if(YELLOW == light) {
    showLight(task_, RED);
  } else {
    showLight(task_, GREEN);
  }
}


void buttonTaskMain(Task_t *, TaskParm_t *) {
  static int lastState = HIGH;
  Byte_t note[CONFIG_NOTIFICATION_VALUE_BYTES] = { 'W' };
  int state = digitalRead(BUTTON_PIN);


  /* Sampling every BUTTON_PERIOD_MS is slow enough to step over most contact
   * bounce, and a stray extra press would do no harm here */
  if((LOW == state) && (HIGH == lastState)) {
    xTaskNotifyGive(controller, 1, note);
  }

  lastState = state;
}


void setup() {
  Task_t *button = null;


  pinMode(RED_PIN, OUTPUT);
  pinMode(YELLOW_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);
  pinMode(WALK_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&controller, (const Byte_t *) "Control ", controllerTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(controller))) {
    xSystemHalt();
  }

  showLight(controller, GREEN);

  if(ERROR(xTaskCreate(&button, (const Byte_t *) "Button  ", buttonTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(button))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(button, BUTTON_PERIOD_MS))) {
    xSystemHalt();
  }

  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
