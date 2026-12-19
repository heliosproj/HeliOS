#include "usart_stm32_driver.h"
#if defined(POSIX_ARCH_OTHER)
  #include <unistd.h>
#endif
static USARTDriverState_t state = {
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
  __DisableInterrupts__();
  state.device = device_;
  state.rxHead = 0x0u;
  state.rxTail = 0x0u;
  state.txHead = 0x0u;
  state.txTail = 0x0u;
  state.txBusy = false;
  state.rxBusy = false;
  state.errorFlags = USART_ERROR_NONE;
  state.initialized = false;
  state.rxSingleByte = 0x0u;
  state.currentRequest.command = 0x0u;
  state.currentRequest.operation = 0x0u;
  state.currentRequest.byteCount = 0x0u;
  state.currentRequest.transferMode = CHAR_IO_MODE_BLOCKING;
  state.currentRequest.timeoutMs = 0x0u;
  device_->available = false;
  __EnableInterrupts__();
  __ReturnOk__();
  FUNCTION_EXIT;
}
Return_t TO_FUNCTION(DEVICE_NAME, _config)(Device_t *device_, Size_t *size_, Addr_t *config_) {
  FUNCTION_ENTER;
  (void) device_;
  if(__PointerIsNotNull__(config_) && __PointerIsNotNull__(size_) && (0x0u < *size_)) {
    switch(*((Byte_t *) config_)) {
    case CHAR_IO_CMD_SET_REQUEST:
      if(*size_ >= sizeof(CharIORequest_t)) {
        CharIORequest_t *req = (CharIORequest_t *) config_;
        state.currentRequest.command = req->command;
        state.currentRequest.operation = req->operation;
        state.currentRequest.byteCount = req->byteCount;
        state.currentRequest.transferMode = req->transferMode;
        state.currentRequest.timeoutMs = req->timeoutMs;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
      break;
    case CHAR_IO_CMD_GET_INFO:
      if(*size_ >= sizeof(CharIOInfo_t)) {
        CharIOInfo_t *info = (CharIOInfo_t *) config_;
        info->rxBufferSize = USART_RX_BUFFER_SIZE;
        info->txBufferSize = USART_TX_BUFFER_SIZE;
        info->supportsDMA = true;
        info->supportsInterrupt = true;
        info->isFullDuplex = true;
        info->maxBaudRate = USART_MAX_BAUD_RATE;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
      break;
    case CHAR_IO_CMD_SET_PARAMS:
      if(*size_ >= sizeof(CharIOUARTParams_t)) {
        CharIOUARTParams_t *params = (CharIOUARTParams_t *) config_;
#if !defined(POSIX_ARCH_OTHER)
          Word_t halParity = 0x0u;
          Word_t halStopBits = 0x0u;
          Word_t halWordLength = 0x0u;
          if(OK(__TranslateHALToParity__(params->parity, &halParity)) &&
            OK(__TranslateHALToStopBits__(params->stopBits, &halStopBits)) &&
            OK(__TranslateHALToWordLength__(params->dataBits, &halWordLength))) {
            state.huart.Init.BaudRate = params->baudRate;
            state.huart.Init.WordLength = halWordLength;
            state.huart.Init.StopBits = halStopBits;
            state.huart.Init.Parity = halParity;
            state.huart.Init.Mode = UART_MODE_TX_RX;
            state.huart.Init.HwFlowCtl = params->hardwareFlowCtrl ? UART_HWCONTROL_RTS_CTS : UART_HWCONTROL_NONE;
            state.huart.Init.OverSampling = UART_OVERSAMPLING_16;
            if(HAL_OK == HAL_UART_Init(&state.huart)) {
              __ReturnOk__();
            } else {
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }
#else
          (void) params;
          __ReturnOk__();
#endif
      } else {
        __AssertOnElse__();
      }
      break;
    case CHAR_IO_CMD_GET_STATUS:
      if(*size_ >= sizeof(CharIOStatus_t)) {
        CharIOStatus_t *status = (CharIOStatus_t *) config_;
        status->rxBytesAvailable = __USARTBufferAvailable__(state.rxHead, state.rxTail, USART_RX_BUFFER_SIZE);
        status->txBytesFree = __USARTBufferSpace__(state.txHead, state.txTail, USART_TX_BUFFER_SIZE);
        status->isTransmitting = state.txBusy;
        status->isReceiving = state.rxBusy;
        status->errorFlags = state.errorFlags;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
      break;
    case USART_CMD_INIT:
      if(*size_ >= sizeof(USARTSTMInitConfig_t)) {
        USARTSTMInitConfig_t *initCfg = (USARTSTMInitConfig_t *) config_;
#if !defined(POSIX_ARCH_OTHER)
          Word_t halParity = 0x0u;
          Word_t halStopBits = 0x0u;
          Word_t halWordLength = 0x0u;
          state.huart.Instance = initCfg->usartInstance;
          if(OK(__TranslateHALToParity__(initCfg->parity, &halParity)) &&
            OK(__TranslateHALToStopBits__(initCfg->stopBits, &halStopBits)) &&
            OK(__TranslateHALToWordLength__(initCfg->dataBits, &halWordLength))) {
            state.huart.Init.BaudRate = initCfg->baudRate;
            state.huart.Init.WordLength = halWordLength;
            state.huart.Init.StopBits = halStopBits;
            state.huart.Init.Parity = halParity;
            state.huart.Init.Mode = UART_MODE_TX_RX;
            state.huart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
            state.huart.Init.OverSampling = UART_OVERSAMPLING_16;
            if(HAL_OK == HAL_UART_Init(&state.huart)) {
              HAL_NVIC_SetPriority(initCfg->irqNumber, USART_IRQ_PRIORITY, 0x0u);
              HAL_NVIC_EnableIRQ(initCfg->irqNumber);
              HAL_UART_Receive_IT(&state.huart, &state.rxSingleByte, USART_SINGLE_BYTE_TRANSFER);
              state.initialized = true;
              __ReturnOk__();
            } else {
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }
#else
          (void) initCfg;
          state.initialized = true;
          __ReturnOk__();
#endif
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
  Byte_t *buffer = null;
  HalfWord_t bytesToRead = 0x0u;
  HalfWord_t bytesRead = 0x0u;
  (void) device_;
  if(__PointerIsNotNull__(size_) && __PointerIsNotNull__(data_) && state.initialized) {
    if(CHAR_IO_MODE_INTERRUPT == state.currentRequest.transferMode) {
      bytesToRead = __USARTBufferAvailable__(state.rxHead, state.rxTail, USART_RX_BUFFER_SIZE);
      if(*size_ < (Size_t) bytesToRead) {
        bytesToRead = (HalfWord_t) *size_;
      }
      if(0x0u == bytesToRead) {
        *data_ = null;
        *size_ = 0x0u;
        __ReturnOk__();
      } else if(OK(__KernelAllocateMemory__((volatile Addr_t **) &buffer, bytesToRead))) {
        for(bytesRead = 0x0u; bytesRead < bytesToRead; bytesRead++) {
          buffer[bytesRead] = __USARTBufferGet__(state.rxBuffer, &state.rxTail, USART_RX_BUFFER_SIZE);
        }
        __USARTRefreshAvailable__();
        *data_ = buffer;
        *size_ = bytesRead;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else if(CHAR_IO_MODE_BLOCKING == state.currentRequest.transferMode) {
#if !defined(POSIX_ARCH_OTHER)
        bytesToRead = (HalfWord_t) *size_;
        if((0x0u < *size_) && ((Size_t) bytesToRead == *size_)) {
          if(OK(__KernelAllocateMemory__((volatile Addr_t **) &buffer, bytesToRead))) {
            if(HAL_OK == HAL_UART_Receive(&state.huart, buffer, bytesToRead, state.currentRequest.timeoutMs)) {
              *data_ = buffer;
              *size_ = bytesToRead;
              __ReturnOk__();
            } else {
              __KernelFreeMemory__(buffer);
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }
        } else {
          __AssertOnElse__();
        }
#else
        *data_ = null;
        *size_ = 0x0u;
        __ReturnOk__();
#endif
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
  HalfWord_t bytesToWrite = 0x0u;
  (void) device_;
  if(__PointerIsNotNull__(size_) && __PointerIsNotNull__(data_) && state.initialized) {
    bytesToWrite = (HalfWord_t) *size_;
#if !defined(POSIX_ARCH_OTHER)
      if(CHAR_IO_MODE_DMA == state.currentRequest.transferMode) {
        state.txBusy = true;
        if(HAL_OK == HAL_UART_Transmit_DMA(&state.huart, (Byte_t *) data_, bytesToWrite)) {
          __ReturnOk__();
        } else {
          state.txBusy = false;
          __AssertOnElse__();
        }
      } else if(CHAR_IO_MODE_INTERRUPT == state.currentRequest.transferMode) {
        state.txBusy = true;
        if(HAL_OK == HAL_UART_Transmit_IT(&state.huart, (Byte_t *) data_, bytesToWrite)) {
          __ReturnOk__();
        } else {
          state.txBusy = false;
          __AssertOnElse__();
        }
      } else {
        if(HAL_OK == HAL_UART_Transmit(&state.huart, (Byte_t *) data_, bytesToWrite, state.currentRequest.timeoutMs)) {
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
      }
#else
      if((ssize_t) bytesToWrite == write(STDOUT_FILENO, data_, bytesToWrite)) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
#endif
  } else {
    __AssertOnElse__();
  }
  FUNCTION_EXIT;
}
Return_t TO_FUNCTION(DEVICE_NAME, _simple_read)(Device_t *device_, Byte_t *data_) {
  FUNCTION_ENTER;
  (void) device_;
  if(__PointerIsNotNull__(data_) && state.initialized) {
    if(__USARTBufferAvailable__(state.rxHead, state.rxTail, USART_RX_BUFFER_SIZE) > 0x0u) {
      *data_ = __USARTBufferGet__(state.rxBuffer, &state.rxTail, USART_RX_BUFFER_SIZE);
      __USARTRefreshAvailable__();
      __ReturnOk__();
    } else {
#if !defined(POSIX_ARCH_OTHER)
        if(HAL_OK == HAL_UART_Receive(&state.huart, data_, USART_SINGLE_BYTE_TRANSFER, USART_DEFAULT_TIMEOUT_MS)) {
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
#else
        __AssertOnElse__();
#endif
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
#if !defined(POSIX_ARCH_OTHER)
      if(HAL_OK == HAL_UART_Transmit(&state.huart, &data_, USART_SINGLE_BYTE_TRANSFER, USART_DEFAULT_TIMEOUT_MS)) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
#else
      if((ssize_t) USART_SINGLE_BYTE_TRANSFER == write(STDOUT_FILENO, &data_, USART_SINGLE_BYTE_TRANSFER)) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
#endif
  } else {
    __AssertOnElse__();
  }
  FUNCTION_EXIT;
}
void USART_TX_IRQHandler(void) {
#if !defined(POSIX_ARCH_OTHER)
    HAL_UART_IRQHandler(&state.huart);
#endif
}
void __USARTReceiveByte__(const Byte_t data_) {
  if(0x0u < __USARTBufferSpace__(state.rxHead, state.rxTail, USART_RX_BUFFER_SIZE)) {
    __USARTBufferPut__(state.rxBuffer, &state.rxHead, USART_RX_BUFFER_SIZE, data_);
  } else {
    state.errorFlags |= USART_ERROR_OVERRUN;
  }
  if(null != state.device) {
    state.device->available = true;
  }
  return;
}
void __USARTRefreshAvailable__(void) {
  __DisableInterrupts__();
  if(null != state.device) {
    state.device->available = (0x0u < __USARTBufferAvailable__(state.rxHead, state.rxTail, USART_RX_BUFFER_SIZE)) ? true : false;
  }
  __EnableInterrupts__();
  return;
}
#if !defined(POSIX_ARCH_OTHER)
  void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if(huart == &state.huart) {
      state.txBusy = false;
    }
  }
  void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) {
    if(huart == &state.huart) {
      __USARTReceiveByte__(state.rxSingleByte);
      HAL_UART_Receive_IT(&state.huart, &state.rxSingleByte, USART_SINGLE_BYTE_TRANSFER);
    }
  }
  void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
    if(huart == &state.huart) {
      Word_t halError = HAL_UART_GetError(huart);
      if(halError & HAL_UART_ERROR_PE) {
        state.errorFlags |= USART_ERROR_PARITY;
      }
      if(halError & HAL_UART_ERROR_NE) {
        state.errorFlags |= USART_ERROR_NOISE;
      }
      if(halError & HAL_UART_ERROR_FE) {
        state.errorFlags |= USART_ERROR_FRAME;
      }
      if(halError & HAL_UART_ERROR_ORE) {
        state.errorFlags |= USART_ERROR_OVERRUN;
      }
      state.txBusy = false;
      state.rxBusy = false;
      HAL_UART_Receive_IT(&state.huart, &state.rxSingleByte, USART_SINGLE_BYTE_TRANSFER);
    }
  }
#endif
HalfWord_t __USARTBufferSpace__(const HalfWord_t head_,
  const HalfWord_t tail_,
  const HalfWord_t size_) {
  if(head_ >= tail_) {
    return (size_ - (head_ - tail_) - USART_SINGLE_BYTE_TRANSFER);
  } else {
    return (tail_ - head_ - USART_SINGLE_BYTE_TRANSFER);
  }
}
HalfWord_t __USARTBufferAvailable__(const HalfWord_t head_,
  const HalfWord_t tail_,
  const HalfWord_t size_) {
  if(head_ >= tail_) {
    return (head_ - tail_);
  } else {
    return (size_ - (tail_ - head_));
  }
}
void __USARTBufferPut__(Byte_t *buffer_,
  volatile HalfWord_t *head_,
  const HalfWord_t size_,
  const Byte_t data_) {
  buffer_[*head_] = data_;
  *head_ = (*head_ + USART_SINGLE_BYTE_TRANSFER) % size_;
}
Byte_t __USARTBufferGet__(const Byte_t *buffer_,
  volatile HalfWord_t *tail_,
  const HalfWord_t size_) {
  Byte_t data = buffer_[*tail_];
  *tail_ = (*tail_ + USART_SINGLE_BYTE_TRANSFER) % size_;
  return(data);
}
#if !defined(POSIX_ARCH_OTHER)
  Return_t __TranslateHALToParity__(const Byte_t parity_, Word_t *halParity_) {
    FUNCTION_ENTER;
    switch(parity_) {
    case CHAR_IO_PARITY_NONE:
      *halParity_ = UART_PARITY_NONE;
      __ReturnOk__();
      break;
    case CHAR_IO_PARITY_EVEN:
      *halParity_ = UART_PARITY_EVEN;
      __ReturnOk__();
      break;
    case CHAR_IO_PARITY_ODD:
      *halParity_ = UART_PARITY_ODD;
      __ReturnOk__();
      break;
    default:
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __TranslateHALToStopBits__(const Byte_t stopBits_, Word_t *halStopBits_) {
    FUNCTION_ENTER;
    switch(stopBits_) {
    case CHAR_IO_STOP_BITS_1:
      *halStopBits_ = UART_STOPBITS_1;
      __ReturnOk__();
      break;
    case CHAR_IO_STOP_BITS_2:
      *halStopBits_ = UART_STOPBITS_2;
      __ReturnOk__();
      break;
    default:
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __TranslateHALToWordLength__(const Byte_t dataBits_, Word_t *halWordLength_) {
    FUNCTION_ENTER;
    switch(dataBits_) {
    case CHAR_IO_DATA_BITS_8:
      *halWordLength_ = UART_WORDLENGTH_8B;
      __ReturnOk__();
      break;
    case CHAR_IO_DATA_BITS_9:
      *halWordLength_ = UART_WORDLENGTH_9B;
      __ReturnOk__();
      break;
    default:
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
#endif
#if defined(POSIX_ARCH_OTHER)
  void __USARTSTMStateClear__(void) {
    state.rxHead = 0x0u;
    state.rxTail = 0x0u;
    state.txHead = 0x0u;
    state.txTail = 0x0u;
    state.txBusy = false;
    state.rxBusy = false;
    state.errorFlags = USART_ERROR_NONE;
    state.initialized = false;
    state.rxSingleByte = 0x0u;
    state.device = null;
    return;
  }
#endif
