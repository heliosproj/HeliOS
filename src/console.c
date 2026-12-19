#include "config.h"
#if defined(CONFIG_ENABLE_IO_SUBSYSTEM)
  #include "console.h"
  #include "fs.h"
  #include "../drivers/char/char_driver.h"
  static ConsoleState_t consoleState;
  static Volume_t *mountedVolume = null;
  static Device_t *cachedDevice = null;
  static HalfWord_t cachedDeviceUID = 0x0u;
  static const ConsoleCommand_t commandTable[] = {{
                                                    (const Byte_t *) "help", __ConsoleCmdHelp__, (const Byte_t *) "Display available commands"
                                                  },
                                                  {
                                                    (const Byte_t *) "version", __ConsoleCmdVersion__, (const Byte_t *) "Display version information"
                                                  },
                                                  {
                                                    (const Byte_t *) "tasks", __ConsoleCmdTasks__, (const Byte_t *) "List running tasks"
                                                  },
                                                  {
                                                    (const Byte_t *) "mem", __ConsoleCmdMem__, (const Byte_t *) "Display memory statistics"
                                                  },
                                                  {
                                                    (const Byte_t *) "clear", __ConsoleCmdClear__, (const Byte_t *) "Clear the screen"
                                                  },
                                                  {
                                                    (const Byte_t *) "echo", __ConsoleCmdEcho__, (const Byte_t *) "Toggle echo mode or print message"
                                                  },
                                                  {
                                                    (const Byte_t *) "ls", __ConsoleCmdLs__, (const Byte_t *) "List directory contents"
                                                  },
                                                  {
                                                    (const Byte_t *) "cd", __ConsoleCmdCd__, (const Byte_t *) "Change directory"
                                                  },
                                                  {
                                                    (const Byte_t *) "pwd", __ConsoleCmdPwd__, (const Byte_t *) "Print working directory"
                                                  },
                                                  {
                                                    (const Byte_t *) "cat", __ConsoleCmdCat__, (const Byte_t *) "Display file contents"
                                                  },
                                                  {
                                                    (const Byte_t *) "mv", __ConsoleCmdMv__, (const Byte_t *) "Move/rename file"
                                                  },
                                                  {
                                                    (const Byte_t *) "rm", __ConsoleCmdRm__, (const Byte_t *) "Remove file"
                                                  },
                                                  {
                                                    (const Byte_t *) "mkdir", __ConsoleCmdMkdir__, (const Byte_t *) "Create directory"
                                                  },
                                                  {
                                                    null, null, null
                                                  }};
  Size_t __strnlen__(const Byte_t *str_, const Size_t size_) {
    Size_t len = 0x0u;
    if(__PointerIsNotNull__(str_) && (size_ > 0x0u)) {
      while((len < size_) && (CHAR_NULL != str_[len])) {
        len++;
      }
    }
    return (len);
  }
  Return_t __strcpy__(Byte_t *dest_, const Byte_t *src_, const Size_t size_) {
    FUNCTION_ENTER;
    Size_t i = 0x0u;
    if(__PointerIsNotNull__(dest_) && __PointerIsNotNull__(src_) && (0x0u < size_)) {
      while((i < (size_ - 0x1u)) && (CHAR_NULL != src_[i])) {
        dest_[i] = src_[i];
        i++;
      }
      dest_[i] = CHAR_NULL;
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __strncpy__(Byte_t *dest_, const Byte_t *src_, const Size_t size_) {
    FUNCTION_ENTER;
    Size_t i = 0x0u;
    if(__PointerIsNotNull__(dest_) && __PointerIsNotNull__(src_) && (0x0u < size_)) {
      for(i = 0x0u; (i < size_) && (CHAR_NULL != src_[i]); i++) {
        dest_[i] = src_[i];
      }
      for(; i < size_; i++) {
        dest_[i] = CHAR_NULL;
      }
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  /* Returns 0x0u if equal, 0x1u if s1_ is greater and 0xFFu (-1 as an unsigned Base_t) if s1_ is less. */
  Base_t __strncmp__(const Byte_t *s1_, const Byte_t *s2_, const Size_t size_) {
    Size_t i = 0x0u;
    if(__PointerIsNull__(s1_) || __PointerIsNull__(s2_) || (0x0u == size_)) {
      return (0x0u);
    }
    while((i < size_) && (CHAR_NULL != s1_[i]) && (CHAR_NULL != s2_[i])) {
      if(s1_[i] != s2_[i]) {
        return ((s1_[i] < s2_[i]) ? 0xFFu : 0x1u);
      }
      i++;
    }
    if((i < size_) && (s1_[i] == s2_[i])) {
      return (0x0u);
    }
    return ((i < size_) ? ((s1_[i] < s2_[i]) ? 0xFFu : 0x1u) : 0x0u);
  }
  Return_t __strcat__(Byte_t *dest_, const Byte_t *src_, const Size_t size_) {
    FUNCTION_ENTER;
    Size_t destLen = 0x0u;
    Size_t i = 0x0u;
    if(__PointerIsNotNull__(dest_) && __PointerIsNotNull__(src_) && (0x0u < size_)) {
      destLen = __strnlen__(dest_, size_);
      if(destLen < size_) {
        while(((destLen + i) < (size_ - 0x1u)) && (CHAR_NULL != src_[i])) {
          dest_[destLen + i] = src_[i];
          i++;
        }
        dest_[destLen + i] = CHAR_NULL;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Byte_t * __strnchr__(const Byte_t *str_, const Byte_t ch_, const Size_t size_) {
    Size_t i = 0x0u;
    if(__PointerIsNull__(str_) || (0x0u == size_)) {
      return (null);
    }
    for(i = 0x0u; i < size_; i++) {
      if(str_[i] == ch_) {
        return ((Byte_t *) &str_[i]);
      }
      if(CHAR_NULL == str_[i]) {
        break;
      }
    }
    return (null);
  }
  Byte_t * __strnrchr__(const Byte_t *str_, const Byte_t ch_, const Size_t size_) {
    Size_t len = 0x0u;
    Size_t i = 0x0u;
    if(__PointerIsNull__(str_) || (0x0u == size_)) {
      return (null);
    }
    len = __strnlen__(str_, size_);
    for(i = len; i > 0x0u; i--) {
      if(str_[i - 0x1u] == ch_) {
        return ((Byte_t *) &str_[i - 0x1u]);
      }
    }
    if((CHAR_NULL == ch_) && (len < size_)) {
      return ((Byte_t *) &str_[len]);
    }
    return (null);
  }
  Return_t __path_join__(Byte_t *dest_, const Byte_t *base_, const Byte_t *path_, Size_t destSize, Size_t baseSize, Size_t pathSize) {
    FUNCTION_ENTER;
    Size_t baseLen = 0x0u;
    Size_t pathLen = 0x0u;
    Size_t offset = 0x0u;
    Base_t needSlash = false;
    if(__PointerIsNotNull__(dest_) && __PointerIsNotNull__(base_) && __PointerIsNotNull__(path_) && (0x0u != destSize) && (0x0u != baseSize) && (0x0u !=
      pathSize)) {
      baseLen = __strnlen__(base_, baseSize);
      pathLen = __strnlen__(path_, pathSize);
      if((0x0u != baseLen) && (0x0u != pathLen)) {
        if(CHAR_SLASH == path_[0x0u]) {
          if(pathLen < destSize) {
            if(OK(__memcpy__(dest_, path_, pathLen))) {
              dest_[pathLen] = CHAR_NULL;
              __ReturnOk__();
            } else {
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }
        } else {
          needSlash = (CHAR_SLASH != base_[baseLen - 0x1u]);
          offset = baseLen + (needSlash ? 0x1u : 0x0u);
          if((offset + pathLen) < destSize) {
            if(OK(__memcpy__(dest_, base_, baseLen))) {
              if(needSlash) {
                dest_[baseLen] = CHAR_SLASH;
              }
              if(OK(__memcpy__(&dest_[offset], path_, pathLen))) {
                dest_[offset + pathLen] = CHAR_NULL;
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
        }
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __path_normalize__(Byte_t *path_, Size_t size_) {
    FUNCTION_ENTER;
    Size_t i = 0x0u;
    Size_t j = 0x0u;
    Size_t len = 0x0u;
    Byte_t temp[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    Byte_t segments[CONFIG_FS_MAX_PATH_LENGTH / PATH_SEGMENTS_DIVISOR][CONFIG_FS_MAX_PATH_LENGTH] = {{
                                                                                   0x0u
                                                                                 }};
    Size_t segmentCount = 0x0u;
    Size_t k = 0x0u;
    Size_t segLen = 0x0u;
    Size_t segIdx = 0x0u;
    if(__PointerIsNotNull__(path_) && (0x0u != size_)) {
      len = __strnlen__(path_, size_);
      if((0x0u != len) && (len < size_) && (len < CONFIG_FS_MAX_PATH_LENGTH)) {
        for(i = 0x0u; i < len; i++) {
          temp[i] = path_[i];
        }
        temp[len] = CHAR_NULL;
        i = 0x0u;
        if(CHAR_SLASH == temp[0x0u]) {
          i = 0x1u;
        }
        segIdx = 0x0u;
        for(; i <= len; i++) {
          if((CHAR_SLASH == temp[i]) || (CHAR_NULL == temp[i])) {
            if(segIdx > 0x0u) {
              segments[segmentCount][segIdx] = CHAR_NULL;
              if((segments[segmentCount][0x0u] == '.') && (segments[segmentCount][0x1u] == '.') && (segments[segmentCount][PATH_SEGMENTS_DIVISOR] == CHAR_NULL)) {
                if(segmentCount > 0x0u) {
                  segmentCount--;
                }
              } else if(!((segments[segmentCount][0x0u] == '.') && (segments[segmentCount][0x1u] == CHAR_NULL))) {
                segmentCount++;
              }
              segIdx = 0x0u;
            }
          } else {
            segments[segmentCount][segIdx++] = temp[i];
          }
        }
        j = 0x0u;
        if(CHAR_SLASH == path_[0x0u]) {
          path_[j++] = CHAR_SLASH;
        }
        for(k = 0x0u; k < segmentCount; k++) {
          Size_t m = 0x0u;
          segLen = __strnlen__(segments[k], CONFIG_FS_MAX_PATH_LENGTH);
          if(k > 0x0u) {
            path_[j++] = CHAR_SLASH;
          }
          for(m = 0x0u; m < segLen; m++) {
            path_[j++] = segments[k][m];
          }
        }
        if((0x0u == j) || ((0x1u == j) && (CHAR_SLASH == path_[0x0u]))) {
          path_[0x0u] = CHAR_SLASH;
          j = 0x1u;
        }
        path_[j] = CHAR_NULL;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Base_t __path_is_absolute__(const Byte_t *path_, Size_t size_) {
    if(__PointerIsNull__(path_) || (0x0u == size_)) {
      return (false);
    }
    return ((CHAR_SLASH == path_[0x0u]) ? true : false);
  }
  Return_t __path_dirname__(Byte_t *dest_, const Byte_t *path_, Size_t destSize, Size_t pathSize) {
    FUNCTION_ENTER;
    Size_t len = 0x0u;
    Size_t i = 0x0u;
    if(__PointerIsNotNull__(dest_) && __PointerIsNotNull__(path_) && (0x0u != destSize) && (0x0u != pathSize)) {
      len = __strnlen__(path_, pathSize);
      if(0x0u == len) {
        if(OK(__strcpy__(dest_, (const Byte_t *) ".", destSize))) {
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
      } else {
        for(i = len; i > 0x0u; i--) {
          if(CHAR_SLASH == path_[i - 0x1u]) {
            break;
          }
        }
        if(0x0u == i) {
          if(OK(__strcpy__(dest_, (const Byte_t *) ".", destSize))) {
            __ReturnOk__();
          } else {
            __AssertOnElse__();
          }
        } else if(0x1u == i) {
          if(OK(__strcpy__(dest_, (const Byte_t *) "/", destSize))) {
            __ReturnOk__();
          } else {
            __AssertOnElse__();
          }
        } else {
          if(i <= destSize) {
            if(OK(__strncpy__(dest_, path_, i - 0x1u))) {
              dest_[i - 0x1u] = CHAR_NULL;
              __ReturnOk__();
            } else {
              __AssertOnElse__();
            }
          } else {
            __AssertOnElse__();
          }
        }
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __path_basename__(Byte_t *dest_, const Byte_t *path_, Size_t destSize, Size_t pathSize) {
    FUNCTION_ENTER;
    Size_t len = 0x0u;
    Size_t i = 0x0u;
    Size_t start = 0x0u;
    if(__PointerIsNotNull__(dest_) && __PointerIsNotNull__(path_) && (0x0u != destSize) && (0x0u != pathSize)) {
      len = __strnlen__(path_, pathSize);
      if(0x0u == len) {
        if(OK(__strcpy__(dest_, (const Byte_t *) ".", destSize))) {
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
      } else {
        for(i = len; i > 0x0u; i--) {
          if(CHAR_SLASH == path_[i - 0x1u]) {
            start = i;
            break;
          }
        }
        if((0x1u == len) && (CHAR_SLASH == path_[0x0u])) {
          if(OK(__strcpy__(dest_, (const Byte_t *) "/", destSize))) {
            __ReturnOk__();
          } else {
            __AssertOnElse__();
          }
        } else if((len - start) < destSize) {
          for(i = 0x0u; i < (len - start); i++) {
            dest_[i] = path_[start + i];
          }
          dest_[len - start] = CHAR_NULL;
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t xConsoleInit(void) {
    FUNCTION_ENTER;
    consoleState.deviceReady = false;
  #if defined(CONFIG_CONSOLE_ECHO_ENABLED)
      consoleState.echoEnabled = true;
  #else
      consoleState.echoEnabled = false;
  #endif
    consoleState.bufferPosition = 0x0u;
    consoleState.previousChar = CHAR_NULL;
    __memset__(consoleState.commandBuffer, CHAR_NULL, CONFIG_CONSOLE_MAX_COMMAND_LENGTH + 0x1u);
    __strcpy__(consoleState.currentWorkingDirectory, (const Byte_t *) "/", CONFIG_FS_MAX_PATH_LENGTH);
    if(__PointerIsNotNull__(mountedVolume)) {
      xFSUnmount(mountedVolume);
      mountedVolume = null;
    }
    __ReturnOk__();
    FUNCTION_EXIT;
  }
  void vConsoleTask(Task_t *task_, TaskParm_t *parm_) {
    Byte_t ch = 0x00u;
    (void) task_;
    (void) parm_;
    if(OK(__ConsoleCheckDevice__())) {
      if(!consoleState.deviceReady) {
        consoleState.deviceReady = true;
        __ConsoleWriteString__((const Byte_t *) CONSOLE_BANNER);
        if(OK(xFSMount(&mountedVolume))) {
          __ConsoleWriteString__((const Byte_t *) "Filesystem mounted successfully.\r\n");
        } else {
          __ConsoleWriteString__((const Byte_t *) "Warning: Filesystem not available.\r\n");
        }
        __ConsolePrintPrompt__();
      }
    } else {
      if(consoleState.deviceReady) {
        consoleState.deviceReady = false;
        consoleState.bufferPosition = 0x0u;
        if(__PointerIsNotNull__(mountedVolume)) {
          xFSUnmount(mountedVolume);
          mountedVolume = null;
        }
      }
      return;
    }
    if(OK(__ConsoleReadChar__(&ch))) {
      if((CHAR_LF == ch) && (CHAR_CR == consoleState.previousChar)) {
      } else if((CHAR_BACKSPACE == ch) || (CHAR_DEL == ch)) {
        __ConsoleHandleBackspace__();
      } else if((CHAR_CR == ch) || (CHAR_LF == ch)) {
        __ConsoleWriteString__((const Byte_t *) "\r\n");
        if(consoleState.bufferPosition > 0x0u) {
          consoleState.commandBuffer[consoleState.bufferPosition] = CHAR_NULL;
          __ConsoleProcessCommand__();
          consoleState.bufferPosition = 0x0u;
        }
        __ConsolePrintPrompt__();
      } else if((ch >= CHAR_PRINTABLE_MIN) && (ch <= CHAR_PRINTABLE_MAX)) {
        if(consoleState.bufferPosition < CONFIG_CONSOLE_MAX_COMMAND_LENGTH) {
          consoleState.commandBuffer[consoleState.bufferPosition++] = ch;
          if(consoleState.echoEnabled) {
            Byte_t echoChar[CONFIG_CONSOLE_ECHO_BUFFER_SIZE] = {
              0x0u
            };
            echoChar[0x0u] = ch;
            echoChar[0x1] = CHAR_NULL;
            __ConsoleWriteString__(echoChar);
          }
        }
      }
      consoleState.previousChar = ch;
    }
  }
  Return_t __ConsoleCheckDevice__(void) {
    FUNCTION_ENTER;
    Base_t needLookup = true;
    if(__PointerIsNotNull__(cachedDevice) && (CONFIG_CHAR_DEVICE_UID == cachedDeviceUID)) {
      if(DeviceStateRunning == cachedDevice->state) {
        needLookup = false;
      } else {
        cachedDevice = null;
        cachedDeviceUID = 0x0u;
      }
    }
    if(needLookup) {
      if(OK(__DeviceListFind__(CONFIG_CHAR_DEVICE_UID, &cachedDevice))) {
        if(__PointerIsNotNull__(cachedDevice) && (DeviceStateRunning == cachedDevice->state)) {
          cachedDeviceUID = CONFIG_CHAR_DEVICE_UID;
        } else {
          cachedDevice = null;
          cachedDeviceUID = 0x0u;
          __AssertOnElse__();
        }
      } else {
        cachedDevice = null;
        cachedDeviceUID = 0x0u;
        __AssertOnElse__();
      }
    }
    if(!needLookup || (__PointerIsNotNull__(cachedDevice) && (DeviceStateRunning == cachedDevice->state))) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleWriteString__(const Byte_t *str_) {
    FUNCTION_ENTER;
    Word_t len = 0x0u;
    Size_t size = 0x0u;
    Device_t *device = null;
    CharDeviceCommand_t cmd = {
      0x0u
    };
    Base_t success = false;
    if(__PointerIsNotNull__(str_)) {
      len = __strnlen__(str_, CONFIG_CONSOLE_MAX_STRING_LENGTH);
      if(0x0u < len) {
        if(__PointerIsNotNull__(cachedDevice) && (CONFIG_CHAR_DEVICE_UID == cachedDeviceUID)) {
          device = cachedDevice;
        } else {
          if(OK(__DeviceListFind__(CONFIG_CHAR_DEVICE_UID, &device))) {
            cachedDevice = device;
            cachedDeviceUID = CONFIG_CHAR_DEVICE_UID;
          } else {
            device = null;
          }
        }
        if(__PointerIsNotNull__(device)) {
          cmd.command = CHAR_CMD_SET_PARAMS;
          cmd.byteCount = (HalfWord_t) len;
          cmd.transferMode = CHAR_IO_MODE_INTERRUPT;
          size = sizeof(CharDeviceCommand_t);
          if(OK((*device->config)(device, &size, (Addr_t *) &cmd))) {
            size = len;
            if(OK((*device->write)(device, &size, (Addr_t *) str_))) {
              success = true;
            } else {
              cmd.transferMode = CHAR_IO_MODE_BLOCKING;
              size = sizeof(CharDeviceCommand_t);
              if(OK((*device->config)(device, &size, (Addr_t *) &cmd))) {
                size = len;
                if(OK((*device->write)(device, &size, (Addr_t *) str_))) {
                  success = true;
                } else {
                  __AssertOnElse__();
                }
              } else {
                __AssertOnElse__();
              }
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
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleReadChar__(Byte_t *ch_) {
    FUNCTION_ENTER;
    Size_t size = 0x1u;
    Addr_t *readData = null;
    Device_t *device = null;
    CharDeviceCommand_t cmd = {
      0x0u
    };
    Base_t success = false;
    if(__PointerIsNotNull__(ch_)) {
      if(__PointerIsNotNull__(cachedDevice) && (CONFIG_CHAR_DEVICE_UID == cachedDeviceUID)) {
        device = cachedDevice;
      } else {
        if(OK(__DeviceListFind__(CONFIG_CHAR_DEVICE_UID, &device))) {
          cachedDevice = device;
          cachedDeviceUID = CONFIG_CHAR_DEVICE_UID;
        } else {
          device = null;
        }
      }
      if(__PointerIsNotNull__(device)) {
        cmd.command = CHAR_CMD_SET_PARAMS;
        cmd.byteCount = 0x1u;
        cmd.transferMode = CHAR_IO_MODE_BLOCKING;
        size = sizeof(CharDeviceCommand_t);
        if(OK((*device->config)(device, &size, (Addr_t *) &cmd))) {
          size = 0x1u;
          if(OK((*device->read)(device, &size, &readData))) {
            if(__PointerIsNotNull__(readData) && (0x0u < size)) {
              *ch_ = *((Byte_t *) readData);
              __KernelFreeMemory__(readData);
              success = true;
            } else {
              if(__PointerIsNotNull__(readData)) {
                __KernelFreeMemory__(readData);
              }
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
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  void __ConsolePrintPrompt__(void) {
    __ConsoleWriteString__((const Byte_t *) CONFIG_CONSOLE_PROMPT);
  }
  Return_t __ConsoleHandleBackspace__(void) {
    FUNCTION_ENTER;
    if(consoleState.bufferPosition > 0x0u) {
      consoleState.bufferPosition--;
      consoleState.commandBuffer[consoleState.bufferPosition] = 0x00u;
      if(consoleState.echoEnabled) {
        __ConsoleWriteString__((const Byte_t *) "\b \b");
      }
      __ReturnOk__();
    } else {
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleProcessCommand__(void) {
    FUNCTION_ENTER;
    Byte_t *cmdName = consoleState.commandBuffer;
    Byte_t *cmdArgs = null;
    Word_t i = 0x0u;
    Base_t commandFound = false;
    Base_t success = false;
    __SkipWhitespace__((const Byte_t **) &cmdName);
    for(i = 0x0u; cmdName[i] != CHAR_NULL; i++) {
      if(CHAR_SPACE == cmdName[i]) {
        cmdName[i] = CHAR_NULL;
        cmdArgs = &cmdName[i + 0x1u];
        __SkipWhitespace__((const Byte_t **) &cmdArgs);
        break;
      }
    }
    if(CHAR_NULL == cmdName[0x0u]) {
      success = true;
    } else {
      for(i = 0x0u; __PointerIsNotNull__(commandTable[i].name) && !commandFound; i++) {
        if(0x0u == __strncmp__(cmdName, commandTable[i].name, CONFIG_CONSOLE_MAX_COMMAND_LENGTH)) {
          if(__PointerIsNotNull__(commandTable[i].handler)) {
            if(OK(commandTable[i].handler((const Byte_t *) cmdArgs))) {
              success = true;
            } else {
              __AssertOnElse__();
            }
            commandFound = true;
          }
        }
      }
      if(!commandFound) {
        __ConsoleWriteString__((const Byte_t *) "Unknown command: ");
        __ConsoleWriteString__(cmdName);
        __ConsoleWriteString__((const Byte_t *) "\r\nType 'help' for available commands.\r\n");
        __AssertOnElse__();
      }
    }
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdHelp__(const Byte_t *args_) {
    FUNCTION_ENTER;
    Word_t i = 0x0u;
    (void) args_;
    __ConsoleWriteString__((const Byte_t *) "Available commands:\r\n");
    for(i = 0x0u; __PointerIsNotNull__(commandTable[i].name); i++) {
      __ConsoleWriteString__((const Byte_t *) "  ");
      __ConsoleWriteString__(commandTable[i].name);
      __ConsoleWriteString__((const Byte_t *) " - ");
      __ConsoleWriteString__(commandTable[i].description);
      __ConsoleWriteString__((const Byte_t *) "\r\n");
    }
    __ReturnOk__();
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdVersion__(const Byte_t *args_) {
    FUNCTION_ENTER;
    (void) args_;
    __ConsoleWriteString__((const Byte_t *) "HeliOS Embedded Operating System\r\n");
    __ConsoleWriteString__((const Byte_t *) "Version: " OS_VERSION_STRING "\r\n");
    __ConsoleWriteString__((const Byte_t *) "(C) 2020-2026 Manny Peterson <manny@heliosproj.org>\r\n");
    __ConsoleWriteString__((const Byte_t *) "License: GPL-2.0-or-later\r\n");
    __ReturnOk__();
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdTasks__(const Byte_t *args_) {
    FUNCTION_ENTER;
    TaskInfo_t *taskList = null;
    Base_t taskCount = 0x0u;
    Base_t i = 0x0u;
    Byte_t numBuf[CONFIG_CONSOLE_NUM_BUFFER_SIZE] = {
      0x0u
    };
    (void) args_;
    __ConsoleWriteString__((const Byte_t *) "Task List:\r\n");
    __ConsoleWriteString__((const Byte_t *) "  ID   State      Runtime\r\n");
    __ConsoleWriteString__((const Byte_t *) "  ---- ---------- --------\r\n");
    if(OK(xTaskGetAllTaskInfo(&taskList, &taskCount))) {
      for(i = 0x0u; i < taskCount; i++) {
        if(!__ObjectIsValid__(&taskList[i])) {
          __ConsoleWriteString__((const Byte_t *) "  [CORRUPTED TASK ENTRY]\r\n");
          continue;
        }
        __ConsoleWriteString__((const Byte_t *) "  ");
        __uitoah__((Word_t) taskList[i].id, numBuf, sizeof(numBuf));
        __ConsoleWriteString__(numBuf);
        __ConsoleWriteString__((const Byte_t *) "   ");
        switch(taskList[i].state) {
        case TaskStateSuspended:
          __ConsoleWriteString__((const Byte_t *) "Suspended  ");
          break;
        case TaskStateRunning:
          __ConsoleWriteString__((const Byte_t *) "Running    ");
          break;
        case TaskStateWaiting:
          __ConsoleWriteString__((const Byte_t *) "Waiting    ");
          break;
        default:
          __ConsoleWriteString__((const Byte_t *) "Unknown    ");
          break;
        }
        __uitoah__((Word_t) taskList[i].totalRunTime, numBuf, sizeof(numBuf));
        __ConsoleWriteString__(numBuf);
        __ConsoleWriteString__((const Byte_t *) "\r\n");
      }
      xMemFree(taskList);
      __ReturnOk__();
    } else {
      __ConsoleWriteString__((const Byte_t *) "Error: Unable to retrieve task information.\r\n");
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdMem__(const Byte_t *args_) {
    FUNCTION_ENTER;
    MemoryRegionStats_t *memState = null;
    Byte_t numBuf[CONFIG_CONSOLE_NUM_BUFFER_SIZE] = {
      0x0u
    };
    (void) args_;
    __ConsoleWriteString__((const Byte_t *) "Memory Statistics:\r\n");
    if(OK(xMemGetHeapStats(&memState))) {
      if(!__ObjectIsValid__(memState)) {
        __ConsoleWriteString__((const Byte_t *) "Error: Corrupted memory statistics.\r\n");
        xMemFree(memState);
        FUNCTION_EXIT;
      }
      __ConsoleWriteString__((const Byte_t *) "  Available Space:  ");
      __uitoah__((Word_t) memState->availableSpaceInBytes, numBuf, sizeof(numBuf));
      __ConsoleWriteString__(numBuf);
      __ConsoleWriteString__((const Byte_t *) " bytes\r\n");
      __ConsoleWriteString__((const Byte_t *) "  Free Blocks:      ");
      __uitoah__((Word_t) memState->numberOfFreeBlocks, numBuf, sizeof(numBuf));
      __ConsoleWriteString__(numBuf);
      __ConsoleWriteString__((const Byte_t *) "\r\n");
      __ConsoleWriteString__((const Byte_t *) "  Largest Free:     ");
      __uitoah__((Word_t) memState->largestFreeEntryInBytes, numBuf, sizeof(numBuf));
      __ConsoleWriteString__(numBuf);
      __ConsoleWriteString__((const Byte_t *) " bytes\r\n");
      __ConsoleWriteString__((const Byte_t *) "  Smallest Free:    ");
      __uitoah__((Word_t) memState->smallestFreeEntryInBytes, numBuf, sizeof(numBuf));
      __ConsoleWriteString__(numBuf);
      __ConsoleWriteString__((const Byte_t *) " bytes\r\n");
      xMemFree(memState);
      __ReturnOk__();
    } else {
      __ConsoleWriteString__((const Byte_t *) "Error: Unable to retrieve memory information.\r\n");
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdClear__(const Byte_t *args_) {
    FUNCTION_ENTER;
    (void) args_;
    __ConsoleWriteString__((const Byte_t *) "\x1b[2J\x1b[H");
    __ReturnOk__();
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdEcho__(const Byte_t *args_) {
    FUNCTION_ENTER;
    if(__PointerIsNotNull__(args_) && (CHAR_NULL != args_[0x0u])) {
      __ConsoleWriteString__(args_);
      __ConsoleWriteString__((const Byte_t *) "\r\n");
    } else {
      consoleState.echoEnabled = !consoleState.echoEnabled;
      if(consoleState.echoEnabled) {
        __ConsoleWriteString__((const Byte_t *) "Echo enabled.\r\n");
      } else {
        __ConsoleWriteString__((const Byte_t *) "Echo disabled.\r\n");
      }
    }
    __ReturnOk__();
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdLs__(const Byte_t *args_) {
    FUNCTION_ENTER;
    Dir_t *dir = null;
    DirEntry_t *entry = null;
    Byte_t path[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    Byte_t numBuf[CONFIG_CONSOLE_NUM_BUFFER_SIZE] = {
      0x0u
    };
    Base_t success = false;
    Base_t pathBuilt = false;
    if(__PointerIsNotNull__(mountedVolume)) {
      if(__PointerIsNotNull__(args_) && (CHAR_NULL != args_[0x0u])) {
        if(OK(__ConsoleResolvePath__(path, args_))) {
          pathBuilt = true;
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Path too long.\r\n");
          __AssertOnElse__();
        }
      } else {
        __strcpy__(path, consoleState.currentWorkingDirectory, CONFIG_FS_MAX_PATH_LENGTH);
        pathBuilt = true;
      }
    }
    if(pathBuilt) {
      if(OK(xDirOpen(&dir, mountedVolume, path))) {
        __ConsoleWriteString__((const Byte_t *) "Directory listing for: ");
        __ConsoleWriteString__(path);
        __ConsoleWriteString__((const Byte_t *) "\r\n");
        while(OK(xDirRead(dir, &entry))) {
          if(!__ObjectIsValid__(entry)) {
            __ConsoleWriteString__((const Byte_t *) "  [CORRUPTED DIR ENTRY]\r\n");
            xMemFree(entry);
            continue;
          }
          __ConsoleWriteString__((const Byte_t *) "  ");
          if(entry->isDirectory) {
            __ConsoleWriteString__((const Byte_t *) "[DIR]  ");
          } else {
            __ConsoleWriteString__((const Byte_t *) "[FILE] ");
          }
          __ConsoleWriteString__(entry->name);
          if(!entry->isDirectory) {
            __ConsoleWriteString__((const Byte_t *) " (");
            __uitoah__((Word_t) entry->size, numBuf, sizeof(numBuf));
            __ConsoleWriteString__(numBuf);
            __ConsoleWriteString__((const Byte_t *) " bytes)");
          }
          __ConsoleWriteString__((const Byte_t *) "\r\n");
          xMemFree(entry);
        }
        xDirClose(dir);
        success = true;
      } else {
        __ConsoleWriteString__((const Byte_t *) "Error: Unable to open directory.\r\n");
        __AssertOnElse__();
      }
    } else if(__PointerIsNull__(mountedVolume)) {
      __ConsoleWriteString__((const Byte_t *) "Error: No filesystem mounted.\r\n");
      __AssertOnElse__();
    } else {
      __AssertOnElse__();
    }
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdCd__(const Byte_t *args_) {
    FUNCTION_ENTER;
    Byte_t newPath[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    Base_t success = false;
    Base_t pathBuilt = false;
    if(__PointerIsNotNull__(mountedVolume)) {
      if(!__PointerIsNotNull__(args_) || (CHAR_NULL == args_[0x0u])) {
        __strcpy__(newPath, (const Byte_t *) "/", CONFIG_FS_MAX_PATH_LENGTH);
        pathBuilt = true;
      } else if(0x0u == __strncmp__(args_, (const Byte_t *) "..", CONFIG_CONSOLE_MAX_COMMAND_LENGTH)) {
        if(OK(__path_dirname__(newPath, consoleState.currentWorkingDirectory, CONFIG_FS_MAX_PATH_LENGTH, CONFIG_FS_MAX_PATH_LENGTH))) {
          pathBuilt = true;
        } else {
          __strcpy__(newPath, (const Byte_t *) "/", CONFIG_FS_MAX_PATH_LENGTH);
          pathBuilt = true;
        }
      } else if(__path_is_absolute__(args_, CONFIG_CONSOLE_MAX_COMMAND_LENGTH)) {
        __strcpy__(newPath, args_, CONFIG_FS_MAX_PATH_LENGTH);
        pathBuilt = true;
      } else {
        if(OK(__path_join__(newPath, consoleState.currentWorkingDirectory, args_, CONFIG_FS_MAX_PATH_LENGTH, CONFIG_FS_MAX_PATH_LENGTH,
          CONFIG_CONSOLE_MAX_COMMAND_LENGTH))) {
          pathBuilt = true;
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Path too long.\r\n");
          __AssertOnElse__();
        }
      }
      if(pathBuilt) {
        if(OK(__path_normalize__(newPath, CONFIG_FS_MAX_PATH_LENGTH))) {
          if(__ConsoleIsDirectory__(newPath)) {
            __strcpy__(consoleState.currentWorkingDirectory, newPath, CONFIG_FS_MAX_PATH_LENGTH);
            success = true;
          } else {
            __ConsoleWriteString__((const Byte_t *) "Error: Directory not found.\r\n");
            __AssertOnElse__();
          }
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Invalid path.\r\n");
          __AssertOnElse__();
        }
      }
    } else {
      __ConsoleWriteString__((const Byte_t *) "Error: No filesystem mounted.\r\n");
      __AssertOnElse__();
    }
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdPwd__(const Byte_t *args_) {
    FUNCTION_ENTER;
    (void) args_;
    __ConsoleWriteString__(consoleState.currentWorkingDirectory);
    __ConsoleWriteString__((const Byte_t *) "\r\n");
    __ReturnOk__();
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdCat__(const Byte_t *args_) {
    FUNCTION_ENTER;
    File_t *file = null;
    Byte_t *buffer = null;
    Word_t bytesToRead = 0x0u;
    Word_t fileSize = 0x0u;
    Word_t totalRead = 0x0u;
    Byte_t path[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    Base_t success = false;
    Base_t pathBuilt = false;
    Base_t fileOpened = false;
    if(__PointerIsNotNull__(mountedVolume) && __PointerIsNotNull__(args_) && (0x00u != args_[0x0u])) {
      if(__path_is_absolute__(args_, CONFIG_CONSOLE_MAX_COMMAND_LENGTH)) {
        __strcpy__(path, args_, CONFIG_FS_MAX_PATH_LENGTH);
        pathBuilt = true;
      } else {
        if(OK(__path_join__(path, consoleState.currentWorkingDirectory, args_, CONFIG_FS_MAX_PATH_LENGTH, CONFIG_FS_MAX_PATH_LENGTH,
          CONFIG_CONSOLE_MAX_COMMAND_LENGTH))) {
          pathBuilt = true;
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Path too long.\r\n");
          __AssertOnElse__();
        }
      }
      if(pathBuilt) {
        if(OK(xFileOpen(&file, mountedVolume, path, FS_MODE_READ))) {
          fileOpened = true;
          if(OK(xFileGetSize(file, &fileSize))) {
            if(0x0u < fileSize) {
              Base_t readError = false;
              Byte_t lastByte = CHAR_NULL;
              while((totalRead < fileSize) && !readError) {
                bytesToRead = (fileSize - totalRead) > CONFIG_CONSOLE_CAT_BUFFER_SIZE ? CONFIG_CONSOLE_CAT_BUFFER_SIZE : (fileSize - totalRead);
                buffer = null;
                if(OK(xFileRead(file, bytesToRead, &buffer))) {
                  Word_t i = 0x0u;
                  Byte_t ch[CONFIG_CONSOLE_ECHO_BUFFER_SIZE] = {
                    0x00u, 0x00u
                  };
                  for(i = 0x0u; i < bytesToRead; i++) {
                    ch[0x0u] = buffer[i];
                    if(CHAR_LF == ch[0x0u]) {
                      __ConsoleWriteString__((const Byte_t *) "\r\n");
                    } else {
                      __ConsoleWriteString__(ch);
                    }
                  }
                  lastByte = buffer[bytesToRead - 0x1u];
                  totalRead += bytesToRead;
                  xMemFree(buffer);
                } else {
                  __ConsoleWriteString__((const Byte_t *) "Error: Failed to read file.\r\n");
                  readError = true;
                  __AssertOnElse__();
                }
              }
              if(!readError) {
                if(CHAR_LF != lastByte) {
                  __ConsoleWriteString__((const Byte_t *) "\r\n");
                }
                success = true;
              }
            } else {
              __ConsoleWriteString__((const Byte_t *) "(empty file)\r\n");
              success = true;
            }
          } else {
            __ConsoleWriteString__((const Byte_t *) "Error: Unable to get file size.\r\n");
            __AssertOnElse__();
          }
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Unable to open file.\r\n");
          __AssertOnElse__();
        }
      }
    } else {
      if(!__PointerIsNotNull__(mountedVolume)) {
        __ConsoleWriteString__((const Byte_t *) "Error: No filesystem mounted.\r\n");
      } else {
        __ConsoleWriteString__((const Byte_t *) "Error: No file specified.\r\n");
      }
      __AssertOnElse__();
    }
    if(fileOpened) {
      xFileClose(file);
    }
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdMv__(const Byte_t *args_) {
    FUNCTION_ENTER;
    Byte_t oldPath[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    Byte_t newPath[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    const Byte_t *src = args_;
    const Byte_t *dst = null;
    Word_t i = 0x0u;
    Base_t success = false;
    if(__PointerIsNotNull__(mountedVolume) && __PointerIsNotNull__(args_) && (CHAR_NULL != args_[0x0u])) {
      for(i = 0x0u; args_[i] != CHAR_NULL; i++) {
        if(CHAR_SPACE == args_[i]) {
          dst = &args_[i + 0x1u];
          __SkipWhitespace__(&dst);
          break;
        }
      }
      if(__PointerIsNotNull__(dst) && (CHAR_NULL != dst[0x0u]) && (i < CONFIG_FS_MAX_PATH_LENGTH)) {
        __memcpy__(newPath, src, i);
        newPath[i] = CHAR_NULL;
        if(OK(__ConsoleResolvePath__(oldPath, newPath)) && OK(__ConsoleResolvePath__(newPath, dst))) {
          if(OK(xFileRename(mountedVolume, oldPath, newPath))) {
            success = true;
          } else {
            __ConsoleWriteString__((const Byte_t *) "Error: Unable to rename/move file.\r\n");
            __AssertOnElse__();
          }
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Path too long.\r\n");
          __AssertOnElse__();
        }
      } else {
        __ConsoleWriteString__((const Byte_t *) "Error: Usage: mv <source> <destination>\r\n");
        __AssertOnElse__();
      }
    } else {
      if(!__PointerIsNotNull__(mountedVolume)) {
        __ConsoleWriteString__((const Byte_t *) "Error: No filesystem mounted.\r\n");
      } else {
        __ConsoleWriteString__((const Byte_t *) "Error: Usage: mv <source> <destination>\r\n");
      }
      __AssertOnElse__();
    }
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdRm__(const Byte_t *args_) {
    FUNCTION_ENTER;
    Byte_t path[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    Base_t success = false;
    Base_t pathBuilt = false;
    if(__PointerIsNotNull__(mountedVolume) && __PointerIsNotNull__(args_) && (CHAR_NULL != args_[0x0u])) {
      if(__path_is_absolute__(args_, CONFIG_CONSOLE_MAX_COMMAND_LENGTH)) {
        __strcpy__(path, args_, CONFIG_FS_MAX_PATH_LENGTH);
        pathBuilt = true;
      } else {
        if(OK(__path_join__(path, consoleState.currentWorkingDirectory, args_, CONFIG_FS_MAX_PATH_LENGTH, CONFIG_FS_MAX_PATH_LENGTH,
          CONFIG_CONSOLE_MAX_COMMAND_LENGTH))) {
          pathBuilt = true;
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Path too long.\r\n");
          __AssertOnElse__();
        }
      }
      if(pathBuilt) {
        if(OK(xFileUnlink(mountedVolume, path))) {
          success = true;
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Unable to remove file.\r\n");
          __AssertOnElse__();
        }
      }
    } else {
      if(!__PointerIsNotNull__(mountedVolume)) {
        __ConsoleWriteString__((const Byte_t *) "Error: No filesystem mounted.\r\n");
      } else {
        __ConsoleWriteString__((const Byte_t *) "Error: No file specified.\r\n");
      }
      __AssertOnElse__();
    }
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleCmdMkdir__(const Byte_t *args_) {
    FUNCTION_ENTER;
    Byte_t path[CONFIG_FS_MAX_PATH_LENGTH] = {
      0x0u
    };
    Base_t success = false;
    Base_t pathBuilt = false;
    if(__PointerIsNotNull__(mountedVolume) && __PointerIsNotNull__(args_) && (CHAR_NULL != args_[0x0u])) {
      if(__path_is_absolute__(args_, CONFIG_CONSOLE_MAX_COMMAND_LENGTH)) {
        __strcpy__(path, args_, CONFIG_FS_MAX_PATH_LENGTH);
        pathBuilt = true;
      } else {
        if(OK(__path_join__(path, consoleState.currentWorkingDirectory, args_, CONFIG_FS_MAX_PATH_LENGTH, CONFIG_FS_MAX_PATH_LENGTH,
          CONFIG_CONSOLE_MAX_COMMAND_LENGTH))) {
          pathBuilt = true;
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Path too long.\r\n");
          __AssertOnElse__();
        }
      }
      if(pathBuilt) {
        if(OK(xDirMake(mountedVolume, path))) {
          success = true;
        } else {
          __ConsoleWriteString__((const Byte_t *) "Error: Unable to create directory.\r\n");
          __AssertOnElse__();
        }
      }
    } else {
      if(!__PointerIsNotNull__(mountedVolume)) {
        __ConsoleWriteString__((const Byte_t *) "Error: No filesystem mounted.\r\n");
      } else {
        __ConsoleWriteString__((const Byte_t *) "Error: No directory specified.\r\n");
      }
      __AssertOnElse__();
    }
    if(success) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConsoleResolvePath__(Byte_t *dest_, const Byte_t *args_) {
    FUNCTION_ENTER;
    if(__PointerIsNotNull__(dest_) && __PointerIsNotNull__(args_) && (CHAR_NULL != args_[0x0u])) {
      if(__path_is_absolute__(args_, CONFIG_FS_MAX_PATH_LENGTH)) {
        if(__strnlen__(args_, CONFIG_FS_MAX_PATH_LENGTH) < CONFIG_FS_MAX_PATH_LENGTH) {
          if(OK(__strcpy__(dest_, args_, CONFIG_FS_MAX_PATH_LENGTH))) {
            if(OK(__path_normalize__(dest_, CONFIG_FS_MAX_PATH_LENGTH))) {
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
      } else if(OK(__path_join__(dest_, consoleState.currentWorkingDirectory, args_, CONFIG_FS_MAX_PATH_LENGTH, CONFIG_FS_MAX_PATH_LENGTH,
        CONFIG_FS_MAX_PATH_LENGTH))) {
        if(OK(__path_normalize__(dest_, CONFIG_FS_MAX_PATH_LENGTH))) {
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
  Base_t __ConsoleIsDirectory__(const Byte_t *path_) {
    Base_t ret = false;
    DirEntry_t *entry = null;
    if(__PointerIsNotNull__(mountedVolume) && __PointerIsNotNull__(path_)) {
      if((CHAR_SLASH == path_[0x0u]) && (CHAR_NULL == path_[0x1u])) {
        ret = true;
      } else if(OK(xFileGetInfo(mountedVolume, path_, &entry))) {
        if(__PointerIsNotNull__(entry)) {
          ret = entry->isDirectory;
          xMemFree(entry);
        }
      }
    }
    return (ret);
  }
  void __SkipWhitespace__(const Byte_t **str_) {
    if(__PointerIsNotNull__(str_) && __PointerIsNotNull__(*str_)) {
      while(CHAR_SPACE == **str_ || CHAR_TAB == **str_) {
        (*str_)++;
      }
    }
  }
  void __uitoah__(Word_t value_, Byte_t *buffer_, Word_t bufferSize_) {
    const Byte_t *hexDigits = (const Byte_t *) "0123456789ABCDEF";
    Word_t i = 0x0u;
    Word_t temp = value_;
    if(!__PointerIsNotNull__(buffer_) || (bufferSize_ < 0x3u)) {
      return;
    }
    buffer_[i++] = CHAR_ZERO;
    buffer_[i++] = CHAR_LOWERCASE_X;
    if(0x0u == value_) {
      if(i < bufferSize_ - 0x1u) {
        buffer_[i++] = CHAR_ZERO;
      }
      buffer_[i] = CHAR_NULL;
      return;
    }
    {
      Word_t start = i;
      Word_t end = 0x0u;
      Byte_t tmpChar = CHAR_NULL;
      while(temp > 0x0u && i < bufferSize_ - 0x1u) {
        buffer_[i++] = hexDigits[temp & HEX_DIGIT_MASK];
        temp >>= 0x4;
      }
      end = i - 0x1u;
      while(start < end) {
        tmpChar = buffer_[start];
        buffer_[start] = buffer_[end];
        buffer_[end] = tmpChar;
        start++;
        end--;
      }
    }
    buffer_[i] = CHAR_NULL;
  }
  #if defined(POSIX_ARCH_OTHER)
    void __ConsoleStateClear__(void) {
      consoleState.deviceReady = false;
    #if defined(CONFIG_CONSOLE_ECHO_ENABLED)
        consoleState.echoEnabled = true;
    #else
        consoleState.echoEnabled = false;
    #endif
      consoleState.bufferPosition = 0x0u;
      consoleState.previousChar = CHAR_NULL;
      __memset__(consoleState.commandBuffer, CHAR_NULL, CONFIG_CONSOLE_MAX_COMMAND_LENGTH + 0x1u);
      __strcpy__(consoleState.currentWorkingDirectory, (const Byte_t *) "/", CONFIG_FS_MAX_PATH_LENGTH);
      if(__PointerIsNotNull__(mountedVolume)) {
        xFSUnmount(mountedVolume);
        mountedVolume = null;
      }
      cachedDevice = null;
      cachedDeviceUID = 0x0u;
    }
  #endif
#endif