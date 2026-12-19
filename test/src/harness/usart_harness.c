/*UNCRUSTIFY-OFF*/
/**
 * @file usart_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief The STM32 USART driver (USART_TX), on its POSIX build
 *
 * The driver's receive interrupt calls __USARTReceiveByte__(); these tests call
 * it directly to stand in for received bytes.
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "usart_harness.h"
#include "test.h"
#include "char_driver.h"
#include "usart_stm32_driver.h"
#include <string.h>


#define USART_UID 0x0200u
#define USART_CAPACITY (USART_RX_BUFFER_SIZE - 0x1u)


static void receive(const char *text_) {
  while(0x0 != *text_) {
    __USARTReceiveByte__((Byte_t) *text_++);
  }
}


static Base_t available(const HalfWord_t uid_) {
  Base_t res = 0x55u;


  if(ERROR(xDeviceIsAvailable(uid_, &res))) {
    res = 0x55u;
  }

  return(res);
}


/* Sends a command structure to a device from a heap copy. */
static Return_t command(const HalfWord_t uid_, const void *cfg_, const Size_t size_) {
  Addr_t *buf = null;
  Size_t size = size_;
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &buf, size_))) {
    memcpy(buf, cfg_, size_);
    ret = xDeviceConfigDevice(uid_, &size, buf);
    xMemFree(buf);
  }

  return(ret);
}


static Return_t usartInit(void) {
  USARTSTMInitConfig_t cfg;


  memset(&cfg, 0x0, sizeof(cfg));
  cfg.command = USART_CMD_INIT;
  cfg.baudRate = 115200u;
  cfg.dataBits = CHAR_IO_DATA_BITS_8;
  cfg.parity = CHAR_IO_PARITY_NONE;
  cfg.stopBits = CHAR_IO_STOP_BITS_1;

  return(command(USART_UID, &cfg, sizeof(cfg)));
}


static Return_t usartMode(const Byte_t mode_) {
  CharIORequest_t req;


  memset(&req, 0x0, sizeof(req));
  req.command = CHAR_IO_CMD_SET_REQUEST;
  req.operation = CHAR_IO_OP_READ;
  req.byteCount = 0x1u;
  req.transferMode = mode_;

  return(command(USART_UID, &req, sizeof(req)));
}


static Return_t usartStatus(CharIOStatus_t *status_) {
  Addr_t *buf = null;
  Size_t size = sizeof(CharIOStatus_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &buf, sizeof(CharIOStatus_t)))) {
    ((CharIOStatus_t *) buf)->command = CHAR_IO_CMD_GET_STATUS;

    if(OK(xDeviceConfigDevice(USART_UID, &size, buf))) {
      memcpy(status_, buf, sizeof(CharIOStatus_t));
      ret = ReturnOK;
    }

    xMemFree(buf);
  }

  return(ret);
}


/* Clean kernel with USART_TX registered, initialised and, if start_, started
 * with USART_CMD_INIT in interrupt mode. */
static Base_t usartSetup(const Base_t start_) {
  reset();

  if(ERROR(xDeviceRegisterDevice(USART_TX_self_register)) || ERROR(xDeviceInitDevice(USART_UID))) {
    return(false);
  }

  if(start_ && (ERROR(usartInit()) || ERROR(usartMode(CHAR_IO_MODE_INTERRUPT)))) {
    return(false);
  }

  return(true);
}


static Size_t heapUsed(void) {
  Size_t used = 0x0u;


  if(ERROR(xMemGetUsed(&used))) {
    used = (Size_t) -0x1;
  }

  return(used);
}


static HalfWord_t kernelLive(void) {
  MemoryRegionStats_t *stats = null;
  HalfWord_t live = 0xFFFFu;


  if(OK(xMemGetKernelStats(&stats)) && __PointerIsNotNull__(stats)) {
    live = (HalfWord_t) (stats->successfulAllocations - stats->successfulFrees);
    xMemFree(stats);
  }

  return(live);
}


static void sectionAvailability(void) {
  Byte_t out = 0x0u;
  Size_t size = 0x0u;
  Byte_t *data = null;


  unit_print("--- USART_TX: xDeviceIsAvailable() ---");

  unit_begin("usart avail: registered but not initialised is not available");
  reset();
  unit_assert_ok(xDeviceRegisterDevice(USART_TX_self_register));
  unit_assert_equal(available(USART_UID), false);
  unit_end();


  unit_begin("usart avail: init with nothing received is not available");
  unit_assert_true(usartSetup(true));
  unit_assert_equal(available(USART_UID), false);
  unit_end();


  unit_begin("usart avail: a received byte makes it available");
  unit_assert_true(usartSetup(true));
  receive("A");
  unit_assert_equal(available(USART_UID), true);
  unit_end();


  unit_begin("usart avail: stays available until the last byte is read");
  unit_assert_true(usartSetup(true));
  receive("AB");
  unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_equal(out, 'A');
  unit_assert_equal(available(USART_UID), true);
  unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_equal(out, 'B');
  unit_assert_equal(available(USART_UID), false);
  unit_end();


  unit_begin("usart avail: a read that drains the buffer clears it");
  unit_assert_true(usartSetup(true));
  receive("abc");
  size = 0x2u;
  data = null;
  unit_assert_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x2u);
  unit_assert_not_null(data);

  if(null != data) {
    unit_assert_equal(memcmp(data, "ab", 0x2u), 0x0);
    xMemFree(data);
  }

  unit_assert_equal(available(USART_UID), true);
  size = 0x10u;
  data = null;
  unit_assert_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x1u);
  unit_assert_not_null(data);

  if(null != data) {
    unit_assert_equal(data[0x0u], 'c');
    xMemFree(data);
  }

  unit_assert_equal(available(USART_UID), false);
  unit_end();


  unit_begin("usart avail: available again after more bytes arrive");
  unit_assert_true(usartSetup(true));
  receive("x");
  unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_equal(available(USART_UID), false);
  receive("y");
  unit_assert_equal(available(USART_UID), true);
  unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_equal(out, 'y');
  unit_end();


  unit_begin("usart avail: init discards waiting bytes and clears it");
  unit_assert_true(usartSetup(true));
  receive("zz");
  unit_assert_ok(xDeviceInitDevice(USART_UID));
  unit_assert_equal(available(USART_UID), false);
  unit_assert_ok(usartInit());
  unit_assert_ok(usartMode(CHAR_IO_MODE_INTERRUPT));
  unit_assert_not_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_end();


  unit_begin("usart avail: a full buffer stays available and flags an overrun");
  {
    CharIOStatus_t status;
    HalfWord_t i = 0x0u;


    memset(&status, 0x0, sizeof(status));
    unit_assert_true(usartSetup(true));

    for(i = 0x0u; i < USART_RX_BUFFER_SIZE; i++) {
      __USARTReceiveByte__((Byte_t) i);
    }

    unit_assert_equal(available(USART_UID), true);
    unit_assert_ok(usartStatus(&status));
    unit_assert_equal(status.rxBytesAvailable, USART_CAPACITY);
    unit_assert_equal(status.errorFlags & USART_ERROR_OVERRUN, USART_ERROR_OVERRUN);
    unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
    unit_assert_equal(out, 0x00u);
  }

  unit_end();
}


static void sectionDriver(void) {
  Byte_t out = 0x0u;
  Size_t size = 0x0u;
  Byte_t *data = null;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;


  unit_print("--- USART_TX: driver contract ---");

  unit_begin("usart: I/O before USART_CMD_INIT is refused");
  unit_assert_true(usartSetup(false));
  unit_assert_ok(usartMode(CHAR_IO_MODE_INTERRUPT));
  receive("q");
  unit_assert_not_ok(xDeviceSimpleRead(USART_UID, &out));
  size = 0x1u;
  data = null;
  unit_assert_not_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_end();


  unit_begin("usart: interrupt read with nothing received returns no data");
  unit_assert_true(usartSetup(true));
  used = heapUsed();
  live = kernelLive();
  size = 0x8u;
  data = (Byte_t *) 0x1;
  unit_assert_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x0u);
  unit_assert_null(data);
  unit_assert_equal(heapUsed(), used);
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("usart: blocking read on POSIX returns no data and leaks nothing");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartMode(CHAR_IO_MODE_BLOCKING));
  used = heapUsed();
  live = kernelLive();
  size = 0x8u;
  data = (Byte_t *) 0x1;
  unit_assert_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x0u);
  unit_assert_null(data);
  unit_assert_equal(heapUsed(), used);
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("usart config: CHAR_IO_CMD_GET_INFO is answered");
  {
    CharIOInfo_t info;


    memset(&info, 0x0, sizeof(info));
    info.command = CHAR_IO_CMD_GET_INFO;
    unit_assert_true(usartSetup(true));
    unit_assert_ok(command(USART_UID, &info, sizeof(info)));
  }

  unit_end();


  unit_begin("usart config: CHAR_IO_CMD_SET_PARAMS is accepted");
  {
    CharIOUARTParams_t params;


    memset(&params, 0x0, sizeof(params));
    params.command = CHAR_IO_CMD_SET_PARAMS;
    params.baudRate = 9600u;
    params.dataBits = CHAR_IO_DATA_BITS_8;
    unit_assert_true(usartSetup(true));
    unit_assert_ok(command(USART_UID, &params, sizeof(params)));
  }

  unit_end();


  unit_begin("usart config: unknown command and short buffers are refused");
  {
    Byte_t bytes[0x40];


    memset(bytes, 0x0, sizeof(bytes));
    unit_assert_true(usartSetup(true));
    bytes[0x0u] = 0x7Eu;
    unit_assert_not_ok(command(USART_UID, bytes, sizeof(bytes)));
    bytes[0x0u] = USART_CMD_INIT;
    unit_assert_not_ok(command(USART_UID, bytes, sizeof(USARTSTMInitConfig_t) - 0x1u));
    bytes[0x0u] = CHAR_IO_CMD_GET_INFO;
    unit_assert_not_ok(command(USART_UID, bytes, sizeof(CharIOInfo_t) - 0x1u));
    bytes[0x0u] = CHAR_IO_CMD_SET_REQUEST;
    unit_assert_not_ok(command(USART_UID, bytes, sizeof(CharIORequest_t) - 0x1u));
  }

  unit_end();


  /* CHARDEV0 over USART_TX: the two drivers link into one program, and
   * CHARDEV0 reads what USART_TX received. */
  unit_begin("usart: CHARDEV0 reads bytes received by USART_TX");
  {
    CharDeviceConfig_t cfg;
    CharDeviceCommand_t cmd;


    memset(&cfg, 0x0, sizeof(cfg));
    memset(&cmd, 0x0, sizeof(cmd));
    unit_assert_true(usartSetup(true));
    unit_assert_ok(xDeviceRegisterDevice(CHARDEV0_self_register));
    unit_assert_ok(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID));
    cfg.command = CHAR_CMD_CONFIG;
    cfg.ioDriverUID = USART_UID;
    cfg.protocol = CHAR_PROTOCOL_RAW;
    cfg.lineMode = CHAR_LINE_RAW;
    unit_assert_ok(command(CONFIG_CHAR_DEVICE_UID, &cfg, sizeof(cfg)));
    cmd.command = CHAR_CMD_SET_PARAMS;
    cmd.byteCount = 0x1u;
    cmd.transferMode = CHAR_IO_MODE_INTERRUPT;
    unit_assert_ok(command(CONFIG_CHAR_DEVICE_UID, &cmd, sizeof(cmd)));
    receive("hi");
    size = 0x2u;
    data = null;
    unit_assert_ok(xDeviceRead(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t **) &data));
    unit_assert_equal(size, 0x2u);
    unit_assert_not_null(data);

    if(null != data) {
      unit_assert_equal(memcmp(data, "hi", 0x2u), 0x0);
      xMemFree(data);
    }

    unit_assert_equal(available(USART_UID), false);
  }

  unit_end();
}


void usart_harness(void) {
  sectionAvailability();
  sectionDriver();
  reset();

  return;
}
