/*UNCRUSTIFY-OFF*/
/**
 * @file usart_stm32_driver.h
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
#ifndef USART_STM32_DRIVER_H_
  #define USART_STM32_DRIVER_H_
  #include "config.h"
  #include "defines.h"
  #include "types.h"
  #if defined(CONFIG_ENABLE_IO_SUBSYSTEM)
    #include "console.h"
    #include "device.h"
    #include "fat.h"
    #include "fs.h"
  #endif
  #include "mem.h"
  #include "port.h"
  #include "posix.h"
  #include "queue.h"
  #include "streams.h"
  #include "sys.h"
  #include "task.h"
  #include "timer.h"
  #include "../char/char_io_interface.h"
  #if defined(DEVICE_NAME)
    #undef DEVICE_NAME
  #endif
  #define DEVICE_NAME USART_TX
  #if defined(DEVICE_UID)
    #undef DEVICE_UID
  #endif
  #define DEVICE_UID 0x0200u
  #if defined(DEVICE_MODE)
    #undef DEVICE_MODE
  #endif
  #define DEVICE_MODE DeviceModeReadWrite
  #if defined(DEVICE_STATE)
    #undef DEVICE_STATE
  #endif
  #define DEVICE_STATE DeviceStateRunning
  #if defined(USART_RX_BUFFER_SIZE)
    #undef USART_RX_BUFFER_SIZE
  #endif
  #define USART_RX_BUFFER_SIZE 0x200u
  #if defined(USART_TX_BUFFER_SIZE)
    #undef USART_TX_BUFFER_SIZE
  #endif
  #define USART_TX_BUFFER_SIZE 0x200u
  #if defined(USART_ERROR_NONE)
    #undef USART_ERROR_NONE
  #endif
  #define USART_ERROR_NONE 0x00u
  #if defined(USART_ERROR_PARITY)
    #undef USART_ERROR_PARITY
  #endif
  #define USART_ERROR_PARITY 0x01u
  #if defined(USART_ERROR_NOISE)
    #undef USART_ERROR_NOISE
  #endif
  #define USART_ERROR_NOISE 0x02u
  #if defined(USART_ERROR_FRAME)
    #undef USART_ERROR_FRAME
  #endif
  #define USART_ERROR_FRAME 0x04u
  #if defined(USART_ERROR_OVERRUN)
    #undef USART_ERROR_OVERRUN
  #endif
  #define USART_ERROR_OVERRUN 0x08u
  #if defined(USART_MAX_BAUD_RATE)
    #undef USART_MAX_BAUD_RATE
  #endif
  #define USART_MAX_BAUD_RATE 0x1C200u
  #if defined(USART_IRQ_PRIORITY)
    #undef USART_IRQ_PRIORITY
  #endif
  #define USART_IRQ_PRIORITY 0x5u
  #if defined(USART_SINGLE_BYTE_TRANSFER)
    #undef USART_SINGLE_BYTE_TRANSFER
  #endif
  #define USART_SINGLE_BYTE_TRANSFER 0x1u
  #if defined(USART_DEFAULT_TIMEOUT_MS)
    #undef USART_DEFAULT_TIMEOUT_MS
  #endif
  #define USART_DEFAULT_TIMEOUT_MS 0x3E8u
  #if defined(USART_CMD_INIT)
    #undef USART_CMD_INIT
  #endif
  #define USART_CMD_INIT 0x20u
  #if defined(USART_POSIX_SENT_BYTES)
    #undef USART_POSIX_SENT_BYTES
  #endif
  #define USART_POSIX_SENT_BYTES 0x800u
  #if defined(USART_ERROR_DMA)
    #undef USART_ERROR_DMA
  #endif
  #define USART_ERROR_DMA 0x10u
  typedef struct USARTSTMInitConfig_s {
    Byte_t command;
  #if !defined(POSIX_ARCH_OTHER)
      USART_TypeDef *usartInstance;
      IRQn_Type irqNumber;
  #else
      void *usartInstance;
      int irqNumber;
  #endif
    Word_t baudRate;
    Byte_t dataBits;
    Byte_t parity;
    Byte_t stopBits;
  } USARTSTMInitConfig_t;
  typedef struct USARTDriverState_s {
  #if !defined(POSIX_ARCH_OTHER)
      UART_HandleTypeDef huart;
  #else
      void *huart;
  #endif
    Byte_t rxBuffer[USART_RX_BUFFER_SIZE];
    Byte_t txBuffer[USART_TX_BUFFER_SIZE];
    volatile HalfWord_t rxHead;
    volatile HalfWord_t rxTail;
    volatile HalfWord_t txHead;
    volatile HalfWord_t txTail;
    volatile Base_t txBusy;
    volatile Base_t rxBusy;
    volatile Byte_t errorFlags;
    volatile HalfWord_t txChunk;
    Byte_t txMode;
    CharIORequest_t currentRequest;
    Base_t initialized;
    Byte_t rxSingleByte;
  } USARTDriverState_t;
  #ifdef __cplusplus
    extern "C" {
  #endif
  Return_t TO_FUNCTION(DEVICE_NAME, _self_register)(void);
  Return_t TO_FUNCTION(DEVICE_NAME, _init)(Device_t *device_);
  Return_t TO_FUNCTION(DEVICE_NAME, _config)(Device_t *device_, Size_t *size_, Addr_t *config_);
  Return_t TO_FUNCTION(DEVICE_NAME, _read)(Device_t *device_, Size_t *size_, Addr_t **data_);
  Return_t TO_FUNCTION(DEVICE_NAME, _write)(Device_t *device_, Size_t *size_, Addr_t *data_);
  Return_t TO_FUNCTION(DEVICE_NAME, _simple_read)(Device_t *device_, Byte_t *data_);
  Return_t TO_FUNCTION(DEVICE_NAME, _simple_write)(Device_t *device_, Byte_t data_);
  void USART_TX_IRQHandler(void);
  void __USARTReceiveByte__(const Byte_t data_);
  void __USARTStartTransmit__(void);
  void __USARTTransmitDone__(void);
  HalfWord_t __USARTEnqueue__(const Byte_t *data_, const HalfWord_t size_);
  HalfWord_t __USARTDequeue__(Byte_t *data_, const HalfWord_t size_);
  Return_t __USARTWriteBytes__(const Byte_t *data_, HalfWord_t *size_);
  Return_t __USARTWaitIdle__(const Ticks_t timeout_);
  void __USARTWaitReceived__(const HalfWord_t size_, const Ticks_t timeout_);
  Ticks_t __USARTTimeout__(void);
  HalfWord_t __USARTBufferSpace__(const HalfWord_t head_, const HalfWord_t tail_, const HalfWord_t size_);
  HalfWord_t __USARTBufferAvailable__(const HalfWord_t head_, const HalfWord_t tail_, const HalfWord_t size_);
  void __USARTBufferPut__(Byte_t *buffer_, volatile HalfWord_t *head_, const HalfWord_t size_, const Byte_t data_);
  Byte_t __USARTBufferGet__(const Byte_t *buffer_, volatile HalfWord_t *tail_, const HalfWord_t size_);
  #if !defined(POSIX_ARCH_OTHER)
    Return_t __TranslateHALToParity__(const Byte_t parity_, Word_t *halParity_);
    Return_t __TranslateHALToStopBits__(const Byte_t stopBits_, Word_t *halStopBits_);
    Return_t __TranslateHALToWordLength__(const Byte_t dataBits_, Word_t *halWordLength_);
  #endif
  #if defined(POSIX_ARCH_OTHER)
    void __USARTSTMStateClear__(void);
    const Byte_t *__USARTSentBytes__(HalfWord_t *length_);
  #endif
  #ifdef __cplusplus
    }
  #endif
#endif /* ifndef USART_STM32_DRIVER_H_ */