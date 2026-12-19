/*UNCRUSTIFY-OFF*/
/**
 * @file device_contract_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for the device I/O syscalls, the bundled drivers and
 * the console
 *
 * Every expected value in this file comes from the documented contract (the
 * syscall documentation in HeliOS.h, config.h, README.md and the driver
 * headers) or from the evident design intent of the code, never from what the
 * implementation happens to do. A test that fails here points at a place where
 * the kernel, a driver or the console disagrees with its contract.
 *
 * The tests use their own drivers so that every call, argument and failure can
 * be observed and injected:
 *
 * - PROBE: a configurable device whose callbacks record their arguments and
 *   return whatever the test asks for (UIDs PROBE_UID_A and PROBE_UID_B).
 * - CONIO: a character I/O device that feeds bytes to CHARDEV0 and captures
 *   everything written to it, used to drive the console.
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "device_contract_harness.h"
#include "test.h"
#include "fs.h"
#include "console.h"
#include "char_driver.h"
#include "block_driver.h"
#include "ramdisk_driver.h"


/* ramdisk_driver.h is included last, so DEVICE_UID is RAMDISK0's UID here.
 * Capture it now so later headers cannot change it. */
static const HalfWord_t ramdiskUid = DEVICE_UID;


/* ============================================================================
 * CONSTANTS
 * ============================================================================
 */
#define PROBE_UID_A 0x0A01u
#define PROBE_UID_B 0x0B02u
#define PROBE_UID_UNKNOWN 0x0C03u
#define PROBE_UID_HIGHEST 0xFFFFu
#define PROBE_CAPTURE_BYTES 0x1000u
#define PROBE_PAYLOAD_BYTES 0x25u /* 37, deliberately not a multiple of the
                                   * memory alignment */
#define PROBE_LARGE_BYTES 0xFA0u /* 4000 */
#define PROBE_SMALL_BYTES 0x0Cu /* 12 */
#define PROBE_PARTIAL_BYTES 0x05u
#define PROBE_ZERO_ALLOC_BYTES 0x10u
#define PROBE_SEED_A 0x30u
#define PROBE_SEED_B 0x90u
#define PROBE_SEED_C 0xC1u
#define PROBE_SENTINEL 0x5Au
#define PROBE_MASS_LIMIT 0x2000u
#define PROBE_MASS_FIRST_UID 0x4000u
#define PROBE_BAD_MODE 0x7F
#define PROBE_BAD_STATE 0x7F
#define PROBE_SIMPLE_BYTE 0x42u
#define PROBE_BYTE_VALUES 0x100u
/* What PROBE's read callback hands back to the kernel */
#define PROBE_READ_KERNEL 0x00u /* a kernel buffer with readSize bytes */
#define PROBE_READ_ZERO_ALLOC 0x01u /* a kernel buffer but a size of zero */
#define PROBE_READ_NULL 0x02u /* a size but no buffer */
#define PROBE_READ_STATIC 0x03u /* a buffer that is not kernel memory */
#define PROBE_READ_EMPTY 0x04u /* no buffer and a size of zero */
/* What PROBE's config callback does with the buffer it is given */
#define PROBE_CFG_INVERT 0x00u /* invert every byte (the driver "answers") */
#define PROBE_CFG_COMMAND 0x01u /* act on the first byte as a command */
#define PROBE_CMD_SUSPEND 'S'
#define PROBE_CMD_RESUME 'R'
#define PROBE_CMD_READ_ONLY 'r'
#define PROBE_CMD_WRITE_ONLY 'w'
#define PROBE_CMD_READ_WRITE 'b'
#define PROBE_CMD_AVAILABLE 'A'
#define PROBE_CMD_UNAVAILABLE 'a'
/* How PROBE's self-register function misbehaves */
#define PROBE_LIE_NONE 0x00u
#define PROBE_LIE_OK_NOTHING 0x01u /* returns OK, registers nothing */
#define PROBE_LIE_ERROR_NOTHING 0x02u /* returns error, registers nothing */
#define PROBE_LIE_TWO_DEVICES 0x03u /* registers PROBE_UID_B as well */
/* Which registration argument PROBE's self-register function passes as null */
#define PROBE_NULL_NONE 0x00u
#define PROBE_NULL_INIT 0x01u
#define PROBE_NULL_CONFIG 0x02u
#define PROBE_NULL_READ 0x03u
#define PROBE_NULL_WRITE 0x04u
#define PROBE_NULL_SIMPLE_READ 0x05u
#define PROBE_NULL_SIMPLE_WRITE 0x06u
#define PROBE_NULL_NAME 0x07u
/* CONIO */
#define CONIO_UID 0x0300u
#define CONIO_IN_BYTES 0x1000u
#define CONIO_OUT_BYTES 0x8000u
#define CONIO_RUN_LIMIT 0x4000u
/* Console */
#define CON_FS_LABEL "HELIOS     "
#define CON_TEXT_FILE "/hello.txt"
#define CON_TEXT_BODY "Hello\nWorld\n"
#define CON_TEXT_SHOWN "Hello\r\nWorld\r\n"
#define CON_EMPTY_FILE "/empty.txt"
#define CON_BIG_FILE "/big.txt"
#define CON_BIG_BYTES ((CONFIG_CONSOLE_CAT_BUFFER_SIZE * 0x2u) + 0x11u)
#define CON_SUB_DIR "/sub"
#define CON_INNER_FILE "/sub/inner.txt"
#define CON_INNER_BODY "inner-body"
#define CON_LINE_BYTES (CONFIG_CONSOLE_MAX_COMMAND_LENGTH + 0x10u)
#define CON_BANNER_TEXT "HeliOS Embedded Operating System"
#define CON_MOUNTED_TEXT "Filesystem mounted successfully."
#define CON_NOT_MOUNTED_TEXT "Error: No filesystem mounted."
#if defined(CONFIG_CONSOLE_ECHO_ENABLED)
  #define CON_TYPED(text_) text_
#else /* if defined(CONFIG_CONSOLE_ECHO_ENABLED) */
  #define CON_TYPED(text_) ""
#endif /* if defined(CONFIG_CONSOLE_ECHO_ENABLED) */


/* ============================================================================
 * PROBE DRIVER
 * ============================================================================
 */
typedef struct ProbeSlot_s {
  Word_t initCalls;
  Word_t configCalls;
  Word_t readCalls;
  Word_t writeCalls;
  Word_t simpleReadCalls;
  Word_t simpleWriteCalls;
  Return_t initResult;
  Return_t configResult;
  Return_t readResult;
  Return_t writeResult;
  Return_t simpleReadResult;
  Return_t simpleWriteResult;
  Device_t *lastDevice;
  Base_t initAvailable;
  Byte_t written[PROBE_CAPTURE_BYTES];
  Size_t writtenLen;
  Addr_t *lastWritePtr;
  Size_t lastWriteSize;
  Size_t writeSizeOut;
  Base_t writeClobber;
  Byte_t simpleWritten[PROBE_CAPTURE_BYTES];
  Size_t simpleWrittenLen;
  Byte_t readMode;
  Size_t readSize;
  Byte_t readSeed;
  Size_t lastReadRequest;
  Byte_t simpleReadByte;
  Byte_t configMode;
  Size_t configSizeOut;
  Size_t failSizeOut;
  Byte_t lastConfig[PROBE_CAPTURE_BYTES];
  Size_t lastConfigSize;
  Addr_t *lastConfigPtr;
} ProbeSlot_t;
typedef struct ProbeReg_s {
  HalfWord_t uid;
  const Byte_t *nameOverride;
  DeviceState_t state;
  DeviceMode_t mode;
  Byte_t nullItem;
  Byte_t lie;
  Word_t calls;
} ProbeReg_t;
static ProbeSlot_t probe[0x2u];
static ProbeReg_t reg;
static Byte_t probeName[CONFIG_DEVICE_NAME_BYTES];
static Byte_t probeStatic[PROBE_CAPTURE_BYTES];


static Byte_t pat(const Size_t i_, const Byte_t seed_) {
  return((Byte_t) (seed_ + (Byte_t) (i_ * 0x7u)));
}


static ProbeSlot_t *probeSlot(const Device_t *device_) {
  if(__PointerIsNotNull__(device_) && (PROBE_UID_B == device_->uid)) {
    return(&probe[0x1u]);
  }

  return(&probe[0x0u]);
}


static Return_t probeInit(Device_t *device_) {
  ProbeSlot_t *p = probeSlot(device_);


  p->initCalls++;
  p->lastDevice = device_;

  if(OK(p->initResult) && __PointerIsNotNull__(device_)) {
    device_->available = p->initAvailable;
  }

  return(p->initResult);
}


static Return_t probeConfig(Device_t *device_, Size_t *size_, Addr_t *config_) {
  ProbeSlot_t *p = probeSlot(device_);
  Byte_t *cfg = (Byte_t *) config_;
  Size_t i = 0x0u;


  p->configCalls++;
  p->lastDevice = device_;
  p->lastConfigPtr = config_;

  if(__PointerIsNull__(size_) || __PointerIsNull__(config_)) {
    return(ReturnError);
  }

  p->lastConfigSize = *size_;

  for(i = 0x0u; (i < *size_) && (i < PROBE_CAPTURE_BYTES); i++) {
    p->lastConfig[i] = cfg[i];
  }

  if(PROBE_CFG_COMMAND == p->configMode) {
    if(__PointerIsNotNull__(device_)) {
      switch(cfg[0x0u]) {
        case PROBE_CMD_SUSPEND:
          device_->state = DeviceStateSuspended;
          break;

        case PROBE_CMD_RESUME:
          device_->state = DeviceStateRunning;
          break;

        case PROBE_CMD_READ_ONLY:
          device_->mode = DeviceModeReadOnly;
          break;

        case PROBE_CMD_WRITE_ONLY:
          device_->mode = DeviceModeWriteOnly;
          break;

        case PROBE_CMD_READ_WRITE:
          device_->mode = DeviceModeReadWrite;
          break;

        case PROBE_CMD_AVAILABLE:
          device_->available = true;
          break;

        case PROBE_CMD_UNAVAILABLE:
          device_->available = false;
          break;

        default:
          break;
      }
    }
  } else {
    /* The driver answers by inverting every byte it was given, but it never
     * writes past the size it was handed. */
    for(i = 0x0u; i < *size_; i++) {
      cfg[i] = (Byte_t) ~cfg[i];
    }
  }

  if(0x0u < p->configSizeOut) {
    *size_ = p->configSizeOut;
  }

  return(p->configResult);
}


static Return_t probeRead(Device_t *device_, Size_t *size_, Addr_t **data_) {
  ProbeSlot_t *p = probeSlot(device_);
  Byte_t *buf = null;
  Size_t i = 0x0u;


  p->readCalls++;
  p->lastDevice = device_;

  if(__PointerIsNull__(size_) || __PointerIsNull__(data_)) {
    return(ReturnError);
  }

  p->lastReadRequest = *size_;

  /* A well behaved driver that fails allocates nothing. A careless one may
   * still have written its size first. */
  if(ERROR(p->readResult)) {
    if(0x0u < p->failSizeOut) {
      *size_ = p->failSizeOut;
    }

    return(ReturnError);
  }

  switch(p->readMode) {
    case PROBE_READ_KERNEL:

      if(ERROR(__KernelAllocateMemory__((volatile Addr_t **) &buf, p->readSize)) || __PointerIsNull__(buf)) {
        return(ReturnError);
      }

      for(i = 0x0u; i < p->readSize; i++) {
        buf[i] = pat(i, p->readSeed);
      }

      *data_ = (Addr_t *) buf;
      *size_ = p->readSize;
      break;

    case PROBE_READ_ZERO_ALLOC:

      if(ERROR(__KernelAllocateMemory__((volatile Addr_t **) &buf, PROBE_ZERO_ALLOC_BYTES)) || __PointerIsNull__(buf)) {
        return(ReturnError);
      }

      *data_ = (Addr_t *) buf;
      *size_ = 0x0u;
      break;

    case PROBE_READ_NULL:
      *data_ = null;
      *size_ = p->readSize;
      break;

    case PROBE_READ_STATIC:

      for(i = 0x0u; (i < p->readSize) && (i < PROBE_CAPTURE_BYTES); i++) {
        probeStatic[i] = pat(i, p->readSeed);
      }

      *data_ = (Addr_t *) probeStatic;
      *size_ = p->readSize;
      break;

    default:
      *data_ = null;
      *size_ = 0x0u;
      break;
  }

  return(ReturnOK);
}


static Return_t probeWrite(Device_t *device_, Size_t *size_, Addr_t *data_) {
  ProbeSlot_t *p = probeSlot(device_);
  Byte_t *bytes = (Byte_t *) data_;
  Size_t i = 0x0u;


  p->writeCalls++;
  p->lastDevice = device_;
  p->lastWritePtr = data_;

  if(__PointerIsNull__(size_) || __PointerIsNull__(data_)) {
    return(ReturnError);
  }

  p->lastWriteSize = *size_;

  if(OK(p->writeResult)) {
    for(i = 0x0u; (i < *size_) && (p->writtenLen < PROBE_CAPTURE_BYTES); i++) {
      p->written[p->writtenLen++] = bytes[i];
    }
  }

  /* A driver may use the buffer it was handed as scratch space. */
  if(p->writeClobber) {
    for(i = 0x0u; i < *size_; i++) {
      bytes[i] = (Byte_t) ~bytes[i];
    }
  }

  if(OK(p->writeResult) && (0x0u < p->writeSizeOut)) {
    *size_ = p->writeSizeOut;
  }

  if(ERROR(p->writeResult) && (0x0u < p->failSizeOut)) {
    *size_ = p->failSizeOut;
  }

  return(p->writeResult);
}


static Return_t probeSimpleRead(Device_t *device_, Byte_t *data_) {
  ProbeSlot_t *p = probeSlot(device_);


  p->simpleReadCalls++;
  p->lastDevice = device_;

  if(OK(p->simpleReadResult) && __PointerIsNotNull__(data_)) {
    *data_ = p->simpleReadByte;
  }

  return(p->simpleReadResult);
}


static Return_t probeSimpleWrite(Device_t *device_, Byte_t data_) {
  ProbeSlot_t *p = probeSlot(device_);


  p->simpleWriteCalls++;
  p->lastDevice = device_;

  if(OK(p->simpleWriteResult) && (p->simpleWrittenLen < PROBE_CAPTURE_BYTES)) {
    p->simpleWritten[p->simpleWrittenLen++] = data_;
  }

  return(p->simpleWriteResult);
}


static Return_t probeRegisterOne(const HalfWord_t uid_) {
  Return_t (*initFn)(Device_t *) = probeInit;
  Return_t (*configFn)(Device_t *, Size_t *, Addr_t *) = probeConfig;
  Return_t (*readFn)(Device_t *, Size_t *, Addr_t **) = probeRead;
  Return_t (*writeFn)(Device_t *, Size_t *, Addr_t *) = probeWrite;
  Return_t (*simpleReadFn)(Device_t *, Byte_t *) = probeSimpleRead;
  Return_t (*simpleWriteFn)(Device_t *, Byte_t) = probeSimpleWrite;
  const Byte_t *name = probeName;


  if(__PointerIsNotNull__(reg.nameOverride)) {
    name = reg.nameOverride;
  }

  switch(reg.nullItem) {
    case PROBE_NULL_INIT:
      initFn = 0;
      break;

    case PROBE_NULL_CONFIG:
      configFn = 0;
      break;

    case PROBE_NULL_READ:
      readFn = 0;
      break;

    case PROBE_NULL_WRITE:
      writeFn = 0;
      break;

    case PROBE_NULL_SIMPLE_READ:
      simpleReadFn = 0;
      break;

    case PROBE_NULL_SIMPLE_WRITE:
      simpleWriteFn = 0;
      break;

    case PROBE_NULL_NAME:
      name = null;
      break;

    default:
      break;
  }

  return(__RegisterDevice__(uid_, name, reg.state, reg.mode, initFn, configFn, readFn, writeFn, simpleReadFn, simpleWriteFn));
}


static Return_t PROBE_self_register(void) {
  Return_t ret = ReturnError;


  reg.calls++;

  if(PROBE_LIE_OK_NOTHING == reg.lie) {
    return(ReturnOK);
  }

  if(PROBE_LIE_ERROR_NOTHING == reg.lie) {
    return(ReturnError);
  }

  ret = probeRegisterOne(reg.uid);

  if(OK(ret) && (PROBE_LIE_TWO_DEVICES == reg.lie)) {
    ret = probeRegisterOne(PROBE_UID_B);
  }

  return(ret);
}


static void probeSetName(const Byte_t first_) {
  Size_t i = 0x0u;


  for(i = 0x0u; i < CONFIG_DEVICE_NAME_BYTES; i++) {
    probeName[i] = (Byte_t) (first_ + (Byte_t) i);
  }
}


static void probeClear(void) {
  Size_t i = 0x0u;


  memset(probe, 0x0, sizeof(probe));

  for(i = 0x0u; i < 0x2u; i++) {
    probe[i].initResult = ReturnOK;
    probe[i].configResult = ReturnOK;
    probe[i].readResult = ReturnOK;
    probe[i].writeResult = ReturnOK;
    probe[i].simpleReadResult = ReturnOK;
    probe[i].simpleWriteResult = ReturnOK;
    probe[i].initAvailable = false;
    probe[i].readMode = PROBE_READ_KERNEL;
    probe[i].readSize = PROBE_PAYLOAD_BYTES;
    probe[i].readSeed = (0x0u == i) ? PROBE_SEED_A : PROBE_SEED_B;
    probe[i].simpleReadByte = PROBE_SIMPLE_BYTE;
    probe[i].configMode = PROBE_CFG_INVERT;
  }

  memset(&reg, 0x0, sizeof(reg));
  reg.uid = PROBE_UID_A;
  reg.state = DeviceStateRunning;
  reg.mode = DeviceModeReadWrite;
  reg.nullItem = PROBE_NULL_NONE;
  reg.lie = PROBE_LIE_NONE;
  probeSetName((Byte_t) 'A');
}


/* Clean kernel with PROBE registered as PROBE_UID_A in the given state and
 * mode. Returns true when the registration succeeded. */
static Base_t setupA(const DeviceState_t state_, const DeviceMode_t mode_) {
  reset();
  probeClear();
  reg.uid = PROBE_UID_A;
  reg.state = state_;
  reg.mode = mode_;

  return(OK(xDeviceRegisterDevice(PROBE_self_register)) ? true : false);
}


static Base_t setupRunningA(void) {
  return(setupA(DeviceStateRunning, DeviceModeReadWrite));
}


/* PROBE_UID_A and PROBE_UID_B, both running and read/write. */
static Base_t setupAB(void) {
  Base_t ok = setupRunningA();


  reg.uid = PROBE_UID_B;
  ok = (ok && OK(xDeviceRegisterDevice(PROBE_self_register))) ? true : false;
  reg.uid = PROBE_UID_A;

  return(ok);
}


static Device_t *findDevice(const HalfWord_t uid_) {
  Device_t *device = null;


  if(OK(__DeviceListFind__(uid_, &device))) {
    return(device);
  }

  return(null);
}


/* Number of live kernel allocations (allocations minus frees). */
static HalfWord_t kernelLive(void) {
  MemoryRegionStats_t *stats = null;
  HalfWord_t live = 0xFFFFu;


  if(OK(xMemGetKernelStats(&stats)) && __PointerIsNotNull__(stats)) {
    live = (HalfWord_t) (stats->successfulAllocations - stats->successfulFrees);
    xMemFree(stats);
  }

  return(live);
}


/* Bytes of user heap in use. */
static Size_t heapUsed(void) {
  Size_t used = 0x0u;


  if(ERROR(xMemGetUsed(&used))) {
    used = (Size_t) -0x1;
  }

  return(used);
}


static Byte_t *heapPattern(const Size_t size_, const Byte_t seed_) {
  Byte_t *buf = null;
  Size_t i = 0x0u;


  if(OK(xMemAlloc((volatile Addr_t **) &buf, size_)) && __PointerIsNotNull__(buf)) {
    for(i = 0x0u; i < size_; i++) {
      buf[i] = pat(i, seed_);
    }
  }

  return(buf);
}


static Base_t isPattern(const Byte_t *buf_, const Size_t size_, const Byte_t seed_) {
  Size_t i = 0x0u;


  if(__PointerIsNull__(buf_)) {
    return(false);
  }

  for(i = 0x0u; i < size_; i++) {
    if(buf_[i] != pat(i, seed_)) {
      return(false);
    }
  }

  return(true);
}


static Base_t isInvertedPattern(const Byte_t *buf_, const Size_t size_, const Byte_t seed_) {
  Size_t i = 0x0u;


  if(__PointerIsNull__(buf_)) {
    return(false);
  }

  for(i = 0x0u; i < size_; i++) {
    if(buf_[i] != (Byte_t) ~pat(i, seed_)) {
      return(false);
    }
  }

  return(true);
}


static Base_t isFilled(const Byte_t *buf_, const Size_t size_, const Byte_t value_) {
  Size_t i = 0x0u;


  if(__PointerIsNull__(buf_)) {
    return(false);
  }

  for(i = 0x0u; i < size_; i++) {
    if(buf_[i] != value_) {
      return(false);
    }
  }

  return(true);
}


/* ============================================================================
 * CONIO DRIVER (character I/O behind CHARDEV0, used to drive the console)
 * ============================================================================
 */
typedef struct ConIO_s {
  Byte_t in[CONIO_IN_BYTES];
  Size_t inLen;
  Size_t inPos;
  Byte_t out[CONIO_OUT_BYTES + 0x1u];
  Size_t outLen;
  Base_t failWrite;
  Word_t readCalls;
  Word_t writeCalls;
  Word_t configCalls;
  Size_t lastReadRequest;
  Size_t lastWriteSize;
} ConIO_t;
static ConIO_t conio;
static Byte_t conioName[CONFIG_DEVICE_NAME_BYTES];


static void conioAppend(const Byte_t *bytes_, const Size_t size_) {
  Size_t i = 0x0u;


  for(i = 0x0u; (i < size_) && (conio.outLen < CONIO_OUT_BYTES); i++) {
    conio.out[conio.outLen++] = bytes_[i];
  }

  conio.out[conio.outLen] = 0x0u;
}


static Return_t conioInit(Device_t *device_) {
  if(__PointerIsNotNull__(device_)) {
    device_->available = true;
  }

  return(ReturnOK);
}


static Return_t conioConfig(Device_t *device_, Size_t *size_, Addr_t *config_) {
  CharIOStatus_t *status = null;


  (void) device_;
  conio.configCalls++;

  if(__PointerIsNull__(size_) || __PointerIsNull__(config_) || (0x0u == *size_)) {
    return(ReturnError);
  }

  if(CHAR_IO_CMD_GET_STATUS == *((Byte_t *) config_)) {
    if(*size_ < sizeof(CharIOStatus_t)) {
      return(ReturnError);
    }

    status = (CharIOStatus_t *) config_;
    status->rxBytesAvailable = (HalfWord_t) (conio.inLen - conio.inPos);
    status->txBytesFree = (HalfWord_t) (CONIO_OUT_BYTES - conio.outLen);
    status->isTransmitting = false;
    status->isReceiving = false;
    status->errorFlags = 0x0u;
  }

  return(ReturnOK);
}


static Return_t conioRead(Device_t *device_, Size_t *size_, Addr_t **data_) {
  Byte_t *buf = null;
  Size_t n = 0x0u;
  Size_t i = 0x0u;


  conio.readCalls++;

  if(__PointerIsNull__(size_) || __PointerIsNull__(data_)) {
    return(ReturnError);
  }

  conio.lastReadRequest = *size_;

  if((0x0u == *size_) || (conio.inPos >= conio.inLen)) {
    return(ReturnError);
  }

  n = conio.inLen - conio.inPos;

  if(*size_ < n) {
    n = *size_;
  }

  if(ERROR(__KernelAllocateMemory__((volatile Addr_t **) &buf, n)) || __PointerIsNull__(buf)) {
    return(ReturnError);
  }

  for(i = 0x0u; i < n; i++) {
    buf[i] = conio.in[conio.inPos++];
  }

  (void) device_;
  *data_ = (Addr_t *) buf;
  *size_ = n;

  return(ReturnOK);
}


static Return_t conioWrite(Device_t *device_, Size_t *size_, Addr_t *data_) {
  (void) device_;
  conio.writeCalls++;

  if(__PointerIsNull__(size_) || __PointerIsNull__(data_) || conio.failWrite) {
    return(ReturnError);
  }

  conio.lastWriteSize = *size_;
  conioAppend((const Byte_t *) data_, *size_);

  return(ReturnOK);
}


static Return_t conioSimpleRead(Device_t *device_, Byte_t *data_) {
  (void) device_;

  if(__PointerIsNull__(data_) || (conio.inPos >= conio.inLen)) {
    return(ReturnError);
  }

  *data_ = conio.in[conio.inPos++];

  return(ReturnOK);
}


static Return_t conioSimpleWrite(Device_t *device_, Byte_t data_) {
  (void) device_;

  if(conio.failWrite) {
    return(ReturnError);
  }

  conioAppend(&data_, 0x1u);

  return(ReturnOK);
}


static Return_t CONIO_self_register(void) {
  Size_t i = 0x0u;


  for(i = 0x0u; i < CONFIG_DEVICE_NAME_BYTES; i++) {
    conioName[i] = (Byte_t) ('c' + (Byte_t) i);
  }

  return(__RegisterDevice__(CONIO_UID, conioName, DeviceStateRunning, DeviceModeReadWrite, conioInit, conioConfig, conioRead, conioWrite, conioSimpleRead,
    conioSimpleWrite));
}


static void conioInput(const char *text_) {
  Size_t i = 0x0u;


  while((0x0 != text_[i]) && (conio.inLen < CONIO_IN_BYTES)) {
    conio.in[conio.inLen++] = (Byte_t) text_[i++];
  }
}


static void conioInputBytes(const Byte_t *bytes_, const Size_t size_) {
  Size_t i = 0x0u;


  for(i = 0x0u; (i < size_) && (conio.inLen < CONIO_IN_BYTES); i++) {
    conio.in[conio.inLen++] = bytes_[i];
  }
}


static void conioClearOutput(void) {
  conio.outLen = 0x0u;
  conio.out[0x0u] = 0x0u;
}


static const char *conOut(void) {
  return((const char *) conio.out);
}


/* Points CHARDEV0 at CONIO. Returns true on success. */
static Base_t charDevAttach(void) {
  CharDeviceConfig_t *cfg = null;
  Size_t size = sizeof(CharDeviceConfig_t);
  Base_t ok = false;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(CharDeviceConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = CHAR_CMD_CONFIG;
    cfg->ioDriverUID = CONIO_UID;
    cfg->protocol = CHAR_PROTOCOL_RAW;
    cfg->lineMode = CHAR_LINE_RAW;
    cfg->baudRate = 115200u;
    cfg->rxBufferSize = 0x0u;
    cfg->txBufferSize = 0x0u;
    ok = OK(xDeviceConfigDevice(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) cfg)) ? true : false;
    xMemFree(cfg);
  }

  return(ok);
}


/* Clean kernel with CONIO and CHARDEV0 registered and initialized. CONIO is
 * registered before CHARDEV0 on purpose: console.c caches the CHARDEV0 device
 * pointer in a static that __ConsoleStateClear__() does not clear, so CHARDEV0
 * must land at the same kernel address as in console_harness.c. */
static Base_t charDevSetup(const Base_t attach_) {
  Base_t ok = true;


  reset();
  memset(&conio, 0x0, sizeof(conio));
  ok = (ok && OK(xDeviceRegisterDevice(CONIO_self_register))) ? true : false;
  ok = (ok && OK(xDeviceRegisterDevice(CHARDEV0_self_register))) ? true : false;
  ok = (ok && OK(xDeviceInitDevice(CONIO_UID))) ? true : false;
  ok = (ok && OK(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID))) ? true : false;

  if(attach_) {
    ok = (ok && charDevAttach()) ? true : false;
  }

  return(ok);
}


/* Registers RAMDISK0 and BLOCKDEV and points BLOCKDEV at RAMDISK0. */
static Base_t blockDevSetup(void) {
  BlockDeviceConfig_t *cfg = null;
  Size_t size = sizeof(BlockDeviceConfig_t);
  Base_t ok = true;


  ok = (ok && OK(xDeviceRegisterDevice(RAMDISK0_self_register))) ? true : false;
  ok = (ok && OK(xDeviceInitDevice(ramdiskUid))) ? true : false;
  ok = (ok && OK(xDeviceRegisterDevice(BLOCKDEV_self_register))) ? true : false;
  ok = (ok && OK(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID))) ? true : false;

  if(ok && OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(BlockDeviceConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = BLOCK_CMD_CONFIG;
    cfg->ioDriverUID = ramdiskUid;
    cfg->protocol = BLOCK_PROTOCOL_RAW;
    cfg->blockSize = CONFIG_DEFAULT_SECTOR_SIZE;
    cfg->totalBlocks = CONFIG_RAMDISK_SIZE_BYTES / CONFIG_DEFAULT_SECTOR_SIZE;
    ok = OK(xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) cfg)) ? true : false;
    xMemFree(cfg);
  } else {
    ok = false;
  }

  return(ok);
}


static Base_t fsMakeFile(Volume_t *volume_, const char *path_, const Byte_t *data_, const Size_t size_) {
  File_t *file = null;
  Base_t ok = false;


  if(OK(xFileOpen(&file, volume_, (const Byte_t *) path_, FS_MODE_CREATE | FS_MODE_WRITE))) {
    ok = true;

    if(0x0u < size_) {
      ok = OK(xFileWrite(file, size_, data_)) ? true : false;
    }

    ok = (OK(xFileClose(file)) && ok) ? true : false;
  }

  return(ok);
}


/* Creating a file and closing it without writing does not leave a file
 * behind in this FAT implementation (see the fs tests), so an empty file is
 * made by writing one byte and truncating it away. */
static Base_t fsMakeEmptyFile(Volume_t *volume_, const char *path_) {
  File_t *file = null;
  Base_t ok = fsMakeFile(volume_, path_, (const Byte_t *) "x", 0x1u);


  if(ok && OK(xFileOpen(&file, volume_, (const Byte_t *) path_, FS_MODE_WRITE))) {
    ok = OK(xFileTruncate(file, 0x0u)) ? true : false;
    ok = (OK(xFileClose(file)) && ok) ? true : false;
  } else {
    ok = false;
  }

  return(ok);
}


static Byte_t conBigBody[CON_BIG_BYTES + 0x1u];


/* Formats the RAM disk and fills it with the files the console tests use. */
static Base_t fsPopulate(void) {
  Volume_t *volume = null;
  Size_t i = 0x0u;
  Base_t ok = true;


  for(i = 0x0u; i < (CON_BIG_BYTES - 0x1u); i++) {
    conBigBody[i] = (Byte_t) ('A' + (i % 0x1Au));
  }

  conBigBody[CON_BIG_BYTES - 0x1u] = (Byte_t) '\n';
  conBigBody[CON_BIG_BYTES] = 0x0u;
  ok = (ok && OK(xFSFormat((const Byte_t *) CON_FS_LABEL))) ? true : false;
  ok = (ok && OK(xFSMount(&volume))) ? true : false;

  if(ok) {
    ok = (ok && fsMakeFile(volume, CON_TEXT_FILE, (const Byte_t *) CON_TEXT_BODY, sizeof(CON_TEXT_BODY) - 0x1u)) ? true : false;
    ok = (ok && fsMakeEmptyFile(volume, CON_EMPTY_FILE)) ? true : false;
    ok = (ok && fsMakeFile(volume, CON_BIG_FILE, conBigBody, CON_BIG_BYTES)) ? true : false;
    ok = (ok && OK(xDirMake(volume, (const Byte_t *) CON_SUB_DIR))) ? true : false;
    ok = (ok && fsMakeFile(volume, CON_INNER_FILE, (const Byte_t *) CON_INNER_BODY, sizeof(CON_INNER_BODY) - 0x1u)) ? true : false;
    ok = (OK(xFSUnmount(volume)) && ok) ? true : false;
  }

  return(ok);
}


/* Runs the console task until every injected byte has been consumed. */
static void conRun(void) {
  Word_t guard = 0x0u;


  vConsoleTask(null, null);

  while((conio.inPos < conio.inLen) && (guard < CONIO_RUN_LIMIT)) {
    vConsoleTask(null, null);
    guard++;
  }
}


/* Clean console attached to CONIO through CHARDEV0, optionally with a
 * formatted and populated FAT volume, connected (banner shown) and with the
 * captured output cleared. */
static Base_t conSetup(const Base_t withFs_) {
  Base_t ok = charDevSetup(true);


  if(withFs_) {
    ok = (ok && blockDevSetup()) ? true : false;
    ok = (ok && fsPopulate()) ? true : false;
  }

  ok = (ok && OK(xConsoleInit())) ? true : false;
  conRun();
  conioClearOutput();

  return(ok);
}


/* Types a line followed by CR and returns everything the console printed. */
static const char *conCmd(const char *line_) {
  conioClearOutput();
  conioInput(line_);
  conioInput("\r");
  conRun();

  return(conOut());
}


static Base_t has(const char *hay_, const char *needle_) {
  return((__PointerIsNotNull__(hay_) && __PointerIsNotNull__(needle_) && __PointerIsNotNull__(strstr(hay_, needle_))) ? true : false);
}


static Word_t countOf(const char *hay_, const char *needle_) {
  Word_t count = 0x0u;
  const char *cursor = hay_;
  Size_t len = strlen(needle_);


  if(0x0u == len) {
    return(0x0u);
  }

  while(__PointerIsNotNull__(cursor = strstr(cursor, needle_))) {
    count++;
    cursor += len;
  }

  return(count);
}


/* Case-insensitive substring search, for names the FAT layer may upper-case. */
static Base_t hasNoCase(const char *hay_, const char *needle_) {
  Size_t i = 0x0u;
  Size_t j = 0x0u;
  Size_t hayLen = strlen(hay_);
  Size_t needleLen = strlen(needle_);
  char a = 0x0;
  char b = 0x0;


  if(needleLen > hayLen) {
    return(false);
  }

  for(i = 0x0u; i <= (hayLen - needleLen); i++) {
    for(j = 0x0u; j < needleLen; j++) {
      a = hay_[i + j];
      b = needle_[j];

      if((a >= 'a') && (a <= 'z')) {
        a = (char) (a - 'a' + 'A');
      }

      if((b >= 'a') && (b <= 'z')) {
        b = (char) (b - 'a' + 'A');
      }

      if(a != b) {
        break;
      }
    }

    if(j == needleLen) {
      return(true);
    }
  }

  return(false);
}


/* ============================================================================
 * SECTION A: DEVICE REGISTRATION (xDeviceRegisterDevice / __RegisterDevice__)
 * ============================================================================
 */
static const Byte_t shortName[0x3u] = {
  'A', 'B', 0x0u
};


/* Registers PROBE_UID_A with one argument replaced by null and checks the
 * registration was refused without side effects. */
static void regNullItem(const Byte_t item_) {
  HalfWord_t live = 0x0u;


  reset();
  probeClear();
  reg.nullItem = item_;
  live = kernelLive();
  unit_assert_not_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_equal(reg.calls, 0x1u);
  unit_assert_null(findDevice(PROBE_UID_A));
  unit_assert_equal(kernelLive(), live);
  /* A rejected registration must not block a correct one. */
  reg.nullItem = PROBE_NULL_NONE;
  unit_assert_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_not_null(findDevice(PROBE_UID_A));
}


static void sectionRegistration(void) {
  Device_t *dev = null;
  Device_t *first = null;
  HalfWord_t live = 0x0u;
  HalfWord_t uid = 0x0u;
  HalfWord_t lastOk = 0x0u;
  Word_t okCount = 0x0u;
  Size_t i = 0x0u;
  Base_t sameName = false;
  Base_t res = false;


  unit_begin("dev reg: null self-register function is rejected");
  reset();
  probeClear();
  live = kernelLive();
  unit_assert_not_ok(xDeviceRegisterDevice(null));
  unit_assert_equal(kernelLive(), live);
  unit_assert_null(findDevice(PROBE_UID_A));
  unit_end();


  unit_begin("dev reg: valid driver is registered once and found");
  unit_assert_true(setupRunningA());
  unit_assert_equal(reg.calls, 0x1u);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->uid, PROBE_UID_A);
  unit_assert_null(findDevice(PROBE_UID_UNKNOWN));
  unit_end();


  unit_begin("dev reg: error from self-register is propagated");
  reset();
  probeClear();
  reg.lie = PROBE_LIE_ERROR_NOTHING;
  live = kernelLive();
  unit_assert_not_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_equal(reg.calls, 0x1u);
  unit_assert_equal(kernelLive(), live);
  unit_assert_null(findDevice(PROBE_UID_A));
  unit_end();


  unit_begin("dev reg: duplicate UID is rejected, first device kept");
  unit_assert_true(setupRunningA());
  first = findDevice(PROBE_UID_A);
  probeSetName((Byte_t) 'Z');
  live = kernelLive();
  unit_assert_not_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_equal(kernelLive(), live);
  dev = findDevice(PROBE_UID_A);
  unit_assert_true(dev == first);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->name[0x0u], 'A');
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x1u);
  unit_end();


  unit_begin("dev reg: UID zero is rejected");
  reset();
  probeClear();
  reg.uid = 0x0u;
  live = kernelLive();
  unit_assert_not_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_equal(kernelLive(), live);
  unit_assert_not_ok(xDeviceIsAvailable(0x0u, &res));
  unit_end();


  unit_begin("dev reg: null name is rejected");
  regNullItem(PROBE_NULL_NAME);
  unit_end();


  unit_begin("dev reg: null init callback is rejected");
  regNullItem(PROBE_NULL_INIT);
  unit_end();


  unit_begin("dev reg: null config callback is rejected");
  regNullItem(PROBE_NULL_CONFIG);
  unit_end();


  unit_begin("dev reg: null read callback is rejected");
  regNullItem(PROBE_NULL_READ);
  unit_end();


  unit_begin("dev reg: null write callback is rejected");
  regNullItem(PROBE_NULL_WRITE);
  unit_end();


  unit_begin("dev reg: null simple read callback is rejected");
  regNullItem(PROBE_NULL_SIMPLE_READ);
  unit_end();


  unit_begin("dev reg: null simple write callback is rejected");
  regNullItem(PROBE_NULL_SIMPLE_WRITE);
  unit_end();


  /* probeName is exactly CONFIG_DEVICE_NAME_BYTES long with no terminator,
   * the length config.h says names "should be exactly". */
  unit_begin("dev reg: full-length name is stored byte for byte");
  unit_assert_true(setupRunningA());
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  sameName = (__PointerIsNotNull__(dev)) ? true : false;

  for(i = 0x0u; sameName && (i < CONFIG_DEVICE_NAME_BYTES); i++) {
    if(dev->name[i] != probeName[i]) {
      sameName = false;
    }
  }

  unit_assert_true(sameName);
  unit_end();


  /* config.h: CONFIG_DEVICE_NAME_BYTES "determines the maximum length of these
   * names including the null terminator", so a shorter name is valid. The name
   * buffer here is exactly three bytes long; reading past it is a bug that
   * AddressSanitizer reports. */
  unit_begin("dev reg: short name is stored without over-reading it");
  reset();
  probeClear();
  reg.nameOverride = shortName;
  unit_assert_ok(xDeviceRegisterDevice(PROBE_self_register));
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);

  if(__PointerIsNotNull__(dev)) {
    unit_assert_equal(dev->name[0x0u], 'A');
    unit_assert_equal(dev->name[0x1u], 'B');
    unit_assert_equal(dev->name[0x2u], 0x0u);
  }

  unit_end();


  unit_begin("dev reg: initial state and mode are stored");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadOnly));
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->state, DeviceStateSuspended);
  unit_assert_equal(dev->mode, DeviceModeReadOnly);
  reg.uid = PROBE_UID_B;
  reg.state = DeviceStateRunning;
  reg.mode = DeviceModeWriteOnly;
  unit_assert_ok(xDeviceRegisterDevice(PROBE_self_register));
  dev = findDevice(PROBE_UID_B);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->state, DeviceStateRunning);
  unit_assert_equal(dev->mode, DeviceModeWriteOnly);
  unit_end();


  unit_begin("dev reg: new device has zero counters, not available");
  unit_assert_true(setupRunningA());
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, 0x0u);
  unit_assert_equal(dev->bytesWritten, 0x0u);
  res = true;
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_false(res);
  unit_end();


  unit_begin("dev reg: registration calls no driver callback");
  unit_assert_true(setupRunningA());
  unit_assert_equal(probe[0x0u].initCalls, 0x0u);
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_equal(probe[0x0u].readCalls, 0x0u);
  unit_assert_equal(probe[0x0u].writeCalls, 0x0u);
  unit_assert_equal(probe[0x0u].simpleReadCalls, 0x0u);
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x0u);
  unit_end();


  /* HeliOS.h: "ReturnOK if the device was successfully registered". A
   * self-register function that reports success without registering anything
   * has not registered a device. */
  unit_begin("dev reg: OK from driver that registered nothing fails");
  reset();
  probeClear();
  reg.lie = PROBE_LIE_OK_NOTHING;
  unit_assert_not_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_null(findDevice(PROBE_UID_A));
  unit_end();


  unit_begin("dev reg: highest UID 0xFFFF works end to end");
  reset();
  probeClear();
  reg.uid = PROBE_UID_HIGHEST;
  unit_assert_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_not_null(findDevice(PROBE_UID_HIGHEST));
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_HIGHEST, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWrittenLen, 0x1u);
  unit_assert_equal(probe[0x0u].simpleWritten[0x0u], PROBE_SIMPLE_BYTE);
  unit_end();


  unit_begin("dev reg: calls are routed to the device with that UID");
  unit_assert_true(setupAB());
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, 0x11u));
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_B, 0x22u));
  unit_assert_equal(probe[0x0u].simpleWrittenLen, 0x1u);
  unit_assert_equal(probe[0x1u].simpleWrittenLen, 0x1u);
  unit_assert_equal(probe[0x0u].simpleWritten[0x0u], 0x11u);
  unit_assert_equal(probe[0x1u].simpleWritten[0x0u], 0x22u);
  unit_assert_true(probe[0x0u].lastDevice == findDevice(PROBE_UID_A));
  unit_assert_true(probe[0x1u].lastDevice == findDevice(PROBE_UID_B));
  unit_end();


  unit_begin("dev reg: driver may register two devices at once");
  reset();
  probeClear();
  reg.lie = PROBE_LIE_TWO_DEVICES;
  unit_assert_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_not_null(findDevice(PROBE_UID_A));
  unit_assert_not_null(findDevice(PROBE_UID_B));
  unit_end();


  unit_begin("dev reg: kernel memory exhaustion fails cleanly");
  reset();
  probeClear();

  for(uid = PROBE_MASS_FIRST_UID; uid < (PROBE_MASS_FIRST_UID + PROBE_MASS_LIMIT); uid++) {
    reg.uid = uid;

    if(ERROR(xDeviceRegisterDevice(PROBE_self_register))) {
      break;
    }

    lastOk = uid;
    okCount++;
  }

  /* Kernel memory is finite, so registration must eventually fail. */
  unit_assert_true(uid < (PROBE_MASS_FIRST_UID + PROBE_MASS_LIMIT));
  unit_assert_true(0x0u < okCount);
  unit_assert_null(findDevice(uid));
  live = kernelLive();
  unit_assert_not_ok(xDeviceRegisterDevice(PROBE_self_register));
  unit_assert_equal(kernelLive(), live);
  unit_assert_not_null(findDevice(PROBE_MASS_FIRST_UID));
  unit_assert_not_null(findDevice(lastOk));
  unit_assert_ok(xDeviceSimpleWrite(lastOk, PROBE_SIMPLE_BYTE));
  unit_end();
  reset();
}


/* ============================================================================
 * SECTION B: xDeviceIsAvailable()
 * ============================================================================
 */
static Byte_t *heapBytes(const Size_t size_, const Byte_t first_) {
  Byte_t *buf = null;


  if(OK(xMemAlloc((volatile Addr_t **) &buf, size_)) && __PointerIsNotNull__(buf)) {
    buf[0x0u] = first_;
  }

  return(buf);
}


/* Sends a one-byte PROBE_CFG_COMMAND to a probe device. */
static Return_t probeCommand(const HalfWord_t uid_, const Byte_t command_) {
  Byte_t *buf = heapBytes(0x1u, command_);
  Size_t size = 0x1u;
  Return_t ret = ReturnError;


  if(__PointerIsNotNull__(buf)) {
    ret = xDeviceConfigDevice(uid_, &size, (Addr_t *) buf);
    xMemFree(buf);
  }

  return(ret);
}


static void sectionAvailable(void) {
  Base_t res = false;
  HalfWord_t live = 0x0u;
  Size_t used = 0x0u;


  unit_begin("dev avail: null result pointer is rejected");
  unit_assert_true(setupRunningA());
  unit_assert_not_ok(xDeviceIsAvailable(PROBE_UID_A, null));
  unit_end();


  unit_begin("dev avail: unknown UID is rejected, result untouched");
  unit_assert_true(setupRunningA());
  res = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceIsAvailable(PROBE_UID_UNKNOWN, &res));
  unit_assert_equal(res, PROBE_SENTINEL);
  unit_end();


  unit_begin("dev avail: UID zero is rejected, result untouched");
  unit_assert_true(setupRunningA());
  res = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceIsAvailable(0x0u, &res));
  unit_assert_equal(res, PROBE_SENTINEL);
  unit_end();


  unit_begin("dev avail: query with no devices registered fails");
  reset();
  res = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_equal(res, PROBE_SENTINEL);
  unit_end();


  unit_begin("dev avail: reports the value the driver init sets");
  unit_assert_true(setupRunningA());
  probe[0x0u].initAvailable = true;
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
  res = false;
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_true(res);
  unit_end();


  unit_begin("dev avail: follows driver changes made later");
  unit_assert_true(setupRunningA());
  probe[0x0u].configMode = PROBE_CFG_COMMAND;
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_AVAILABLE));
  res = false;
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_true(res);
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_UNAVAILABLE));
  res = true;
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_false(res);
  unit_end();


  unit_begin("dev avail: is tracked per device");
  unit_assert_true(setupAB());
  probe[0x1u].configMode = PROBE_CFG_COMMAND;
  unit_assert_ok(probeCommand(PROBE_UID_B, PROBE_CMD_AVAILABLE));
  res = true;
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_false(res);
  res = false;
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_B, &res));
  unit_assert_true(res);
  unit_end();


  unit_begin("dev avail: suspended device can still be queried");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadWrite));
  res = true;
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_false(res);
  unit_end();


  unit_begin("dev avail: query calls no driver code, allocates nothing");
  unit_assert_true(setupRunningA());
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(xDeviceIsAvailable(PROBE_UID_A, &res));
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_assert_equal(probe[0x0u].initCalls + probe[0x0u].configCalls + probe[0x0u].readCalls + probe[0x0u].writeCalls + probe[0x0u].simpleReadCalls +
    probe[0x0u].simpleWriteCalls, 0x0u);
  unit_end();
}


/* ============================================================================
 * SECTION C: xDeviceInitDevice()
 * ============================================================================
 */
static void sectionInit(void) {
  Device_t *dev = null;
  HalfWord_t live = 0x0u;
  Size_t used = 0x0u;


  unit_begin("dev init: unknown UID is rejected");
  unit_assert_true(setupRunningA());
  unit_assert_not_ok(xDeviceInitDevice(PROBE_UID_UNKNOWN));
  unit_assert_equal(probe[0x0u].initCalls, 0x0u);
  unit_end();


  unit_begin("dev init: UID zero is rejected");
  unit_assert_true(setupRunningA());
  unit_assert_not_ok(xDeviceInitDevice(0x0u));
  unit_assert_equal(probe[0x0u].initCalls, 0x0u);
  unit_end();


  unit_begin("dev init: with no devices registered fails");
  reset();
  probeClear();
  unit_assert_not_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_equal(probe[0x0u].initCalls, 0x0u);
  unit_end();


  unit_begin("dev init: driver init is called once with its device");
  unit_assert_true(setupRunningA());
  dev = findDevice(PROBE_UID_A);
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_equal(probe[0x0u].initCalls, 0x1u);
  unit_assert_not_null(dev);
  unit_assert_true(probe[0x0u].lastDevice == dev);
  unit_end();


  unit_begin("dev init: driver init error is propagated");
  unit_assert_true(setupRunningA());
  probe[0x0u].initResult = ReturnError;
  probe[0x0u].initAvailable = true;
  unit_assert_not_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_equal(probe[0x0u].initCalls, 0x1u);
  unit_end();


  /* HeliOS.h: init typically sets "device to DeviceStateRunning", so it must
   * reach a driver whose device is still suspended. */
  unit_begin("dev init: reaches a suspended, read-only device");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadOnly));
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_equal(probe[0x0u].initCalls, 0x1u);
  unit_end();


  unit_begin("dev init: allocates nothing, touches no counters");
  unit_assert_true(setupRunningA());
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, 0x0u);
  unit_assert_equal(dev->bytesWritten, 0x0u);
  unit_end();


  unit_begin("dev init: only the addressed device is initialized");
  unit_assert_true(setupAB());
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_B));
  unit_assert_equal(probe[0x0u].initCalls, 0x0u);
  unit_assert_equal(probe[0x1u].initCalls, 0x1u);
  unit_end();
}


/* ============================================================================
 * SECTION D: xDeviceConfigDevice()
 * ============================================================================
 */
static void sectionConfig(void) {
  Byte_t *buf = null;
  Byte_t *guard = null;
  Byte_t stackCfg[PROBE_SMALL_BYTES];
  Size_t size = 0x0u;
  Size_t i = 0x0u;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;
  Return_t r = ReturnError;
  Device_t *dev = null;


  unit_begin("dev cfg: null config pointer is rejected");
  unit_assert_true(setupRunningA());
  live = kernelLive();
  size = PROBE_SMALL_BYTES;
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_A, &size, null));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_equal(size, PROBE_SMALL_BYTES);
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("dev cfg: zero size is rejected, buffer untouched");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = 0x0u;
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_true(isPattern(buf, PROBE_SMALL_BYTES, PROBE_SEED_A));
  unit_end();


  unit_begin("dev cfg: unknown UID is rejected, buffer untouched");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  live = kernelLive();
  size = PROBE_SMALL_BYTES;
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_UNKNOWN, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_equal(size, PROBE_SMALL_BYTES);
  unit_assert_true(isPattern(buf, PROBE_SMALL_BYTES, PROBE_SEED_A));
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("dev cfg: UID zero is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_not_ok(xDeviceConfigDevice(0x0u, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_true(isPattern(buf, PROBE_SMALL_BYTES, PROBE_SEED_A));
  unit_end();


  unit_begin("dev cfg: with no devices registered fails");
  reset();
  probeClear();
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_end();


  unit_begin("dev cfg: null size pointer is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  live = kernelLive();
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_A, null, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_true(isPattern(buf, PROBE_SMALL_BYTES, PROBE_SEED_A));
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("dev cfg: driver receives the exact bytes and size");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x1u);
  unit_assert_equal(probe[0x0u].lastConfigSize, PROBE_PAYLOAD_BYTES);
  unit_assert_true(isPattern(probe[0x0u].lastConfig, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  unit_assert_true(probe[0x0u].lastDevice == findDevice(PROBE_UID_A));
  unit_end();


  unit_begin("dev cfg: driver's answer is copied back to the caller");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_assert_true(isInvertedPattern(buf, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  unit_end();


  unit_begin("dev cfg: one-byte configuration round trips");
  unit_assert_true(setupRunningA());
  buf = heapPattern(0x1u, PROBE_SEED_C);
  size = 0x1u;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(size, 0x1u);
  unit_assert_true(isInvertedPattern(buf, 0x1u, PROBE_SEED_C));
  unit_end();


  unit_begin("dev cfg: smaller size reported by driver is returned");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  size = PROBE_PAYLOAD_BYTES;
  probe[0x0u].configSizeOut = PROBE_PARTIAL_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(size, PROBE_PARTIAL_BYTES);
  unit_assert_true(isInvertedPattern(buf, PROBE_PARTIAL_BYTES, PROBE_SEED_A));
  unit_end();


  /* The kernel copies the driver's answer back into the caller's buffer. If the
   * driver reports a size larger than the caller's buffer, that copy must not
   * run past the end of it: here into the heap block allocated right after. */
  unit_begin("dev cfg: enlarged driver size must not overrun caller");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  guard = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_B);
  unit_assert_not_null(guard);
  size = PROBE_SMALL_BYTES;
  probe[0x0u].configSizeOut = PROBE_SMALL_BYTES + PROBE_PAYLOAD_BYTES + PROBE_PAYLOAD_BYTES;
  r = xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_assert_true(isPattern(guard, PROBE_PAYLOAD_BYTES, PROBE_SEED_B));
  unit_assert_true(ERROR(r) || (size <= PROBE_SMALL_BYTES));
  unit_end();
  reset();


  unit_begin("dev cfg: driver error is propagated, buffer unchanged");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  probe[0x0u].configResult = ReturnError;
  live = kernelLive();
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x1u);
  unit_assert_true(isPattern(buf, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("dev cfg: successful call leaks no memory");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  live = kernelLive();
  used = heapUsed();
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  /* HeliOS.h: "devices can be placed in suspended state via
   * xDeviceConfigDevice()", so configuration must still reach a suspended
   * device or it could never be resumed. */
  unit_begin("dev cfg: reaches a suspended device");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadWrite));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x1u);
  unit_end();


  unit_begin("dev cfg: reaches read-only and write-only devices");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeReadOnly));
  reg.uid = PROBE_UID_B;
  reg.mode = DeviceModeWriteOnly;
  unit_assert_ok(xDeviceRegisterDevice(PROBE_self_register));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_B, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x1u);
  unit_assert_equal(probe[0x1u].configCalls, 0x1u);
  unit_end();


  unit_begin("dev cfg: driver can resume a suspended device");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadWrite));
  probe[0x0u].configMode = PROBE_CFG_COMMAND;
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_RESUME));
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->state, DeviceStateRunning);
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x1u);
  unit_end();


  unit_begin("dev cfg: size beyond all kernel memory is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  live = kernelLive();
  size = (Size_t) CONFIG_MEMORY_REGION_SIZE + 0x1u;
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_equal(kernelLive(), live);
  unit_assert_true(isPattern(buf, PROBE_SMALL_BYTES, PROBE_SEED_A));
  unit_end();


  /* The kernel copies the caller's configuration into a buffer of its own, so
   * the caller's buffer may live anywhere: a stack buffer must work exactly
   * like a heap one, in both directions, and leave no kernel memory behind. */
  unit_begin("dev cfg: config buffer on the stack is accepted");
  unit_assert_true(setupRunningA());

  for(i = 0x0u; i < sizeof(stackCfg); i++) {
    stackCfg[i] = pat(i, PROBE_SEED_A);
  }

  size = sizeof(stackCfg);
  live = kernelLive();
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) stackCfg));
  unit_assert_equal(probe[0x0u].configCalls, 0x1u);
  unit_assert_equal(probe[0x0u].lastConfigSize, sizeof(stackCfg));
  unit_assert_true(isPattern(probe[0x0u].lastConfig, sizeof(stackCfg), PROBE_SEED_A));
  unit_assert_equal(size, sizeof(stackCfg));
  unit_assert_true(isInvertedPattern(stackCfg, sizeof(stackCfg), PROBE_SEED_A));
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("dev cfg: only the addressed device is configured");
  unit_assert_true(setupAB());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceConfigDevice(PROBE_UID_B, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].configCalls, 0x0u);
  unit_assert_equal(probe[0x1u].configCalls, 0x1u);
  unit_assert_true(probe[0x1u].lastDevice == findDevice(PROBE_UID_B));
  unit_end();
}


/* ============================================================================
 * SECTION E: xDeviceWrite()
 * ============================================================================
 */
static void writeRejected(const HalfWord_t uid_, Size_t *size_, Addr_t *data_) {
  HalfWord_t live = kernelLive();
  Size_t used = heapUsed();
  Device_t *dev = findDevice(PROBE_UID_A);


  unit_assert_not_ok(xDeviceWrite(uid_, size_, data_));
  unit_assert_equal(probe[0x0u].writeCalls, 0x0u);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);

  if(__PointerIsNotNull__(dev)) {
    unit_assert_equal(dev->bytesWritten, 0x0u);
  }
}


static void sectionWrite(void) {
  Byte_t *buf = null;
  Byte_t stackBuf[PROBE_SMALL_BYTES];
  Size_t size = 0x0u;
  Size_t i = 0x0u;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;
  Device_t *dev = null;


  unit_begin("dev write: null size pointer is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  writeRejected(PROBE_UID_A, null, (Addr_t *) buf);
  unit_end();


  unit_begin("dev write: null data pointer is rejected");
  unit_assert_true(setupRunningA());
  size = PROBE_SMALL_BYTES;
  writeRejected(PROBE_UID_A, &size, null);
  unit_assert_equal(size, PROBE_SMALL_BYTES);
  unit_end();


  unit_begin("dev write: zero size is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = 0x0u;
  writeRejected(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_assert_equal(size, 0x0u);
  unit_end();


  unit_begin("dev write: unknown UID is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  writeRejected(PROBE_UID_UNKNOWN, &size, (Addr_t *) buf);
  unit_assert_equal(size, PROBE_SMALL_BYTES);
  unit_end();


  unit_begin("dev write: UID zero is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  writeRejected(0x0u, &size, (Addr_t *) buf);
  unit_end();


  unit_begin("dev write: with no devices registered fails");
  reset();
  probeClear();
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  writeRejected(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_end();


  unit_begin("dev write: driver receives the exact bytes and size");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].writeCalls, 0x1u);
  unit_assert_equal(probe[0x0u].lastWriteSize, PROBE_PAYLOAD_BYTES);
  unit_assert_equal(probe[0x0u].writtenLen, PROBE_PAYLOAD_BYTES);
  unit_assert_true(isPattern(probe[0x0u].written, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, PROBE_PAYLOAD_BYTES);
  unit_end();


  /* HeliOS.h data flow: "Data is copied from user heap to kernel memory" and
   * "Driver's write callback is invoked with kernel memory". */
  unit_begin("dev write: driver gets a kernel copy, caller buffer safe");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  probe[0x0u].writeClobber = true;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_true(probe[0x0u].lastWritePtr != (Addr_t *) buf);
  unit_assert_true(isPattern(buf, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  unit_end();


  unit_begin("dev write: successful write leaks no memory");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  live = kernelLive();
  used = heapUsed();
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  unit_begin("dev write: partial write size from driver is reported");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  probe[0x0u].writeSizeOut = PROBE_PARTIAL_BYTES;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(size, PROBE_PARTIAL_BYTES);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, PROBE_PARTIAL_BYTES);
  unit_end();


  unit_begin("dev write: driver error propagated, nothing counted");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  probe[0x0u].writeResult = ReturnError;
  live = kernelLive();
  used = heapUsed();
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].writeCalls, 0x1u);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, 0x0u);
  unit_end();


  unit_begin("dev write: read-only device is rejected");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeReadOnly));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  writeRejected(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_end();


  unit_begin("dev write: suspended device is rejected");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadWrite));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  writeRejected(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_end();


  unit_begin("dev write: out-of-range mode value is rejected");
  unit_assert_true(setupA(DeviceStateRunning, (DeviceMode_t) PROBE_BAD_MODE));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  writeRejected(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_end();


  unit_begin("dev write: out-of-range state value is rejected");
  unit_assert_true(setupA((DeviceState_t) PROBE_BAD_STATE, DeviceModeReadWrite));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  writeRejected(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_end();


  unit_begin("dev write: write-only device accepts writes");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeWriteOnly));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_true(isPattern(probe[0x0u].written, PROBE_SMALL_BYTES, PROBE_SEED_A));
  unit_end();


  unit_begin("dev write: size beyond all kernel memory is rejected");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = (Size_t) CONFIG_MEMORY_REGION_SIZE + 0x1u;
  writeRejected(PROBE_UID_A, &size, (Addr_t *) buf);
  unit_end();


  /* The kernel copies the caller's data into a buffer of its own, so the
   * caller's buffer may live anywhere: the device must receive exactly the
   * bytes of a stack buffer, and no kernel memory may be left behind. */
  unit_begin("dev write: data buffer on the stack is accepted");
  unit_assert_true(setupRunningA());

  for(i = 0x0u; i < sizeof(stackBuf); i++) {
    stackBuf[i] = pat(i, PROBE_SEED_B);
  }

  size = sizeof(stackBuf);
  live = kernelLive();
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) stackBuf));
  unit_assert_equal(size, sizeof(stackBuf));
  unit_assert_equal(probe[0x0u].writeCalls, 0x1u);
  unit_assert_equal(probe[0x0u].writtenLen, sizeof(stackBuf));
  unit_assert_true(isPattern(probe[0x0u].written, sizeof(stackBuf), PROBE_SEED_B));
  unit_assert_true(isPattern(stackBuf, sizeof(stackBuf), PROBE_SEED_B));
  unit_assert_equal(kernelLive(), live);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);

  if(__PointerIsNotNull__(dev)) {
    unit_assert_equal(dev->bytesWritten, sizeof(stackBuf));
  }

  unit_end();


  unit_begin("dev write: bytesWritten accumulates across calls");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, PROBE_PAYLOAD_BYTES + PROBE_SMALL_BYTES + 0x1u);
  unit_assert_equal(probe[0x0u].writtenLen, PROBE_PAYLOAD_BYTES + PROBE_SMALL_BYTES);
  unit_assert_true(isPattern(&probe[0x0u].written[PROBE_PAYLOAD_BYTES], PROBE_SMALL_BYTES, PROBE_SEED_A));
  unit_end();


  unit_begin("dev write: large 4000-byte write arrives intact");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_LARGE_BYTES, PROBE_SEED_C);
  unit_assert_not_null(buf);
  size = PROBE_LARGE_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].writtenLen, PROBE_LARGE_BYTES);
  unit_assert_true(isPattern(probe[0x0u].written, PROBE_LARGE_BYTES, PROBE_SEED_C));
  unit_end();


  unit_begin("dev write: one-byte write arrives intact");
  unit_assert_true(setupRunningA());
  buf = heapPattern(0x1u, PROBE_SEED_C);
  size = 0x1u;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].writtenLen, 0x1u);
  unit_assert_equal(probe[0x0u].written[0x0u], PROBE_SEED_C);
  unit_end();


  unit_begin("dev write: only the addressed device is written");
  unit_assert_true(setupAB());
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_B, &size, (Addr_t *) buf));
  unit_assert_equal(probe[0x0u].writeCalls, 0x0u);
  unit_assert_equal(probe[0x1u].writtenLen, PROBE_SMALL_BYTES);
  unit_end();
}


/* ============================================================================
 * SECTION F: xDeviceSimpleWrite()
 * ============================================================================
 */
static void sectionSimpleWrite(void) {
  Device_t *dev = null;
  HalfWord_t live = 0x0u;
  Size_t used = 0x0u;
  Size_t i = 0x0u;
  Base_t inOrder = true;
  Base_t allOk = true;


  unit_begin("dev swrite: unknown UID is rejected");
  unit_assert_true(setupRunningA());
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_UNKNOWN, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x0u);
  unit_end();


  unit_begin("dev swrite: UID zero is rejected");
  unit_assert_true(setupRunningA());
  unit_assert_not_ok(xDeviceSimpleWrite(0x0u, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x0u);
  unit_end();


  unit_begin("dev swrite: with no devices registered fails");
  reset();
  probeClear();
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x0u);
  unit_end();


  unit_begin("dev swrite: byte is delivered and counted");
  unit_assert_true(setupRunningA());
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x1u);
  unit_assert_equal(probe[0x0u].simpleWrittenLen, 0x1u);
  unit_assert_equal(probe[0x0u].simpleWritten[0x0u], PROBE_SIMPLE_BYTE);
  unit_assert_equal(probe[0x0u].writeCalls, 0x0u);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, 0x1u);
  unit_end();


  unit_begin("dev swrite: all 256 byte values arrive in order");
  unit_assert_true(setupRunningA());

  for(i = 0x0u; i < PROBE_BYTE_VALUES; i++) {
    if(ERROR(xDeviceSimpleWrite(PROBE_UID_A, (Byte_t) i))) {
      allOk = false;
    }
  }

  for(i = 0x0u; i < PROBE_BYTE_VALUES; i++) {
    if(probe[0x0u].simpleWritten[i] != (Byte_t) i) {
      inOrder = false;
    }
  }

  unit_assert_true(allOk);
  unit_assert_true(inOrder);
  unit_assert_equal(probe[0x0u].simpleWrittenLen, PROBE_BYTE_VALUES);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, PROBE_BYTE_VALUES);
  unit_end();


  unit_begin("dev swrite: read-only device is rejected");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeReadOnly));
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x0u);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, 0x0u);
  unit_end();


  unit_begin("dev swrite: suspended device is rejected");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadWrite));
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x0u);
  unit_end();


  unit_begin("dev swrite: write-only device accepts the byte");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeWriteOnly));
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWritten[0x0u], PROBE_SIMPLE_BYTE);
  unit_end();


  unit_begin("dev swrite: driver error propagated, nothing counted");
  unit_assert_true(setupRunningA());
  probe[0x0u].simpleWriteResult = ReturnError;
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(probe[0x0u].simpleWriteCalls, 0x1u);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, 0x0u);
  unit_end();


  unit_begin("dev swrite: allocates no memory");
  unit_assert_true(setupRunningA());
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();
}


/* ============================================================================
 * SECTION G: xDeviceSimpleRead()
 * ============================================================================
 */
static void sectionSimpleRead(void) {
  Device_t *dev = null;
  Byte_t out = 0x0u;
  HalfWord_t live = 0x0u;
  Size_t used = 0x0u;
  Size_t i = 0x0u;
  Base_t allOk = true;


  unit_begin("dev sread: null data pointer is rejected");
  unit_assert_true(setupRunningA());
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_A, null));
  unit_assert_equal(probe[0x0u].simpleReadCalls, 0x0u);
  unit_end();


  unit_begin("dev sread: unknown UID rejected, output untouched");
  unit_assert_true(setupRunningA());
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_UNKNOWN, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_assert_equal(probe[0x0u].simpleReadCalls, 0x0u);
  unit_end();


  unit_begin("dev sread: UID zero rejected, output untouched");
  unit_assert_true(setupRunningA());
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(0x0u, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_end();


  unit_begin("dev sread: with no devices registered fails");
  reset();
  probeClear();
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_end();


  unit_begin("dev sread: byte is returned and counted");
  unit_assert_true(setupRunningA());
  out = 0x0u;
  unit_assert_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(out, PROBE_SIMPLE_BYTE);
  unit_assert_equal(probe[0x0u].simpleReadCalls, 0x1u);
  unit_assert_equal(probe[0x0u].readCalls, 0x0u);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, 0x1u);
  unit_end();


  unit_begin("dev sread: every byte value is returned exactly");
  unit_assert_true(setupRunningA());

  for(i = 0x0u; i < PROBE_BYTE_VALUES; i++) {
    probe[0x0u].simpleReadByte = (Byte_t) i;
    out = (Byte_t) ~i;

    if(ERROR(xDeviceSimpleRead(PROBE_UID_A, &out)) || (out != (Byte_t) i)) {
      allOk = false;
    }
  }

  unit_assert_true(allOk);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, PROBE_BYTE_VALUES);
  unit_end();


  unit_begin("dev sread: write-only device rejected, output untouched");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeWriteOnly));
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_assert_equal(probe[0x0u].simpleReadCalls, 0x0u);
  unit_end();


  unit_begin("dev sread: suspended device rejected, output untouched");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadWrite));
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_assert_equal(probe[0x0u].simpleReadCalls, 0x0u);
  unit_end();


  unit_begin("dev sread: read-only device returns the byte");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeReadOnly));
  unit_assert_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(out, PROBE_SIMPLE_BYTE);
  unit_end();


  unit_begin("dev sread: driver error propagated, output untouched");
  unit_assert_true(setupRunningA());
  probe[0x0u].simpleReadResult = ReturnError;
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_assert_equal(probe[0x0u].simpleReadCalls, 0x1u);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, 0x0u);
  unit_end();


  unit_begin("dev sread: allocates no memory");
  unit_assert_true(setupRunningA());
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();
}


/* ============================================================================
 * SECTION H: xDeviceRead()
 * ============================================================================
 */
#define HOG_SLOTS 0x400u
static Addr_t *hog[HOG_SLOTS];


/* Allocates heap memory until even a small allocation fails. */
static void heapExhaust(void) {
  Size_t n = 0x0u;
  Size_t chunk = 0x400u;


  memset(hog, 0x0, sizeof(hog));

  while((0x0u < chunk) && (n < HOG_SLOTS)) {
    if(OK(xMemAlloc((volatile Addr_t **) &hog[n], chunk)) && __PointerIsNotNull__(hog[n])) {
      n++;
    } else {
      hog[n] = null;
      chunk >>= 0x1u;
    }
  }
}


static void heapRelease(void) {
  Size_t n = 0x0u;


  for(n = 0x0u; n < HOG_SLOTS; n++) {
    if(__PointerIsNotNull__(hog[n])) {
      xMemFree(hog[n]);
      hog[n] = null;
    }
  }
}


static void readRejected(const HalfWord_t uid_, Size_t *size_, Addr_t **data_) {
  HalfWord_t live = kernelLive();
  Size_t used = heapUsed();
  Device_t *dev = findDevice(PROBE_UID_A);


  unit_assert_not_ok(xDeviceRead(uid_, size_, data_));
  unit_assert_equal(probe[0x0u].readCalls, 0x0u);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);

  if(__PointerIsNotNull__(data_)) {
    unit_assert_null(*data_);
  }

  if(__PointerIsNotNull__(dev)) {
    unit_assert_equal(dev->bytesRead, 0x0u);
  }
}


static void sectionRead(void) {
  Byte_t out = 0x0u;
  Byte_t *data = null;
  Byte_t *second = null;
  Size_t size = 0x0u;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;
  Device_t *dev = null;
  Return_t r = ReturnError;


  unit_begin("dev read: null size pointer is rejected");
  unit_assert_true(setupRunningA());
  data = null;
  readRejected(PROBE_UID_A, null, (Addr_t **) &data);
  unit_end();


  unit_begin("dev read: null data pointer is rejected");
  unit_assert_true(setupRunningA());
  size = PROBE_PAYLOAD_BYTES;
  readRejected(PROBE_UID_A, &size, null);
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_end();


  unit_begin("dev read: unknown UID rejected, outputs untouched");
  unit_assert_true(setupRunningA());
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  readRejected(PROBE_UID_UNKNOWN, &size, (Addr_t **) &data);
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_end();


  unit_begin("dev read: UID zero is rejected");
  unit_assert_true(setupRunningA());
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  readRejected(0x0u, &size, (Addr_t **) &data);
  unit_end();


  unit_begin("dev read: with no devices registered fails");
  reset();
  probeClear();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  readRejected(PROBE_UID_A, &size, (Addr_t **) &data);
  unit_end();


  unit_begin("dev read: returns the driver's bytes in a heap buffer");
  unit_assert_true(setupRunningA());
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(probe[0x0u].readCalls, 0x1u);
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_assert_not_null(data);
  unit_assert_true(isPattern(data, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  /* HeliOS.h: the caller "MUST free this buffer with xMemFree()". */
  unit_assert_ok(xMemFree(data));
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, PROBE_PAYLOAD_BYTES);
  unit_end();


  unit_begin("dev read: kernel buffer released, heap back after free");
  unit_assert_true(setupRunningA());
  live = kernelLive();
  used = heapUsed();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(kernelLive(), live);
  unit_assert_ok(xMemFree(data));
  unit_assert_equal(heapUsed(), used);
  unit_end();


  unit_begin("dev read: bytesRead accumulates across calls");
  unit_assert_true(setupRunningA());
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  xMemFree(data);
  probe[0x0u].readSize = PROBE_SMALL_BYTES;
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  xMemFree(data);
  unit_assert_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, PROBE_PAYLOAD_BYTES + PROBE_SMALL_BYTES + 0x1u);
  unit_end();


  /* HeliOS.h: size_ is "Set to 0 if no data available" and the call returns
   * "ReturnOK if data was read successfully (size may be 0)". */
  unit_begin("dev read: no data available is OK with size 0");
  unit_assert_true(setupRunningA());
  probe[0x0u].readMode = PROBE_READ_EMPTY;
  live = kernelLive();
  used = heapUsed();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x0u);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  /* A driver that hands back a kernel buffer but reports zero bytes: whatever
   * the kernel returns, the kernel buffer must not be lost. */
  unit_begin("dev read: zero-size kernel buffer from driver not leaked");
  unit_assert_true(setupRunningA());
  probe[0x0u].readMode = PROBE_READ_ZERO_ALLOC;
  live = kernelLive();
  used = heapUsed();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  r = xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data);
  unit_assert_equal(kernelLive(), live);

  if(OK(r) && __PointerIsNotNull__(data)) {
    xMemFree(data);
  }

  unit_assert_equal(heapUsed(), used);
  unit_end();


  /* A driver that returns memory the kernel did not allocate is broken; the
   * kernel must refuse it without handing the caller a leaked heap copy. */
  unit_begin("dev read: non-kernel driver buffer is refused, no leak");
  unit_assert_true(setupRunningA());
  probe[0x0u].readMode = PROBE_READ_STATIC;
  used = heapUsed();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_equal(heapUsed(), used);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, 0x0u);
  unit_end();


  unit_begin("dev read: driver size without buffer is refused");
  unit_assert_true(setupRunningA());
  probe[0x0u].readMode = PROBE_READ_NULL;
  used = heapUsed();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  unit_begin("dev read: driver error propagated, outputs untouched");
  unit_assert_true(setupRunningA());
  probe[0x0u].readResult = ReturnError;
  live = kernelLive();
  used = heapUsed();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(probe[0x0u].readCalls, 0x1u);
  unit_assert_null(data);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, 0x0u);
  unit_end();


  unit_begin("dev read: write-only device is rejected");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeWriteOnly));
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  readRejected(PROBE_UID_A, &size, (Addr_t **) &data);
  unit_end();


  unit_begin("dev read: suspended device is rejected");
  unit_assert_true(setupA(DeviceStateSuspended, DeviceModeReadWrite));
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  readRejected(PROBE_UID_A, &size, (Addr_t **) &data);
  unit_end();


  unit_begin("dev read: out-of-range mode value is rejected");
  unit_assert_true(setupA(DeviceStateRunning, (DeviceMode_t) PROBE_BAD_MODE));
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  readRejected(PROBE_UID_A, &size, (Addr_t **) &data);
  unit_end();


  unit_begin("dev read: read-only device returns data");
  unit_assert_true(setupA(DeviceStateRunning, DeviceModeReadOnly));
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_true(isPattern(data, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  xMemFree(data);
  unit_end();


  unit_begin("dev read: heap exhaustion fails cleanly");
  unit_assert_true(setupRunningA());
  live = kernelLive();
  heapExhaust();
  used = heapUsed();
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(probe[0x0u].readCalls, 0x1u);
  unit_assert_null(data);
  unit_assert_equal(heapUsed(), used);
  heapRelease();
  /* kernelLive() needs heap memory, so check the kernel once it is back. */
  unit_assert_equal(kernelLive(), live);
  dev = findDevice(PROBE_UID_A);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesRead, 0x0u);
  unit_end();


  unit_begin("dev read: large 4000-byte read arrives intact");
  unit_assert_true(setupRunningA());
  probe[0x0u].readSize = PROBE_LARGE_BYTES;
  probe[0x0u].readSeed = PROBE_SEED_C;
  data = null;
  size = PROBE_LARGE_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(size, PROBE_LARGE_BYTES);
  unit_assert_true(isPattern(data, PROBE_LARGE_BYTES, PROBE_SEED_C));
  xMemFree(data);
  unit_end();


  unit_begin("dev read: successive reads return independent buffers");
  unit_assert_true(setupRunningA());
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  probe[0x0u].readSeed = PROBE_SEED_C;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &second));
  unit_assert_true(data != second);
  unit_assert_true(isPattern(data, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  unit_assert_true(isPattern(second, PROBE_PAYLOAD_BYTES, PROBE_SEED_C));
  xMemFree(data);
  xMemFree(second);
  unit_end();


  unit_begin("dev read: only the addressed device is read");
  unit_assert_true(setupAB());
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(PROBE_UID_B, &size, (Addr_t **) &data));
  unit_assert_equal(probe[0x0u].readCalls, 0x0u);
  unit_assert_equal(probe[0x1u].readCalls, 0x1u);
  unit_assert_true(isPattern(data, PROBE_PAYLOAD_BYTES, PROBE_SEED_B));
  xMemFree(data);
  unit_end();
}


/* ============================================================================
 * SECTION I: STATE AND MODE CHANGED BY THE DRIVER
 * ============================================================================
 */
static Word_t probeIoCalls(const ProbeSlot_t *p_) {
  return(p_->readCalls + p_->writeCalls + p_->simpleReadCalls + p_->simpleWriteCalls);
}


static void sectionStateMode(void) {
  Byte_t *buf = null;
  Byte_t *data = null;
  Byte_t out = 0x0u;
  Size_t size = 0x0u;


  unit_begin("dev state: driver suspend blocks all four I/O calls");
  unit_assert_true(setupRunningA());
  probe[0x0u].configMode = PROBE_CFG_COMMAND;
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_SUSPEND));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_not_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  size = PROBE_SMALL_BYTES;
  unit_assert_not_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(probeIoCalls(&probe[0x0u]), 0x0u);
  unit_end();


  unit_begin("dev state: driver resume re-enables all four I/O calls");
  unit_assert_true(setupRunningA());
  probe[0x0u].configMode = PROBE_CFG_COMMAND;
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_SUSPEND));
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_RESUME));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  size = PROBE_SMALL_BYTES;
  data = null;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  xMemFree(data);
  unit_assert_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  unit_assert_equal(probeIoCalls(&probe[0x0u]), 0x4u);
  unit_end();


  unit_begin("dev mode: driver switch to read-only blocks writes only");
  unit_assert_true(setupRunningA());
  probe[0x0u].configMode = PROBE_CFG_COMMAND;
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_READ_ONLY));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_not_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_not_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  size = PROBE_SMALL_BYTES;
  data = null;
  unit_assert_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  xMemFree(data);
  unit_assert_equal(probe[0x0u].writeCalls + probe[0x0u].simpleWriteCalls, 0x0u);
  unit_end();


  unit_begin("dev mode: driver switch to write-only blocks reads only");
  unit_assert_true(setupRunningA());
  probe[0x0u].configMode = PROBE_CFG_COMMAND;
  unit_assert_ok(probeCommand(PROBE_UID_A, PROBE_CMD_WRITE_ONLY));
  buf = heapPattern(PROBE_SMALL_BYTES, PROBE_SEED_A);
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_ok(xDeviceSimpleWrite(PROBE_UID_A, PROBE_SIMPLE_BYTE));
  unit_assert_not_ok(xDeviceSimpleRead(PROBE_UID_A, &out));
  size = PROBE_SMALL_BYTES;
  data = null;
  unit_assert_not_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(probe[0x0u].readCalls + probe[0x0u].simpleReadCalls, 0x0u);
  unit_end();
}


/* ============================================================================
 * SECTION J: CHARDEV0 (drivers/char) THROUGH THE DEVICE SYSCALLS
 * ============================================================================
 */
#define CHAR_TEXT "HELLO"
#define CHAR_TEXT_BYTES 0x5u
#define CHAR_STALE_COUNT 0x14u /* 20 */
#define CHAR_INPUT "abc"
#define CHAR_INPUT_BYTES 0x3u


/* Sends CHAR_CMD_SET_PARAMS with the given byte count to CHARDEV0. */
static Return_t charSetParams(const HalfWord_t count_) {
  CharDeviceCommand_t *cmd = null;
  Size_t size = sizeof(CharDeviceCommand_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cmd, sizeof(CharDeviceCommand_t))) && __PointerIsNotNull__(cmd)) {
    cmd->command = CHAR_CMD_SET_PARAMS;
    cmd->byteCount = count_;
    cmd->transferMode = CHAR_IO_MODE_BLOCKING;
    ret = xDeviceConfigDevice(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) cmd);
    xMemFree(cmd);
  }

  return(ret);
}


/* Reads CHARDEV0's CHAR_CMD_GET_INFO answer into info_. */
static Return_t charGetInfo(CharDeviceInfo_t *info_) {
  CharDeviceInfo_t *info = null;
  Size_t size = sizeof(CharDeviceInfo_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &info, sizeof(CharDeviceInfo_t))) && __PointerIsNotNull__(info)) {
    info->command = CHAR_CMD_GET_INFO;
    ret = xDeviceConfigDevice(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) info);
    memcpy(info_, info, sizeof(CharDeviceInfo_t));
    xMemFree(info);
  }

  return(ret);
}


static Return_t charConfigure(const Byte_t protocol_, const Byte_t lineMode_, const Word_t baud_, const Size_t size_) {
  CharDeviceConfig_t *cfg = null;
  Size_t size = size_;
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(CharDeviceConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = CHAR_CMD_CONFIG;
    cfg->ioDriverUID = CONIO_UID;
    cfg->protocol = protocol_;
    cfg->lineMode = lineMode_;
    cfg->baudRate = baud_;
    cfg->rxBufferSize = 0x0u;
    cfg->txBufferSize = 0x0u;
    ret = xDeviceConfigDevice(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) cfg);
    xMemFree(cfg);
  }

  return(ret);
}


static void sectionCharDevice(void) {
  Byte_t *buf = null;
  Byte_t *data = null;
  Byte_t out = 0x0u;
  Size_t size = 0x0u;
  HalfWord_t live = 0x0u;
  Size_t used = 0x0u;
  CharDeviceInfo_t info;


  memset(&info, 0x0, sizeof(info));


  /* HeliOS.h xDeviceWrite(): size_ "On input: number of bytes to write". */
  unit_begin("char: xDeviceWrite sends exactly size bytes");
  unit_assert_true(charDevSetup(true));
  buf = heapBytes(CHAR_TEXT_BYTES, 0x0u);
  unit_assert_not_null(buf);
  memcpy(buf, CHAR_TEXT, CHAR_TEXT_BYTES);
  size = CHAR_TEXT_BYTES;
  unit_assert_ok(xDeviceWrite(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) buf));
  unit_assert_equal(conio.outLen, CHAR_TEXT_BYTES);
  unit_assert_equal(memcmp(conio.out, CHAR_TEXT, CHAR_TEXT_BYTES), 0x0);
  unit_end();


  unit_begin("char: xDeviceWrite ignores an earlier byte count");
  unit_assert_true(charDevSetup(true));
  unit_assert_ok(charSetParams(CHAR_STALE_COUNT));
  buf = heapBytes(CHAR_TEXT_BYTES, 0x0u);
  unit_assert_not_null(buf);
  memcpy(buf, CHAR_TEXT, CHAR_TEXT_BYTES);
  size = CHAR_TEXT_BYTES;
  unit_assert_ok(xDeviceWrite(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) buf));
  /* Anything beyond CHAR_TEXT_BYTES was read past the caller's data. */
  unit_assert_equal(conio.outLen, CHAR_TEXT_BYTES);
  unit_assert_equal(memcmp(conio.out, CHAR_TEXT, CHAR_TEXT_BYTES), 0x0);
  unit_end();


  unit_begin("char: xDeviceSimpleWrite sends exactly one byte");
  unit_assert_true(charDevSetup(true));
  unit_assert_ok(xDeviceSimpleWrite(CONFIG_CHAR_DEVICE_UID, (Byte_t) 'Z'));
  unit_assert_equal(conio.outLen, 0x1u);
  unit_assert_equal(conio.out[0x0u], 'Z');
  unit_end();


  unit_begin("char: xDeviceSimpleRead returns the next input byte");
  unit_assert_true(charDevSetup(true));
  conioInput(CHAR_INPUT);
  unit_assert_ok(xDeviceSimpleRead(CONFIG_CHAR_DEVICE_UID, &out));
  unit_assert_equal(out, 'a');
  unit_assert_ok(xDeviceSimpleRead(CONFIG_CHAR_DEVICE_UID, &out));
  unit_assert_equal(out, 'b');
  unit_assert_equal(conio.inPos, 0x2u);
  unit_end();


  unit_begin("char: xDeviceSimpleRead with no input fails cleanly");
  unit_assert_true(charDevSetup(true));
  live = kernelLive();
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(CONFIG_CHAR_DEVICE_UID, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_assert_equal(kernelLive(), live);
  unit_end();


  /* HeliOS.h xDeviceRead(): size_ "receives the number of bytes read". With
   * input waiting, a read must return it rather than fail. */
  unit_begin("char: xDeviceRead returns waiting input");
  unit_assert_true(charDevSetup(true));
  conioInput(CHAR_INPUT);
  data = null;
  size = CHAR_INPUT_BYTES;
  unit_assert_ok(xDeviceRead(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_true((0x0u < size) && (size <= CHAR_INPUT_BYTES));
  unit_assert_not_null(data);

  if(__PointerIsNotNull__(data)) {
    unit_assert_equal(memcmp(data, CHAR_INPUT, size), 0x0);
    xMemFree(data);
  }

  unit_end();


  unit_begin("char: SET_PARAMS count is honoured by xDeviceRead");
  unit_assert_true(charDevSetup(true));
  conioInput(CHAR_INPUT);
  unit_assert_ok(charSetParams(0x2u));
  live = kernelLive();
  used = heapUsed();
  data = null;
  size = 0x2u;
  unit_assert_ok(xDeviceRead(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x2u);
  unit_assert_not_null(data);

  if(__PointerIsNotNull__(data)) {
    unit_assert_equal(data[0x0u], 'a');
    unit_assert_equal(data[0x1u], 'b');
    xMemFree(data);
  }

  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  unit_begin("char: unknown config command is rejected");
  unit_assert_true(charDevSetup(true));
  buf = heapBytes(sizeof(CharDeviceCommand_t), 0x7Eu);
  size = sizeof(CharDeviceCommand_t);
  unit_assert_not_ok(xDeviceConfigDevice(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) buf));
  unit_end();


  unit_begin("char: truncated CHAR_CMD_CONFIG is rejected");
  unit_assert_true(charDevSetup(true));
  unit_assert_not_ok(charConfigure(CHAR_PROTOCOL_RAW, CHAR_LINE_RAW, 9600u, sizeof(CharDeviceConfig_t) - 0x1u));
  unit_assert_ok(charGetInfo(&info));
  unit_assert_equal(info.baudRate, 115200u);
  unit_assert_ok(xDeviceSimpleWrite(CONFIG_CHAR_DEVICE_UID, (Byte_t) 'k'));
  unit_assert_equal(conio.outLen, 0x1u);
  unit_end();


  unit_begin("char: GET_INFO reports the active configuration");
  unit_assert_true(charDevSetup(true));
  conioInput(CHAR_INPUT);
  unit_assert_ok(charGetInfo(&info));
  unit_assert_equal(info.protocol, CHAR_PROTOCOL_RAW);
  unit_assert_equal(info.lineMode, CHAR_LINE_RAW);
  unit_assert_equal(info.baudRate, 115200u);
  unit_assert_true(info.isInitialized);
  unit_assert_equal(info.rxBytesAvailable, CHAR_INPUT_BYTES);
  unit_end();


  /* A configuration the driver rejects must not take effect: the device must
   * keep the configuration it had. */
  unit_begin("char: rejected CHAR_CMD_CONFIG keeps previous config");
  unit_assert_true(charDevSetup(true));
  unit_assert_not_ok(charConfigure(CHAR_PROTOCOL_UART, CHAR_LINE_RAW, 9600u, sizeof(CharDeviceConfig_t)));
  unit_assert_ok(charGetInfo(&info));
  unit_assert_equal(info.protocol, CHAR_PROTOCOL_RAW);
  unit_assert_equal(info.baudRate, 115200u);
  buf = heapBytes(0x1u, (Byte_t) 'q');
  size = 0x1u;
  unit_assert_ok(charSetParams(0x1u));
  unit_assert_ok(xDeviceWrite(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) buf));
  unit_end();


  unit_begin("char: I/O before CHAR_CMD_CONFIG is refused");
  unit_assert_true(charDevSetup(false));
  conioInput(CHAR_INPUT);
  unit_assert_not_ok(xDeviceSimpleWrite(CONFIG_CHAR_DEVICE_UID, (Byte_t) 'k'));
  unit_assert_not_ok(xDeviceSimpleRead(CONFIG_CHAR_DEVICE_UID, &out));
  unit_assert_equal(conio.outLen, 0x0u);
  unit_assert_equal(conio.inPos, 0x0u);
  unit_end();


  unit_begin("char: I/O driver write error is propagated");
  unit_assert_true(charDevSetup(true));
  conio.failWrite = true;
  live = kernelLive();
  unit_assert_not_ok(xDeviceSimpleWrite(CONFIG_CHAR_DEVICE_UID, (Byte_t) 'k'));
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("char: simple I/O leaks no kernel memory");
  unit_assert_true(charDevSetup(true));
  conioInput(CHAR_INPUT);
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(xDeviceSimpleWrite(CONFIG_CHAR_DEVICE_UID, (Byte_t) 'k'));
  unit_assert_ok(xDeviceSimpleRead(CONFIG_CHAR_DEVICE_UID, &out));
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  /* Re-applying a cooked-mode configuration must not lose the receive and
   * transmit buffers allocated by the previous one. */
  unit_begin("char: reconfiguring cooked mode leaks no kernel memory");
  unit_assert_true(charDevSetup(true));
  unit_assert_ok(charConfigure(CHAR_PROTOCOL_RAW, CHAR_LINE_COOKED, 115200u, sizeof(CharDeviceConfig_t)));
  live = kernelLive();
  unit_assert_ok(charConfigure(CHAR_PROTOCOL_RAW, CHAR_LINE_COOKED, 115200u, sizeof(CharDeviceConfig_t)));
  unit_assert_equal(kernelLive(), live);
  unit_end();
  reset();
}


/* ============================================================================
 * SECTION K: RAMDISK0 (drivers/ramdisk) THROUGH THE DEVICE SYSCALLS
 * ============================================================================
 */
#define DISK_OFFSET 0x3E8u /* 1000 */
#define DISK_FILL 0xEEu
#define DISK_PEEK 0x10u


static Base_t ramdiskSetup(void) {
  reset();

  return((OK(xDeviceRegisterDevice(RAMDISK0_self_register)) && OK(xDeviceInitDevice(ramdiskUid))) ? true : false);
}


static Return_t ramdiskSeek(const Word_t position_) {
  RAMDiskPositionConfig_t *cfg = null;
  Size_t size = sizeof(RAMDiskPositionConfig_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(RAMDiskPositionConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = RAMDISK_CMD_SET_POSITION;
    cfg->position = position_;
    ret = xDeviceConfigDevice(ramdiskUid, &size, (Addr_t *) cfg);
    xMemFree(cfg);
  }

  return(ret);
}


static Return_t ramdiskClear(const Byte_t fill_) {
  RAMDiskClearConfig_t *cfg = null;
  Size_t size = sizeof(RAMDiskClearConfig_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(RAMDiskClearConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = RAMDISK_CMD_CLEAR_DISK;
    cfg->fillPattern = fill_;
    ret = xDeviceConfigDevice(ramdiskUid, &size, (Addr_t *) cfg);
    xMemFree(cfg);
  }

  return(ret);
}


static Return_t ramdiskStats(RAMDiskStats_t *stats_) {
  RAMDiskStats_t *stats = null;
  Size_t size = sizeof(RAMDiskStats_t);
  Return_t ret = ReturnError;


  memset(stats_, 0x0, sizeof(RAMDiskStats_t));

  if(OK(xMemAlloc((volatile Addr_t **) &stats, sizeof(RAMDiskStats_t))) && __PointerIsNotNull__(stats)) {
    stats->command = RAMDISK_CMD_GET_STATS;
    ret = xDeviceConfigDevice(ramdiskUid, &size, (Addr_t *) stats);
    memcpy(stats_, stats, sizeof(RAMDiskStats_t));
    xMemFree(stats);
  }

  return(ret);
}


/* Writes a heap copy of the pattern at the current position. */
static Return_t ramdiskWritePattern(const Size_t bytes_, const Byte_t seed_, Size_t *written_) {
  Byte_t *buf = heapPattern(bytes_, seed_);
  Return_t ret = ReturnError;


  *written_ = bytes_;

  if(__PointerIsNotNull__(buf)) {
    ret = xDeviceWrite(ramdiskUid, written_, (Addr_t *) buf);
    xMemFree(buf);
  }

  return(ret);
}


static void sectionRamDisk(void) {
  Byte_t *data = null;
  Byte_t out = 0x0u;
  Size_t size = 0x0u;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;
  RAMDiskStats_t stats;
  Device_t *dev = null;
  Return_t r = ReturnError;


  unit_begin("ramdisk: written bytes read back at same position");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  unit_assert_ok(ramdiskWritePattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A, &size));
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_assert_true(isPattern(data, PROBE_PAYLOAD_BYTES, PROBE_SEED_A));
  xMemFree(data);
  unit_end();


  unit_begin("ramdisk: I/O advances the position and stats count it");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  unit_assert_ok(ramdiskWritePattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A, &size));
  unit_assert_ok(ramdiskStats(&stats));
  unit_assert_equal(stats.currentPosition, DISK_OFFSET + PROBE_PAYLOAD_BYTES);
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  size = PROBE_SMALL_BYTES;
  unit_assert_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  xMemFree(data);
  unit_assert_ok(ramdiskStats(&stats));
  unit_assert_equal(stats.totalSize, CONFIG_RAMDISK_SIZE_BYTES);
  unit_assert_equal(stats.currentPosition, DISK_OFFSET + PROBE_SMALL_BYTES);
  unit_assert_equal(stats.bytesWritten, PROBE_PAYLOAD_BYTES);
  unit_assert_equal(stats.bytesRead, PROBE_SMALL_BYTES);
  unit_assert_equal(stats.writeOperations, 0x1u);
  unit_assert_equal(stats.readOperations, 0x1u);
  unit_end();


  unit_begin("ramdisk: write at last byte is truncated to one byte");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(CONFIG_RAMDISK_SIZE_BYTES - 0x1u));
  unit_assert_ok(ramdiskWritePattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A, &size));
  unit_assert_equal(size, 0x1u);
  dev = findDevice(ramdiskUid);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, 0x1u);
  unit_end();


  /* Nothing can be written once the position is at the end of the disk;
   * reporting success for a write of zero bytes hides lost data. */
  unit_begin("ramdisk: write at end of disk fails");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(CONFIG_RAMDISK_SIZE_BYTES - 0x1u));
  unit_assert_ok(ramdiskWritePattern(0x1u, PROBE_SEED_A, &size));
  r = ramdiskWritePattern(PROBE_PARTIAL_BYTES, PROBE_SEED_A, &size);
  unit_assert_not_ok(r);
  dev = findDevice(ramdiskUid);
  unit_assert_not_null(dev);
  unit_assert_equal(dev->bytesWritten, 0x1u);
  unit_end();


  unit_begin("ramdisk: read at end of disk fails without leaking");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(CONFIG_RAMDISK_SIZE_BYTES - 0x1u));
  unit_assert_ok(xDeviceSimpleRead(ramdiskUid, &out));
  live = kernelLive();
  used = heapUsed();
  data = null;
  size = PROBE_PARTIAL_BYTES;
  unit_assert_not_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_assert_not_ok(xDeviceSimpleRead(ramdiskUid, &out));
  unit_end();


  unit_begin("ramdisk: position beyond the disk is rejected");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  unit_assert_not_ok(ramdiskSeek(CONFIG_RAMDISK_SIZE_BYTES));
  unit_assert_ok(ramdiskStats(&stats));
  unit_assert_equal(stats.currentPosition, DISK_OFFSET);
  unit_end();


  unit_begin("ramdisk: simple write and simple read round trip");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  unit_assert_ok(xDeviceSimpleWrite(ramdiskUid, 0xA5u));
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  out = 0x0u;
  unit_assert_ok(xDeviceSimpleRead(ramdiskUid, &out));
  unit_assert_equal(out, 0xA5u);
  unit_end();


  unit_begin("ramdisk: unknown config command is rejected");
  unit_assert_true(ramdiskSetup());
  data = heapBytes(sizeof(RAMDiskStats_t), 0x7Eu);
  size = sizeof(RAMDiskStats_t);
  unit_assert_not_ok(xDeviceConfigDevice(ramdiskUid, &size, (Addr_t *) data));
  unit_end();


  unit_begin("ramdisk: truncated position command is rejected");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  data = heapBytes(0x1u, RAMDISK_CMD_SET_POSITION);
  size = 0x1u;
  unit_assert_not_ok(xDeviceConfigDevice(ramdiskUid, &size, (Addr_t *) data));
  unit_assert_ok(ramdiskStats(&stats));
  unit_assert_equal(stats.currentPosition, DISK_OFFSET);
  unit_end();


  unit_begin("ramdisk: clear fills the disk and resets statistics");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  unit_assert_ok(ramdiskWritePattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A, &size));
  unit_assert_ok(ramdiskClear(DISK_FILL));
  unit_assert_ok(ramdiskStats(&stats));
  unit_assert_equal(stats.currentPosition, 0x0u);
  unit_assert_equal(stats.bytesWritten, 0x0u);
  unit_assert_ok(ramdiskSeek(DISK_OFFSET));
  data = null;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  unit_assert_true(isFilled(data, PROBE_PAYLOAD_BYTES, DISK_FILL));
  xMemFree(data);
  unit_end();


  unit_begin("ramdisk: read and write leak no memory");
  unit_assert_true(ramdiskSetup());
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(ramdiskWritePattern(PROBE_LARGE_BYTES, PROBE_SEED_A, &size));
  unit_assert_ok(ramdiskSeek(0x0u));
  size = PROBE_LARGE_BYTES;
  unit_assert_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  unit_assert_true(isPattern(data, PROBE_LARGE_BYTES, PROBE_SEED_A));
  xMemFree(data);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();
}


/* ============================================================================
 * SECTION L: BLOCKDEV (drivers/block) ON TOP OF RAMDISK0
 * ============================================================================
 */
#define BLOCK_TEST_BLOCK 0x3u
#define BLOCK_SHORT_BLOCK 0x5u
#define BLOCK_SMALL_GEOMETRY 0x4u
#define BLOCK_BEYOND_GEOMETRY 0xAu


static Return_t blockAddress(const Word_t block_, const HalfWord_t count_) {
  BlockDeviceCommand_t *cmd = null;
  Size_t size = sizeof(BlockDeviceCommand_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cmd, sizeof(BlockDeviceCommand_t))) && __PointerIsNotNull__(cmd)) {
    cmd->command = BLOCK_CMD_SET_ADDRESS;
    cmd->blockNumber = block_;
    cmd->blockCount = count_;
    cmd->transferMode = BLOCK_IO_MODE_BLOCKING;
    ret = xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) cmd);
    xMemFree(cmd);
  }

  return(ret);
}


static Return_t blockConfigure(const Byte_t protocol_, const Word_t totalBlocks_) {
  BlockDeviceConfig_t *cfg = null;
  Size_t size = sizeof(BlockDeviceConfig_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(BlockDeviceConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = BLOCK_CMD_CONFIG;
    cfg->ioDriverUID = ramdiskUid;
    cfg->protocol = protocol_;
    cfg->blockSize = CONFIG_DEFAULT_SECTOR_SIZE;
    cfg->totalBlocks = totalBlocks_;
    ret = xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) cfg);
    xMemFree(cfg);
  }

  return(ret);
}


static Return_t blockInfo(BlockDeviceInfo_t *info_) {
  BlockDeviceInfo_t *info = null;
  Size_t size = sizeof(BlockDeviceInfo_t);
  Return_t ret = ReturnError;


  memset(info_, 0x0, sizeof(BlockDeviceInfo_t));

  if(OK(xMemAlloc((volatile Addr_t **) &info, sizeof(BlockDeviceInfo_t))) && __PointerIsNotNull__(info)) {
    info->command = BLOCK_CMD_GET_INFO;
    ret = xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) info);
    memcpy(info_, info, sizeof(BlockDeviceInfo_t));
    xMemFree(info);
  }

  return(ret);
}


static Base_t blockSetup(void) {
  reset();

  return(blockDevSetup());
}


static void sectionBlockDevice(void) {
  Byte_t *buf = null;
  Byte_t *data = null;
  Byte_t out = 0x0u;
  Size_t size = 0x0u;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;
  BlockDeviceInfo_t info;


  unit_begin("block: I/O before BLOCK_CMD_CONFIG is refused");
  reset();
  unit_assert_ok(xDeviceRegisterDevice(RAMDISK0_self_register));
  unit_assert_ok(xDeviceInitDevice(ramdiskUid));
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  (void) blockAddress(0x0u, 0x1u); /* whether addressing is refused this early is not documented */
  buf = heapPattern(CONFIG_DEFAULT_SECTOR_SIZE, PROBE_SEED_A);
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_not_ok(xDeviceWrite(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) buf));
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_not_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_end();


  unit_begin("block: GET_INFO reports the configured geometry");
  unit_assert_true(blockSetup());
  unit_assert_ok(blockInfo(&info));
  unit_assert_equal(info.blockSize, CONFIG_DEFAULT_SECTOR_SIZE);
  unit_assert_equal(info.totalBlocks, CONFIG_RAMDISK_SIZE_BYTES / CONFIG_DEFAULT_SECTOR_SIZE);
  unit_assert_equal(info.totalBytes, CONFIG_RAMDISK_SIZE_BYTES);
  unit_assert_equal(info.protocol, BLOCK_PROTOCOL_RAW);
  unit_assert_true(info.isInitialized);
  unit_end();


  unit_begin("block: one block round trips and lands on the disk");
  unit_assert_true(blockSetup());
  unit_assert_ok(blockAddress(BLOCK_TEST_BLOCK, 0x1u));
  buf = heapPattern(CONFIG_DEFAULT_SECTOR_SIZE, PROBE_SEED_A);
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_ok(xDeviceWrite(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) buf));
  unit_assert_ok(blockAddress(BLOCK_TEST_BLOCK, 0x1u));
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, CONFIG_DEFAULT_SECTOR_SIZE);
  unit_assert_true(isPattern(data, CONFIG_DEFAULT_SECTOR_SIZE, PROBE_SEED_A));
  xMemFree(data);
  unit_assert_ok(ramdiskSeek(BLOCK_TEST_BLOCK * CONFIG_DEFAULT_SECTOR_SIZE));
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  unit_assert_true(isPattern(data, CONFIG_DEFAULT_SECTOR_SIZE, PROBE_SEED_A));
  xMemFree(data);
  unit_end();


  /* xDeviceWrite() is given DISK_PEEK bytes; the block driver must not write
   * anything beyond them (it has no other data to write). */
  unit_begin("block: short write never writes past the caller's data");
  unit_assert_true(blockSetup());
  unit_assert_ok(ramdiskClear(DISK_FILL));
  unit_assert_ok(blockAddress(BLOCK_SHORT_BLOCK, 0x1u));
  buf = heapPattern(DISK_PEEK, PROBE_SEED_A);
  size = DISK_PEEK;
  (void) xDeviceWrite(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) buf);
  unit_assert_ok(ramdiskSeek((BLOCK_SHORT_BLOCK * CONFIG_DEFAULT_SECTOR_SIZE) + DISK_PEEK));
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE - DISK_PEEK;
  unit_assert_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  unit_assert_true(isFilled(data, CONFIG_DEFAULT_SECTOR_SIZE - DISK_PEEK, DISK_FILL));
  xMemFree(data);
  unit_end();


  unit_begin("block: simple read and simple write are refused");
  unit_assert_true(blockSetup());
  out = PROBE_SENTINEL;
  unit_assert_not_ok(xDeviceSimpleRead(CONFIG_FS_BLOCK_DEVICE_UID, &out));
  unit_assert_equal(out, PROBE_SENTINEL);
  unit_assert_not_ok(xDeviceSimpleWrite(CONFIG_FS_BLOCK_DEVICE_UID, PROBE_SIMPLE_BYTE));
  unit_end();


  unit_begin("block: rejected config keeps previous configuration");
  unit_assert_true(blockSetup());
  unit_assert_not_ok(blockConfigure(BLOCK_PROTOCOL_SD_CARD, BLOCK_SMALL_GEOMETRY));
  unit_assert_ok(blockInfo(&info));
  unit_assert_equal(info.protocol, BLOCK_PROTOCOL_RAW);
  unit_assert_equal(info.totalBlocks, CONFIG_RAMDISK_SIZE_BYTES / CONFIG_DEFAULT_SECTOR_SIZE);
  unit_assert_ok(blockAddress(0x0u, 0x1u));
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  xMemFree(data);
  unit_end();


  /* A block device configured with BLOCK_SMALL_GEOMETRY blocks has no block
   * BLOCK_BEYOND_GEOMETRY. */
  unit_begin("block: block beyond configured totalBlocks is refused");
  unit_assert_true(blockSetup());
  unit_assert_ok(blockConfigure(BLOCK_PROTOCOL_RAW, BLOCK_SMALL_GEOMETRY));
  (void) blockAddress(BLOCK_BEYOND_GEOMETRY, 0x1u);
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_not_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));

  if(__PointerIsNotNull__(data)) {
    xMemFree(data);
  }

  unit_end();


  unit_begin("block: zero block count read fails without leaking");
  unit_assert_true(blockSetup());
  unit_assert_ok(blockAddress(0x0u, 0x0u));
  live = kernelLive();
  used = heapUsed();
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE;
  unit_assert_not_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  unit_begin("block: block I/O leaks no memory");
  unit_assert_true(blockSetup());
  buf = heapPattern(CONFIG_DEFAULT_SECTOR_SIZE * 0x2u, PROBE_SEED_B);
  live = kernelLive();
  used = heapUsed();
  unit_assert_ok(blockAddress(0x0u, 0x2u));
  size = CONFIG_DEFAULT_SECTOR_SIZE * 0x2u;
  unit_assert_ok(xDeviceWrite(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) buf));
  unit_assert_ok(blockAddress(0x0u, 0x2u));
  data = null;
  size = CONFIG_DEFAULT_SECTOR_SIZE * 0x2u;
  unit_assert_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_true(isPattern(data, CONFIG_DEFAULT_SECTOR_SIZE * 0x2u, PROBE_SEED_B));
  xMemFree(data);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();
}


/* ============================================================================
 * SECTION: xDeviceIsAvailable() on the shipped drivers
 * ============================================================================
 */
static Base_t isAvailable(const HalfWord_t uid_) {
  Base_t res = PROBE_SENTINEL;


  if(ERROR(xDeviceIsAvailable(uid_, &res))) {
    res = PROBE_SENTINEL;
  }

  return(res);
}


/* Sends BLOCK_CMD_CONFIG to BLOCKDEV over the given lower device. */
static Return_t blockConfigOver(const HalfWord_t ioUid_, const Byte_t protocol_, const HalfWord_t blockSize_, const Word_t totalBlocks_) {
  BlockDeviceConfig_t *cfg = null;
  Size_t size = sizeof(BlockDeviceConfig_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(BlockDeviceConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = BLOCK_CMD_CONFIG;
    cfg->ioDriverUID = ioUid_;
    cfg->protocol = protocol_;
    cfg->blockSize = blockSize_;
    cfg->totalBlocks = totalBlocks_;
    ret = xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) cfg);
    xMemFree(cfg);
  }

  return(ret);
}


/* Sends BLOCK_CMD_CONFIG to BLOCKDEV over RAMDISK0 with the given protocol. */
static Return_t blockConfig(const Byte_t protocol_) {
  return(blockConfigOver(ramdiskUid, protocol_, CONFIG_DEFAULT_SECTOR_SIZE, CONFIG_RAMDISK_SIZE_BYTES / CONFIG_DEFAULT_SECTOR_SIZE));
}


/* Sends CHAR_CMD_CONFIG to CHARDEV0 over the given lower device. */
static Return_t charConfigOver(const HalfWord_t ioUid_, const Byte_t protocol_, const Byte_t lineMode_) {
  CharDeviceConfig_t *cfg = null;
  Size_t size = sizeof(CharDeviceConfig_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(CharDeviceConfig_t))) && __PointerIsNotNull__(cfg)) {
    cfg->command = CHAR_CMD_CONFIG;
    cfg->ioDriverUID = ioUid_;
    cfg->protocol = protocol_;
    cfg->lineMode = lineMode_;
    cfg->baudRate = 115200u;
    cfg->rxBufferSize = 0x0u;
    cfg->txBufferSize = 0x0u;
    ret = xDeviceConfigDevice(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t *) cfg);
    xMemFree(cfg);
  }

  return(ret);
}


/* Sends CHAR_CMD_CONFIG to CHARDEV0 over CONIO. */
static Return_t charConfig(const Byte_t protocol_, const Byte_t lineMode_) {
  return(charConfigOver(CONIO_UID, protocol_, lineMode_));
}


static void sectionDriverAvailable(void) {
  HalfWord_t live = 0x0u;
  Byte_t byte = 0x0u;
  Size_t size = 0x0u;
  Byte_t *data = null;


  /* RAMDISK0: available once initialised */
  unit_begin("ramdisk avail: registered but not initialised is not available");
  reset();
  unit_assert_ok(xDeviceRegisterDevice(RAMDISK0_self_register));
  unit_assert_equal(isAvailable(ramdiskUid), false);
  unit_end();


  unit_begin("ramdisk avail: available once initialised");
  unit_assert_true(ramdiskSetup());
  unit_assert_equal(isAvailable(ramdiskUid), true);
  unit_assert_ok(xDeviceInitDevice(ramdiskUid));
  unit_assert_equal(isAvailable(ramdiskUid), true);
  unit_end();


  /* Available means I/O is possible, so a RAMDISK0 that has not been
   * initialised must refuse I/O rather than serve whatever the array holds. */
  unit_begin("ramdisk: I/O before init is refused");
  reset();
  unit_assert_ok(xDeviceRegisterDevice(RAMDISK0_self_register));
  unit_assert_not_ok(xDeviceSimpleWrite(ramdiskUid, 0x5Au));
  unit_assert_not_ok(xDeviceSimpleRead(ramdiskUid, &byte));
  size = 0x4u;
  unit_assert_not_ok(xDeviceWrite(ramdiskUid, &size, (Addr_t *) "abcd"));
  size = 0x4u;
  data = null;
  unit_assert_not_ok(xDeviceRead(ramdiskUid, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_ok(xDeviceInitDevice(ramdiskUid));
  unit_assert_ok(xDeviceSimpleWrite(ramdiskUid, 0x5Au));
  unit_end();


  /* BLOCKDEV: available once BLOCK_CMD_CONFIG is accepted, until init */
  unit_begin("block avail: not available until BLOCK_CMD_CONFIG");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), false);
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), false);
  unit_assert_ok(blockConfig(BLOCK_PROTOCOL_RAW));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), true);
  unit_end();


  unit_begin("block avail: a refused BLOCK_CMD_CONFIG leaves it unavailable");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_not_ok(blockConfig(0x7Eu));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), false);
  unit_end();


  /* BLOCKDEV can only do I/O when the device under it can. */
  unit_begin("block config: refused over a lower device that is not available");
  reset();
  unit_assert_ok(xDeviceRegisterDevice(RAMDISK0_self_register));
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_not_ok(blockConfig(BLOCK_PROTOCOL_RAW));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), false);
  unit_assert_ok(xDeviceInitDevice(ramdiskUid));
  unit_assert_ok(blockConfig(BLOCK_PROTOCOL_RAW));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), true);
  unit_end();


  unit_begin("block config: refused over an unregistered lower device");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_not_ok(blockConfigOver(0x7777u, BLOCK_PROTOCOL_RAW, CONFIG_DEFAULT_SECTOR_SIZE, 0x10u));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), false);
  unit_end();


  /* Once BLOCKDEV is available it would pass its own availability check, and
   * every block read would call itself until the stack ran out. */
  unit_begin("block config: refused over itself");
  unit_assert_true(blockSetup());
  unit_assert_not_ok(blockConfigOver(CONFIG_FS_BLOCK_DEVICE_UID, BLOCK_PROTOCOL_RAW, CONFIG_DEFAULT_SECTOR_SIZE, 0x10u));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), true);
  unit_end();


  unit_begin("block config: zero block size or zero block count is refused");
  unit_assert_true(ramdiskSetup());
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_not_ok(blockConfigOver(ramdiskUid, BLOCK_PROTOCOL_RAW, 0x0u, 0x10u));
  unit_assert_not_ok(blockConfigOver(ramdiskUid, BLOCK_PROTOCOL_RAW, CONFIG_DEFAULT_SECTOR_SIZE, 0x0u));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), false);
  unit_end();


  unit_begin("block avail: init makes a configured device unavailable");
  unit_assert_true(blockSetup());
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), true);
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_equal(isAvailable(CONFIG_FS_BLOCK_DEVICE_UID), false);
  unit_end();


  /* CHARDEV0: available once CHAR_CMD_CONFIG is accepted, until init */
  unit_begin("char avail: not available until CHAR_CMD_CONFIG");
  unit_assert_true(charDevSetup(false));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), false);
  unit_assert_ok(charConfig(CHAR_PROTOCOL_RAW, CHAR_LINE_RAW));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), true);
  unit_end();


  unit_begin("char avail: a cooked configuration makes it available");
  unit_assert_true(charDevSetup(false));
  unit_assert_ok(charConfig(CHAR_PROTOCOL_RAW, CHAR_LINE_COOKED));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), true);
  unit_end();


  unit_begin("char avail: a refused CHAR_CMD_CONFIG leaves it unavailable");
  unit_assert_true(charDevSetup(false));
  unit_assert_not_ok(charConfig(0x7Eu, CHAR_LINE_RAW));
  unit_assert_not_ok(charConfig(CHAR_PROTOCOL_RAW, 0x7Eu));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), false);
  unit_end();


  unit_begin("char config: refused over a lower device that is not available");
  reset();
  memset(&conio, 0x0, sizeof(conio));
  unit_assert_ok(xDeviceRegisterDevice(CONIO_self_register));
  unit_assert_ok(xDeviceRegisterDevice(CHARDEV0_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID));
  unit_assert_not_ok(charConfig(CHAR_PROTOCOL_RAW, CHAR_LINE_RAW));
  unit_assert_not_ok(charConfig(CHAR_PROTOCOL_RAW, CHAR_LINE_COOKED));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), false);
  unit_assert_ok(xDeviceInitDevice(CONIO_UID));
  unit_assert_ok(charConfig(CHAR_PROTOCOL_RAW, CHAR_LINE_RAW));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), true);
  unit_end();


  unit_begin("char config: refused over an unregistered lower device");
  unit_assert_true(charDevSetup(false));
  unit_assert_not_ok(charConfigOver(0x7777u, CHAR_PROTOCOL_RAW, CHAR_LINE_RAW));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), false);
  unit_end();


  unit_begin("char config: refused over itself");
  unit_assert_true(charDevSetup(true));
  unit_assert_not_ok(charConfigOver(CONFIG_CHAR_DEVICE_UID, CHAR_PROTOCOL_RAW, CHAR_LINE_RAW));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), true);
  unit_assert_ok(xDeviceSimpleWrite(CONFIG_CHAR_DEVICE_UID, 'k'));
  unit_assert_equal(conio.outLen, 0x1u);
  unit_end();


  unit_begin("char avail: init makes a configured device unavailable");
  unit_assert_true(charDevSetup(true));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), true);
  unit_assert_ok(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID));
  unit_assert_equal(isAvailable(CONFIG_CHAR_DEVICE_UID), false);
  unit_end();


  unit_begin("char init: frees the buffers a cooked configuration allocated");
  unit_assert_true(charDevSetup(false));
  live = kernelLive();
  unit_assert_ok(charConfig(CHAR_PROTOCOL_RAW, CHAR_LINE_COOKED));
  unit_assert_equal(kernelLive(), live + 0x2u);
  unit_assert_ok(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID));
  unit_assert_equal(kernelLive(), live);
  unit_end();
}


/* ============================================================================
 * SECTION: sizes after failed calls, and short or empty reads from drivers
 * ============================================================================
 */
static Return_t blockSetAddress(const Word_t block_, const Word_t count_) {
  BlockDeviceCommand_t *cmd = null;
  Size_t size = sizeof(BlockDeviceCommand_t);
  Return_t ret = ReturnError;


  if(OK(xMemAlloc((volatile Addr_t **) &cmd, sizeof(BlockDeviceCommand_t))) && __PointerIsNotNull__(cmd)) {
    cmd->command = BLOCK_CMD_SET_ADDRESS;
    cmd->blockNumber = block_;
    cmd->blockCount = count_;
    cmd->transferMode = BLOCK_IO_MODE_BLOCKING;
    ret = xDeviceConfigDevice(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t *) cmd);
    xMemFree(cmd);
  }

  return(ret);
}


static void sectionFailedSizes(void) {
  Byte_t *buf = null;
  Byte_t *data = null;
  Size_t size = 0x0u;
  HalfWord_t live = 0x0u;
  Size_t used = 0x0u;


  unit_print("--- Sizes after failed calls, short and empty reads ---");

  /* The caller's size is an input on failure as well as on success: a driver
   * that writes its size and then fails must not change it. */
  unit_begin("dev read: a failed read leaves the caller's size alone");
  unit_assert_true(setupRunningA());
  probe[0x0u].readResult = ReturnError;
  probe[0x0u].failSizeOut = PROBE_PARTIAL_BYTES;
  size = PROBE_PAYLOAD_BYTES;
  data = null;
  unit_assert_not_ok(xDeviceRead(PROBE_UID_A, &size, (Addr_t **) &data));
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_assert_null(data);
  unit_end();


  unit_begin("dev write: a failed write leaves the caller's size alone");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  probe[0x0u].writeResult = ReturnError;
  probe[0x0u].failSizeOut = PROBE_PARTIAL_BYTES;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceWrite(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_end();


  unit_begin("dev cfg: a failed config leaves the caller's size alone");
  unit_assert_true(setupRunningA());
  buf = heapPattern(PROBE_PAYLOAD_BYTES, PROBE_SEED_A);
  probe[0x0u].configResult = ReturnError;
  probe[0x0u].configSizeOut = PROBE_PARTIAL_BYTES;
  size = PROBE_PAYLOAD_BYTES;
  unit_assert_not_ok(xDeviceConfigDevice(PROBE_UID_A, &size, (Addr_t *) buf));
  unit_assert_equal(size, PROBE_PAYLOAD_BYTES);
  unit_end();


  /* BLOCKDEV reports blockSize * blockCount bytes to its caller, so a lower
   * device that answers with fewer bytes must fail the read rather than hand
   * out a buffer shorter than the size it claims. */
  unit_begin("block read: a short read from the lower device fails and leaks nothing");
  unit_assert_true(setupRunningA());
  probe[0x0u].initAvailable = true;
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_ok(blockConfigOver(PROBE_UID_A, BLOCK_PROTOCOL_RAW, 0x200u, 0x10u));
  unit_assert_ok(blockSetAddress(0x0u, 0x1u));
  probe[0x0u].readMode = PROBE_READ_KERNEL;
  probe[0x0u].readSize = 0x100u;
  live = kernelLive();
  used = heapUsed();
  size = 0x200u;
  data = null;
  unit_assert_not_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  probe[0x0u].readSize = 0x200u;
  size = 0x200u;
  unit_assert_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x200u);
  unit_assert_not_null(data);
  xMemFree(data);
  unit_end();


  unit_begin("block read: an empty read from the lower device fails");
  unit_assert_true(setupRunningA());
  probe[0x0u].initAvailable = true;
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_ok(xDeviceRegisterDevice(BLOCKDEV_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
  unit_assert_ok(blockConfigOver(PROBE_UID_A, BLOCK_PROTOCOL_RAW, 0x200u, 0x10u));
  unit_assert_ok(blockSetAddress(0x0u, 0x1u));
  probe[0x0u].readMode = PROBE_READ_ZERO_ALLOC;
  live = kernelLive();
  size = 0x200u;
  data = null;
  unit_assert_not_ok(xDeviceRead(CONFIG_FS_BLOCK_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_null(data);
  unit_assert_equal(kernelLive(), live);
  unit_end();


  /* "Nothing received" is not an error: CHARDEV0 passes an empty read from
   * the device under it through as size 0. */
  unit_begin("char read: nothing received from the lower device is OK with size 0");
  unit_assert_true(setupRunningA());
  probe[0x0u].initAvailable = true;
  unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
  unit_assert_ok(xDeviceRegisterDevice(CHARDEV0_self_register));
  unit_assert_ok(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID));
  unit_assert_ok(charConfigOver(PROBE_UID_A, CHAR_PROTOCOL_RAW, CHAR_LINE_RAW));
  probe[0x0u].readMode = PROBE_READ_EMPTY;
  live = kernelLive();
  used = heapUsed();
  size = 0x4u;
  data = (Byte_t *) 0x1;
  unit_assert_ok(xDeviceRead(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x0u);
  unit_assert_null(data);
  probe[0x0u].readMode = PROBE_READ_ZERO_ALLOC;
  size = 0x4u;
  data = (Byte_t *) 0x1;
  unit_assert_ok(xDeviceRead(CONFIG_CHAR_DEVICE_UID, &size, (Addr_t **) &data));
  unit_assert_equal(size, 0x0u);
  unit_assert_null(data);
  unit_assert_equal(kernelLive(), live);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  /* The FAT layer reads whole sectors from CONFIG_FS_BLOCK_DEVICE_UID, which
   * can be any driver. One that answers with fewer bytes than a sector must
   * make the mount fail instead of letting the boot sector be parsed from a
   * buffer that is too short. */
  unit_begin("fs mount: a block device that returns short sectors is refused");
  {
    Volume_t *volume = null;


    reset();
    probeClear();
    reg.uid = CONFIG_FS_BLOCK_DEVICE_UID;
    reg.state = DeviceStateRunning;
    reg.mode = DeviceModeReadWrite;
    unit_assert_ok(xDeviceRegisterDevice(PROBE_self_register));
    probe[0x0u].initAvailable = true;
    unit_assert_ok(xDeviceInitDevice(CONFIG_FS_BLOCK_DEVICE_UID));
    probe[0x0u].readMode = PROBE_READ_KERNEL;
    probe[0x0u].readSize = 0x10u;
    probe[0x0u].readSeed = 0x0u;
    live = kernelLive();
    unit_assert_not_ok(xFSMount(&volume));
    unit_assert_null(volume);
    unit_assert_equal(kernelLive(), live);
    reg.uid = PROBE_UID_A;
  }

  unit_end();


  unit_begin("char simple read: nothing received fails and leaks nothing");
  {
    Byte_t byte = 0x0u;


    unit_assert_true(setupRunningA());
    probe[0x0u].initAvailable = true;
    unit_assert_ok(xDeviceInitDevice(PROBE_UID_A));
    unit_assert_ok(xDeviceRegisterDevice(CHARDEV0_self_register));
    unit_assert_ok(xDeviceInitDevice(CONFIG_CHAR_DEVICE_UID));
    unit_assert_ok(charConfigOver(PROBE_UID_A, CHAR_PROTOCOL_RAW, CHAR_LINE_RAW));
    probe[0x0u].readMode = PROBE_READ_ZERO_ALLOC;
    live = kernelLive();
    unit_assert_not_ok(xDeviceSimpleRead(CONFIG_CHAR_DEVICE_UID, &byte));
    unit_assert_equal(kernelLive(), live);
  }

  unit_end();
  reset();
}


/* ============================================================================
 * SECTION M: CONSOLE (xConsoleInit / vConsoleTask)
 * ============================================================================
 */
#define CON_PROMPT CONFIG_CONSOLE_PROMPT
#define CON_UNKNOWN_TAIL "\r\nType 'help' for available commands.\r\n"
#define CON_BS_ECHO "\b \b"
static char conLine[CON_LINE_BYTES + 0x1u];
static char conExpect[CON_LINE_BYTES + 0x10u];


static Base_t same(const char *actual_, const char *expected_) {
  return((0x0 == strcmp(actual_, expected_)) ? true : false);
}


static Base_t endsWith(const char *hay_, const char *tail_) {
  Size_t hayLen = strlen(hay_);
  Size_t tailLen = strlen(tail_);


  return(((hayLen >= tailLen) && (0x0 == strcmp(&hay_[hayLen - tailLen], tail_))) ? true : false);
}


/* Clean console attached to CONIO, connected, with nothing cleared yet. The
 * one console cycle run right after reset() lets console.c drop the CHARDEV0
 * pointer it cached before reset() (reset() zeroes kernel memory, so the
 * stale device reads as suspended). */
static Base_t conStart(const Base_t withFs_) {
  Base_t ok = false;


  reset();
  vConsoleTask(null, null);
  ok = charDevSetup(true);

  if(withFs_) {
    ok = (ok && blockDevSetup()) ? true : false;
    ok = (ok && fsPopulate()) ? true : false;
  }

  ok = (ok && OK(xConsoleInit())) ? true : false;
  conRun();

  return(ok);
}


/* Fills conLine with prefix_ followed by fill_ up to total_ characters. */
static void conBuildLine(const char *prefix_, const char fill_, const Size_t total_) {
  Size_t i = strlen(prefix_);


  memset(conLine, 0x0, sizeof(conLine));
  memcpy(conLine, prefix_, i);

  for(; (i < total_) && (i < CON_LINE_BYTES); i++) {
    conLine[i] = fill_;
  }

  conLine[i] = 0x0;
}


static void conTaskMain(Task_t *task_, TaskParm_t *parm_) {
  (void) task_;
  (void) parm_;
}


static Device_t *charDevice(void) {
  return(findDevice(CONFIG_CHAR_DEVICE_UID));
}


static void sectionConsoleBasics(void) {
  const char *out = null;
  Byte_t odd[0x8u];
  Size_t len = 0x0u;


  unit_begin("con: xConsoleInit returns OK and can be repeated");
  reset();
  unit_assert_ok(xConsoleInit());
  unit_assert_ok(xConsoleInit());
  unit_end();


  unit_begin("con: no character device means no output");
  reset();
  vConsoleTask(null, null);
  memset(&conio, 0x0, sizeof(conio));
  unit_assert_ok(xConsoleInit());
  vConsoleTask(null, null);
  vConsoleTask(null, null);
  unit_assert_equal(conio.outLen, 0x0u);
  unit_end();


  unit_begin("con: banner shows name and version, ends with prompt");
  unit_assert_true(conStart(false));
  out = conOut();
  unit_assert_true(has(out, CON_BANNER_TEXT));
  unit_assert_true(has(out, OS_VERSION_STRING));
  unit_assert_equal(countOf(out, CON_BANNER_TEXT), 0x1u);
  unit_assert_true(endsWith(out, CON_PROMPT));
  unit_end();


  unit_begin("con: banner is printed once, idle cycles print nothing");
  unit_assert_true(conStart(false));
  conioClearOutput();
  vConsoleTask(null, null);
  vConsoleTask(null, null);
  vConsoleTask(null, null);
  unit_assert_equal(conio.outLen, 0x0u);
  unit_end();


  unit_begin("con: connect without a disk warns FS is unavailable");
  unit_assert_true(conStart(false));
  out = conOut();
  unit_assert_true(has(out, "Warning: Filesystem not available.\r\n"));
  unit_assert_false(has(out, CON_MOUNTED_TEXT));
  unit_end();


  /* HeliOS.h: "The console automatically mounts the filesystem using
   * CONFIG_FS_BLOCK_DEVICE_UID when the character device becomes ready." */
  unit_begin("con: connect with a formatted disk mounts it");
  unit_assert_true(conStart(true));
  out = conOut();
  unit_assert_true(has(out, CON_MOUNTED_TEXT "\r\n"));
  unit_assert_false(has(out, "Warning"));
  unit_assert_true(endsWith(out, CON_PROMPT));
  unit_end();


  unit_begin("con: typed characters are echoed exactly once");
  unit_assert_true(conSetup(false));
  conioInput("abc");
  conRun();
  unit_assert_true(same(conOut(), CON_TYPED("abc")));
  unit_end();


  unit_begin("con: empty line prints only a newline and the prompt");
  unit_assert_true(conSetup(false));
  unit_assert_true(same(conCmd(""), "\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: whitespace-only line is not a command");
  unit_assert_true(conSetup(false));
  unit_assert_true(same(conCmd("   "), CON_TYPED("   ") "\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: unknown command message is exact");
  unit_assert_true(conSetup(false));
  out = conCmd("frob");
  unit_assert_true(same(out, CON_TYPED("frob") "\r\nUnknown command: frob" CON_UNKNOWN_TAIL CON_PROMPT));
  unit_end();


  unit_begin("con: command names are case sensitive");
  unit_assert_true(conSetup(false));
  unit_assert_true(has(conCmd("HELP"), "Unknown command: HELP\r\n"));
  unit_assert_true(has(conCmd("Pwd"), "Unknown command: Pwd\r\n"));
  unit_end();


  unit_begin("con: prefix or extension of a command is unknown");
  unit_assert_true(conSetup(false));
  unit_assert_true(has(conCmd("hel"), "Unknown command: hel\r\n"));
  unit_assert_true(has(conCmd("helpx"), "Unknown command: helpx\r\n"));
  unit_assert_true(has(conCmd("pwdd"), "Unknown command: pwdd\r\n"));
  unit_end();


  unit_begin("con: spaces around a command are ignored");
  unit_assert_true(conSetup(false));
  out = conCmd("   pwd   ");
  unit_assert_true(has(out, "\r\n/\r\n"));
  unit_assert_false(has(out, "Unknown"));
  unit_end();


  unit_begin("con: CR alone ends a line");
  unit_assert_true(conSetup(false));
  unit_assert_true(same(conCmd("pwd"), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: LF alone ends a line");
  unit_assert_true(conSetup(false));
  conioClearOutput();
  conioInput("pwd\n");
  conRun();
  unit_assert_true(same(conOut(), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  /* CR LF is the usual end of line from a terminal; it is one line end, so it
   * must produce one prompt, not a second empty command. */
  unit_begin("con: CR LF ends one line with one prompt");
  unit_assert_true(conSetup(false));
  conioClearOutput();
  conioInput("pwd\r\n");
  conRun();
  unit_assert_true(same(conOut(), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: several lines in one burst all run in order");
  unit_assert_true(conSetup(false));
  conioClearOutput();
  conioInput("pwd\rversion\r");
  conRun();
  out = conOut();
  unit_assert_equal(countOf(out, CON_PROMPT), 0x2u);
  unit_assert_true(has(out, "\r\n/\r\n"));
  unit_assert_true(has(out, "Version: " OS_VERSION_STRING "\r\n"));
  unit_assert_true(__PointerIsNotNull__(strstr(out, "Version: ")) && (strstr(out, "/\r\n") < strstr(out, "Version: ")));
  unit_end();


  unit_begin("con: backspace at an empty line prints nothing");
  unit_assert_true(conSetup(false));
  conioInput("\b\b");
  conioInputBytes((const Byte_t *) "\x7f", 0x1u);
  conRun();
  unit_assert_equal(conio.outLen, 0x0u);
  unit_assert_true(same(conCmd("pwd"), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: backspace removes the last typed character");
  unit_assert_true(conSetup(false));
  out = conCmd("echo abc\b\bX");
  unit_assert_true(has(out, "\r\naX\r\n"));
  unit_end();


  unit_begin("con: DEL removes the last typed character");
  unit_assert_true(conSetup(false));
  out = conCmd("echo abc\x7f\x7fY");
  unit_assert_true(has(out, "\r\naY\r\n"));
  unit_end();


  unit_begin("con: backspace is echoed as BS space BS");
  unit_assert_true(conSetup(false));
  conioInput("ab\b");
  conRun();
  unit_assert_true(same(conOut(), CON_TYPED("ab" CON_BS_ECHO)));
  unit_end();


  unit_begin("con: extra backspaces stop at the start of the line");
  unit_assert_true(conSetup(false));
  out = conCmd("ab\b\b\b\b\bpwd");
  unit_assert_true(has(out, "\r\n/\r\n"));
  unit_assert_false(has(out, "Unknown"));
#if defined(CONFIG_CONSOLE_ECHO_ENABLED)
  unit_assert_equal(countOf(out, CON_BS_ECHO), 0x2u);
#endif /* if defined(CONFIG_CONSOLE_ECHO_ENABLED) */
  unit_end();


  unit_begin("con: control characters are ignored, not echoed");
  unit_assert_true(conSetup(false));
  conioClearOutput();
  odd[0x0u] = 0x01u;
  odd[0x1u] = 0x07u;
  odd[0x2u] = 0x0Bu;
  odd[0x3u] = 0x0Cu;
  odd[0x4u] = 0x1Bu;
  odd[0x5u] = 0x1Fu;
  odd[0x6u] = 0x00u;
  conioInput("pw");
  conioInputBytes(odd, 0x7u);
  conioInput("d\r");
  conRun();
  unit_assert_true(same(conOut(), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: bytes with the high bit set are ignored");
  unit_assert_true(conSetup(false));
  conioClearOutput();
  odd[0x0u] = 0x80u;
  odd[0x1u] = 0xC3u;
  odd[0x2u] = 0xA9u;
  odd[0x3u] = 0xFFu;
  conioInput("pw");
  conioInputBytes(odd, 0x4u);
  conioInput("d\r");
  conRun();
  unit_assert_true(same(conOut(), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: printable boundary characters are accepted");
  unit_assert_true(conSetup(false));
  unit_assert_true(has(conCmd("echo ~ !"), "\r\n~ !\r\n"));
  unit_end();


#if CONFIG_CONSOLE_MAX_COMMAND_LENGTH > 0x8u


  /* config.h: CONFIG_CONSOLE_MAX_COMMAND_LENGTH "specifies the maximum number
   * of characters that can be entered in a single command line". A line of
   * exactly that many characters must be kept whole. */
  unit_begin("con: line of exactly MAX characters is kept whole");
  unit_assert_true(conSetup(false));
  conBuildLine("echo ", 'x', CONFIG_CONSOLE_MAX_COMMAND_LENGTH);
  memset(conExpect, 0x0, sizeof(conExpect));
  strcpy(conExpect, "\r\n");
  strcat(conExpect, &conLine[0x5u]);
  strcat(conExpect, "\r\n");
  out = conCmd(conLine);
  unit_assert_true(has(out, conExpect));
  unit_end();


  unit_begin("con: line of MAX-1 characters is kept whole");
  unit_assert_true(conSetup(false));
  conBuildLine("echo ", 'x', CONFIG_CONSOLE_MAX_COMMAND_LENGTH - 0x1u);
  memset(conExpect, 0x0, sizeof(conExpect));
  strcpy(conExpect, "\r\n");
  strcat(conExpect, &conLine[0x5u]);
  strcat(conExpect, "\r\n");
  out = conCmd(conLine);
  unit_assert_true(has(out, conExpect));
  unit_end();


  /* config.h: "Commands exceeding this length will be rejected or truncated."
   * Either way the over-long text must not reach the command, and the console
   * must be fine afterwards. */
  unit_begin("con: over-long line is cut off and the next line works");
  unit_assert_true(conSetup(false));
  conBuildLine("echo ", 'y', CONFIG_CONSOLE_MAX_COMMAND_LENGTH + 0x1u);
  memset(conExpect, 0x0, sizeof(conExpect));
  strcpy(conExpect, "\r\n");
  strcat(conExpect, &conLine[0x5u]);
  strcat(conExpect, "\r\n");
  out = conCmd(conLine);
  unit_assert_false(has(out, conExpect));
  unit_assert_true(same(conCmd("pwd"), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  conBuildLine("echo ", 'z', CON_LINE_BYTES);
  len = strlen(conCmd(conLine));
  unit_assert_true(0x0u < len);
  unit_assert_true(same(conCmd("pwd"), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();
#endif /* if CONFIG_CONSOLE_MAX_COMMAND_LENGTH > 0x8u */


  unit_begin("con: arguments do not leak into the next command");
  unit_assert_true(conSetup(false));
  out = conCmd("echo first");
  unit_assert_true(has(out, "\r\nfirst\r\n"));
  out = conCmd("echo");
  unit_assert_false(has(out, "first"));
#if defined(CONFIG_CONSOLE_ECHO_ENABLED)
  unit_assert_true(has(out, "Echo disabled.\r\n"));
#else /* if defined(CONFIG_CONSOLE_ECHO_ENABLED) */
  unit_assert_true(has(out, "Echo enabled.\r\n"));
#endif /* if defined(CONFIG_CONSOLE_ECHO_ENABLED) */
  unit_end();
}


static void sectionConsoleCommands(void) {
  const char *out = null;
  Task_t *taskA = null;
  Task_t *taskB = null;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;
  Word_t round = 0x0u;


  unit_begin("con: help lists all thirteen commands");
  unit_assert_true(conSetup(false));
  out = conCmd("help");
  unit_assert_true(has(out, "\r\nAvailable commands:\r\n"));
  unit_assert_true(has(out, "  help - "));
  unit_assert_true(has(out, "  version - "));
  unit_assert_true(has(out, "  tasks - "));
  unit_assert_true(has(out, "  mem - "));
  unit_assert_true(has(out, "  clear - "));
  unit_assert_true(has(out, "  echo - "));
  unit_assert_true(has(out, "  ls - "));
  unit_assert_true(has(out, "  cd - "));
  unit_assert_true(has(out, "  pwd - "));
  unit_assert_true(has(out, "  cat - "));
  unit_assert_true(has(out, "  mv - "));
  unit_assert_true(has(out, "  rm - "));
  unit_assert_true(has(out, "  mkdir - "));
  unit_assert_equal(countOf(out, " - "), 0xDu);
  unit_assert_true(endsWith(out, CON_PROMPT));
  unit_end();


  unit_begin("con: help ignores arguments");
  unit_assert_true(conSetup(false));
  out = conCmd("help me");
  unit_assert_true(has(out, "\r\nAvailable commands:\r\n"));
  unit_assert_equal(countOf(out, " - "), 0xDu);
  unit_end();


  unit_begin("con: version prints the OS version string");
  unit_assert_true(conSetup(false));
  out = conCmd("version");
  unit_assert_true(has(out, "\r\nHeliOS Embedded Operating System\r\nVersion: " OS_VERSION_STRING "\r\n"));
  unit_assert_true(has(out, "License: GPL-2.0-or-later\r\n"));
  unit_assert_true(endsWith(out, CON_PROMPT));
  unit_end();


  unit_begin("con: clear sends exactly the clear-screen sequence");
  unit_assert_true(conSetup(false));
  unit_assert_true(same(conCmd("clear"), CON_TYPED("clear") "\r\n\x1b[2J\x1b[H" CON_PROMPT));
  unit_end();


  unit_begin("con: echo prints its arguments exactly");
  unit_assert_true(conSetup(false));
  unit_assert_true(same(conCmd("echo hello world"), CON_TYPED("echo hello world") "\r\nhello world\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: echo keeps spacing inside its arguments");
  unit_assert_true(conSetup(false));
  unit_assert_true(has(conCmd("echo a  b   c"), "\r\na  b   c\r\n"));
  unit_end();


  unit_begin("con: echo with no arguments toggles typed-character echo");
  unit_assert_true(conSetup(false));
#if defined(CONFIG_CONSOLE_ECHO_ENABLED)
  unit_assert_true(same(conCmd("echo"), "echo\r\nEcho disabled.\r\n" CON_PROMPT));
  conioClearOutput();
  conioInput("xyz");
  conRun();
  unit_assert_equal(conio.outLen, 0x0u);
  conioInput("\b\b\b");
  conRun();
  unit_assert_equal(conio.outLen, 0x0u);
  unit_assert_true(same(conCmd("echo"), "\r\nEcho enabled.\r\n" CON_PROMPT));
  conioClearOutput();
  conioInput("xyz");
  conRun();
  unit_assert_true(same(conOut(), "xyz"));
#else /* if defined(CONFIG_CONSOLE_ECHO_ENABLED) */
  unit_assert_true(same(conCmd("echo"), "\r\nEcho enabled.\r\n" CON_PROMPT));
  unit_assert_true(same(conCmd("echo"), "echo\r\nEcho disabled.\r\n" CON_PROMPT));
#endif /* if defined(CONFIG_CONSOLE_ECHO_ENABLED) */
  unit_end();


  unit_begin("con: pwd prints the root directory at start");
  unit_assert_true(conSetup(false));
  unit_assert_true(same(conCmd("pwd"), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: mem prints every statistic and leaks nothing");
  unit_assert_true(conSetup(false));
  used = heapUsed();
  live = kernelLive();
  out = conCmd("mem");
  unit_assert_true(has(out, "\r\nMemory Statistics:\r\n"));
  unit_assert_true(has(out, "  Available Space:  0x"));
  unit_assert_true(has(out, "  Free Blocks:      0x"));
  unit_assert_true(has(out, "  Largest Free:     0x"));
  unit_assert_true(has(out, "  Smallest Free:    0x"));
  unit_assert_false(has(out, "Error"));
  unit_assert_equal(heapUsed(), used);
  unit_assert_equal(kernelLive(), live);
  unit_end();


  unit_begin("con: tasks lists each task with its state");
  unit_assert_true(conSetup(false));
  unit_assert_ok(xTaskCreate(&taskA, (const Byte_t *) "CONTASKA", conTaskMain, null));
  unit_assert_ok(xTaskCreate(&taskB, (const Byte_t *) "CONTASKB", conTaskMain, null));
  unit_assert_ok(xTaskResume(taskB));
  used = heapUsed();
  out = conCmd("tasks");
  unit_assert_true(has(out, "\r\nTask List:\r\n  ID   State      Runtime\r\n  ---- ---------- --------\r\n"));
  unit_assert_equal(countOf(out, "Suspended  "), 0x1u);
  unit_assert_equal(countOf(out, "Running    "), 0x1u);
  unit_assert_false(has(out, "Error"));
  unit_assert_equal(heapUsed(), used);
  unit_end();


  unit_begin("con: commands without a filesystem report it");
  unit_assert_true(conSetup(false));
  unit_assert_true(has(conCmd("ls"), CON_NOT_MOUNTED_TEXT "\r\n"));
  unit_assert_true(has(conCmd("ls /"), CON_NOT_MOUNTED_TEXT "\r\n"));
  unit_assert_true(has(conCmd("cd /"), CON_NOT_MOUNTED_TEXT "\r\n"));
  unit_assert_true(has(conCmd("cat /hello.txt"), CON_NOT_MOUNTED_TEXT "\r\n"));
  unit_assert_true(has(conCmd("mv /a.txt /b.txt"), CON_NOT_MOUNTED_TEXT "\r\n"));
  unit_assert_true(has(conCmd("rm /a.txt"), CON_NOT_MOUNTED_TEXT "\r\n"));
  unit_assert_true(has(conCmd("mkdir /d"), CON_NOT_MOUNTED_TEXT "\r\n"));
  unit_assert_true(same(conCmd("pwd"), CON_TYPED("pwd") "\r\n/\r\n" CON_PROMPT));
  unit_end();


  unit_begin("con: repeated commands leak no memory");
  unit_assert_true(conSetup(false));

  for(round = 0x0u; round < 0x3u; round++) {
    if(0x1u == round) {
      used = heapUsed();
      live = kernelLive();
    }

    (void) conCmd("help");
    (void) conCmd("version");
    (void) conCmd("pwd");
    (void) conCmd("echo hi");
    (void) conCmd("mem");
    (void) conCmd("clear");
    (void) conCmd("zzz");
    (void) conCmd("");
    (void) conCmd("ls");
  }

  unit_assert_equal(heapUsed(), used);
  unit_assert_equal(kernelLive(), live);
  unit_end();
}


static void sectionConsoleFs(void) {
  const char *out = null;
  Size_t used = 0x0u;
  Size_t i = 0x0u;
  static char bigShown[CON_BIG_BYTES + 0x4u];


  unit_begin("con: cd to an absolute directory changes pwd");
  unit_assert_true(conSetup(true));
  unit_assert_true(same(conCmd("cd " CON_SUB_DIR), CON_TYPED("cd " CON_SUB_DIR) "\r\n" CON_PROMPT));
  unit_assert_true(has(conCmd("pwd"), "\r\n" CON_SUB_DIR "\r\n"));
  unit_end();


  unit_begin("con: cd relative then cd .. returns to the parent");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  unit_assert_true(has(conCmd("pwd"), "\r\n/sub\r\n"));
  (void) conCmd("cd ..");
  unit_assert_true(has(conCmd("pwd"), "\r\n/\r\n"));
  unit_end();


  unit_begin("con: cd to a missing directory fails, pwd unchanged");
  unit_assert_true(conSetup(true));
  out = conCmd("cd /nowhere");
  unit_assert_true(has(out, "Error: Directory not found.\r\n"));
  unit_assert_true(has(conCmd("pwd"), "\r\n/\r\n"));
  unit_end();


  /* cd is "Change directory": a regular file is not a directory. */
  unit_begin("con: cd into a regular file is refused");
  unit_assert_true(conSetup(true));
  out = conCmd("cd " CON_TEXT_FILE);
  unit_assert_true(has(out, "Error: Directory not found.\r\n"));
  unit_assert_true(has(conCmd("pwd"), "\r\n/\r\n"));
  unit_end();


  unit_begin("con: cd with no argument returns to root");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd /sub");
  (void) conCmd("cd");
  unit_assert_true(has(conCmd("pwd"), "\r\n/\r\n"));
  unit_end();


  unit_begin("con: cd .. at root stays at root");
  unit_assert_true(conSetup(true));
  out = conCmd("cd ..");
  unit_assert_false(has(out, "Error"));
  unit_assert_true(has(conCmd("pwd"), "\r\n/\r\n"));
  unit_end();


  unit_begin("con: mkdir creates a directory cd can enter");
  unit_assert_true(conSetup(true));
  unit_assert_true(same(conCmd("mkdir /newdir"), CON_TYPED("mkdir /newdir") "\r\n" CON_PROMPT));
  (void) conCmd("cd /newdir");
  unit_assert_true(has(conCmd("pwd"), "\r\n/newdir\r\n"));
  unit_end();


  unit_begin("con: mkdir with a relative path uses the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  out = conCmd("mkdir deep");
  unit_assert_false(has(out, "Error"));
  out = conCmd("cd /sub/deep");
  unit_assert_false(has(out, "Error"));
  unit_assert_true(has(conCmd("pwd"), "\r\n/sub/deep\r\n"));
  unit_end();


  unit_begin("con: mkdir without a name reports it");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("mkdir"), "Error: No directory specified.\r\n"));
  unit_end();


  unit_begin("con: mkdir of an existing name fails");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("mkdir " CON_SUB_DIR), "Error: Unable to create directory.\r\n"));
  unit_end();


  unit_begin("con: cat prints a file with LF turned into CR LF");
  unit_assert_true(conSetup(true));
  out = conCmd("cat " CON_TEXT_FILE);
  unit_assert_true(same(out, CON_TYPED("cat " CON_TEXT_FILE) "\r\n" CON_TEXT_SHOWN CON_PROMPT));
  unit_end();


  unit_begin("con: cat with a relative path uses the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  out = conCmd("cat inner.txt");
  unit_assert_true(has(out, "\r\n" CON_INNER_BODY "\r\n"));
  unit_assert_false(has(out, "Error"));
  unit_end();


  /* The console frees what it allocates; a cat must not use up heap. */
  unit_begin("con: cat leaks no heap memory");
  unit_assert_true(conSetup(true));
  used = heapUsed();
  (void) conCmd("cat " CON_TEXT_FILE);
  unit_assert_equal(heapUsed(), used);
  (void) conCmd("cat " CON_BIG_FILE);
  unit_assert_equal(heapUsed(), used);
  unit_end();


  unit_begin("con: cat prints every byte of a multi-chunk file");
  unit_assert_true(conSetup(true));
  memset(bigShown, 0x0, sizeof(bigShown));
  memcpy(bigShown, "\r\n", 0x2u);

  for(i = 0x0u; i < (CON_BIG_BYTES - 0x1u); i++) {
    bigShown[0x2u + i] = (char) conBigBody[i];
  }

  memcpy(&bigShown[0x2u + CON_BIG_BYTES - 0x1u], "\r\n", 0x2u);
  out = conCmd("cat " CON_BIG_FILE);
  unit_assert_true(has(out, bigShown));
  unit_assert_true(endsWith(out, CON_PROMPT));
  unit_end();


  unit_begin("con: cat of an empty file says so");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("cat " CON_EMPTY_FILE), "\r\n(empty file)\r\n"));
  unit_end();


  unit_begin("con: cat without a file name reports it");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("cat"), "Error: No file specified.\r\n"));
  unit_end();


  unit_begin("con: cat of a missing file reports it");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("cat /missing.txt"), "Error: Unable to open file.\r\n"));
  unit_end();


  unit_begin("con: cat of a directory reports an error");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("cat " CON_SUB_DIR), "Error: "));
  unit_end();


  unit_begin("con: rm deletes a file");
  unit_assert_true(conSetup(true));
  unit_assert_true(same(conCmd("rm " CON_TEXT_FILE), CON_TYPED("rm " CON_TEXT_FILE) "\r\n" CON_PROMPT));
  unit_assert_true(has(conCmd("cat " CON_TEXT_FILE), "Error: Unable to open file.\r\n"));
  unit_end();


  unit_begin("con: rm with a relative path uses the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  unit_assert_false(has(conCmd("rm inner.txt"), "Error"));
  unit_assert_true(has(conCmd("cat " CON_INNER_FILE), "Error: Unable to open file.\r\n"));
  unit_end();


  /* cat, rm and mkdir resolve "." and ".." against the working directory,
   * as cd, ls and mv do */
  unit_begin("con: cat resolves .. against the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  out = conCmd("cat ../hello.txt");
  unit_assert_true(has(out, CON_TEXT_SHOWN));
  unit_assert_false(has(out, "Error"));
  unit_end();


  unit_begin("con: rm resolves . against the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  unit_assert_false(has(conCmd("rm ./inner.txt"), "Error"));
  unit_assert_true(has(conCmd("cat " CON_INNER_FILE), "Error: Unable to open file.\r\n"));
  unit_end();


  unit_begin("con: mkdir resolves .. against the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  unit_assert_false(has(conCmd("mkdir ../top"), "Error"));
  unit_assert_false(has(conCmd("cd /top"), "Error"));
  unit_assert_true(has(conCmd("pwd"), "\r\n/top\r\n"));
  unit_end();


  unit_begin("con: rm without a file name reports it");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("rm"), "Error: No file specified.\r\n"));
  unit_end();


  unit_begin("con: rm of a missing file reports it");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("rm /missing.txt"), "Error: Unable to remove file.\r\n"));
  unit_end();


  unit_begin("con: mv renames a file");
  unit_assert_true(conSetup(true));
  unit_assert_true(same(conCmd("mv " CON_TEXT_FILE " /bye.txt"), CON_TYPED("mv " CON_TEXT_FILE " /bye.txt") "\r\n" CON_PROMPT));
  unit_assert_true(has(conCmd("cat /bye.txt"), "\r\n" CON_TEXT_SHOWN));
  unit_assert_true(has(conCmd("cat " CON_TEXT_FILE), "Error: Unable to open file.\r\n"));
  unit_end();


  unit_begin("con: mv with one argument prints usage");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("mv " CON_TEXT_FILE), "Error: Usage: mv <source> <destination>\r\n"));
  unit_assert_true(has(conCmd("mv"), "Error: Usage: mv <source> <destination>\r\n"));
  unit_end();


  /* cat, rm and mkdir resolve relative paths against the working directory;
   * mv must do the same. */
  unit_begin("con: mv with relative paths uses the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  unit_assert_false(has(conCmd("mv inner.txt moved.txt"), "Error"));
  unit_assert_true(has(conCmd("cat /sub/moved.txt"), "\r\n" CON_INNER_BODY "\r\n"));
  unit_end();


  unit_begin("con: mv of a missing file reports it");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("mv /missing.txt /other.txt"), "Error: Unable to rename/move file.\r\n"));
  unit_end();


  unit_begin("con: ls lists the root directory");
  unit_assert_true(conSetup(true));
  out = conCmd("ls");
  unit_assert_true(has(out, "\r\nDirectory listing for: /\r\n"));
  unit_assert_true(hasNoCase(out, "[DIR]  sub\r\n"));
  unit_assert_true(hasNoCase(out, "[FILE] hello.txt (0xC bytes)\r\n"));
  unit_assert_true(hasNoCase(out, "[FILE] empty.txt (0x0 bytes)\r\n"));
  unit_assert_true(endsWith(out, CON_PROMPT));
  unit_end();


  unit_begin("con: ls of an absolute directory lists it");
  unit_assert_true(conSetup(true));
  out = conCmd("ls " CON_SUB_DIR);
  unit_assert_true(hasNoCase(out, "[FILE] inner.txt"));
  unit_assert_false(hasNoCase(out, "hello.txt"));
  unit_end();


  unit_begin("con: ls with no argument lists the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  out = conCmd("ls");
  unit_assert_true(has(out, "Directory listing for: /sub\r\n"));
  unit_assert_true(hasNoCase(out, "[FILE] inner.txt"));
  unit_end();


  /* Like cd, cat, rm and mkdir, a relative ls argument is relative to the
   * working directory: "." in /sub is /sub, not the root directory. */
  unit_begin("con: ls with a relative path uses the cwd");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd sub");
  out = conCmd("ls .");
  unit_assert_false(has(out, "Error"));
  unit_assert_true(hasNoCase(out, "[FILE] inner.txt"));
  unit_assert_false(hasNoCase(out, "hello.txt"));
  unit_end();


  unit_begin("con: ls of a missing directory reports it");
  unit_assert_true(conSetup(true));
  unit_assert_true(has(conCmd("ls /nowhere"), "Error: Unable to open directory.\r\n"));
  unit_end();


  unit_begin("con: ls leaks no heap memory");
  unit_assert_true(conSetup(true));
  used = heapUsed();
  (void) conCmd("ls");
  (void) conCmd("ls /sub");
  unit_assert_equal(heapUsed(), used);
  unit_end();
}


static void sectionConsoleLifecycle(void) {
  const char *out = null;
  Device_t *dev = null;
  Size_t used = 0x0u;
  HalfWord_t live = 0x0u;


  unit_begin("con: xConsoleInit restores the default echo mode");
  unit_assert_true(conSetup(false));
  (void) conCmd("echo");
  unit_assert_ok(xConsoleInit());
  conRun();
  conioClearOutput();
  conioInput("ab");
  conRun();
  unit_assert_true(same(conOut(), CON_TYPED("ab")));
  unit_end();


  unit_begin("con: xConsoleInit discards a partly typed line");
  unit_assert_true(conSetup(false));
  conioInput("ec");
  conRun();
  unit_assert_ok(xConsoleInit());
  conRun();
  out = conCmd("ho hi");
  unit_assert_true(has(out, "Unknown command: ho\r\n"));
  unit_end();


  unit_begin("con: xConsoleInit resets the working directory");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd /sub");
  unit_assert_ok(xConsoleInit());
  conRun();
  unit_assert_true(has(conCmd("pwd"), "\r\n/\r\n"));
  unit_end();


  /* HeliOS.h: the console mounts the filesystem "when the character device
   * becomes ready". Re-initializing while a volume is mounted must not leave
   * the console without one. */
  unit_begin("con: xConsoleInit while mounted keeps the FS usable");
  unit_assert_true(conSetup(true));
  unit_assert_ok(xConsoleInit());
  conioClearOutput();
  conRun();
  out = conOut();
  unit_assert_true(has(out, CON_MOUNTED_TEXT));
  unit_assert_true(has(conCmd("cat " CON_TEXT_FILE), "\r\n" CON_TEXT_SHOWN));
  unit_end();


  unit_begin("con: no output while the character device is suspended");
  unit_assert_true(conSetup(false));
  dev = charDevice();
  unit_assert_not_null(dev);

  if(__PointerIsNotNull__(dev)) {
    dev->state = DeviceStateSuspended;
    conioInput("pwd\r");
    conRun();
    unit_assert_equal(conio.outLen, 0x0u);
    dev->state = DeviceStateRunning;
  }

  unit_end();


  /* The console connects only to a CHARDEV0 that can do I/O: until
   * CHAR_CMD_CONFIG succeeds nothing is printed, and the banner then appears
   * on the next pass instead of being lost. */
  unit_begin("con: waits for CHARDEV0 to be available before the banner");
  unit_assert_true(charDevSetup(false));
  unit_assert_ok(xConsoleInit());
  vConsoleTask(null, null);
  vConsoleTask(null, null);
  unit_assert_equal(conio.outLen, 0x0u);
  unit_assert_equal(conio.writeCalls, 0x0u);
  unit_assert_true(charDevAttach());
  vConsoleTask(null, null);
  unit_assert_true(has(conOut(), "HeliOS"));
  unit_assert_true(has(conOut(), CON_PROMPT));
  conioClearOutput();
  vConsoleTask(null, null);
  unit_assert_equal(conio.outLen, 0x0u);
  unit_end();


  unit_begin("con: an unavailable CHARDEV0 disconnects and reconnects the console");
  unit_assert_true(conSetup(false));
  dev = charDevice();
  unit_assert_not_null(dev);

  if(__PointerIsNotNull__(dev)) {
    dev->available = false;
    conioInput("pwd\r");
    conRun();
    unit_assert_equal(conio.outLen, 0x0u);
    dev->available = true;
    conioInput("\r");
    conRun();
    unit_assert_true(has(conOut(), "HeliOS"));
  }

  unit_end();


  unit_begin("con: disconnect discards a partly typed line");
  unit_assert_true(conSetup(false));
  conioInput("ec");
  conRun();
  dev = charDevice();
  unit_assert_not_null(dev);

  if(__PointerIsNotNull__(dev)) {
    dev->state = DeviceStateSuspended;
    vConsoleTask(null, null);
    dev->state = DeviceStateRunning;
    vConsoleTask(null, null);
  }

  out = conCmd("ho hi");
  unit_assert_true(has(out, "Unknown command: ho\r\n"));
  unit_end();


  unit_begin("con: reconnect shows the banner and remounts the FS");
  unit_assert_true(conSetup(true));
  (void) conCmd("cd /sub");
  dev = charDevice();
  unit_assert_not_null(dev);

  if(__PointerIsNotNull__(dev)) {
    dev->state = DeviceStateSuspended;
    vConsoleTask(null, null);
    dev->state = DeviceStateRunning;
    conioClearOutput();
    vConsoleTask(null, null);
  }

  out = conOut();
  unit_assert_true(has(out, CON_BANNER_TEXT));
  unit_assert_true(has(out, CON_MOUNTED_TEXT));
  unit_assert_true(has(conCmd("cat " CON_TEXT_FILE), "\r\n" CON_TEXT_SHOWN));
  unit_end();


  unit_begin("con: disconnect and reconnect leak no memory");
  unit_assert_true(conSetup(true));
  used = heapUsed();
  live = kernelLive();
  dev = charDevice();
  unit_assert_not_null(dev);

  if(__PointerIsNotNull__(dev)) {
    dev->state = DeviceStateSuspended;
    vConsoleTask(null, null);
    dev->state = DeviceStateRunning;
    vConsoleTask(null, null);
  }

  unit_assert_equal(heapUsed(), used);
  unit_assert_equal(kernelLive(), live);
  unit_end();
  reset();
}


/* ============================================================================
 * ENTRY POINT
 * ============================================================================
 */
void device_contract_harness(void) {
  sectionRegistration();
  sectionAvailable();
  sectionInit();
  sectionConfig();
  sectionWrite();
  sectionSimpleWrite();
  sectionSimpleRead();
  sectionRead();
  sectionStateMode();
  sectionCharDevice();
  sectionRamDisk();
  sectionBlockDevice();
  sectionDriverAvailable();
  sectionFailedSizes();
  sectionConsoleBasics();
  sectionConsoleCommands();
  sectionConsoleFs();
  sectionConsoleLifecycle();
  reset();

  return;
}
