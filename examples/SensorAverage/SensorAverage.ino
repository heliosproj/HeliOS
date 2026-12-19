/*UNCRUSTIFY-OFF*/
/**
 * @file SensorAverage.ino
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Sample an analog sensor in one task and report from another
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
 * SensorAverage
 *
 * Analog sensors are noisy, so it is common to read one often and report a
 * summary now and then. Here a sampler task reads an analog input five times
 * a second and puts each reading in a message queue. A reporter task wakes
 * once a second, takes every reading waiting in the queue, and prints how
 * many there were and their minimum, average and maximum to the serial
 * monitor.
 *
 * The queue decouples the two tasks: the sampler never waits for the
 * reporter, and the reporter receives the readings in the order they were
 * taken.
 *
 * What it shows:
 *   - creating a message queue with xQueueCreate()
 *   - sending messages with xQueueSend() and handling a full queue
 *   - receiving messages with xQueueReceive(), and freeing each with
 *     xMemFree()
 *   - two tasks running on different periods
 *
 * Hardware: anything that gives a voltage on SENSOR_PIN, such as a
 * potentiometer (outer pins to 5 V or 3.3 V and ground, wiper to the pin), a
 * light-dependent resistor in a voltage divider, or an analog temperature
 * sensor. With nothing connected the pin floats and the readings wander.
 *
 * Open the serial monitor at 115200 baud.
 */
#include <Arduino.h>
#include <HeliOS.h>


#define SENSOR_PIN A0
#define SAMPLE_PERIOD_MS 200
#define REPORT_PERIOD_MS 1000

/* The queue holds the readings taken between two reports, with room to
 * spare. Each queued message uses memory in the kernel's memory region, so
 * on a board with little RAM, such as an Uno, keep this small. */
#define QUEUE_LIMIT 8


static Queue_t *readings = null;
static unsigned long dropped = 0;


void samplerTaskMain(Task_t *, TaskParm_t *) {
  unsigned int value = analogRead(SENSOR_PIN);
  Byte_t message[CONFIG_MESSAGE_VALUE_BYTES] = { 0 };


  /* A message is a few raw bytes (up to CONFIG_MESSAGE_VALUE_BYTES, 8 by
   * default). Store the reading low byte first. */
  message[0] = (Byte_t) (value & 0xFF);
  message[1] = (Byte_t) (value >> 8);

  /* If the queue is full, xQueueSend() returns an error. The reading is
   * lost, so count it. */
  if(ERROR(xQueueSend(readings, 2, message))) {
    dropped++;
  }
}


void reporterTaskMain(Task_t *, TaskParm_t *) {
  Base_t waiting = 0;
  QueueMessage_t *message = null;
  unsigned int value;
  unsigned int minimum = 0xFFFF;
  unsigned int maximum = 0;
  unsigned long sum = 0;
  unsigned int count = 0;


  /* Take every reading that is waiting. xQueueReceive() hands back a copy of
   * the oldest message, which must be freed with xMemFree(). */
  while(OK(xQueueMessagesWaiting(readings, &waiting)) && (0 < waiting)) {
    if(ERROR(xQueueReceive(readings, &message))) {
      break;
    }

    value = (unsigned int) message->messageValue[0] | ((unsigned int) message->messageValue[1] << 8);
    xMemFree(message);

    if(value < minimum) {
      minimum = value;
    }

    if(value > maximum) {
      maximum = value;
    }

    sum += value;
    count++;
  }

  if(0 == count) {
    Serial.println(F("No readings"));

    return;
  }

  Serial.print(F("Readings: "));
  Serial.print(count);
  Serial.print(F("  min: "));
  Serial.print(minimum);
  Serial.print(F("  avg: "));
  Serial.print(sum / count);
  Serial.print(F("  max: "));
  Serial.print(maximum);

  if(0 < dropped) {
    Serial.print(F("  dropped: "));
    Serial.print(dropped);
  }

  Serial.println();
}


void setup() {
  Task_t *sampler = null;
  Task_t *reporter = null;


  Serial.begin(115200);

  if(ERROR(xSystemInit())) {
    xSystemHalt();
  }

  if(ERROR(xQueueCreate(&readings, QUEUE_LIMIT))) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&sampler, (const Byte_t *) "Sampler", samplerTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(sampler))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(sampler, SAMPLE_PERIOD_MS))) {
    xSystemHalt();
  }

  if(ERROR(xTaskCreate(&reporter, (const Byte_t *) "Reporter", reporterTaskMain, null))) {
    xSystemHalt();
  }

  if(ERROR(xTaskWait(reporter))) {
    xSystemHalt();
  }

  if(ERROR(xTaskChangePeriod(reporter, REPORT_PERIOD_MS))) {
    xSystemHalt();
  }

  xTaskStartScheduler();
  xSystemHalt();
}


void loop() {
  /* Never reached: HeliOS runs the tasks instead. */
}
