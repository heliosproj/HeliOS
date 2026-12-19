/*UNCRUSTIFY-OFF*/
/**
 * @file char_driver.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Character device driver (CHARDEV0) for serial I/O
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "char_driver.h"
static CharDeviceState_t state = {
  0x0u
};


Return_t TO_FUNCTION(DEVICE_NAME, _self_register)(void) {
  FUNCTION_ENTER;

  if(OK(__RegisterDevice__(DEVICE_UID,
    (Byte_t *) TO_LITERAL(DEVICE_NAME),
    DEVICE_STATE,
    DEVICE_MODE,
    TO_FUNCTION(DEVICE_NAME, _init),
    TO_FUNCTION(DEVICE_NAME, _config),
    TO_FUNCTION(DEVICE_NAME, _read),
    TO_FUNCTION(DEVICE_NAME, _write),
    TO_FUNCTION(DEVICE_NAME, _simple_read),
    TO_FUNCTION(DEVICE_NAME, _simple_write)))) {
    __ReturnOk__();
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _init)(Device_t *device_) {
  FUNCTION_ENTER;
  __CharDeviceReleaseBuffers__();
  state.initialized = false;
  state.ioDriverUID = 0x0u;
  state.protocol = 0x0u;
  state.lineMode = CHAR_LINE_RAW;
  state.baudRate = 0x0u;
  state.rxBufferSize = 0x0u;
  state.txBufferSize = 0x0u;
  state.rxBuffer = null;
  state.txBuffer = null;
  state.rxHead = 0x0u;
  state.rxTail = 0x0u;
  state.txHead = 0x0u;
  state.txTail = 0x0u;
  state.currentByteCount = 0x0u;
  state.currentTransferMode = CHAR_IO_MODE_BLOCKING;
  device_->available = false;
  __ReturnOk__();
  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _config)(Device_t *device_, Size_t *size_, Addr_t *config_) {
  FUNCTION_ENTER;

  if(__PointerIsNotNull__(config_) && __PointerIsNotNull__(size_)) {
    Byte_t command = *(Byte_t *) config_;

    switch(command) {
    case CHAR_CMD_CONFIG:

      if(*size_ >= sizeof(CharDeviceConfig_t)) {
        CharDeviceConfig_t *cfg = (CharDeviceConfig_t *) config_;
        HalfWord_t rxBufferSize = (0x0u == cfg->rxBufferSize) ? CONFIG_CHAR_DEFAULT_RX_BUFFER_SIZE : cfg->rxBufferSize;
        HalfWord_t txBufferSize = (0x0u == cfg->txBufferSize) ? CONFIG_CHAR_DEFAULT_TX_BUFFER_SIZE : cfg->txBufferSize;
        Byte_t *rxBuffer = null;
        Byte_t *txBuffer = null;
        Base_t ioAvailable = false;

        if((CHAR_PROTOCOL_RAW != cfg->protocol) || (device_->uid == cfg->ioDriverUID) || ERROR(xDeviceIsAvailable(cfg->ioDriverUID, &ioAvailable)) || (false ==
          ioAvailable)) {
          __AssertOnElse__();
        } else if(CHAR_LINE_RAW == cfg->lineMode) {
          __CharDeviceReleaseBuffers__();
          __CharDeviceApplyConfig__(cfg, rxBufferSize, txBufferSize);
          device_->available = true;
          __ReturnOk__();
        } else if(CHAR_LINE_COOKED == cfg->lineMode) {
          if(OK(__KernelAllocateMemory__((volatile Addr_t **) &rxBuffer, rxBufferSize))) {
            if(OK(__KernelAllocateMemory__((volatile Addr_t **) &txBuffer, txBufferSize))) {
              __CharDeviceReleaseBuffers__();
              state.rxBuffer = rxBuffer;
              state.txBuffer = txBuffer;
              __CharDeviceApplyConfig__(cfg, rxBufferSize, txBufferSize);
              device_->available = true;
              __ReturnOk__();
            } else {
              __KernelFreeMemory__(rxBuffer);
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }
        } else {
          __AssertOnElse__();
        }
      } else {
        __AssertOnElse__();
      }

      break;

    case CHAR_CMD_SET_PARAMS:

      if(*size_ >= sizeof(CharDeviceCommand_t)) {
        CharDeviceCommand_t *cmd = (CharDeviceCommand_t *) config_;

        state.currentByteCount = cmd->byteCount;
        state.currentTransferMode = cmd->transferMode;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }

      break;

    case CHAR_CMD_GET_INFO:

      if(*size_ >= sizeof(CharDeviceInfo_t)) {
        CharDeviceInfo_t *info = (CharDeviceInfo_t *) config_;

        info->protocol = state.protocol;
        info->lineMode = state.lineMode;
        info->baudRate = state.baudRate;

        if(CHAR_LINE_COOKED == state.lineMode) {
          info->rxBytesAvailable = __CircularBufferAvailable__(state.rxHead, state.rxTail, state.rxBufferSize);
          info->txBytesFree = __CircularBufferSpace__(state.txHead, state.txTail, state.txBufferSize);
        } else {
          CharIOStatus_t ioStatus;
          Size_t statusSize = sizeof(CharIOStatus_t);

          ioStatus.command = CHAR_IO_CMD_GET_STATUS;

          if(OK(__DeviceConfigDevice__(state.ioDriverUID, &statusSize, (Addr_t *) &ioStatus))) {
            info->rxBytesAvailable = ioStatus.rxBytesAvailable;
            info->txBytesFree = ioStatus.txBytesFree;
          } else {
            info->rxBytesAvailable = 0x0u;
            info->txBytesFree = 0x0u;
          }
        }

        info->isInitialized = state.initialized;
        info->isConnected = true;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }

      break;

    default:
      __AssertOnElse__();
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _read)(Device_t *device_, Size_t *size_, Addr_t **data_) {
  FUNCTION_ENTER;
  Byte_t *charData = null;
  Size_t bytesRead = 0x0u;

  (void) device_;

  if(__PointerIsNotNull__(size_) && ((Size_t) ((HalfWord_t) *size_) == *size_) && __PointerIsNotNull__(data_) && state.initialized) {
    if(CHAR_PROTOCOL_RAW == state.protocol) {
      if(0x0u < *size_) {
        state.currentByteCount = (HalfWord_t) *size_;
      }

      if(OK(__CharDeviceReadRAW__(&charData, &bytesRead))) {
        *data_ = charData;
        *size_ = bytesRead;
        __ReturnOk__();
      } else {
      }
    } else {
      __AssertOnElse__();
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _write)(Device_t *device_, Size_t *size_, Addr_t *data_) {
  FUNCTION_ENTER;
  (void) device_;

  if(__PointerIsNotNull__(size_) && (0x0u < *size_) && ((Size_t) ((HalfWord_t) *size_) == *size_) && __PointerIsNotNull__(data_) && state.initialized) {
    if(CHAR_PROTOCOL_RAW == state.protocol) {
      state.currentByteCount = (HalfWord_t) *size_;

      if(OK(__CharDeviceWriteRAW__((Byte_t *) data_))) {
        __ReturnOk__();
      } else {
      }
    } else {
      __AssertOnElse__();
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _simple_read)(Device_t *device_, Byte_t *data_) {
  FUNCTION_ENTER;
  (void) device_;

  if(__PointerIsNotNull__(data_) && state.initialized) {
    Byte_t *byteData = null;
    Size_t bytesRead = 0x0u;

    state.currentByteCount = CHAR_SINGLE_BYTE_COUNT;

    if(OK(__CharDeviceReadRAW__(&byteData, &bytesRead))) {
      if(bytesRead > 0x0u) {
        *data_ = byteData[0x0u];
        __KernelFreeMemory__(byteData);
        __ReturnOk__();
      } else {
        if(null != byteData) {
          __KernelFreeMemory__(byteData);
        }

        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _simple_write)(Device_t *device_, Byte_t data_) {
  FUNCTION_ENTER;
  (void) device_;

  if(state.initialized) {
    state.currentByteCount = CHAR_SINGLE_BYTE_COUNT;

    if(OK(__CharDeviceWriteRAW__(&data_))) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t __PrepareCharIORequest__(const Byte_t operation_,
  CharIORequest_t **request_,
  Size_t *configSize_) {
  FUNCTION_ENTER;
  Byte_t *ioConfig = null;

  if(OK(__KernelAllocateMemory__((volatile Addr_t **) &ioConfig, sizeof(CharIORequest_t)))) {
    CharIORequest_t *request = (CharIORequest_t *) ioConfig;

    request->command = CHAR_IO_CMD_SET_REQUEST;
    request->operation = operation_;
    request->byteCount = state.currentByteCount;
    request->transferMode = state.currentTransferMode;
    request->timeoutMs = CHAR_DEFAULT_TIMEOUT_MS;
    *request_ = request;
    *configSize_ = sizeof(CharIORequest_t);
    __ReturnOk__();
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t __CharDeviceReadRAW__(Byte_t **data_,
  Size_t *bytesRead_) {
  FUNCTION_ENTER;
  Size_t requestSize = (Size_t) state.currentByteCount;
  Byte_t *buffer = null;
  CharIORequest_t *request = null;
  Size_t configSize = 0x0u;

  if(OK(__PrepareCharIORequest__(CHAR_IO_OP_READ, &request, &configSize))) {
    if(OK(__DeviceConfigDevice__(state.ioDriverUID, &configSize, (Addr_t *) request))) {
      if(OK(__DeviceRead__(state.ioDriverUID, &requestSize, (Addr_t **) &buffer))) {
        *data_ = buffer;
        *bytesRead_ = requestSize;
        __KernelFreeMemory__(request);
        __ReturnOk__();
      } else {
        __KernelFreeMemory__(request);
      }
    } else {
      __KernelFreeMemory__(request);
    }
  } else {
  }

  FUNCTION_EXIT;
}


Return_t __CharDeviceWriteRAW__(const Byte_t *data_) {
  FUNCTION_ENTER;
  Size_t writeSize = (Size_t) state.currentByteCount;
  CharIORequest_t *request = null;
  Size_t configSize = 0x0u;

  if(OK(__PrepareCharIORequest__(CHAR_IO_OP_WRITE, &request, &configSize))) {
    if(OK(__DeviceConfigDevice__(state.ioDriverUID, &configSize, (Addr_t *) request))) {
      if(OK(__DeviceWrite__(state.ioDriverUID, &writeSize, (Addr_t *) data_))) {
        __KernelFreeMemory__(request);
        __ReturnOk__();
      } else {
        __KernelFreeMemory__(request);
      }
    } else {
      __KernelFreeMemory__(request);
    }
  } else {
  }

  FUNCTION_EXIT;
}


void __CharDeviceReleaseBuffers__(void) {
  if(null != state.rxBuffer) {
    __KernelFreeMemory__(state.rxBuffer);
    state.rxBuffer = null;
  }

  if(null != state.txBuffer) {
    __KernelFreeMemory__(state.txBuffer);
    state.txBuffer = null;
  }

  state.rxHead = 0x0u;
  state.rxTail = 0x0u;
  state.txHead = 0x0u;
  state.txTail = 0x0u;

  return;
}


void __CharDeviceApplyConfig__(CharDeviceConfig_t *config_,
  const HalfWord_t rxBufferSize_,
  const HalfWord_t txBufferSize_) {
  state.ioDriverUID = config_->ioDriverUID;
  state.protocol = config_->protocol;
  state.lineMode = config_->lineMode;
  state.baudRate = config_->baudRate;
  state.rxBufferSize = rxBufferSize_;
  state.txBufferSize = txBufferSize_;
  state.initialized = true;
  config_->rxBufferSize = rxBufferSize_;
  config_->txBufferSize = txBufferSize_;

  return;
}


HalfWord_t __CircularBufferSpace__(const HalfWord_t head_,
  const HalfWord_t tail_,
  const HalfWord_t size_) {
  if(head_ >= tail_) {
    return (size_ - (head_ - tail_) - CHAR_SINGLE_BYTE_COUNT);
  } else {
    return (tail_ - head_ - CHAR_SINGLE_BYTE_COUNT);
  }
}


HalfWord_t __CircularBufferAvailable__(const HalfWord_t head_,
  const HalfWord_t tail_,
  const HalfWord_t size_) {
  if(head_ >= tail_) {
    return (head_ - tail_);
  } else {
    return (size_ - (tail_ - head_));
  }
}


#if defined(POSIX_ARCH_OTHER)


  void __CharDeviceStateClear__(void) {
    if(null != state.rxBuffer) {
      __KernelFreeMemory__(state.rxBuffer);
    }

    if(null != state.txBuffer) {
      __KernelFreeMemory__(state.txBuffer);
    }

    state.ioDriverUID = 0x0u;
    state.protocol = 0x0u;
    state.lineMode = CHAR_LINE_RAW;
    state.baudRate = 0x0u;
    state.initialized = false;
    state.rxBufferSize = 0x0u;
    state.txBufferSize = 0x0u;
    state.rxBuffer = null;
    state.txBuffer = null;
    state.rxHead = 0x0u;
    state.rxTail = 0x0u;
    state.txHead = 0x0u;
    state.txTail = 0x0u;
    state.currentByteCount = 0x0u;
    state.currentTransferMode = CHAR_IO_MODE_BLOCKING;

    return;
  }


#endif /* if defined(POSIX_ARCH_OTHER) */