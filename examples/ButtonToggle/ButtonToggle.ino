/*UNCRUSTIFY-OFF*/
/**
 * @file ButtonToggle.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Debounce a push button and send its presses to another task
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 */
/*UNCRUSTIFY-ON*/

/*
 * ButtonToggle
 *
 * A short press of the button turns the LED on or off. A long press (one
 * second or more) makes it blink, until the next press.
 *
 * Two tasks split the work. The button task reads the button every few
 * milliseconds and debounces it: a mechanical button bounces for a few
 * milliseconds when pressed or released, so a reading only counts once it
 * has been the same for DEBOUNCE_MS. When it recognizes a short or a long
 * press, it sends the LED task a notification: a message of up to 8 bytes,
 * here a single letter. The LED task has no period of its own while the LED
 * is steady, so it sleeps until a notification arrives. In blink mode it
 * also runs on a period.
 *
 * What it shows:
 *   - a task that polls an input on a short period
 *   - sending a task a notification with xTaskNotifyGive()
 *   - an event-driven task that runs only when notified, and takes the
 *     notification with xTaskNotifyTake()
 *   - a task changing its own period with xTaskChangePeriod()
 *
 * Hardware: a push button between BUTTON_PIN and ground. The pin's internal
 * pull-up resistor holds it high until the button is pressed, so no
 * resistor is needed. The LED is the built-in one.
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

#define SAMPLE_PERIOD_MS 5    /* How often the button task reads the button */
#define DEBOUNCE_MS 30        /* How long a reading must hold to count */
#define LONG_PRESS_MS 1000    /* How long a press must last to be long */
#define BLINK_PERIOD_MS 200   /* LED toggle time in blink mode */

/* The notification values the button task sends */
#define EVENT_SHORT_PRESS 'S'
#define EVENT_LONG_PRESS 'L'


static Task_t *ledTask = null;


/* Send the LED task a one-byte event. A task holds one notification at a
 * time, so if the LED task has not yet taken the previous one,
 * xTaskNotifyGive() returns an error and this event is dropped. */
static void sendEvent(Byte_t event) {
  Byte_t value[CONFIG_NOTIFICATION_VALUE_BYTES] = { 0 };


  value[0] = event;
  xTaskNotifyGive(ledTask, 1, value);
}


void buttonTaskMain(Task_t *, TaskParm_t *) {
  /* static variables keep their values from one run of the task to the
   * next */
  static int lastReading = HIGH;
  static int debounced = HIGH;   /* HIGH is released, LOW is pressed */
  static unsigned long changedAt = 0;
  static unsigned long pressedAt = 0;
  static bool longPressSent = false;
  int reading = digitalRead(BUTTON_PIN);
  unsigned long now = millis();


  if(reading != lastReading) {
    /* The contacts moved (or bounced): start timing again */
    lastReading = reading;
    changedAt = now;
  } else if((reading != debounced) && ((now - changedAt) >= DEBOUNCE_MS)) {
    /* The reading has held long enough to believe */
    debounced = reading;

    if(LOW == debounced) {
      pressedAt = now;
      longPressSent = false;
    } else if(!longPressSent) {
      /* Released before it became a long press */
      sendEvent(EVENT_SHORT_PRESS);
    }
  }

  /* Report a long press as soon as it reaches LONG_PRESS_MS, without waiting
   * for the release */
  if((LOW == debounced) && !longPressSent && ((now - pressedAt) >= LONG_PRESS_MS)) {
    sendEvent(EVENT_LONG_PRESS);
    longPressSent = true;
  }
}


void ledTaskMain(Task_t *task_, TaskParm_t *) {
  static bool ledOn = false;
  static bool blinking = false;
  Base_t waiting = false;
  TaskNotification_t *notification = null;
  Byte_t event = 0;


  /* The task runs when it is notified or, in blink mode, when its period
   * passes. Only the first case has a notification to take. */
  if(OK(xTaskNotificationIsWaiting(task_, &waiting)) && waiting) {
    /* xTaskNotifyTake() hands back a copy of the notification that this
     * task must free with xMemFree() */
    if(OK(xTaskNotifyTake(task_, &notification))) {
      event = notification->notificationValue[0];
      xMemFree(notification);
    }

    if(EVENT_SHORT_PRESS == event) {
      /* Toggle the LED, or, if it is blinking, stop with it off */
      ledOn = blinking ? false : !ledOn;
      blinking = false;
    } else if(EVENT_LONG_PRESS == event) {
      blinking = !blinking;
      ledOn = blinking;
    }

    /* A period of zero means "run only when notified" */
    xTaskChangePeriod(task_, blinking ? BLINK_PERIOD_MS : 0);
    xTaskResetTimer(task_);
  } else if(blinking) {
    ledOn = !ledOn;
  }

  digitalWrite(LED_BUILTIN, ledOn ? HIGH : LOW);
}


void setup() {
  Task_t *buttonTask = null;


  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);

  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&buttonTask, (const Byte_t *) "Button  ", buttonTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(buttonTask))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(buttonTask, SAMPLE_PERIOD_MS))) {
    xSystemHalt();
  }

  /* The LED task waits with no period: it runs only when notified */
  if(ERROR(xTaskCreate(&ledTask, (const Byte_t *) "LED     ", ledTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(ledTask))) {
    xSystemHalt();
  }

  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
