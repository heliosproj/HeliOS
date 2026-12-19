#include "config.h"
#if defined(CONFIG_ENABLE_IO_SUBSYSTEM)
  #include "fat.h"
  static HalfWord_t mountedDevices[CONFIG_FAT_MAX_MOUNTED_VOLUMES];
  static Byte_t mountedDeviceCount = 0x0u;
  HalfWord_t __ReadLE16__(const Byte_t *data_) {
    return ((HalfWord_t) data_[0x0u] | ((HalfWord_t) data_[FAT_LE16_HIGH_BYTE_OFFSET] << FAT_BYTE_SHIFT_8));
  }
  Word_t __ReadLE32__(const Byte_t *data_) {
    return ((Word_t) data_[0x0u] | ((Word_t) data_[FAT_LE16_HIGH_BYTE_OFFSET] << FAT_BYTE_SHIFT_8) | ((Word_t) data_[0x2] << FAT_BYTE_SHIFT_16) | ((Word_t) data_[0x3] << FAT_BYTE_SHIFT_24));
  }
  void __WriteLE16__(Byte_t *data_, HalfWord_t value_) {
    data_[0x0u] = (Byte_t) (value_ & FAT_BYTE_MASK);
    data_[FAT_LE16_HIGH_BYTE_OFFSET] = (Byte_t) ((value_ >> FAT_BYTE_SHIFT_8) & FAT_BYTE_MASK);
  }
  void __WriteLE32__(Byte_t *data_, Word_t value_) {
    data_[0x0u] = (Byte_t) (value_ & FAT_BYTE_MASK);
    data_[FAT_LE16_HIGH_BYTE_OFFSET] = (Byte_t) ((value_ >> FAT_BYTE_SHIFT_8) & FAT_BYTE_MASK);
    data_[0x2] = (Byte_t) ((value_ >> FAT_BYTE_SHIFT_16) & FAT_BYTE_MASK);
    data_[0x3] = (Byte_t) ((value_ >> FAT_BYTE_SHIFT_24) & FAT_BYTE_MASK);
  }
  static File_t *openFiles = null;
  Base_t __ByteCompare__(const Byte_t *s1_, const Byte_t *s2_, Word_t len_) {
    Word_t i = 0x0u;
    for(i = 0x0u; i < len_; i++) {
      if(s1_[i] != s2_[i]) {
        return (false);
      }
    }
    return (true);
  }
  Base_t __FATCharIsIllegal__(const Byte_t c_) {
    Base_t illegal = false;
    if(0x20u >= c_) {
      illegal = true;
    } else {
      switch(c_) {
      case '"':
      case '*':
      case '+':
      case ',':
      case '/':
      case ':':
      case ';':
      case '<':
      case '=':
      case '>':
      case '?':
      case '[':
      case '\\':
      case ']':
      case '|':
      case 0x7Fu:
        illegal = true;
        break;
      default:
        break;
      }
    }
    return (illegal);
  }
  Return_t __NameToFAT83__(const Byte_t *name_, const Word_t length_, Byte_t *fat83_) {
    FUNCTION_ENTER;
    Word_t i = 0x0u;
    Word_t baseLength = 0x0u;
    Word_t extensionLength = 0x0u;
    Base_t inExtension = false;
    Base_t valid = true;
    Byte_t c = 0x0u;
    if(__PointerIsNotNull__(name_) && __PointerIsNotNull__(fat83_) && (0x0u < length_)) {
      for(i = 0x0u; i < FAT_83_NAME_LENGTH; i++) {
        fat83_[i] = ' ';
      }
      for(i = 0x0u; (i < length_) && valid; i++) {
        c = name_[i];
        if(FAT_EXTENSION_SEPARATOR == c) {
          if(inExtension || (0x0u == baseLength)) {
            valid = false;
          } else {
            inExtension = true;
          }
        } else if(__FATCharIsIllegal__(c)) {
          valid = false;
        } else {
          if((c >= 'a') && (c <= 'z')) {
            c = c - 'a' + 'A';
          }
          if(inExtension) {
            if(extensionLength < FAT_83_EXTENSION_LENGTH) {
              fat83_[FAT_83_EXTENSION_OFFSET + extensionLength] = c;
              extensionLength++;
            } else {
              valid = false;
            }
          } else {
            if(baseLength < FAT_83_BASENAME_LENGTH) {
              fat83_[baseLength] = c;
              baseLength++;
            } else {
              valid = false;
            }
          }
        }
      }
      if(valid && (0x0u < baseLength) && (!inExtension || (0x0u < extensionLength)) && (FAT_ENTRY_DELETED != fat83_[0x0u])) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ConvertToFAT83__(const Byte_t *path_, Byte_t *fat83_) {
    FUNCTION_ENTER;
    Word_t length = 0x0u;
    if(__PointerIsNotNull__(path_) && __PointerIsNotNull__(fat83_)) {
      while((length <= FAT_83_NAME_MAX_INPUT) && ('\0' != path_[length])) {
        length++;
      }
      if((length <= FAT_83_NAME_MAX_INPUT) && OK(__NameToFAT83__(path_, length, fat83_))) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Base_t __ClusterIsValid__(const Volume_t *vol_, const Word_t cluster_) {
    return ((FAT_MIN_VALID_CLUSTER <= cluster_) && ((cluster_ - FAT_MIN_VALID_CLUSTER) < vol_->clusterCount));
  }
  Word_t __EntryCluster__(const FAT32DirEntry_t *entry_) {
    return (((Word_t) __ReadLE16__(entry_->firstClusterHigh) << FAT_CLUSTER_HIGH_SHIFT) | (Word_t) __ReadLE16__(entry_->firstClusterLow));
  }
  void __SetEntryCluster__(FAT32DirEntry_t *entry_, const Word_t cluster_) {
    __WriteLE16__(entry_->firstClusterHigh, (HalfWord_t) ((cluster_ >> FAT_CLUSTER_HIGH_SHIFT) & FAT_CLUSTER_LOW_MASK));
    __WriteLE16__(entry_->firstClusterLow, (HalfWord_t) (cluster_ & FAT_CLUSTER_LOW_MASK));
  }
  Base_t __EntryIsDirectory__(const FAT32DirEntry_t *entry_) {
    return ((0x0u != (entry_->attr & FAT_ATTR_DIRECTORY)) ? true : false);
  }
  Base_t __EntryIsListed__(const FAT32DirEntry_t *entry_) {
    return ((FAT_ENTRY_DELETED != entry_->name[0x0u]) && (FAT_ATTR_LONG_NAME != (entry_->attr & FAT_ATTR_LONG_NAME)) && (0x0u == (entry_->attr &
           FAT_ATTR_VOLUME_ID)));
  }
  Base_t __EntryIsDot__(const FAT32DirEntry_t *entry_) {
    return (__ByteCompare__(entry_->name, (const Byte_t *) ".          ", FAT_83_NAME_LENGTH) || __ByteCompare__(entry_->name, (const Byte_t *) "..         ",
           FAT_83_NAME_LENGTH));
  }
  void __FillDirEntry__(DirEntry_t *dirEntry_, const FAT32DirEntry_t *fatEntry_) {
    Word_t i = 0x0u;
    Word_t j = 0x0u;
    dirEntry_->valid = OBJECT_VALID;
    for(i = 0x0u; (i < FAT_83_BASENAME_LENGTH) && (' ' != fatEntry_->name[i]); i++) {
      dirEntry_->name[j++] = fatEntry_->name[i];
    }
    if(' ' != fatEntry_->name[FAT_83_EXTENSION_OFFSET]) {
      dirEntry_->name[j++] = FAT_EXTENSION_SEPARATOR;
      for(i = FAT_83_EXTENSION_OFFSET; (i < FAT_83_NAME_LENGTH) && (' ' != fatEntry_->name[i]); i++) {
        dirEntry_->name[j++] = fatEntry_->name[i];
      }
    }
    dirEntry_->name[j] = '\0';
    dirEntry_->size = __ReadLE32__(fatEntry_->fileSize);
    dirEntry_->firstCluster = __EntryCluster__(fatEntry_);
    dirEntry_->isDirectory = __EntryIsDirectory__(fatEntry_);
    dirEntry_->isReadOnly = (0x0u != (fatEntry_->attr & FAT_ATTR_READ_ONLY)) ? true : false;
    dirEntry_->isHidden = (0x0u != (fatEntry_->attr & FAT_ATTR_HIDDEN)) ? true : false;
    dirEntry_->isSystem = (0x0u != (fatEntry_->attr & FAT_ATTR_SYSTEM)) ? true : false;
    return;
  }
  Return_t __FindDirEntry__(const Volume_t *vol_, Word_t dirCluster_, const Byte_t *name83_, FAT32DirEntry_t *entry_, Word_t *entryCluster_, Word_t *
    entryOffset_) {
    FUNCTION_ENTER;
    Byte_t *sectorData = null;
    const FAT32DirEntry_t *fatEntry = null;
    Word_t cluster = dirCluster_;
    Word_t sector = 0x0u;
    Word_t offset = 0x0u;
    Word_t steps = 0x0u;
    Base_t done = false;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(name83_)) {
      while(!done && __ClusterIsValid__(vol_, cluster) && (steps < vol_->clusterCount)) {
        for(sector = 0x0u; (sector < vol_->sectorsPerCluster) && !done; sector++) {
          if(OK(__ReadSector__(vol_, __ClusterToSector__(vol_, cluster) + sector, &sectorData))) {
            for(offset = 0x0u; (offset < vol_->bytesPerSector) && !done; offset += FAT_DIR_ENTRY_SIZE) {
              fatEntry = (const FAT32DirEntry_t *) (sectorData + offset);
              if(0x0u == fatEntry->name[0x0u]) {
                done = true;
              } else if(__EntryIsListed__(fatEntry) && __ByteCompare__(fatEntry->name, name83_, FAT_83_NAME_LENGTH)) {
                if(__PointerIsNotNull__(entry_)) {
                  __memcpy__(entry_, fatEntry, sizeof(FAT32DirEntry_t));
                }
                if(__PointerIsNotNull__(entryCluster_)) {
                  *entryCluster_ = cluster;
                }
                if(__PointerIsNotNull__(entryOffset_)) {
                  *entryOffset_ = (sector * vol_->bytesPerSector) + offset;
                }
                __ReturnOk__();
                done = true;
              }
            }
            __KernelFreeMemory__(sectorData);
          } else {
            __AssertOnElse__();
            done = true;
          }
        }
        if(!done) {
          if(ERROR(__GetFATEntry__(vol_, cluster, &cluster))) {
            __AssertOnElse__();
            done = true;
          }
          steps++;
        }
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ResolvePath__(const Volume_t *vol_, const Byte_t *path_, FATPath_t *result_) {
    FUNCTION_ENTER;
    Word_t i = 0x0u;
    Word_t start = 0x0u;
    Word_t dirCluster = 0x0u;
    Base_t done = false;
    Base_t valid = true;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(path_) && __PointerIsNotNull__(result_)) {
      __memset__(result_, 0x0u, sizeof(FATPath_t));
      while((i <= CONFIG_FS_MAX_PATH_LENGTH) && ('\0' != path_[i])) {
        i++;
      }
      if((0x0u < i) && (i <= CONFIG_FS_MAX_PATH_LENGTH)) {
        dirCluster = vol_->rootDirCluster;
        result_->parentCluster = dirCluster;
        result_->parentFound = true;
        i = (FAT_PATH_SEPARATOR == path_[0x0u]) ? 0x1u : 0x0u;
        if('\0' == path_[i]) {
          result_->isRoot = true;
          result_->found = true;
        } else {
          while(!done && valid) {
            start = i;
            while(('\0' != path_[i]) && (FAT_PATH_SEPARATOR != path_[i])) {
              i++;
            }
            if(OK(__NameToFAT83__(&path_[start], i - start, result_->name83))) {
              if(FAT_PATH_SEPARATOR == path_[i]) {
                i++;
              }
              if('\0' == path_[i]) {
                done = true;
                result_->trailingSlash = (FAT_PATH_SEPARATOR == path_[i - 0x1u]) ? true : false;
                if(result_->parentFound) {
                  result_->parentCluster = dirCluster;
                  if(OK(__FindDirEntry__(vol_, dirCluster, result_->name83, &result_->entry, &result_->entryCluster, &result_->entryOffset))) {
                    result_->found = true;
                  }
                }
              } else if(result_->parentFound) {
                if(OK(__FindDirEntry__(vol_, dirCluster, result_->name83, &result_->entry, null, null)) && __EntryIsDirectory__(&result_->entry) &&
                  __ClusterIsValid__(vol_, __EntryCluster__(&result_->entry))) {
                  dirCluster = __EntryCluster__(&result_->entry);
                } else {
                  result_->parentFound = false;
                }
              }
            } else {
              valid = false;
            }
          }
        }
        if(valid) {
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
  Return_t __InitCluster__(const Volume_t *vol_, const Word_t cluster_, const FAT32DirEntry_t *entry_, const Word_t parentCluster_) {
    FUNCTION_ENTER;
    Byte_t *sectorData = null;
    FAT32DirEntry_t *dot = null;
    Word_t sector = 0x0u;
    Base_t success = true;
    if(__ObjectIsValid__(vol_) && __ClusterIsValid__(vol_, cluster_)) {
      if(OK(__KernelAllocateMemory__((volatile Addr_t **) &sectorData, vol_->bytesPerSector))) {
        for(sector = 0x0u; (sector < vol_->sectorsPerCluster) && success; sector++) {
          __memset__(sectorData, 0x0u, vol_->bytesPerSector);
          if(0x0u == sector) {
            if(__PointerIsNotNull__(entry_)) {
              __memcpy__(sectorData, entry_, sizeof(FAT32DirEntry_t));
            } else {
              dot = (FAT32DirEntry_t *) sectorData;
              __memset__(dot->name, ' ', FAT_83_NAME_LENGTH);
              dot->name[0x0u] = FAT_EXTENSION_SEPARATOR;
              dot->attr = FAT_ATTR_DIRECTORY;
              __SetEntryCluster__(dot, cluster_);
              dot = (FAT32DirEntry_t *) (sectorData + FAT_DIR_ENTRY_SIZE);
              __memset__(dot->name, ' ', FAT_83_NAME_LENGTH);
              dot->name[0x0u] = FAT_EXTENSION_SEPARATOR;
              dot->name[0x1u] = FAT_EXTENSION_SEPARATOR;
              dot->attr = FAT_ATTR_DIRECTORY;
              __SetEntryCluster__(dot, (parentCluster_ == vol_->rootDirCluster) ? 0x0u : parentCluster_);
            }
          }
          if(ERROR(__WriteSector__(vol_, __ClusterToSector__(vol_, cluster_) + sector, sectorData))) {
            success = false;
          }
        }
        __KernelFreeMemory__(sectorData);
        if(success) {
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
  Return_t __CreateDirEntry__(const Volume_t *vol_, Word_t parentCluster_, const FAT32DirEntry_t *entry_, Word_t *entryCluster_, Word_t *entryOffset_) {
    FUNCTION_ENTER;
    Byte_t *sectorData = null;
    FAT32DirEntry_t *fatEntry = null;
    Word_t cluster = parentCluster_;
    Word_t next = 0x0u;
    Word_t sector = 0x0u;
    Word_t offset = 0x0u;
    Word_t steps = 0x0u;
    Base_t done = false;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(entry_) && __PointerIsNotNull__(entryCluster_) && __PointerIsNotNull__(entryOffset_)) {
      while(!done && __ClusterIsValid__(vol_, cluster) && (steps < vol_->clusterCount)) {
        for(sector = 0x0u; (sector < vol_->sectorsPerCluster) && !done; sector++) {
          if(OK(__ReadSector__(vol_, __ClusterToSector__(vol_, cluster) + sector, &sectorData))) {
            for(offset = 0x0u; (offset < vol_->bytesPerSector) && !done; offset += FAT_DIR_ENTRY_SIZE) {
              fatEntry = (FAT32DirEntry_t *) (sectorData + offset);
              if((0x0u == fatEntry->name[0x0u]) || (FAT_ENTRY_DELETED == fatEntry->name[0x0u])) {
                __memcpy__(fatEntry, entry_, sizeof(FAT32DirEntry_t));
                if(OK(__WriteSector__(vol_, __ClusterToSector__(vol_, cluster) + sector, sectorData))) {
                  *entryCluster_ = cluster;
                  *entryOffset_ = (sector * vol_->bytesPerSector) + offset;
                  __ReturnOk__();
                } else {
                  __AssertOnElse__();
                }
                done = true;
              }
            }
            __KernelFreeMemory__(sectorData);
          } else {
            __AssertOnElse__();
            done = true;
          }
        }
        if(!done) {
          if(OK(__GetFATEntry__(vol_, cluster, &next))) {
            if(FAT32_EOC_MIN <= next) {
              if(OK(__FindFreeCluster__(vol_, cluster + FAT_CLUSTER_INCREMENT, &next)) && OK(__SetFATEntry__(vol_, next, FAT32_EOC_MAX))) {
                if(OK(__InitCluster__(vol_, next, entry_, 0x0u)) && OK(__SetFATEntry__(vol_, cluster, next))) {
                  *entryCluster_ = next;
                  *entryOffset_ = 0x0u;
                  __ReturnOk__();
                } else {
                  __SetFATEntry__(vol_, next, FAT32_FREE_CLUSTER);
                  __AssertOnElse__();
                }
              } else {
                __AssertOnElse__();
              }
              done = true;
            } else {
              cluster = next;
            }
          } else {
            __AssertOnElse__();
            done = true;
          }
          steps++;
        }
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ModifyDirEntry__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_, const Base_t delete_, const Word_t firstCluster_,
    const Word_t size_) {
    FUNCTION_ENTER;
    Byte_t *sectorData = null;
    FAT32DirEntry_t *fatEntry = null;
    Word_t sector = 0x0u;
    if(__ObjectIsValid__(vol_) && __ClusterIsValid__(vol_, entryCluster_) && (entryOffset_ < ((Word_t) vol_->bytesPerSector * vol_->sectorsPerCluster))) {
      sector = __ClusterToSector__(vol_, entryCluster_) + (entryOffset_ / vol_->bytesPerSector);
      if(OK(__ReadSector__(vol_, sector, &sectorData))) {
        fatEntry = (FAT32DirEntry_t *) (sectorData + (entryOffset_ % vol_->bytesPerSector));
        if(delete_) {
          fatEntry->name[0x0u] = FAT_ENTRY_DELETED;
        } else {
          __SetEntryCluster__(fatEntry, firstCluster_);
          __WriteLE32__(fatEntry->fileSize, size_);
        }
        if(OK(__WriteSector__(vol_, sector, sectorData))) {
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
        __KernelFreeMemory__(sectorData);
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __UpdateDirEntry__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_, const Word_t firstCluster_, const Word_t size_) {
    return (__ModifyDirEntry__(vol_, entryCluster_, entryOffset_, false, firstCluster_, size_));
  }
  Return_t __DeleteDirEntry__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_) {
    return (__ModifyDirEntry__(vol_, entryCluster_, entryOffset_, true, 0x0u, 0x0u));
  }
  Return_t __DirIsEmpty__(const Volume_t *vol_, const Word_t dirCluster_, Base_t *empty_) {
    FUNCTION_ENTER;
    Byte_t *sectorData = null;
    const FAT32DirEntry_t *fatEntry = null;
    Word_t cluster = dirCluster_;
    Word_t sector = 0x0u;
    Word_t offset = 0x0u;
    Word_t steps = 0x0u;
    Base_t done = false;
    Base_t failed = false;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(empty_)) {
      *empty_ = true;
      while(!done && !failed && __ClusterIsValid__(vol_, cluster) && (steps < vol_->clusterCount)) {
        for(sector = 0x0u; (sector < vol_->sectorsPerCluster) && !done && !failed; sector++) {
          if(OK(__ReadSector__(vol_, __ClusterToSector__(vol_, cluster) + sector, &sectorData))) {
            for(offset = 0x0u; (offset < vol_->bytesPerSector) && !done; offset += FAT_DIR_ENTRY_SIZE) {
              fatEntry = (const FAT32DirEntry_t *) (sectorData + offset);
              if(0x0u == fatEntry->name[0x0u]) {
                done = true;
              } else if(__EntryIsListed__(fatEntry) && !__EntryIsDot__(fatEntry)) {
                *empty_ = false;
                done = true;
              }
            }
            __KernelFreeMemory__(sectorData);
          } else {
            failed = true;
          }
        }
        if(!done && !failed) {
          if(ERROR(__GetFATEntry__(vol_, cluster, &cluster))) {
            failed = true;
          }
          steps++;
        }
      }
      if(!failed) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ReadSector__(const Volume_t *vol_, Word_t sector_, Byte_t **data_) {
    FUNCTION_ENTER;
    Size_t blockSize = sizeof(BlockDeviceCommand_t);
    BlockDeviceCommand_t *cmd = null;
    Size_t readSize = 0x0u;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(data_)) {
      if(OK(__KernelAllocateMemory__((volatile Addr_t **) &cmd, blockSize))) {
        cmd->command = BLOCK_CMD_SET_ADDRESS;
        cmd->blockNumber = sector_;
        cmd->blockCount = 0x1u;
        cmd->transferMode = BLOCK_IO_MODE_BLOCKING;
        if(OK(__DeviceConfigDevice__(vol_->blockDeviceUID, &blockSize, (Addr_t *) cmd))) {
          readSize = (Size_t) vol_->bytesPerSector;
          *data_ = null;
          if(OK(__DeviceRead__(vol_->blockDeviceUID, &readSize, (Addr_t **) data_)) && __PointerIsNotNull__(*data_) && (readSize >= (Size_t)
            vol_->bytesPerSector)) {
            __KernelFreeMemory__(cmd);
            __ReturnOk__();
          } else {
            if(__PointerIsNotNull__(*data_)) {
              __KernelFreeMemory__(*data_);
              *data_ = null;
            }
            __KernelFreeMemory__(cmd);
            __AssertOnElse__();
          }
        } else {
          __KernelFreeMemory__(cmd);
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
  Return_t __WriteSector__(const Volume_t *vol_, Word_t sector_, const Byte_t *data_) {
    FUNCTION_ENTER;
    Size_t blockSize = sizeof(BlockDeviceCommand_t);
    BlockDeviceCommand_t *cmd = null;
    Size_t writeSize = 0x0u;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(data_)) {
      if(OK(__KernelAllocateMemory__((volatile Addr_t **) &cmd, blockSize))) {
        cmd->command = BLOCK_CMD_SET_ADDRESS;
        cmd->blockNumber = sector_;
        cmd->blockCount = 0x1u;
        cmd->transferMode = BLOCK_IO_MODE_BLOCKING;
        if(OK(__DeviceConfigDevice__(vol_->blockDeviceUID, &blockSize, (Addr_t *) cmd))) {
          writeSize = (Size_t) vol_->bytesPerSector;
          if(OK(__DeviceWrite__(vol_->blockDeviceUID, &writeSize, (Addr_t *) data_))) {
            __KernelFreeMemory__(cmd);
            __ReturnOk__();
          } else {
            __KernelFreeMemory__(cmd);
            __AssertOnElse__();
          }
        } else {
          __KernelFreeMemory__(cmd);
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
  Word_t __ClusterToSector__(const Volume_t *vol_, Word_t cluster_) {
    return (vol_->dataStartSector + ((cluster_ - FAT_MIN_VALID_CLUSTER) * vol_->sectorsPerCluster));
  }
  Return_t __FATLocate__(const Volume_t *vol_, const Word_t cluster_, Word_t *sector_, Word_t *offset_) {
    FUNCTION_ENTER;
    Word_t entriesPerSector = 0x0u;
    if(__ObjectIsValid__(vol_) && (FAT32_ENTRY_SIZE_BYTES <= vol_->bytesPerSector)) {
      entriesPerSector = vol_->bytesPerSector / FAT32_ENTRY_SIZE_BYTES;
      if((cluster_ / entriesPerSector) < vol_->sectorsPerFAT) {
        *sector_ = vol_->fatStartSector + (cluster_ / entriesPerSector);
        *offset_ = (cluster_ % entriesPerSector) * FAT32_ENTRY_SIZE_BYTES;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __GetFATEntry__(const Volume_t *vol_, Word_t cluster_, Word_t *nextCluster_) {
    FUNCTION_ENTER;
    Word_t fatSector = 0x0u;
    Word_t entryOffset = 0x0u;
    Byte_t *sectorData = null;
    if(__PointerIsNotNull__(nextCluster_) && OK(__FATLocate__(vol_, cluster_, &fatSector, &entryOffset))) {
      if(OK(__ReadSector__(vol_, fatSector, &sectorData))) {
        *nextCluster_ = __ReadLE32__(sectorData + entryOffset) & FAT32_ENTRY_MASK;
        __KernelFreeMemory__(sectorData);
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __SetFATEntry__(const Volume_t *vol_, Word_t cluster_, Word_t value_) {
    FUNCTION_ENTER;
    Word_t fatSector = 0x0u;
    Word_t entryOffset = 0x0u;
    Byte_t *sectorData = null;
    Byte_t i = 0x0u;
    Base_t success = true;
    if(OK(__FATLocate__(vol_, cluster_, &fatSector, &entryOffset))) {
      if(OK(__ReadSector__(vol_, fatSector, &sectorData))) {
        __WriteLE32__(sectorData + entryOffset, (value_ & FAT32_ENTRY_MASK) | (__ReadLE32__(sectorData + entryOffset) & FAT32_RESERVED_BITS_MASK));
        for(i = 0x0u; (i < vol_->numFATs) && success; i++) {
          if(ERROR(__WriteSector__(vol_, fatSector + (i * vol_->sectorsPerFAT), sectorData))) {
            success = false;
          }
        }
        __KernelFreeMemory__(sectorData);
        if(success) {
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
  Return_t __ScanFAT__(const Volume_t *vol_, const Word_t start_, const Word_t span_, const Base_t first_, Word_t *result_) {
    FUNCTION_ENTER;
    Byte_t *sectorData = null;
    Word_t cluster = start_;
    Word_t loadedSector = 0x0u;
    Word_t fatSector = 0x0u;
    Word_t entryOffset = 0x0u;
    Word_t checked = 0x0u;
    Word_t count = 0x0u;
    Base_t done = false;
    Base_t failed = false;
    while(!done && !failed && (checked < span_)) {
      if(OK(__FATLocate__(vol_, cluster, &fatSector, &entryOffset))) {
        if(__PointerIsNull__(sectorData) || (fatSector != loadedSector)) {
          if(__PointerIsNotNull__(sectorData)) {
            __KernelFreeMemory__(sectorData);
            sectorData = null;
          }
          if(OK(__ReadSector__(vol_, fatSector, &sectorData))) {
            loadedSector = fatSector;
          } else {
            sectorData = null;
            failed = true;
          }
        }
        if(!failed) {
          if(FAT32_FREE_CLUSTER == (__ReadLE32__(sectorData + entryOffset) & FAT32_ENTRY_MASK)) {
            count++;
            if(first_) {
              *result_ = cluster;
              done = true;
            }
          }
          cluster++;
          if(cluster >= (FAT_MIN_VALID_CLUSTER + span_)) {
            cluster = FAT_MIN_VALID_CLUSTER;
          }
          checked++;
        }
      } else {
        failed = true;
      }
    }
    if(__PointerIsNotNull__(sectorData)) {
      __KernelFreeMemory__(sectorData);
    }
    if(!failed && (done || !first_)) {
      if(!first_) {
        *result_ = count;
      }
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __FindFreeCluster__(const Volume_t *vol_, Word_t startHint_, Word_t *freeCluster_) {
    FUNCTION_ENTER;
    Word_t span = 0x0u;
    Word_t start = FAT_MIN_VALID_CLUSTER;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(freeCluster_)) {
      span = vol_->clusterCount;
      if(span > CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS) {
        span = CONFIG_FAT_MAX_SEARCHABLE_CLUSTERS;
      }
      if((FAT_MIN_VALID_CLUSTER <= startHint_) && ((startHint_ - FAT_MIN_VALID_CLUSTER) < span)) {
        start = startHint_;
      }
      if(OK(__ScanFAT__(vol_, start, span, true, freeCluster_))) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __CountFreeClusters__(const Volume_t *vol_, Word_t *freeClusters_) {
    FUNCTION_ENTER;
    Word_t span = 0x0u;
    if(__ObjectIsValid__(vol_) && __PointerIsNotNull__(freeClusters_)) {
      span = vol_->clusterCount;
      if(span > CONFIG_FS_VOL_INFO_CLUSTER_LIMIT) {
        span = CONFIG_FS_VOL_INFO_CLUSTER_LIMIT;
      }
      if(OK(__ScanFAT__(vol_, FAT_MIN_VALID_CLUSTER, span, false, freeClusters_))) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __FreeClusters__(const Volume_t *vol_, Word_t startCluster_) {
    FUNCTION_ENTER;
    Word_t cluster = startCluster_;
    Word_t next = 0x0u;
    Word_t steps = 0x0u;
    Base_t failed = false;
    if(__ObjectIsValid__(vol_)) {
      while(!failed && __ClusterIsValid__(vol_, cluster) && (steps < vol_->clusterCount)) {
        if(OK(__GetFATEntry__(vol_, cluster, &next)) && OK(__SetFATEntry__(vol_, cluster, FAT32_FREE_CLUSTER))) {
          cluster = next;
          steps++;
        } else {
          failed = true;
        }
      }
      if(!failed) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __AllocateCluster__(const Volume_t *vol_, const Word_t hint_, Word_t *cluster_) {
    FUNCTION_ENTER;
    if(OK(__FindFreeCluster__(vol_, hint_, cluster_)) && OK(__SetFATEntry__(vol_, *cluster_, FAT32_EOC_MAX))) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __FileClusterAt__(File_t *file_, const Word_t index_, const Base_t extend_) {
    FUNCTION_ENTER;
    const Volume_t *vol = null;
    Word_t cluster = 0x0u;
    Word_t index = 0x0u;
    Word_t next = 0x0u;
    Word_t added = 0x0u;
    Word_t tail = 0x0u;
    Base_t newFirst = false;
    Base_t wasDirty = false;
    Base_t failed = false;
    if(__ObjectIsValid__(file_) && __ObjectIsValid__(file_->volume)) {
      vol = file_->volume;
      wasDirty = file_->isDirty;
      if(index_ >= vol->clusterCount) {
        failed = true;
      } else if(FAT32_FREE_CLUSTER == file_->firstCluster) {
        if(extend_ && OK(__AllocateCluster__(vol, FAT_MIN_VALID_CLUSTER, &next))) {
          file_->firstCluster = next;
          file_->isDirty = true;
          newFirst = true;
        } else {
          failed = true;
        }
      } else if(!__ClusterIsValid__(vol, file_->firstCluster)) {
        failed = true;
      }
      if(!failed) {
        if(__ClusterIsValid__(vol, file_->currentCluster) && (file_->currentIndex <= index_)) {
          cluster = file_->currentCluster;
          index = file_->currentIndex;
        } else {
          cluster = file_->firstCluster;
          index = 0x0u;
        }
        while(!failed && (index < index_)) {
          if(OK(__GetFATEntry__(vol, cluster, &next))) {
            if(__ClusterIsValid__(vol, next)) {
              cluster = next;
              index++;
            } else if(extend_ && (FAT32_EOC_MIN <= next) && OK(__AllocateCluster__(vol, cluster + FAT_CLUSTER_INCREMENT, &next))) {
              if(OK(__SetFATEntry__(vol, cluster, next))) {
                if(FAT32_FREE_CLUSTER == added) {
                  added = next;
                  tail = cluster;
                }
                cluster = next;
                index++;
              } else {
                __SetFATEntry__(vol, next, FAT32_FREE_CLUSTER);
                failed = true;
              }
            } else {
              failed = true;
            }
          } else {
            failed = true;
          }
        }
      }
      if(!failed) {
        file_->currentCluster = cluster;
        file_->currentIndex = index;
        __ReturnOk__();
      } else {
        if(newFirst) {
          __FreeClusters__(vol, file_->firstCluster);
          file_->firstCluster = FAT32_FREE_CLUSTER;
          file_->isDirty = wasDirty;
        } else if(FAT32_FREE_CLUSTER != added) {
          __SetFATEntry__(vol, tail, FAT32_EOC_MAX);
          __FreeClusters__(vol, added);
        }
        file_->currentCluster = FAT32_FREE_CLUSTER;
        file_->currentIndex = 0x0u;
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __FileTrimChain__(File_t *file_, const Word_t size_) {
    FUNCTION_ENTER;
    const Volume_t *vol = null;
    Word_t clusterSize = 0x0u;
    Word_t next = 0x0u;
    if(__ObjectIsValid__(file_) && __ObjectIsValid__(file_->volume)) {
      vol = file_->volume;
      clusterSize = (Word_t) vol->bytesPerSector * vol->sectorsPerCluster;
      file_->currentCluster = FAT32_FREE_CLUSTER;
      file_->currentIndex = 0x0u;
      if(FAT32_FREE_CLUSTER == file_->firstCluster) {
        __ReturnOk__();
      } else if(0x0u == size_) {
        if(OK(__FreeClusters__(vol, file_->firstCluster))) {
          file_->firstCluster = FAT32_FREE_CLUSTER;
          file_->isDirty = true;
          __ReturnOk__();
        } else {
          __AssertOnElse__();
        }
      } else if(OK(__FileClusterAt__(file_, (size_ - 0x1u) / clusterSize, false)) && OK(__GetFATEntry__(vol, file_->currentCluster, &next))) {
        if(__ClusterIsValid__(vol, next)) {
          if(OK(__SetFATEntry__(vol, file_->currentCluster, FAT32_EOC_MAX)) && OK(__FreeClusters__(vol, next))) {
            __ReturnOk__();
          } else {
            __AssertOnElse__();
          }
        } else {
          __ReturnOk__();
        }
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __FileWriteRange__(File_t *file_, const Word_t start_, const Word_t end_, const Byte_t *data_) {
    FUNCTION_ENTER;
    const Volume_t *vol = null;
    Byte_t *sectorData = null;
    Word_t clusterSize = 0x0u;
    Word_t offset = start_;
    Word_t inCluster = 0x0u;
    Word_t inSector = 0x0u;
    Word_t chunk = 0x0u;
    Word_t sector = 0x0u;
    Base_t failed = false;
    if(__ObjectIsValid__(file_) && __ObjectIsValid__(file_->volume) && (start_ <= end_)) {
      vol = file_->volume;
      clusterSize = (Word_t) vol->bytesPerSector * vol->sectorsPerCluster;
      while(!failed && (offset < end_)) {
        inCluster = offset % clusterSize;
        inSector = inCluster % vol->bytesPerSector;
        chunk = vol->bytesPerSector - inSector;
        if(chunk > (end_ - offset)) {
          chunk = end_ - offset;
        }
        if(OK(__FileClusterAt__(file_, offset / clusterSize, false))) {
          sector = __ClusterToSector__(vol, file_->currentCluster) + (inCluster / vol->bytesPerSector);
          if((chunk == vol->bytesPerSector) && __PointerIsNotNull__(data_)) {
            if(ERROR(__WriteSector__(vol, sector, data_ + (offset - start_)))) {
              failed = true;
            }
          } else {
            sectorData = null;
            if(chunk == vol->bytesPerSector) {
              if(OK(__KernelAllocateMemory__((volatile Addr_t **) &sectorData, vol->bytesPerSector))) {
                __memset__(sectorData, 0x0u, vol->bytesPerSector);
              } else {
                sectorData = null;
              }
            } else if(ERROR(__ReadSector__(vol, sector, &sectorData))) {
              sectorData = null;
            }
            if(__PointerIsNotNull__(sectorData)) {
              if(__PointerIsNotNull__(data_)) {
                __memcpy__(sectorData + inSector, data_ + (offset - start_), chunk);
              } else {
                __memset__(sectorData + inSector, 0x0u, chunk);
              }
              if(ERROR(__WriteSector__(vol, sector, sectorData))) {
                failed = true;
              }
              __KernelFreeMemory__(sectorData);
            } else {
              failed = true;
            }
          }
          offset += chunk;
        } else {
          failed = true;
        }
      }
      if(!failed) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }
    FUNCTION_EXIT;
  }
  Return_t __ParseBootSector__(Volume_t *vol_, const Byte_t *sector_) {
    FUNCTION_ENTER;
    const FAT32BootSector_t *bs = (const FAT32BootSector_t *) sector_;
    Word_t totalSectors = 0x0u;
    Word_t entriesPerSector = 0x0u;
    if(__PointerIsNotNull__(vol_) && __PointerIsNotNull__(sector_)) {
      vol_->bytesPerSector = __ReadLE16__(bs->bytesPerSector);
      vol_->sectorsPerCluster = bs->sectorsPerCluster;
      vol_->reservedSectors = __ReadLE16__(bs->reservedSectors);
      vol_->numFATs = bs->numFATs;
      vol_->sectorsPerFAT = __ReadLE32__(bs->FATSize32);
      vol_->rootDirCluster = __ReadLE32__(bs->rootCluster);
      vol_->fatStartSector = vol_->reservedSectors;
      totalSectors = __ReadLE32__(bs->totalSectors32);
      if((FAT_BOOT_SIG_55 == sector_[FAT_BOOT_SIG_OFFSET]) && (FAT_BOOT_SIG_AA == sector_[FAT_BOOT_SIG_OFFSET + 0x1u]) && (FAT_SECTOR_SIZE_MIN <=
        vol_->bytesPerSector) && (FAT_SECTOR_SIZE_MAX >= vol_->bytesPerSector) && (0x0u == (vol_->bytesPerSector & (vol_->bytesPerSector - 0x1u))) && (0x0u
        != vol_->sectorsPerCluster) && (0x0u == (vol_->sectorsPerCluster & (vol_->sectorsPerCluster - 0x1u))) && (0x0u != vol_->reservedSectors) && (0x0u !=
        vol_->numFATs) && (0x0u != vol_->sectorsPerFAT) && (0x0u == __ReadLE16__(bs->rootEntryCount)) && (0x0u == __ReadLE16__(bs->FATSize16)) &&
        (totalSectors > vol_->reservedSectors)) {
        if(vol_->sectorsPerFAT < ((totalSectors - vol_->reservedSectors) / vol_->numFATs)) {
          vol_->dataStartSector = vol_->reservedSectors + (vol_->numFATs * vol_->sectorsPerFAT);
          vol_->clusterCount = (totalSectors - vol_->dataStartSector) / vol_->sectorsPerCluster;
          entriesPerSector = vol_->bytesPerSector / FAT32_ENTRY_SIZE_BYTES;
          if((0x0u != vol_->clusterCount) && (vol_->clusterCount < (FAT32_BAD_CLUSTER - FAT_MIN_VALID_CLUSTER)) && (((vol_->clusterCount +
            FAT_CLUSTER_INCREMENT) / entriesPerSector) < vol_->sectorsPerFAT) && __ClusterIsValid__(vol_, vol_->rootDirCluster)) {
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
  void __OpenFileAdd__(File_t *file_) {
    file_->next = openFiles;
    openFiles = file_;
    return;
  }
  void __OpenFileRemove__(const File_t *file_) {
    File_t *cursor = openFiles;
    File_t *previous = null;
    while(__PointerIsNotNull__(cursor) && (cursor != file_)) {
      previous = cursor;
      cursor = cursor->next;
    }
    if(__PointerIsNotNull__(cursor)) {
      if(__PointerIsNotNull__(previous)) {
        previous->next = cursor->next;
      } else {
        openFiles = cursor->next;
      }
      cursor->next = null;
    }
    return;
  }
  Base_t __FileIsOpen__(const File_t *file_) {
    const File_t *cursor = openFiles;
    Base_t open = false;
    if(__PointerIsNotNull__(file_)) {
      while(__PointerIsNotNull__(cursor) && (cursor != file_)) {
        cursor = cursor->next;
      }
      if(__PointerIsNotNull__(cursor) && (OBJECT_VALID == cursor->valid) && cursor->isOpen && __ObjectIsValid__(cursor->volume) && cursor->volume->mounted) {
        open = true;
      }
    }
    return (open);
  }
  Base_t __OpenFileConflict__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_, const Base_t writer_) {
    const File_t *cursor = openFiles;
    Base_t conflict = false;
    while(__PointerIsNotNull__(cursor) && !conflict) {
      if((cursor->volume == vol_) && (cursor->entryCluster == entryCluster_) && (cursor->entryOffset == entryOffset_) && (writer_ || (0x0u != (cursor->mode &
        FAT_FS_MODE_WRITER)))) {
        conflict = true;
      }
      cursor = cursor->next;
    }
    return (conflict);
  }
  File_t *__OpenFileOnVolume__(const Volume_t *vol_) {
    File_t *cursor = openFiles;
    while(__PointerIsNotNull__(cursor) && (cursor->volume != vol_)) {
      cursor = cursor->next;
    }
    return (cursor);
  }
  Base_t __IsDeviceMounted__(const HalfWord_t blockDeviceUID_) {
    Byte_t i = 0x0u;
    for(i = 0x0u; i < mountedDeviceCount; i++) {
      if(mountedDevices[i] == blockDeviceUID_) {
        return (true);
      }
    }
    return (false);
  }
  Return_t __AddMountedDevice__(const HalfWord_t blockDeviceUID_) {
    if((mountedDeviceCount < CONFIG_FAT_MAX_MOUNTED_VOLUMES) && !__IsDeviceMounted__(blockDeviceUID_)) {
      mountedDevices[mountedDeviceCount] = blockDeviceUID_;
      mountedDeviceCount++;
      return (ReturnOK);
    }
    return (ReturnError);
  }
  Return_t __RemoveMountedDevice__(const HalfWord_t blockDeviceUID_) {
    Byte_t i = 0x0u;
    Byte_t j = 0x0u;
    for(i = 0x0u; i < mountedDeviceCount; i++) {
      if(mountedDevices[i] == blockDeviceUID_) {
        for(j = i; j < mountedDeviceCount - 0x1u; j++) {
          mountedDevices[j] = mountedDevices[j + 0x1u];
        }
        mountedDeviceCount--;
        return (ReturnOK);
      }
    }
    return (ReturnError);
  }
  #if defined(POSIX_ARCH_OTHER)
    void __FSStateClear__(void) {
      mountedDeviceCount = 0x0u;
      openFiles = null;
      return;
    }
  #endif
#endif