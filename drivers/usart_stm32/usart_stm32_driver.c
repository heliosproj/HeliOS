/*UNCRUSTIFY-OFF*/
/**
 * @file usart_stm32_driver.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief USART device driver (USART_TX) for STM32 microcontrollers
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "usart_stm32_driver.h"
static USARTDriverState_t state = {
  0x0u
};
#if defined(POSIX_ARCH_OTHER)
  static Byte_t sentBytes[USART_POSIX_SENT_BYTES];
  static HalfWord_t sentLength = 0x0u;
#endif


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
  Word_t irqState = 0x0u;
#if !defined(POSIX_ARCH_OTHER)

    if(state.initialized) {
      HAL_UART_Abort(&state.huart);
    }

#endif
  __SaveInterrupts__(irqState);
  state.rxHead = 0x0u;
  state.rxTail = 0x0u;
  state.txHead = 0x0u;
  state.txTail = 0x0u;
  state.txBusy = false;
  state.rxBusy = false;
  state.txChunk = 0x0u;
  state.txMode = CHAR_IO_MODE_BLOCKING;
  state.errorFlags = USART_ERROR_NONE;
  state.initialized = false;
  state.rxSingleByte = 0x0u;
  state.currentRequest.command = 0x0u;
  state.currentRequest.operation = 0x0u;
  state.currentRequest.byteCount = 0x0u;
  state.currentRequest.transferMode = CHAR_IO_MODE_BLOCKING;
  state.currentRequest.timeoutMs = 0x0u;
  device_->available = false;
  __RestoreInterrupts__(irqState);
  __ReturnOk__();
  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _config)(Device_t *device_, Size_t *size_, Addr_t *config_) {
  FUNCTION_ENTER;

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
#if !defined(POSIX_ARCH_OTHER)
          info->supportsDMA = (null != state.huart.hdmatx) ? true : false;
#else
          info->supportsDMA = false;
#endif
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

          if(state.initialized && (0x0u < params->baudRate) && OK(__TranslateHALToParity__(params->parity, &halParity)) &&
            OK(__TranslateHALToStopBits__(params->stopBits, &halStopBits)) &&
            OK(__TranslateHALToWordLength__(params->dataBits, &halWordLength)) && OK(__USARTWaitIdle__(__USARTTimeout__()))) {
            state.huart.Init.BaudRate = params->baudRate;
            state.huart.Init.WordLength = halWordLength;
            state.huart.Init.StopBits = halStopBits;
            state.huart.Init.Parity = halParity;
            state.huart.Init.Mode = UART_MODE_TX_RX;
            state.huart.Init.HwFlowCtl = params->hardwareFlowCtrl ? UART_HWCONTROL_RTS_CTS : UART_HWCONTROL_NONE;
            state.huart.Init.OverSampling = UART_OVERSAMPLING_16;
            HAL_UART_Abort(&state.huart);

            if(HAL_OK == HAL_UART_Init(&state.huart)) {
              HAL_UART_Receive_IT(&state.huart, &state.rxSingleByte, USART_SINGLE_BYTE_TRANSFER);
              __ReturnOk__();
            } else {
              state.initialized = false;
              device_->available = false;
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }

#else  /* if !defined(POSIX_ARCH_OTHER) */

          if(state.initialized && (CHAR_IO_DATA_BITS_8 <= params->dataBits) && (CHAR_IO_DATA_BITS_9 >= params->dataBits) &&
            (CHAR_IO_PARITY_ODD >= params->parity) && ((CHAR_IO_STOP_BITS_1 == params->stopBits) || (CHAR_IO_STOP_BITS_2 == params->stopBits)) && (0x0u <
            params->baudRate)) {
            __ReturnOk__();
          } else {
            __AssertOnElse__();
          }

#endif /* if !defined(POSIX_ARCH_OTHER) */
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

          if(__PointerIsNotNull__(initCfg->usartInstance) && (0x0u < initCfg->baudRate) && OK(__TranslateHALToParity__(initCfg->parity, &halParity)) &&
            OK(__TranslateHALToStopBits__(initCfg->stopBits, &halStopBits)) &&
            OK(__TranslateHALToWordLength__(initCfg->dataBits, &halWordLength)) && ((false == state.initialized) || OK(__USARTWaitIdle__(__USARTTimeout__()))))
              {
            if(state.initialized) {
              HAL_UART_Abort(&state.huart);
            }

            state.initialized = false;
            device_->available = false;
            state.huart.Instance = initCfg->usartInstance;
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

              if(HAL_OK == HAL_UART_Receive_IT(&state.huart, &state.rxSingleByte, USART_SINGLE_BYTE_TRANSFER)) {
                state.initialized = true;
                device_->available = true;
                __ReturnOk__();
              } else {
                __AssertOnElse__();
              }
            } else {
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }

#else  /* if !defined(POSIX_ARCH_OTHER) */

          if((CHAR_IO_DATA_BITS_8 <= initCfg->dataBits) && (CHAR_IO_DATA_BITS_9 >= initCfg->dataBits) && (CHAR_IO_PARITY_ODD >= initCfg->parity) &&
            ((CHAR_IO_STOP_BITS_1 == initCfg->stopBits) || (CHAR_IO_STOP_BITS_2 == initCfg->stopBits)) && (0x0u < initCfg->baudRate)) {
            state.initialized = true;
            device_->available = true;
            __ReturnOk__();
          } else {
            __AssertOnElse__();
          }

#endif /* if !defined(POSIX_ARCH_OTHER) */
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
  HalfWord_t wanted = 0x0u;

  (void) device_;

  if(__PointerIsNotNull__(size_) && __PointerIsNotNull__(data_) && state.initialized && ((CHAR_IO_MODE_BLOCKING == state.currentRequest.transferMode) ||
    (CHAR_IO_MODE_NONBLOCKING == state.currentRequest.transferMode) || (CHAR_IO_MODE_INTERRUPT == state.currentRequest.transferMode) || (CHAR_IO_MODE_DMA ==
    state.currentRequest.transferMode))) {
    wanted = ((Size_t) (USART_RX_BUFFER_SIZE - USART_SINGLE_BYTE_TRANSFER) < *size_) ? (USART_RX_BUFFER_SIZE - USART_SINGLE_BYTE_TRANSFER) : (HalfWord_t) *size_
    ;

    if(CHAR_IO_MODE_BLOCKING == state.currentRequest.transferMode) {
      __USARTWaitReceived__(wanted, __USARTTimeout__());
    }

    bytesToRead = __USARTBufferAvailable__(state.rxHead, state.rxTail, USART_RX_BUFFER_SIZE);

    if(wanted < bytesToRead) {
      bytesToRead = wanted;
    }

    if(0x0u == bytesToRead) {
      *data_ = null;
      *size_ = 0x0u;
      __ReturnOk__();
    } else if(OK(__KernelAllocateMemory__((volatile Addr_t **) &buffer, bytesToRead))) {
      *size_ = __USARTDequeue__(buffer, bytesToRead);
      *data_ = buffer;
      __ReturnOk__();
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

  if(__PointerIsNotNull__(size_) && (0x0u < *size_) && ((Size_t) ((HalfWord_t) *size_) == *size_) && __PointerIsNotNull__(data_) && state.initialized) {
    bytesToWrite = (HalfWord_t) *size_;

    if(OK(__USARTWriteBytes__((const Byte_t *) data_, &bytesToWrite))) {
      *size_ = (Size_t) bytesToWrite;
      __ReturnOk__();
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
    if(CHAR_IO_MODE_BLOCKING == state.currentRequest.transferMode) {
      __USARTWaitReceived__(USART_SINGLE_BYTE_TRANSFER, __USARTTimeout__());
    }

    if(USART_SINGLE_BYTE_TRANSFER == __USARTDequeue__(data_, USART_SINGLE_BYTE_TRANSFER)) {
      __ReturnOk__();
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
  HalfWord_t bytesToWrite = USART_SINGLE_BYTE_TRANSFER;

  (void) device_;

  if(state.initialized) {
    if(OK(__USARTWriteBytes__(&data_, &bytesToWrite)) && (USART_SINGLE_BYTE_TRANSFER == bytesToWrite)) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t __USARTWriteBytes__(const Byte_t *data_, HalfWord_t *size_) {
  FUNCTION_ENTER;
  HalfWord_t accepted = 0x0u;
  Ticks_t started = 0x0u;
  Ticks_t timeout = 0x0u;

  if((CHAR_IO_MODE_INTERRUPT == state.currentRequest.transferMode) || (CHAR_IO_MODE_DMA == state.currentRequest.transferMode) || (CHAR_IO_MODE_NONBLOCKING ==
    state.currentRequest.transferMode)) {
    state.txMode = (CHAR_IO_MODE_DMA == state.currentRequest.transferMode) ? CHAR_IO_MODE_DMA : CHAR_IO_MODE_INTERRUPT;
    accepted = __USARTEnqueue__(data_, *size_);
#if !defined(POSIX_ARCH_OTHER)

      if(CHAR_IO_MODE_NONBLOCKING != state.currentRequest.transferMode) {
        timeout = __USARTTimeout__();
        started = __PortGetSysTicks__();

        while((accepted < *size_) && ((Ticks_t) (__PortGetSysTicks__() - started) < timeout)) {
          accepted += __USARTEnqueue__(&data_[accepted], (HalfWord_t) (*size_ - accepted));
        }
      }

#else  /* if !defined(POSIX_ARCH_OTHER) */
      (void) started;
      (void) timeout;
#endif /* if !defined(POSIX_ARCH_OTHER) */

    if(0x0u < accepted) {
      *size_ = accepted;
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
  } else if(CHAR_IO_MODE_BLOCKING == state.currentRequest.transferMode) {
    if(OK(__USARTWaitIdle__(__USARTTimeout__()))) {
#if !defined(POSIX_ARCH_OTHER)

        if(HAL_OK == HAL_UART_Transmit(&state.huart, (Byte_t *) data_, *size_, (Word_t) __USARTTimeout__())) {
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }

#else

        for(accepted = 0x0u; accepted < *size_; accepted++) {
          if(USART_POSIX_SENT_BYTES > sentLength) {
            sentBytes[sentLength++] = data_[accepted];
          }
        }

        (void) started;
        (void) timeout;
        __ReturnOk__();
#endif /* if !defined(POSIX_ARCH_OTHER) */
    } else {
      __AssertOnElse__();
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


HalfWord_t __USARTEnqueue__(const Byte_t *data_, const HalfWord_t size_) {
  Word_t irqState = 0x0u;
  HalfWord_t head = state.txHead;
  HalfWord_t count = __USARTBufferSpace__(state.txHead, state.txTail, USART_TX_BUFFER_SIZE);
  HalfWord_t i = 0x0u;

  if(size_ < count) {
    count = size_;
  }

  for(i = 0x0u; i < count; i++) {
    state.txBuffer[head] = data_[i];
    head = (HalfWord_t) ((head + USART_SINGLE_BYTE_TRANSFER) % USART_TX_BUFFER_SIZE);
  }

  __SaveInterrupts__(irqState);
  state.txHead = head;
  __USARTStartTransmit__();
  __RestoreInterrupts__(irqState);

  return(count);
}


HalfWord_t __USARTDequeue__(Byte_t *data_, const HalfWord_t size_) {
  Word_t irqState = 0x0u;
  HalfWord_t count = 0x0u;

  __SaveInterrupts__(irqState);

  while((count < size_) && (state.rxHead != state.rxTail)) {
    data_[count] = __USARTBufferGet__(state.rxBuffer, &state.rxTail, USART_RX_BUFFER_SIZE);
    count++;
  }

  __RestoreInterrupts__(irqState);

  return(count);
}


void __USARTStartTransmit__(void) {
  HalfWord_t chunk = 0x0u;

  if((false == state.txBusy) && (state.txHead != state.txTail)) {
    chunk = (state.txHead > state.txTail) ? (HalfWord_t) (state.txHead - state.txTail) : (HalfWord_t) (USART_TX_BUFFER_SIZE - state.txTail);
    state.txChunk = chunk;
    state.txBusy = true;
#if !defined(POSIX_ARCH_OTHER)

      if((CHAR_IO_MODE_DMA == state.txMode) && (null != state.huart.hdmatx)) {
        if(HAL_OK != HAL_UART_Transmit_DMA(&state.huart, &state.txBuffer[state.txTail], chunk)) {
          state.txChunk = 0x0u;
          state.txBusy = false;
        }
      } else {
        if(HAL_OK != HAL_UART_Transmit_IT(&state.huart, &state.txBuffer[state.txTail], chunk)) {
          state.txChunk = 0x0u;
          state.txBusy = false;
        }
      }

#endif /* if !defined(POSIX_ARCH_OTHER) */
  }

  return;
}


void __USARTTransmitDone__(void) {
#if defined(POSIX_ARCH_OTHER)
    HalfWord_t i = 0x0u;
#endif

  if(state.txBusy) {
#if defined(POSIX_ARCH_OTHER)

      for(i = 0x0u; i < state.txChunk; i++) {
        if(USART_POSIX_SENT_BYTES > sentLength) {
          sentBytes[sentLength++] = state.txBuffer[state.txTail + i];
        }
      }

#endif
    state.txTail = (HalfWord_t) ((state.txTail + state.txChunk) % USART_TX_BUFFER_SIZE);
    state.txChunk = 0x0u;
    state.txBusy = false;
    __USARTStartTransmit__();
  }

  return;
}


Return_t __USARTWaitIdle__(const Ticks_t timeout_) {
  FUNCTION_ENTER;
  Word_t irqState = 0x0u;
#if !defined(POSIX_ARCH_OTHER)
    Ticks_t started = __PortGetSysTicks__();

    while((state.txBusy || (state.txHead != state.txTail)) && ((Ticks_t) (__PortGetSysTicks__() - started) < timeout_)) {
      __SaveInterrupts__(irqState);
      __USARTStartTransmit__();
      __RestoreInterrupts__(irqState);
    }

#else
    (void) timeout_;
    (void) irqState;
#endif /* if !defined(POSIX_ARCH_OTHER) */

  if((false == state.txBusy) && (state.txHead == state.txTail)) {
    __ReturnOk__();
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


void __USARTWaitReceived__(const HalfWord_t size_, const Ticks_t timeout_) {
#if !defined(POSIX_ARCH_OTHER)
    Ticks_t started = __PortGetSysTicks__();

    while((__USARTBufferAvailable__(state.rxHead, state.rxTail, USART_RX_BUFFER_SIZE) < size_) && ((Ticks_t) (__PortGetSysTicks__() - started) < timeout_)) {
    }

#else
    (void) size_;
    (void) timeout_;
#endif

  return;
}


Ticks_t __USARTTimeout__(void) {
  return((0x0u == state.currentRequest.timeoutMs) ? (Ticks_t) USART_DEFAULT_TIMEOUT_MS : (Ticks_t) state.currentRequest.timeoutMs);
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

  return;
}


#if !defined(POSIX_ARCH_OTHER)


  void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
    if(huart == &state.huart) {
      __USARTTransmitDone__();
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

      if((halError & HAL_UART_ERROR_DMA) && state.txBusy) {
        state.errorFlags |= USART_ERROR_DMA;
        state.txMode = CHAR_IO_MODE_INTERRUPT;
        state.txBusy = false;
        state.txChunk = 0x0u;
        __USARTStartTransmit__();
      }

      state.rxBusy = false;
      HAL_UART_Receive_IT(&state.huart, &state.rxSingleByte, USART_SINGLE_BYTE_TRANSFER);
    }
  }


#endif /* if !defined(POSIX_ARCH_OTHER) */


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


#endif /* if !defined(POSIX_ARCH_OTHER) */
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
    state.txChunk = 0x0u;
    state.txMode = CHAR_IO_MODE_BLOCKING;
    state.currentRequest.transferMode = CHAR_IO_MODE_BLOCKING;
    state.currentRequest.timeoutMs = 0x0u;
    sentLength = 0x0u;

    return;
  }


  const Byte_t *__USARTSentBytes__(HalfWord_t *length_) {
    if(null != length_) {
      *length_ = sentLength;
    }

    return(sentBytes);
  }


#endif /* if defined(POSIX_ARCH_OTHER) */