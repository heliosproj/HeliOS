/*UNCRUSTIFY-OFF*/
/**
 * @file ramdisk_driver.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief RAM disk device driver (RAMDISK0)
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "ramdisk_driver.h"
static Byte_t ramdisk[CONFIG_RAMDISK_SIZE_BYTES] = {
  0x0u
};
static RAMDiskState_t state = {
  0x0u
};
#define __UpdateReadStats__(bytes_) \
        do { \
          state.currentPosition += (bytes_); \
          state.bytesRead += (bytes_); \
          state.readOperations++; \
        } while (0x0u)
#define __UpdateWriteStats__(bytes_) \
        do { \
          state.currentPosition += (bytes_); \
          state.bytesWritten += (bytes_); \
          state.writeOperations++; \
        } while (0x0u)
#define __ValidateBufferParams__(size_, data_) \
        (state.initialized && __PointerIsNotNull__(size_) && __PointerIsNotNull__(data_) && (0x0u < *(size_)))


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
  state.currentPosition = 0x0u;
  state.bytesRead = 0x0u;
  state.bytesWritten = 0x0u;
  state.readOperations = 0x0u;
  state.writeOperations = 0x0u;
  state.initialized = true;
  __memset__(ramdisk, 0x00u, CONFIG_RAMDISK_SIZE_BYTES);
  device_->available = true;
  __ReturnOk__();
  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _config)(Device_t *device_, Size_t *size_, Addr_t *config_) {
  FUNCTION_ENTER;
  (void) device_;

  if(__PointerIsNotNull__(config_) && __PointerIsNotNull__(size_)) {
    Byte_t command = *(Byte_t *) config_;

    if(BLOCK_IO_CMD_SET_REQUEST == command) {
      if(*size_ >= sizeof(BlockIORequest_t)) {
        BlockIORequest_t *request = (BlockIORequest_t *) config_;
        Word_t byteOffset = request->blockNumber * request->blockSize;
        Word_t totalBytes = (Word_t) request->blockCount * request->blockSize;

        if((byteOffset + totalBytes) <= CONFIG_RAMDISK_SIZE_BYTES) {
          state.currentPosition = byteOffset;
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
      }
    } else if(BLOCK_IO_CMD_GET_INFO == command) {
      if(*size_ >= sizeof(BlockIOInfo_t)) {
        BlockIOInfo_t *info = (BlockIOInfo_t *) config_;

        info->command = BLOCK_IO_CMD_GET_INFO;
        info->totalSizeBytes = CONFIG_RAMDISK_SIZE_BYTES;
        info->nativeBlockSize = 0x1u;
        info->supportsRandomAccess = true;
        info->requiresErase = false;
        __ReturnOk__();
      }
    } else if(RAMDISK_CMD_SET_POSITION == command) {
      if(*size_ >= sizeof(RAMDiskPositionConfig_t)) {
        RAMDiskPositionConfig_t *cfg = (RAMDiskPositionConfig_t *) config_;

        if(cfg->position < CONFIG_RAMDISK_SIZE_BYTES) {
          state.currentPosition = cfg->position;
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
      }
    } else if(RAMDISK_CMD_CLEAR_DISK == command) {
      if(*size_ >= sizeof(RAMDiskClearConfig_t)) {
        RAMDiskClearConfig_t *cfg = (RAMDiskClearConfig_t *) config_;

        __memset__(ramdisk, cfg->fillPattern, CONFIG_RAMDISK_SIZE_BYTES);
        state.currentPosition = 0x0u;
        state.bytesRead = 0x0u;
        state.bytesWritten = 0x0u;
        state.readOperations = 0x0u;
        state.writeOperations = 0x0u;
        __ReturnOk__();
      }
    } else if(RAMDISK_CMD_GET_STATS == command) {
      if(*size_ >= sizeof(RAMDiskStats_t)) {
        RAMDiskStats_t *stats = (RAMDiskStats_t *) config_;

        stats->command = RAMDISK_CMD_GET_STATS;
        stats->totalSize = CONFIG_RAMDISK_SIZE_BYTES;
        stats->currentPosition = state.currentPosition;
        stats->bytesRead = state.bytesRead;
        stats->bytesWritten = state.bytesWritten;
        stats->readOperations = state.readOperations;
        stats->writeOperations = state.writeOperations;
        __ReturnOk__();
      }
    }
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _read)(Device_t *device_, Size_t *size_, Addr_t **data_) {
  FUNCTION_ENTER;
  Byte_t *buffer = null;
  Size_t bytesToRead = 0x0u;

  (void) device_;

  if(__ValidateBufferParams__(size_, data_)) {
    if(OK(__ValidateAndTruncateSize__(*size_, &bytesToRead))) {
      if(OK(__KernelAllocateMemory__((volatile Addr_t **) &buffer, bytesToRead))) {
        __memcpy__(buffer, &ramdisk[state.currentPosition], bytesToRead);
        __UpdateReadStats__(bytesToRead);
        *data_ = buffer;
        *size_ = bytesToRead;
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

  FUNCTION_EXIT;
}


Return_t TO_FUNCTION(DEVICE_NAME, _write)(Device_t *device_, Size_t *size_, Addr_t *data_) {
  FUNCTION_ENTER;
  Size_t bytesToWrite = 0x0u;

  (void) device_;

  if(__ValidateBufferParams__(size_, data_)) {
    if(OK(__ValidateAndTruncateSize__(*size_, &bytesToWrite))) {
      __memcpy__(&ramdisk[state.currentPosition], data_, bytesToWrite);
      __UpdateWriteStats__(bytesToWrite);
      *size_ = bytesToWrite;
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
    if(state.currentPosition < CONFIG_RAMDISK_SIZE_BYTES) {
      *data_ = ramdisk[state.currentPosition];
      __UpdateReadStats__(0x1u);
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
  (void) device_;

  if(state.initialized && (state.currentPosition < CONFIG_RAMDISK_SIZE_BYTES)) {
    ramdisk[state.currentPosition] = data_;
    __UpdateWriteStats__(0x1u);
    __ReturnOk__();
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


Return_t __ValidateAndTruncateSize__(Size_t requested_, Size_t *actual_) {
  FUNCTION_ENTER;

  if((0x0u < requested_) && (state.currentPosition < CONFIG_RAMDISK_SIZE_BYTES)) {
    if(requested_ > (CONFIG_RAMDISK_SIZE_BYTES - state.currentPosition)) {
      *actual_ = CONFIG_RAMDISK_SIZE_BYTES - state.currentPosition;
    } else {
      *actual_ = requested_;
    }

    __ReturnOk__();
  } else {
    __AssertOnElse__();
  }

  FUNCTION_EXIT;
}


#if defined(POSIX_ARCH_OTHER)


  void __RAMDiskStateClear__(void) {
    state.currentPosition = 0x0u;
    state.bytesRead = 0x0u;
    state.bytesWritten = 0x0u;
    state.readOperations = 0x0u;
    state.writeOperations = 0x0u;
    state.initialized = false;
    __memset__(ramdisk, 0x00u, CONFIG_RAMDISK_SIZE_BYTES);

    return;
  }


#endif /* if defined(POSIX_ARCH_OTHER) */