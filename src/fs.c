/*UNCRUSTIFY-OFF*/
/**
 * @file fs.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source for the filesystem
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
  #include "fs.h"
  #include "fat.h"


  Return_t xFSMount(Volume_t **volume_) {
    FUNCTION_ENTER;
    Volume_t *vol = null;
    Byte_t *bootSectorData = null;
    Base_t parsed = false;

    if(__PointerIsNotNull__(volume_) && !__IsDeviceMounted__(CONFIG_FS_BLOCK_DEVICE_UID)) {
      if(OK(__KernelAllocateMemory__((volatile Addr_t **) &vol, sizeof(Volume_t)))) {
        vol->valid = OBJECT_VALID;
        vol->kind = FAT_KIND_VOLUME;
        vol->blockDeviceUID = CONFIG_FS_BLOCK_DEVICE_UID;
        vol->bytesPerSector = CONFIG_DEFAULT_SECTOR_SIZE;
        vol->mounted = false;

        if(OK(__ReadSector__(vol, 0x0u, &bootSectorData))) {
          parsed = OK(__ParseBootSector__(vol, bootSectorData)) ? true : false;
          __KernelFreeMemory__(bootSectorData);
        }

        if(parsed && OK(__AddMountedDevice__(CONFIG_FS_BLOCK_DEVICE_UID))) {
          vol->mounted = true;
          *volume_ = vol;
          __ReturnOk__();
        } else {
          vol->valid = OBJECT_INVALID;
          vol->kind = FAT_KIND_NONE;
          __KernelFreeMemory__(vol);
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


  Return_t xFSUnmount(Volume_t *volume_) {
    FUNCTION_ENTER;
    File_t *file = null;
    Base_t flushed = true;
    Base_t released = false;

    if(OK(__VolumeCheck__(volume_))) {
      file = __OpenFileOnVolume__(volume_);

      while(__PointerIsNotNull__(file)) {
        if(file->isDirty && ERROR(__UpdateDirEntry__(volume_, file->entryCluster, file->entryOffset, file->firstCluster, file->fileSize))) {
          flushed = false;
        }

        __OpenFileRemove__(file);
        file->isOpen = false;
        file->valid = OBJECT_INVALID;
        file->kind = FAT_KIND_NONE;
        __KernelFreeMemory__(file);
        file = __OpenFileOnVolume__(volume_);
      }

      released = OK(__CloseDirsOnVolume__(volume_)) ? true : false;
      __RemoveMountedDevice__(volume_->blockDeviceUID);
      volume_->mounted = false;
      volume_->valid = OBJECT_INVALID;
      volume_->kind = FAT_KIND_NONE;

      if(OK(__KernelFreeMemory__(volume_)) && flushed && released) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFSGetVolumeInfo(const Volume_t *volume_, VolumeInfo_t **info_) {
    FUNCTION_ENTER;
    VolumeInfo_t *info = null;
    Word_t freeClusters = 0x0u;

    if(OK(__VolumeCheck__(volume_)) && __PointerIsNotNull__(info_)) {
      if(OK(__CountFreeClusters__(volume_, &freeClusters))) {
        if(OK(xMemAlloc((volatile Addr_t **) &info, sizeof(VolumeInfo_t)))) {
          if(OK(__FillVolumeInfo__(volume_, freeClusters, info))) {
            *info_ = info;
            __ReturnOk__();
          } else {
            xMemFree((Addr_t *) info);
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


  Return_t xFSFormat(const Byte_t *volumeLabel_) {
    FUNCTION_ENTER;
    FATFormat_t format;

    format.totalSectors = CONFIG_FAT_DEFAULT_TOTAL_SECTORS;
    format.bytesPerSector = CONFIG_FS_FORMAT_BYTES_PER_SECTOR;
    format.sectorsPerCluster = CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER;
    format.reservedSectors = CONFIG_FS_FORMAT_RESERVED_SECTORS;
    format.numFATs = CONFIG_FS_FORMAT_NUM_FATS;
    format.sectorsPerFAT = CONFIG_FS_FORMAT_SECTORS_PER_FAT;
    format.rootCluster = CONFIG_FS_FORMAT_ROOT_CLUSTER;
    format.volumeID = CONFIG_FAT_DEFAULT_VOLUME_ID;

    if(OK(__FormatVolume__(&format, volumeLabel_))) {
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFileOpen(File_t **file_, Volume_t *volume_, const Byte_t *path_, const Byte_t mode_) {
    FUNCTION_ENTER;
    File_t *file = null;
    FATPath_t path;
    Base_t writer = (0x0u != (mode_ & FAT_FS_MODE_WRITER)) ? true : false;
    Base_t valid = false;

    if(__PointerIsNotNull__(file_) && OK(__VolumeCheck__(volume_)) && (0x0u != mode_) && (mode_ == (mode_ & FAT_FS_MODE_MASK))) {
      if(OK(__ResolvePath__(volume_, path_, &path)) && !path.isRoot && !path.trailingSlash) {
        if(path.found) {
          valid = (!__EntryIsDirectory__(&path.entry) && !(writer && (0x0u != (path.entry.attr & FAT_ATTR_READ_ONLY))) && !__OpenFileConflict__(volume_,
            path.entryCluster, path.entryOffset, writer)) ? true : false;
        } else {
          valid = (path.parentFound && (0x0u != (mode_ & FS_MODE_CREATE))) ? true : false;
        }
      }

      if(valid) {
        if(OK(__KernelAllocateMemory__((volatile Addr_t **) &file, sizeof(File_t)))) {
          file->valid = OBJECT_VALID;
          file->kind = FAT_KIND_FILE;
          file->volume = volume_;
          file->next = null;
          file->mode = mode_;
          file->position = 0x0u;
          file->currentCluster = FAT32_FREE_CLUSTER;
          file->currentIndex = 0x0u;
          file->isDirty = false;
          file->isOpen = true;

          if(path.found) {
            file->firstCluster = __EntryCluster__(&path.entry);
            file->fileSize = __ReadLE32__(path.entry.fileSize);
            file->entryCluster = path.entryCluster;
            file->entryOffset = path.entryOffset;
          } else {
            file->firstCluster = FAT32_FREE_CLUSTER;
            file->fileSize = 0x0u;
            __memset__(&path.entry, 0x0u, sizeof(FAT32DirEntry_t));
            __memcpy__(path.entry.name, path.name83, FAT_83_NAME_LENGTH);
            path.entry.attr = FAT_ATTR_ARCHIVE;
            valid = OK(__CreateDirEntry__(volume_, path.parentCluster, &path.entry, &file->entryCluster, &file->entryOffset)) ? true : false;
          }

          if(valid && (FS_MODE_WRITE == (mode_ & (FS_MODE_READ | FS_MODE_WRITE | FS_MODE_APPEND))) && ((0x0u != file->fileSize) || (FAT32_FREE_CLUSTER !=
            file->firstCluster))) {
            if(OK(__UpdateDirEntry__(volume_, file->entryCluster, file->entryOffset, FAT32_FREE_CLUSTER, 0x0u)) && OK(__FreeClusters__(volume_,
              file->firstCluster))) {
              file->firstCluster = FAT32_FREE_CLUSTER;
              file->fileSize = 0x0u;
            } else {
              valid = false;
            }
          }

          if(valid) {
            if(0x0u != (mode_ & FS_MODE_APPEND)) {
              file->position = file->fileSize;
            }

            __OpenFileAdd__(file);
            *file_ = file;
            __ReturnOk__();
          } else {
            file->valid = OBJECT_INVALID;
            file->kind = FAT_KIND_NONE;
            __KernelFreeMemory__(file);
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


  Return_t xFileClose(File_t *file_) {
    FUNCTION_ENTER;
    Base_t flushed = true;

    if(OK(__FileCheck__(file_))) {
      if(file_->isDirty && ERROR(__UpdateDirEntry__(file_->volume, file_->entryCluster, file_->entryOffset, file_->firstCluster, file_->fileSize))) {
        flushed = false;
      }

      __OpenFileRemove__(file_);
      file_->isOpen = false;
      file_->valid = OBJECT_INVALID;
      file_->kind = FAT_KIND_NONE;

      if(OK(__KernelFreeMemory__(file_)) && flushed) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFileRead(File_t *file_, const Size_t size_, Byte_t **data_) {
    FUNCTION_ENTER;
    const Volume_t *vol = null;
    Byte_t *buffer = null;
    Byte_t *sectorData = null;
    Word_t count = 0x0u;
    Word_t done = 0x0u;
    Word_t offset = 0x0u;
    Word_t clusterSize = 0x0u;
    Word_t inCluster = 0x0u;
    Word_t inSector = 0x0u;
    Word_t chunk = 0x0u;
    Base_t failed = false;

    if(OK(__FileCheck__(file_)) && __PointerIsNotNull__(data_) && (0x0u != (file_->mode & FS_MODE_READ))) {
      vol = file_->volume;
      clusterSize = (Word_t) vol->bytesPerSector * vol->sectorsPerCluster;

      if(file_->position < file_->fileSize) {
        count = file_->fileSize - file_->position;

        if(((Word_t) ((Size_t) count) != count) || (size_ < (Size_t) count)) {
          count = (Word_t) size_;
        }
      }

      if(0x0u == count) {
        *data_ = null;
        __ReturnOk__();
      } else if(OK(xMemAlloc((volatile Addr_t **) &buffer, (Size_t) count))) {
        while(!failed && (done < count)) {
          offset = file_->position + done;
          inCluster = offset % clusterSize;
          inSector = inCluster % vol->bytesPerSector;
          chunk = vol->bytesPerSector - inSector;

          if(chunk > (count - done)) {
            chunk = count - done;
          }

          if(OK(__FileClusterAt__(file_, offset / clusterSize, false)) && OK(__ReadSector__(vol, __ClusterToSector__(vol, file_->currentCluster) + (inCluster
            / vol->bytesPerSector), &sectorData))) {
            __memcpy__(buffer + done, sectorData + inSector, chunk);
            __KernelFreeMemory__(sectorData);
            done += chunk;
          } else {
            failed = true;
          }
        }

        if(!failed) {
          file_->position += count;
          *data_ = buffer;
          __ReturnOk__();
        } else {
          xMemFree((Addr_t *) buffer);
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


  Return_t xFileWrite(File_t *file_, const Size_t size_, const Byte_t *data_) {
    FUNCTION_ENTER;
    Word_t start = 0x0u;
    Word_t end = 0x0u;
    Word_t clusterSize = 0x0u;
    Word_t startIndex = 0x0u;
    Word_t startCluster = 0x0u;
    Base_t success = false;

    if(OK(__FileCheck__(file_)) && __PointerIsNotNull__(data_) && (0x0u != (file_->mode & FAT_FS_MODE_WRITER))) {
      start = (0x0u != (file_->mode & FS_MODE_APPEND)) ? file_->fileSize : file_->position;

      if(0x0u == size_) {
        __ReturnOk__();
      } else if(((Size_t) ((Word_t) size_) == size_) && ((Word_t) size_ <= (((Word_t) ~((Word_t) 0x0u)) - start))) {
        end = start + (Word_t) size_;
        clusterSize = (Word_t) file_->volume->bytesPerSector * file_->volume->sectorsPerCluster;

        if(OK(__FileClusterAt__(file_, start / clusterSize, true))) {
          startIndex = file_->currentIndex;
          startCluster = file_->currentCluster;

          if(OK(__FileClusterAt__(file_, (end - 0x1u) / clusterSize, true))) {
            file_->currentIndex = startIndex;
            file_->currentCluster = startCluster;
            success = true;

            if(start > file_->fileSize) {
              success = OK(__FileWriteRange__(file_, file_->fileSize, start, null)) ? true : false;
            }

            if(success) {
              success = OK(__FileWriteRange__(file_, start, end, data_)) ? true : false;
            }
          }
        }

        if(success) {
          if(end > file_->fileSize) {
            file_->fileSize = end;
          }

          file_->position = end;
          file_->isDirty = true;
          __ReturnOk__();
        } else {
          __FileTrimChain__(file_, file_->fileSize);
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


  Return_t xFileSeek(File_t *file_, const Word_t offset_, const Byte_t origin_) {
    FUNCTION_ENTER;
    Word_t base = 0x0u;
    Word_t magnitude = 0x0u;
    Word_t position = 0x0u;
    Base_t valid = true;

    if(OK(__FileCheck__(file_))) {
      if(FS_SEEK_SET == origin_) {
        position = offset_;
      } else {
        if(FS_SEEK_CUR == origin_) {
          base = file_->position;
        } else if(FS_SEEK_END == origin_) {
          base = file_->fileSize;
        } else {
          valid = false;
        }

        if(valid) {
          if(0x0u != (offset_ & FAT_WORD_SIGN_BIT)) {
            magnitude = (Word_t) (((Word_t) 0x0u) - offset_);

            if(magnitude <= base) {
              position = base - magnitude;
            } else {
              valid = false;
            }
          } else if(offset_ <= (((Word_t) ~((Word_t) 0x0u)) - base)) {
            position = base + offset_;
          } else {
            valid = false;
          }
        }
      }

      if(valid) {
        file_->position = position;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFileTell(const File_t *file_, Word_t *position_) {
    FUNCTION_ENTER;

    if(OK(__FileCheck__(file_)) && __PointerIsNotNull__(position_)) {
      *position_ = file_->position;
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFileGetSize(const File_t *file_, Word_t *size_) {
    FUNCTION_ENTER;

    if(OK(__FileCheck__(file_)) && __PointerIsNotNull__(size_)) {
      *size_ = file_->fileSize;
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFileSync(File_t *file_) {
    FUNCTION_ENTER;

    if(OK(__FileCheck__(file_))) {
      if(!file_->isDirty) {
        __ReturnOk__();
      } else if(OK(__UpdateDirEntry__(file_->volume, file_->entryCluster, file_->entryOffset, file_->firstCluster, file_->fileSize))) {
        file_->isDirty = false;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFileTruncate(File_t *file_, const Word_t size_) {
    FUNCTION_ENTER;
    Word_t oldSize = 0x0u;
    Word_t clusterSize = 0x0u;
    Base_t success = false;

    if(OK(__FileCheck__(file_)) && (0x0u != (file_->mode & FAT_FS_MODE_WRITER))) {
      oldSize = file_->fileSize;
      clusterSize = (Word_t) file_->volume->bytesPerSector * file_->volume->sectorsPerCluster;

      if(size_ > oldSize) {
        if(OK(__FileClusterAt__(file_, (size_ - 0x1u) / clusterSize, true))) {
          if(OK(__FileWriteRange__(file_, oldSize, size_, null))) {
            success = true;
          } else {
            __FileTrimChain__(file_, oldSize);
          }
        }
      } else if(size_ < oldSize) {
        if(OK(__UpdateDirEntry__(file_->volume, file_->entryCluster, file_->entryOffset, (0x0u == size_) ? FAT32_FREE_CLUSTER : file_->firstCluster,
          size_))) {
          success = OK(__FileTrimChain__(file_, size_)) ? true : false;
        }
      } else {
        success = true;
      }

      if(success) {
        file_->fileSize = size_;
        file_->currentCluster = FAT32_FREE_CLUSTER;
        file_->currentIndex = 0x0u;

        if(file_->position > size_) {
          file_->position = size_;
        }

        if((size_ < oldSize) || ((size_ == oldSize) && !file_->isDirty)) {
          file_->isDirty = false;
          __ReturnOk__();
        } else if(OK(__UpdateDirEntry__(file_->volume, file_->entryCluster, file_->entryOffset, file_->firstCluster, file_->fileSize))) {
          file_->isDirty = false;
          __ReturnOk__();
        } else {
          file_->isDirty = true;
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


  Return_t xFileEOF(const File_t *file_, Base_t *eof_) {
    FUNCTION_ENTER;

    if(OK(__FileCheck__(file_)) && __PointerIsNotNull__(eof_)) {
      *eof_ = (file_->position >= file_->fileSize) ? true : false;
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDirOpen(Dir_t **dir_, Volume_t *volume_, const Byte_t *path_) {
    FUNCTION_ENTER;
    Dir_t *dir = null;
    FATPath_t path;
    Word_t cluster = 0x0u;

    if(__PointerIsNotNull__(dir_) && OK(__VolumeCheck__(volume_))) {
      if(OK(__ResolvePath__(volume_, path_, &path)) && path.found && (path.isRoot || (__EntryIsDirectory__(&path.entry) && __ClusterIsValid__(volume_,
        __EntryCluster__(&path.entry))))) {
        cluster = path.isRoot ? volume_->rootDirCluster : __EntryCluster__(&path.entry);

        if(OK(__KernelAllocateMemory__((volatile Addr_t **) &dir, sizeof(Dir_t)))) {
          dir->valid = OBJECT_VALID;
          dir->kind = FAT_KIND_DIR;
          dir->volume = volume_;
          dir->firstCluster = cluster;
          dir->currentCluster = cluster;
          dir->entryIndex = 0x0u;
          dir->isOpen = true;
          dir->next = null;

          if(OK(__OpenDirAdd__(dir))) {
            *dir_ = dir;
            __ReturnOk__();
          } else {
            dir->valid = OBJECT_INVALID;
            dir->kind = FAT_KIND_NONE;
            __KernelFreeMemory__(dir);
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


  Return_t xDirClose(Dir_t *dir_) {
    FUNCTION_ENTER;

    if(OK(__DirCheck__(dir_))) {
      if(OK(__DirRelease__(dir_))) {
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDirRead(Dir_t *dir_, DirEntry_t **entry_) {
    FUNCTION_ENTER;
    const Volume_t *vol = null;
    Byte_t *sectorData = null;
    const FAT32DirEntry_t *fatEntry = null;
    DirEntry_t *dirEntry = null;
    Word_t entriesPerSector = 0x0u;
    Word_t entriesPerCluster = 0x0u;
    Word_t sector = 0x0u;
    Word_t loadedSector = 0x0u;
    Word_t next = 0x0u;
    Word_t steps = 0x0u;
    Base_t found = false;
    Base_t done = false;
    Base_t failed = false;

    if(OK(__DirCheck__(dir_)) && __PointerIsNotNull__(entry_)) {
      vol = dir_->volume;
      entriesPerSector = vol->bytesPerSector / FAT_DIR_ENTRY_SIZE;
      entriesPerCluster = entriesPerSector * vol->sectorsPerCluster;

      while(!found && !done && !failed) {
        if(!__ClusterIsValid__(vol, dir_->currentCluster)) {
          done = true;
        } else if(dir_->entryIndex >= entriesPerCluster) {
          if((steps < vol->clusterCount) && OK(__GetFATEntry__(vol, dir_->currentCluster, &next))) {
            dir_->currentCluster = __ClusterIsValid__(vol, next) ? next : FAT32_FREE_CLUSTER;
            dir_->entryIndex = 0x0u;
            steps++;
          } else {
            failed = true;
          }
        } else {
          sector = __ClusterToSector__(vol, dir_->currentCluster) + (dir_->entryIndex / entriesPerSector);

          if(__PointerIsNull__(sectorData) || (sector != loadedSector)) {
            if(__PointerIsNotNull__(sectorData)) {
              __KernelFreeMemory__(sectorData);
              sectorData = null;
            }

            if(OK(__ReadSector__(vol, sector, &sectorData))) {
              loadedSector = sector;
            } else {
              sectorData = null;
              failed = true;
            }
          }

          if(!failed) {
            fatEntry = (const FAT32DirEntry_t *) (sectorData + ((dir_->entryIndex % entriesPerSector) * FAT_DIR_ENTRY_SIZE));

            if(0x0u == fatEntry->name[0x0u]) {
              dir_->currentCluster = FAT32_FREE_CLUSTER;
              done = true;
            } else {
              dir_->entryIndex++;

              if(__EntryIsListed__(fatEntry)) {
                found = true;
              }
            }
          }
        }
      }

      if(found && OK(xMemAlloc((volatile Addr_t **) &dirEntry, sizeof(DirEntry_t)))) {
        __FillDirEntry__(dirEntry, fatEntry);
        *entry_ = dirEntry;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }

      if(__PointerIsNotNull__(sectorData)) {
        __KernelFreeMemory__(sectorData);
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDirRewind(Dir_t *dir_) {
    FUNCTION_ENTER;

    if(OK(__DirCheck__(dir_))) {
      dir_->currentCluster = dir_->firstCluster;
      dir_->entryIndex = 0x0u;
      __ReturnOk__();
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xDirMake(Volume_t *volume_, const Byte_t *path_) {
    FUNCTION_ENTER;
    FATPath_t path;
    Word_t cluster = 0x0u;
    Word_t entryCluster = 0x0u;
    Word_t entryOffset = 0x0u;

    if(OK(__VolumeCheck__(volume_))) {
      if(OK(__ResolvePath__(volume_, path_, &path)) && !path.isRoot && !path.found && path.parentFound) {
        if(OK(__AllocateCluster__(volume_, FAT_MIN_VALID_CLUSTER, &cluster))) {
          __memset__(&path.entry, 0x0u, sizeof(FAT32DirEntry_t));
          __memcpy__(path.entry.name, path.name83, FAT_83_NAME_LENGTH);
          path.entry.attr = FAT_ATTR_DIRECTORY;
          __SetEntryCluster__(&path.entry, cluster);

          if(OK(__InitCluster__(volume_, cluster, null, path.parentCluster)) && OK(__CreateDirEntry__(volume_, path.parentCluster, &path.entry, &entryCluster,
            &entryOffset))) {
            __ReturnOk__();
          } else {
            __FreeClusters__(volume_, cluster);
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


  Return_t xDirRemove(Volume_t *volume_, const Byte_t *path_) {
    FUNCTION_ENTER;
    FATPath_t path;
    Word_t cluster = 0x0u;
    Base_t empty = false;

    if(OK(__VolumeCheck__(volume_))) {
      if(OK(__ResolvePath__(volume_, path_, &path)) && path.found && !path.isRoot && __EntryIsDirectory__(&path.entry)) {
        cluster = __EntryCluster__(&path.entry);

        if(OK(__DirIsEmpty__(volume_, cluster, &empty)) && empty) {
          if(OK(__DeleteDirEntry__(volume_, path.entryCluster, path.entryOffset)) && OK(__FreeClusters__(volume_, cluster))) {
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


  Return_t xFileExists(Volume_t *volume_, const Byte_t *path_, Base_t *exists_) {
    FUNCTION_ENTER;
    FATPath_t path;

    if(OK(__VolumeCheck__(volume_)) && __PointerIsNotNull__(exists_)) {
      if(OK(__ResolvePath__(volume_, path_, &path))) {
        *exists_ = (path.found && !path.isRoot && !path.trailingSlash && !__EntryIsDirectory__(&path.entry)) ? true : false;
        __ReturnOk__();
      } else {
        __AssertOnElse__();
      }
    } else {
      __AssertOnElse__();
    }

    FUNCTION_EXIT;
  }


  Return_t xFileUnlink(Volume_t *volume_, const Byte_t *path_) {
    FUNCTION_ENTER;
    FATPath_t path;
    Word_t cluster = 0x0u;

    if(OK(__VolumeCheck__(volume_))) {
      if(OK(__ResolvePath__(volume_, path_, &path)) && path.found && !path.isRoot && !path.trailingSlash && !__EntryIsDirectory__(&path.entry) &&
        !__OpenFileConflict__(volume_, path.entryCluster, path.entryOffset, true)) {
        cluster = __EntryCluster__(&path.entry);

        if(OK(__DeleteDirEntry__(volume_, path.entryCluster, path.entryOffset)) && OK(__FreeClusters__(volume_, cluster))) {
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


  Return_t xFileRename(Volume_t *volume_, const Byte_t *oldPath_, const Byte_t *newPath_) {
    FUNCTION_ENTER;
    FATPath_t path;
    Byte_t newName[FAT_83_NAME_LENGTH];
    Word_t newParent = 0x0u;
    Word_t entryCluster = 0x0u;
    Word_t entryOffset = 0x0u;
    Base_t newTrailingSlash = false;
    Base_t isDirectory = false;

    if(OK(__VolumeCheck__(volume_))) {
      if(OK(__ResolvePath__(volume_, newPath_, &path)) && !path.isRoot && !path.found && path.parentFound) {
        newParent = path.parentCluster;
        newTrailingSlash = path.trailingSlash;
        __memcpy__(newName, path.name83, FAT_83_NAME_LENGTH);

        if(OK(__ResolvePath__(volume_, oldPath_, &path)) && path.found && !path.isRoot && !__OpenFileConflict__(volume_, path.entryCluster, path.entryOffset,
          true)) {
          isDirectory = __EntryIsDirectory__(&path.entry);

          if((isDirectory || (!path.trailingSlash && !newTrailingSlash)) && (!isDirectory || (newParent == path.parentCluster))) {
            __memcpy__(path.entry.name, newName, FAT_83_NAME_LENGTH);

            if(OK(__CreateDirEntry__(volume_, newParent, &path.entry, &entryCluster, &entryOffset))) {
              if(OK(__DeleteDirEntry__(volume_, path.entryCluster, path.entryOffset))) {
                __ReturnOk__();
              } else {
                __DeleteDirEntry__(volume_, entryCluster, entryOffset);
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


  Return_t xFileGetInfo(Volume_t *volume_, const Byte_t *path_, DirEntry_t **entry_) {
    FUNCTION_ENTER;
    FATPath_t path;
    DirEntry_t *dirEntry = null;

    if(OK(__VolumeCheck__(volume_)) && __PointerIsNotNull__(entry_)) {
      if(OK(__ResolvePath__(volume_, path_, &path)) && path.found && !path.isRoot && (!path.trailingSlash || __EntryIsDirectory__(&path.entry))) {
        if(OK(xMemAlloc((volatile Addr_t **) &dirEntry, sizeof(DirEntry_t)))) {
          __FillDirEntry__(dirEntry, &path.entry);
          *entry_ = dirEntry;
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


#endif /* if defined(CONFIG_ENABLE_IO_SUBSYSTEM) */