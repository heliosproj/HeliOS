/*UNCRUSTIFY-OFF*/
/**
 * @file device.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source for device I/O
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "config.h"
#if defined(CONFIG_ENABLE_IO_SUBSYSTEM)
  #include "device.h"
  static DeviceList_t *dlist = null;


  Return_t xDeviceRegisterDevice(Return_t (*device_self_register_)(void)) {
    FUNCTION_ENTER;
    Device_t *tail = null;

    if(__PointerIsNotNull__(device_self_register_)) {
      if(__PointerIsNotNull__(dlist)) {
        tail = dlist->head;

        while(__PointerIsNotNull__(tail) && __PointerIsNotNull__(tail->next)) {
          tail = tail->next;
        }
      }

      if(OK((*device_self_register_)())) {
        if(__PointerIsNotNull__(dlist) && ((__PointerIsNull__(tail) && __PointerIsNotNull__(dlist->head)) || (__PointerIsNotNull__(tail) &&
          __PointerIsNotNull__(tail->next)))) {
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


  Return_t __RegisterDevice__(const HalfWord_t uid_, const Byte_t *name_, const DeviceState_t state_, const DeviceMode_t mode_, Return_t (*init_)(Device_t *
    device_), Return_t (*config_)(Device_t *device_, Size_t *size_, Addr_t *config_), Return_t (*read_)(Device_t *device_, Size_t *size_, Addr_t **data_),
    Return_t (*write_)(Device_t *device_, Size_t *size_, Addr_t *data_), Return_t (*simple_read_)(Device_t *device_, Byte_t *data_), Return_t (*simple_write_)(
    Device_t *device_, Byte_t data_)) {
    FUNCTION_ENTER;
    Device_t *device = null;
    Device_t *cursor = null;

    if((__DeviceUidNonZero__() && __PointerIsNotNull__(name_) && __PointerIsNotNull__(init_) && __PointerIsNotNull__(config_) && __PointerIsNotNull__(read_) &&
      __PointerIsNotNull__(write_) && __PointerIsNotNull__(simple_read_) && __PointerIsNotNull__(simple_write_) && __PointerIsNotNull__(dlist)) || (
      __DeviceUidNonZero__() && __PointerIsNotNull__(name_) && __PointerIsNotNull__(init_) && __PointerIsNotNull__(config_) && __PointerIsNotNull__(read_) &&
      __PointerIsNotNull__(write_) && __PointerIsNotNull__(simple_read_) && __PointerIsNotNull__(simple_write_) && __PointerIsNull__(dlist) && OK(
      __KernelAllocateMemory__((volatile Addr_t **) &dlist, sizeof(DeviceList_t))))) {
      if(__PointerIsNotNull__(dlist) && !__ObjectIsValid__(dlist)) {
        dlist->valid = OBJECT_VALID;
        dlist->length = 0x0u;
        dlist->head = null;
      }

      if(__PointerIsNotNull__(dlist)) {
        if(!OK(__DeviceListFind__(uid_, &device))) {
          if(__PointerIsNull__(device)) {
            if(OK(__KernelAllocateMemory__((volatile Addr_t **) &device, sizeof(Device_t)))) {
              if(__PointerIsNotNull__(device)) {
                __NameCopy__(device->name, name_, CONFIG_DEVICE_NAME_BYTES);
                device->valid = OBJECT_VALID;
                device->uid = uid_;
                device->state = state_;
                device->mode = mode_;
                device->bytesWritten = 0x0u;
                device->bytesRead = 0x0u;
                device->available = 0x0u;
                device->init = init_;
                device->config = config_;
                device->read = read_;
                device->write = write_;
                device->simple_read = simple_read_;
                device->simple_write = simple_write_;
                cursor = dlist->head;

                if(__PointerIsNotNull__(dlist->head)) {
                  while(__PointerIsNotNull__(cursor->next)) {
                    cursor = cursor->next;
                  }

                  cursor->next = device;
                } else {
                  dlist->head = device;
                }

                dlist->length++;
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


  Return_t xDeviceIsAvailable(const HalfWord_t uid_, Base_t *res_) {
    FUNCTION_ENTER;
    Device_t *device = null;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(res_) && __PointerIsNotNull__(dlist)) {
      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__PointerIsNotNull__(device)) {
          *res_ = device->available;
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


  Return_t xDeviceSimpleWrite(const HalfWord_t uid_, Byte_t data_) {
    FUNCTION_ENTER;
    Device_t *device = null;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(dlist)) {
      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__PointerIsNotNull__(device)) {
          if(((DeviceModeReadWrite == device->mode) || (DeviceModeWriteOnly == device->mode)) && (DeviceStateRunning == device->state)) {
            if(OK((*device->simple_write)(device, data_))) {
              device->bytesWritten += sizeof(Byte_t);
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
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDeviceWrite(const HalfWord_t uid_, Size_t *size_, Addr_t *data_) {
    FUNCTION_ENTER;
    Device_t *device = null;
    Byte_t *data = null;
    Size_t size = 0x0u;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(size_) && (0x0u < *size_) && __PointerIsNotNull__(data_) && __PointerIsNotNull__(dlist)) {
      size = *size_;

      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__PointerIsNotNull__(device)) {
          if(((DeviceModeReadWrite == device->mode) || (DeviceModeWriteOnly == device->mode)) && (DeviceStateRunning == device->state)) {
            if(OK(__KernelAllocateMemory__((volatile Addr_t **) &data, *size_))) {
              if(__PointerIsNotNull__(data)) {
                if(OK(__memcpy__(data, data_, *size_))) {
                  if(OK((*device->write)(device, &size, data))) {
                    if(OK(__KernelFreeMemory__(data))) {
                      device->bytesWritten += size;
                      *size_ = size;
                      __ReturnOk__();
                    } else {
                      __AssertOnElse__();
                    }
                  } else {
                    __AssertOnElse__();
                    __KernelFreeMemory__(data);
                  }
                } else {
                  __AssertOnElse__();
                  __KernelFreeMemory__(data);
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


  Return_t __DeviceWrite__(const HalfWord_t uid_, Size_t *size_, Addr_t *data_) {
    FUNCTION_ENTER;
    Device_t *device = null;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(size_) && (0x0u < *size_) && __PointerIsNotNull__(data_) && __PointerIsNotNull__(dlist)) {
      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__ObjectIsValid__(device)) {
          if(((DeviceModeReadWrite == device->mode) || (DeviceModeWriteOnly == device->mode)) && (DeviceStateRunning == device->state)) {
            if(OK((*device->write)(device, size_, data_))) {
              device->bytesWritten += *size_;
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
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDeviceSimpleRead(const HalfWord_t uid_, Byte_t *data_) {
    FUNCTION_ENTER;
    Device_t *device = null;
    Byte_t data = 0x0u;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(data_) && __PointerIsNotNull__(dlist)) {
      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__PointerIsNotNull__(device)) {
          if(((DeviceModeReadWrite == device->mode) || (DeviceModeReadOnly == device->mode)) && (DeviceStateRunning == device->state)) {
            if(OK((*device->simple_read)(device, &data))) {
              *data_ = data;
              device->bytesRead += sizeof(Byte_t);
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
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDeviceRead(const HalfWord_t uid_, Size_t *size_, Addr_t **data_) {
    FUNCTION_ENTER;
    Device_t *device = null;
    Addr_t *data = null;
    Size_t size = 0x0u;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(size_) && __PointerIsNotNull__(data_) && __PointerIsNotNull__(dlist)) {
      size = *size_;

      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__PointerIsNotNull__(device)) {
          if(((DeviceModeReadWrite == device->mode) || (DeviceModeReadOnly == device->mode)) && (DeviceStateRunning == device->state)) {
            if(OK((*device->read)(device, &size, &data))) {
              if(0x0u == size) {
                if(__PointerIsNull__(data) || OK(__KernelFreeMemory__(data))) {
                  *data_ = null;
                  *size_ = 0x0u;
                  __ReturnOk__();
                } else {
                  __AssertOnElse__();
                }
              } else if(__PointerIsNotNull__(data)) {
                if(OK(__HeapAllocateMemory__((volatile Addr_t **) data_, size))) {
                  if(__PointerIsNotNull__(*data_)) {
                    if(OK(__memcpy__(*data_, data, size))) {
                      if(OK(__KernelFreeMemory__(data))) {
                        device->bytesRead += size;
                        *size_ = size;
                        __ReturnOk__();
                      } else {
                        __AssertOnElse__();
                        __HeapFreeMemory__(*data_);
                        *data_ = null;
                      }
                    } else {
                      __AssertOnElse__();
                      __KernelFreeMemory__(data);
                      __HeapFreeMemory__(*data_);
                      *data_ = null;
                    }
                  } else {
                    __AssertOnElse__();
                    __KernelFreeMemory__(data);
                  }
                } else {
                  __AssertOnElse__();
                  __KernelFreeMemory__(data);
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


  Return_t __DeviceRead__(const HalfWord_t uid_, Size_t *size_, Addr_t **data_) {
    FUNCTION_ENTER;
    Device_t *device = null;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(size_) && __PointerIsNotNull__(data_) && __PointerIsNotNull__(dlist)) {
      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__ObjectIsValid__(device)) {
          if(((DeviceModeReadWrite == device->mode) || (DeviceModeReadOnly == device->mode)) && (DeviceStateRunning == device->state)) {
            if(OK((*device->read)(device, size_, data_))) {
              if(0x0u == *size_) {
                if(__PointerIsNotNull__(*data_)) {
                  __KernelFreeMemory__(*data_);
                }

                *data_ = null;
                __ReturnOk__();
              } else if(__PointerIsNotNull__(*data_)) {
                device->bytesRead += *size_;
                __ReturnOk__();
              } else {
                __AssertOnElse__();
              }
            } else {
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
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t __DeviceListFind__(const HalfWord_t uid_, Device_t **device_) {
    FUNCTION_ENTER;
    Device_t *cursor = null;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(device_) && __PointerIsNotNull__(dlist)) {
      cursor = dlist->head;

      while(__PointerIsNotNull__(cursor) && (uid_ != cursor->uid)) {
        cursor = cursor->next;
      }

      if(__PointerIsNotNull__(cursor)) {
        *device_ = cursor;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDeviceInitDevice(const HalfWord_t uid_) {
    FUNCTION_ENTER;
    Device_t *device = null;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(dlist)) {
      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__PointerIsNotNull__(device)) {
          if(OK((*device->init)(device))) {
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
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDeviceConfigDevice(const HalfWord_t uid_, Size_t *size_, Addr_t *config_) {
    FUNCTION_ENTER;
    Device_t *device = null;
    Addr_t *config = null;
    Size_t size = 0x0u;
    Size_t returned = 0x0u;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(size_) && (0x0u < *size_) && __PointerIsNotNull__(config_) && __PointerIsNotNull__(dlist)) {
      size = *size_;
      returned = size;

      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__PointerIsNotNull__(device)) {
          if(OK(__KernelAllocateMemory__((volatile Addr_t **) &config, size))) {
            if(__PointerIsNotNull__(config)) {
              if(OK(__memcpy__(config, config_, size))) {
                if(OK((*device->config)(device, &returned, config))) {
                  if((0x0u < returned) && (size >= returned)) {
                    if(OK(__memcpy__(config_, config, returned))) {
                      if(OK(__KernelFreeMemory__(config))) {
                        *size_ = returned;
                        __ReturnOk__();
                      } else {
                        __AssertOnElse__();
                      }
                    } else {
                      __AssertOnElse__();
                      __KernelFreeMemory__(config);
                    }
                  } else {
                    __AssertOnElse__();
                    __KernelFreeMemory__(config);
                  }
                } else {
                  __AssertOnElse__();
                  __KernelFreeMemory__(config);
                }
              } else {
                __AssertOnElse__();
                __KernelFreeMemory__(config);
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
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t __DeviceConfigDevice__(const HalfWord_t uid_, Size_t *size_, Addr_t *config_) {
    FUNCTION_ENTER;
    Device_t *device = null;

    if(__DeviceUidNonZero__() && __PointerIsNotNull__(size_) && (0x0u < *size_) && __PointerIsNotNull__(config_) && __PointerIsNotNull__(dlist)) {
      if(OK(__DeviceListFind__(uid_, &device))) {
        if(__ObjectIsValid__(device)) {
          if(OK((*device->config)(device, size_, config_))) {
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
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  #if defined(POSIX_ARCH_OTHER)


    void __DeviceStateClear__(void) {
      dlist = null;

      return;
    }


  #endif
#endif /* if defined(CONFIG_ENABLE_IO_SUBSYSTEM) */