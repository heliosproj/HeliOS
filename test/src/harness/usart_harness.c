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


/* Writes text_ through xDeviceWrite(), which hands the driver a kernel copy
 * that it frees as soon as the driver returns. */
static Return_t usartWrite(const char *text_, Size_t *size_) {
  *size_ = (Size_t) strlen(text_);

  return(xDeviceWrite(USART_UID, size_, (Addr_t *) text_));
}


/* True when exactly the bytes in expect_ (length len_) have gone out. */
static Base_t sentIs(const Byte_t *expect_, const HalfWord_t len_) {
  HalfWord_t length = 0xFFFFu;
  const Byte_t *bytes = __USARTSentBytes__(&length);


  return(((length == len_) && ((0x0u == len_) || (0x0 == memcmp(bytes, expect_, len_)))) ? true : false);
}


static Base_t sentText(const char *expect_) {
  return(sentIs((const Byte_t *) expect_, (HalfWord_t) strlen(expect_)));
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


  unit_begin("usart avail: init alone is not available until USART_CMD_INIT");
  unit_assert_true(usartSetup(false));
  unit_assert_equal(available(USART_UID), false);
  unit_end();


  unit_begin("usart avail: USART_CMD_INIT makes it available with nothing received");
  unit_assert_true(usartSetup(true));
  unit_assert_equal(available(USART_UID), true);
  unit_end();


  unit_begin("usart avail: stays available after the last byte is read");
  unit_assert_true(usartSetup(true));
  receive("AB");
  unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_equal(out, 'A');
  unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_equal(out, 'B');
  unit_assert_equal(available(USART_UID), true);
  size = 0x10u;
  data = (Byte_t *) 0x1;
  unit_assert_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x0u);
  unit_assert_null(data);
  unit_assert_equal(available(USART_UID), true);
  unit_end();


  unit_begin("usart avail: stays available while bytes are sent");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartWrite("tx", &size));
  unit_assert_equal(available(USART_UID), true);
  __USARTTransmitDone__();
  unit_assert_equal(available(USART_UID), true);
  unit_end();


  unit_begin("usart avail: a refused USART_CMD_INIT leaves it unavailable");
  {
    USARTSTMInitConfig_t cfg;
    Byte_t field = 0x0u;


    for(field = 0x0u; field < 0x4u; field++) {
      unit_assert_true(usartSetup(false));
      memset(&cfg, 0x0, sizeof(cfg));
      cfg.command = USART_CMD_INIT;
      cfg.baudRate = 115200u;
      cfg.dataBits = CHAR_IO_DATA_BITS_8;
      cfg.parity = CHAR_IO_PARITY_NONE;
      cfg.stopBits = CHAR_IO_STOP_BITS_1;

      if(0x0u == field) {
        cfg.dataBits = CHAR_IO_DATA_BITS_7;
      } else if(0x1u == field) {
        cfg.parity = 0x7Eu;
      } else if(0x2u == field) {
        cfg.stopBits = CHAR_IO_STOP_BITS_1_5;
      } else {
        cfg.baudRate = 0x0u;
      }

      unit_assert_not_ok(command(USART_UID, &cfg, sizeof(cfg)));
      unit_assert_equal(available(USART_UID), false);
      unit_assert_not_ok(xDeviceSimpleWrite(USART_UID, 'x'));
    }
  }

  unit_end();


  unit_begin("usart avail: a refused USART_CMD_INIT keeps a started device usable");
  {
    USARTSTMInitConfig_t cfg;


    unit_assert_true(usartSetup(true));
    memset(&cfg, 0x0, sizeof(cfg));
    cfg.command = USART_CMD_INIT;
    cfg.baudRate = 115200u;
    cfg.dataBits = CHAR_IO_DATA_BITS_7;
    unit_assert_not_ok(command(USART_UID, &cfg, sizeof(cfg)));
    unit_assert_equal(available(USART_UID), true);
    receive("k");
    unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
    unit_assert_equal(out, 'k');
  }

  unit_end();


  unit_begin("usart avail: init discards waiting bytes and clears it");
  unit_assert_true(usartSetup(true));
  receive("zz");
  unit_assert_ok(xDeviceInitDevice(USART_UID));
  unit_assert_equal(available(USART_UID), false);
  unit_assert_not_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_ok(usartInit());
  unit_assert_ok(usartMode(CHAR_IO_MODE_INTERRUPT));
  unit_assert_equal(available(USART_UID), true);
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


static void sectionTransmit(void) {
  Size_t size = 0x0u;
  CharIOStatus_t status;
  HalfWord_t live = 0x0u;
  Size_t used = 0x0u;


  unit_print("--- USART_TX: transmit ring ---");

  /* xDeviceWrite() frees its copy of the caller's bytes as soon as the driver
   * returns, so a driver that starts an interrupt transfer from that copy
   * sends freed memory. The bytes must be queued in the driver's own ring. */
  unit_begin("usart tx: an interrupt write is held until the transfer completes");
  unit_assert_true(usartSetup(true));
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(usartWrite("hello", &size));
  unit_assert_equal(size, 0x5u);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_assert_true(sentText(""));
  memset(&status, 0x0, sizeof(status));
  unit_assert_ok(usartStatus(&status));
  unit_assert_true(status.isTransmitting);
  unit_assert_equal(status.txBytesFree, USART_TX_BUFFER_SIZE - 0x1u - 0x5u);
  __USARTTransmitDone__();
  unit_assert_true(sentText("hello"));
  unit_assert_ok(usartStatus(&status));
  unit_assert_false(status.isTransmitting);
  unit_assert_equal(status.txBytesFree, USART_TX_BUFFER_SIZE - 0x1u);
  unit_end();


  unit_begin("usart tx: the freed copy being reused does not change what is sent");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartWrite("hello", &size));
  unit_assert_ok(usartWrite("ZZZZZ", &size));
  __USARTTransmitDone__();
  unit_assert_true(sentText("hello"));
  __USARTTransmitDone__();
  unit_assert_true(sentText("helloZZZZZ"));
  unit_end();


  unit_begin("usart tx: bytes written during a transfer follow it in order");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartWrite("abc", &size));
  unit_assert_ok(usartWrite("def", &size));
  unit_assert_ok(xDeviceSimpleWrite(USART_UID, 'g'));
  __USARTTransmitDone__();
  unit_assert_true(sentText("abc"));
  __USARTTransmitDone__();
  unit_assert_true(sentText("abcdefg"));
  __USARTTransmitDone__();
  unit_assert_true(sentText("abcdefg"));
  unit_end();


  unit_begin("usart tx: a completion with nothing in flight sends nothing");
  unit_assert_true(usartSetup(true));
  __USARTTransmitDone__();
  unit_assert_true(sentText(""));
  unit_end();


  unit_begin("usart tx: a write past the free space is cut to what fits");
  {
    Byte_t *big = null;
    Size_t i = 0x0u;


    unit_assert_true(usartSetup(true));
    unit_assert_ok(xMemAlloc((volatile Addr_t **) &big, USART_TX_BUFFER_SIZE + 0x10u));

    if(null != big) {
      for(i = 0x0u; i < (USART_TX_BUFFER_SIZE + 0x10u); i++) {
        big[i] = (Byte_t) (i * 0x7u);
      }

      size = USART_TX_BUFFER_SIZE + 0x10u;
      unit_assert_ok(xDeviceWrite(USART_UID, &size, big));
      unit_assert_equal(size, USART_TX_BUFFER_SIZE - 0x1u);
      memset(&status, 0x0, sizeof(status));
      unit_assert_ok(usartStatus(&status));
      unit_assert_equal(status.txBytesFree, 0x0u);
      size = 0x1u;
      unit_assert_not_ok(xDeviceWrite(USART_UID, &size, big));
      unit_assert_not_ok(xDeviceSimpleWrite(USART_UID, 'x'));
      __USARTTransmitDone__();
      unit_assert_true(sentIs(big, USART_TX_BUFFER_SIZE - 0x1u));
      unit_assert_ok(usartStatus(&status));
      unit_assert_equal(status.txBytesFree, USART_TX_BUFFER_SIZE - 0x1u);
      xMemFree(big);
    }
  }

  unit_end();


  unit_begin("usart tx: a write that wraps the ring is sent whole and in order");
  {
    Byte_t *first = null;
    Byte_t *second = null;
    Byte_t *both = null;
    Size_t i = 0x0u;


    unit_assert_true(usartSetup(true));
    unit_assert_ok(xMemAlloc((volatile Addr_t **) &first, 0x12Cu));
    unit_assert_ok(xMemAlloc((volatile Addr_t **) &second, 0x12Cu));
    unit_assert_ok(xMemAlloc((volatile Addr_t **) &both, 0x258u));

    if((null != first) && (null != second) && (null != both)) {
      for(i = 0x0u; i < 0x12Cu; i++) {
        first[i] = (Byte_t) i;
        second[i] = (Byte_t) (0xFFu - i);
        both[i] = first[i];
        both[0x12Cu + i] = second[i];
      }

      size = 0x12Cu;
      unit_assert_ok(xDeviceWrite(USART_UID, &size, first));
      __USARTTransmitDone__();
      size = 0x12Cu;
      unit_assert_ok(xDeviceWrite(USART_UID, &size, second));
      unit_assert_equal(size, 0x12Cu);
      __USARTTransmitDone__();
      unit_assert_true(sentIs(both, 0x12Cu + (USART_TX_BUFFER_SIZE - 0x12Cu)));
      __USARTTransmitDone__();
      unit_assert_true(sentIs(both, 0x258u));
      memset(&status, 0x0, sizeof(status));
      unit_assert_ok(usartStatus(&status));
      unit_assert_false(status.isTransmitting);
    }

    xMemFree(first);
    xMemFree(second);
    xMemFree(both);
  }

  unit_end();


  unit_begin("usart tx: DMA and non-blocking writes are queued the same way");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartMode(CHAR_IO_MODE_DMA));
  unit_assert_ok(usartWrite("dma", &size));
  unit_assert_ok(usartMode(CHAR_IO_MODE_NONBLOCKING));
  unit_assert_ok(usartWrite("nb", &size));
  unit_assert_true(sentText(""));
  __USARTTransmitDone__();
  __USARTTransmitDone__();
  unit_assert_true(sentText("dmanb"));
  unit_end();


  unit_begin("usart tx: a blocking write waits for queued bytes to go first");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartWrite("first", &size));
  unit_assert_ok(usartMode(CHAR_IO_MODE_BLOCKING));
  unit_assert_not_ok(usartWrite("second", &size));
  unit_assert_not_ok(xDeviceSimpleWrite(USART_UID, '!'));
  __USARTTransmitDone__();
  unit_assert_ok(usartWrite("second", &size));
  unit_assert_ok(xDeviceSimpleWrite(USART_UID, '!'));
  unit_assert_true(sentText("firstsecond!"));
  unit_end();


  unit_begin("usart tx: init drops queued bytes and a late completion sends nothing");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartWrite("lost", &size));
  unit_assert_ok(xDeviceInitDevice(USART_UID));
  __USARTTransmitDone__();
  unit_assert_true(sentText(""));
  unit_assert_ok(usartInit());
  unit_assert_ok(usartMode(CHAR_IO_MODE_INTERRUPT));
  memset(&status, 0x0, sizeof(status));
  unit_assert_ok(usartStatus(&status));
  unit_assert_false(status.isTransmitting);
  unit_assert_equal(status.txBytesFree, USART_TX_BUFFER_SIZE - 0x1u);
  unit_end();


  unit_begin("usart tx: CHARDEV0 output reaches the wire intact");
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
    live = kernelLive();
    size = 0x6u;
    unit_assert_ok(xDeviceWrite(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) "HeliOS"));
    unit_assert_ok(xDeviceSimpleWrite(CONFIG_CHAR_DEVICE_UID, '>'));
    unit_assert_equal(kernelLive(), live);
    __USARTTransmitDone__();
    __USARTTransmitDone__();
    unit_assert_true(sentText("HeliOS>"));
  }

  unit_end();
}


static void sectionConfig(void) {
  Byte_t out = 0x0u;
  Size_t size = 0x0u;
  Byte_t *data = null;


  unit_print("--- USART_TX: configuration ---");

  unit_begin("usart info: DMA is not offered without a linked DMA channel");
  unit_assert_true(usartSetup(true));
  {
    Addr_t *buf = null;
    Size_t infoSize = sizeof(CharIOInfo_t);


    unit_assert_ok(xMemAlloc((volatile Addr_t **) &buf, sizeof(CharIOInfo_t)));

    if(null != buf) {
      ((CharIOInfo_t *) buf)->command = CHAR_IO_CMD_GET_INFO;
      ((CharIOInfo_t *) buf)->supportsDMA = true;
      unit_assert_ok(xDeviceConfigDevice(USART_UID, &infoSize, buf));
      unit_assert_false(((CharIOInfo_t *) buf)->supportsDMA);
      unit_assert_true(((CharIOInfo_t *) buf)->supportsInterrupt);
      unit_assert_equal(((CharIOInfo_t *) buf)->txBufferSize, USART_TX_BUFFER_SIZE);
      unit_assert_equal(((CharIOInfo_t *) buf)->rxBufferSize, USART_RX_BUFFER_SIZE);
      xMemFree(buf);
    }
  }

  unit_end();


  unit_begin("usart config: CHAR_IO_CMD_SET_PARAMS before USART_CMD_INIT is refused");
  {
    CharIOUARTParams_t params;


    memset(&params, 0x0, sizeof(params));
    params.command = CHAR_IO_CMD_SET_PARAMS;
    params.baudRate = 9600u;
    params.dataBits = CHAR_IO_DATA_BITS_8;
    unit_assert_true(usartSetup(false));
    unit_assert_not_ok(command(USART_UID, &params, sizeof(params)));
    unit_assert_true(usartSetup(true));
    unit_assert_ok(command(USART_UID, &params, sizeof(params)));
    params.dataBits = CHAR_IO_DATA_BITS_7;
    unit_assert_not_ok(command(USART_UID, &params, sizeof(params)));
    params.dataBits = CHAR_IO_DATA_BITS_8;
    params.baudRate = 0x0u;
    unit_assert_not_ok(command(USART_UID, &params, sizeof(params)));
  }

  unit_end();


  unit_begin("usart: a non-blocking read returns the bytes waiting");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartMode(CHAR_IO_MODE_NONBLOCKING));
  receive("nb");
  size = 0x8u;
  data = null;
  unit_assert_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x2u);
  unit_assert_not_null(data);

  if(null != data) {
    unit_assert_equal(memcmp(data, "nb", 0x2u), 0x0);
    xMemFree(data);
  }

  unit_end();


  unit_begin("usart: a blocking read returns the bytes the interrupt received");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartMode(CHAR_IO_MODE_BLOCKING));
  receive("xyz");
  size = 0x2u;
  data = null;
  unit_assert_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x2u);
  unit_assert_not_null(data);

  if(null != data) {
    unit_assert_equal(memcmp(data, "xy", 0x2u), 0x0);
    xMemFree(data);
  }

  unit_assert_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_assert_equal(out, 'z');
  unit_assert_not_ok(xDeviceSimpleRead(USART_UID, &out));
  unit_end();


  unit_begin("usart: an unknown transfer mode is refused for I/O");
  unit_assert_true(usartSetup(true));
  unit_assert_ok(usartMode(0x7Eu));
  receive("q");
  size = 0x1u;
  data = null;
  unit_assert_not_ok(xDeviceRead(USART_UID, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_not_ok(usartWrite("q", &size));
  unit_assert_true(sentText(""));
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

    unit_assert_equal(available(USART_UID), true);
  }

  unit_end();
}


void usart_harness(void) {
  sectionAvailability();
  sectionTransmit();
  sectionConfig();
  sectionDriver();
  reset();

  return;
}
