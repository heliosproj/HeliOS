/*UNCRUSTIFY-OFF*/
/**
 * @file fat.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Kernel source for FAT32 on-disk structures and helpers
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef FAT_H_
  #define FAT_H_
  #include "config.h"
  #if defined(CONFIG_ENABLE_IO_SUBSYSTEM)
    #include "defines.h"
    #include "types.h"
    #include "console.h"
    #include "device.h"
    #include "fs.h"
    #include "mem.h"
    #include "port.h"
    #include "posix.h"
    #include "queue.h"
    #include "streams.h"
    #include "sys.h"
    #include "task.h"
    #include "timer.h"
    #if defined(BLOCK_CMD_SET_ADDRESS)
      #undef BLOCK_CMD_SET_ADDRESS
    #endif
    #define BLOCK_CMD_SET_ADDRESS 0x02u
    #if defined(BLOCK_IO_MODE_BLOCKING)
      #undef BLOCK_IO_MODE_BLOCKING
    #endif
    #define BLOCK_IO_MODE_BLOCKING 0x00u
    #if defined(BLOCK_CMD_GET_INFO)
      #undef BLOCK_CMD_GET_INFO
    #endif
    #define BLOCK_CMD_GET_INFO 0x03u
    typedef struct __attribute__ ((packed)) FAT32BootSector_s {
      Byte_t jumpBoot[0x3];
      Byte_t oemName[0x8];
      Byte_t bytesPerSector[0x2];
      Byte_t sectorsPerCluster;
      Byte_t reservedSectors[0x2];
      Byte_t numFATs;
      Byte_t rootEntryCount[0x2];
      Byte_t totalSectors16[0x2];
      Byte_t mediaType;
      Byte_t FATSize16[0x2];
      Byte_t sectorsPerTrack[0x2];
      Byte_t numHeads[0x2];
      Byte_t hiddenSectors[0x4];
      Byte_t totalSectors32[0x4];
      Byte_t FATSize32[0x4];
      Byte_t extFlags[0x2];
      Byte_t fsVersion[0x2];
      Byte_t rootCluster[0x4];
      Byte_t fsInfo[0x2];
      Byte_t backupBootSector[0x2];
      Byte_t reserved[0xC];
      Byte_t driveNumber;
      Byte_t reserved1;
      Byte_t bootSignature;
      Byte_t volumeID[0x4];
      Byte_t volumeLabel[0xB];
      Byte_t fsType[0x8];
    }
    FAT32BootSector_t;
    typedef struct __attribute__ ((packed)) FAT32DirEntry_s {
      Byte_t name[0xB];
      Byte_t attr;
      Byte_t ntReserved;
      Byte_t createTimeTenth;
      Byte_t createTime[0x2];
      Byte_t createDate[0x2];
      Byte_t lastAccessDate[0x2];
      Byte_t firstClusterHigh[0x2];
      Byte_t writeTime[0x2];
      Byte_t writeDate[0x2];
      Byte_t firstClusterLow[0x2];
      Byte_t fileSize[0x4];
    }
    FAT32DirEntry_t;
    typedef struct FATPath_s {
      FAT32DirEntry_t entry;
      Word_t parentCluster;
      Word_t entryCluster;
      Word_t entryOffset;
      Byte_t name83[0xB];
      Base_t isRoot;
      Base_t found;
      Base_t parentFound;
      Base_t trailingSlash;
    } FATPath_t;
    typedef struct FATFormat_s {
      Word_t totalSectors;
      Word_t bytesPerSector;
      Word_t sectorsPerCluster;
      Word_t reservedSectors;
      Word_t numFATs;
      Word_t sectorsPerFAT;
      Word_t rootCluster;
      Word_t volumeID;
    } FATFormat_t;
    typedef struct FATDeviceInfo_s {
      Byte_t command;
      HalfWord_t blockSize;
      Word_t totalBlocks;
      Word_t totalBytes;
      Byte_t protocol;
      Base_t isWriteProtected;
      Base_t isInitialized;
    } FATDeviceInfo_t;
    #if defined(FAT_ATTR_READ_ONLY)
      #undef FAT_ATTR_READ_ONLY
    #endif
    #define FAT_ATTR_READ_ONLY 0x01u
    #if defined(FAT_ATTR_HIDDEN)
      #undef FAT_ATTR_HIDDEN
    #endif
    #define FAT_ATTR_HIDDEN 0x02u
    #if defined(FAT_ATTR_SYSTEM)
      #undef FAT_ATTR_SYSTEM
    #endif
    #define FAT_ATTR_SYSTEM 0x04u
    #if defined(FAT_ATTR_VOLUME_ID)
      #undef FAT_ATTR_VOLUME_ID
    #endif
    #define FAT_ATTR_VOLUME_ID 0x08u
    #if defined(FAT_ATTR_DIRECTORY)
      #undef FAT_ATTR_DIRECTORY
    #endif
    #define FAT_ATTR_DIRECTORY 0x10u
    #if defined(FAT_ATTR_ARCHIVE)
      #undef FAT_ATTR_ARCHIVE
    #endif
    #define FAT_ATTR_ARCHIVE 0x20u
    #if defined(FAT_ATTR_LONG_NAME)
      #undef FAT_ATTR_LONG_NAME
    #endif
    #define FAT_ATTR_LONG_NAME 0x0Fu
    #if defined(FAT32_EOC_MIN)
      #undef FAT32_EOC_MIN
    #endif
    #define FAT32_EOC_MIN 0x0FFFFFF8u
    #if defined(FAT32_EOC_MAX)
      #undef FAT32_EOC_MAX
    #endif
    #define FAT32_EOC_MAX 0x0FFFFFFFu
    #if defined(FAT32_BAD_CLUSTER)
      #undef FAT32_BAD_CLUSTER
    #endif
    #define FAT32_BAD_CLUSTER 0x0FFFFFF7u
    #if defined(FAT32_FREE_CLUSTER)
      #undef FAT32_FREE_CLUSTER
    #endif
    #define FAT32_FREE_CLUSTER 0x00000000u
    #if defined(FAT32_ENTRY_MASK)
      #undef FAT32_ENTRY_MASK
    #endif
    #define FAT32_ENTRY_MASK 0x0FFFFFFFu
    #if defined(FAT32_RESERVED_BITS_MASK)
      #undef FAT32_RESERVED_BITS_MASK
    #endif
    #define FAT32_RESERVED_BITS_MASK 0xF0000000u
    #if defined(FAT32_MEDIA_DESCRIPTOR_ENTRY)
      #undef FAT32_MEDIA_DESCRIPTOR_ENTRY
    #endif
    #define FAT32_MEDIA_DESCRIPTOR_ENTRY 0x0FFFFFF8u
    #if defined(FAT32_ENTRY_SIZE_BYTES)
      #undef FAT32_ENTRY_SIZE_BYTES
    #endif
    #define FAT32_ENTRY_SIZE_BYTES 0x4u
    #if defined(FAT_83_NAME_LENGTH)
      #undef FAT_83_NAME_LENGTH
    #endif
    #define FAT_83_NAME_LENGTH 0xBu
    #if defined(FAT_83_BASENAME_LENGTH)
      #undef FAT_83_BASENAME_LENGTH
    #endif
    #define FAT_83_BASENAME_LENGTH 0x8u
    #if defined(FAT_83_EXTENSION_LENGTH)
      #undef FAT_83_EXTENSION_LENGTH
    #endif
    #define FAT_83_EXTENSION_LENGTH 0x3u
    #if defined(FAT_83_EXTENSION_OFFSET)
      #undef FAT_83_EXTENSION_OFFSET
    #endif
    #define FAT_83_EXTENSION_OFFSET 0x8u
    #if defined(FAT_ENTRY_DELETED)
      #undef FAT_ENTRY_DELETED
    #endif
    #define FAT_ENTRY_DELETED 0xE5u
    #if defined(FAT_BYTE_MASK)
      #undef FAT_BYTE_MASK
    #endif
    #define FAT_BYTE_MASK 0xFFu
    #if defined(FAT_BYTE_SHIFT_8)
      #undef FAT_BYTE_SHIFT_8
    #endif
    #define FAT_BYTE_SHIFT_8 0x8
    #if defined(FAT_BYTE_SHIFT_16)
      #undef FAT_BYTE_SHIFT_16
    #endif
    #define FAT_BYTE_SHIFT_16 0x10
    #if defined(FAT_BYTE_SHIFT_24)
      #undef FAT_BYTE_SHIFT_24
    #endif
    #define FAT_BYTE_SHIFT_24 0x18
    #if defined(FAT_CLUSTER_HIGH_SHIFT)
      #undef FAT_CLUSTER_HIGH_SHIFT
    #endif
    #define FAT_CLUSTER_HIGH_SHIFT 0x10u
    #if defined(FAT_CLUSTER_LOW_MASK)
      #undef FAT_CLUSTER_LOW_MASK
    #endif
    #define FAT_CLUSTER_LOW_MASK 0xFFFFu
    #if defined(FAT_MIN_VALID_CLUSTER)
      #undef FAT_MIN_VALID_CLUSTER
    #endif
    #define FAT_MIN_VALID_CLUSTER 0x2u
    #if defined(FAT_CLUSTER_DATA_OFFSET)
      #undef FAT_CLUSTER_DATA_OFFSET
    #endif
    #define FAT_CLUSTER_DATA_OFFSET 0x2u
    #if defined(FAT_CLUSTER_INCREMENT)
      #undef FAT_CLUSTER_INCREMENT
    #endif
    #define FAT_CLUSTER_INCREMENT 0x1u
    #if defined(FAT_MIN_SEARCH_CLUSTER)
      #undef FAT_MIN_SEARCH_CLUSTER
    #endif
    #define FAT_MIN_SEARCH_CLUSTER 0x3u
    #if defined(FAT_OEM_NAME_SIZE)
      #undef FAT_OEM_NAME_SIZE
    #endif
    #define FAT_OEM_NAME_SIZE 0x8u
    #if defined(FAT_VOLUME_LABEL_SIZE)
      #undef FAT_VOLUME_LABEL_SIZE
    #endif
    #define FAT_VOLUME_LABEL_SIZE 0xBu
    #if defined(FAT_FS_TYPE_SIZE)
      #undef FAT_FS_TYPE_SIZE
    #endif
    #define FAT_FS_TYPE_SIZE 0x8u
    #if defined(FAT_BOOT_JMP_EB)
      #undef FAT_BOOT_JMP_EB
    #endif
    #define FAT_BOOT_JMP_EB 0xEBu
    #if defined(FAT_BOOT_JMP_58)
      #undef FAT_BOOT_JMP_58
    #endif
    #define FAT_BOOT_JMP_58 0x58u
    #if defined(FAT_BOOT_JMP_90)
      #undef FAT_BOOT_JMP_90
    #endif
    #define FAT_BOOT_JMP_90 0x90u
    #if defined(FAT_BOOT_SIG_55)
      #undef FAT_BOOT_SIG_55
    #endif
    #define FAT_BOOT_SIG_55 0x55u
    #if defined(FAT_BOOT_SIG_AA)
      #undef FAT_BOOT_SIG_AA
    #endif
    #define FAT_BOOT_SIG_AA 0xAAu
    #if defined(FAT_MEDIA_TYPE_HARD_DISK)
      #undef FAT_MEDIA_TYPE_HARD_DISK
    #endif
    #define FAT_MEDIA_TYPE_HARD_DISK 0xF8u
    #if defined(FAT_DEFAULT_SECTORS_PER_TRACK)
      #undef FAT_DEFAULT_SECTORS_PER_TRACK
    #endif
    #define FAT_DEFAULT_SECTORS_PER_TRACK 0x3Fu
    #if defined(FAT_DEFAULT_NUM_HEADS)
      #undef FAT_DEFAULT_NUM_HEADS
    #endif
    #define FAT_DEFAULT_NUM_HEADS 0x10u
    #if defined(FAT_DRIVE_NUMBER_HDD)
      #undef FAT_DRIVE_NUMBER_HDD
    #endif
    #define FAT_DRIVE_NUMBER_HDD 0x80u
    #if defined(FAT_EXTENDED_BOOT_SIG)
      #undef FAT_EXTENDED_BOOT_SIG
    #endif
    #define FAT_EXTENDED_BOOT_SIG 0x29u
    #if defined(FAT_FSINFO_SECTOR)
      #undef FAT_FSINFO_SECTOR
    #endif
    #define FAT_FSINFO_SECTOR 0x1u
    #if defined(FAT_BACKUP_BOOT_SECTOR)
      #undef FAT_BACKUP_BOOT_SECTOR
    #endif
    #define FAT_BACKUP_BOOT_SECTOR 0x6u
    #if defined(FAT_DIR_ENTRY_SIZE)
      #undef FAT_DIR_ENTRY_SIZE
    #endif
    #define FAT_DIR_ENTRY_SIZE 0x20u
    #if defined(FAT_DOT_ENTRY_COUNT)
      #undef FAT_DOT_ENTRY_COUNT
    #endif
    #define FAT_DOT_ENTRY_COUNT 0x2u
    #if defined(FAT_PATH_SEPARATOR)
      #undef FAT_PATH_SEPARATOR
    #endif
    #define FAT_PATH_SEPARATOR '/'
    #if defined(FAT_EXTENSION_SEPARATOR)
      #undef FAT_EXTENSION_SEPARATOR
    #endif
    #define FAT_EXTENSION_SEPARATOR '.'
    #if defined(FAT_BOOT_SIG_OFFSET)
      #undef FAT_BOOT_SIG_OFFSET
    #endif
    #define FAT_BOOT_SIG_OFFSET 0x1FEu
    #if defined(FAT_BACKUP_FSINFO_SECTOR)
      #undef FAT_BACKUP_FSINFO_SECTOR
    #endif
    #define FAT_BACKUP_FSINFO_SECTOR 0x7u
    #if defined(FAT_FSINFO_LEAD_SIG)
      #undef FAT_FSINFO_LEAD_SIG
    #endif
    #define FAT_FSINFO_LEAD_SIG 0x41615252u
    #if defined(FAT_FSINFO_STRUCT_SIG)
      #undef FAT_FSINFO_STRUCT_SIG
    #endif
    #define FAT_FSINFO_STRUCT_SIG 0x61417272u
    #if defined(FAT_FSINFO_TRAIL_SIG)
      #undef FAT_FSINFO_TRAIL_SIG
    #endif
    #define FAT_FSINFO_TRAIL_SIG 0xAA550000u
    #if defined(FAT_FSINFO_UNKNOWN)
      #undef FAT_FSINFO_UNKNOWN
    #endif
    #define FAT_FSINFO_UNKNOWN 0xFFFFFFFFu
    #if defined(FAT_FSINFO_STRUCT_SIG_OFFSET)
      #undef FAT_FSINFO_STRUCT_SIG_OFFSET
    #endif
    #define FAT_FSINFO_STRUCT_SIG_OFFSET 0x1E4u
    #if defined(FAT_FSINFO_FREE_COUNT_OFFSET)
      #undef FAT_FSINFO_FREE_COUNT_OFFSET
    #endif
    #define FAT_FSINFO_FREE_COUNT_OFFSET 0x1E8u
    #if defined(FAT_FSINFO_NEXT_FREE_OFFSET)
      #undef FAT_FSINFO_NEXT_FREE_OFFSET
    #endif
    #define FAT_FSINFO_NEXT_FREE_OFFSET 0x1ECu
    #if defined(FAT_FSINFO_TRAIL_SIG_OFFSET)
      #undef FAT_FSINFO_TRAIL_SIG_OFFSET
    #endif
    #define FAT_FSINFO_TRAIL_SIG_OFFSET 0x1FCu
    #if defined(FAT_SECTOR_SIZE_MIN)
      #undef FAT_SECTOR_SIZE_MIN
    #endif
    #define FAT_SECTOR_SIZE_MIN 0x200u
    #if defined(FAT_SECTOR_SIZE_MAX)
      #undef FAT_SECTOR_SIZE_MAX
    #endif
    #define FAT_SECTOR_SIZE_MAX 0x1000u
    #if defined(FAT_83_NAME_MAX_INPUT)
      #undef FAT_83_NAME_MAX_INPUT
    #endif
    #define FAT_83_NAME_MAX_INPUT 0xCu
    #if defined(FAT_FS_MODE_MASK)
      #undef FAT_FS_MODE_MASK
    #endif
    #define FAT_FS_MODE_MASK (FS_MODE_READ | FS_MODE_WRITE | FS_MODE_APPEND | FS_MODE_CREATE)
    #if defined(FAT_FS_MODE_WRITER)
      #undef FAT_FS_MODE_WRITER
    #endif
    #define FAT_FS_MODE_WRITER (FS_MODE_WRITE | FS_MODE_APPEND)
    #if defined(FAT_WORD_SIGN_BIT)
      #undef FAT_WORD_SIGN_BIT
    #endif
    #define FAT_WORD_SIGN_BIT 0x80000000u
    #if defined(FAT_LE16_HIGH_BYTE_OFFSET)
      #undef FAT_LE16_HIGH_BYTE_OFFSET
    #endif
    #define FAT_LE16_HIGH_BYTE_OFFSET 0x1
    #if defined(FAT_SECTORS_PER_CLUSTER_MAX)
      #undef FAT_SECTORS_PER_CLUSTER_MAX
    #endif
    #define FAT_SECTORS_PER_CLUSTER_MAX 0x80u
    #if defined(FAT_CLUSTER_SIZE_MAX)
      #undef FAT_CLUSTER_SIZE_MAX
    #endif
    #define FAT_CLUSTER_SIZE_MAX 0x8000u
    #if defined(FAT_RESERVED_SECTORS_MIN)
      #undef FAT_RESERVED_SECTORS_MIN
    #endif
    #define FAT_RESERVED_SECTORS_MIN (FAT_BACKUP_FSINFO_SECTOR + 0x1u)
    #if defined(FAT_BYTE_MAX)
      #undef FAT_BYTE_MAX
    #endif
    #define FAT_BYTE_MAX 0xFFu
    #if defined(FAT_HALFWORD_MAX)
      #undef FAT_HALFWORD_MAX
    #endif
    #define FAT_HALFWORD_MAX 0xFFFFu
    #if defined(FAT_WORD_MAX)
      #undef FAT_WORD_MAX
    #endif
    #define FAT_WORD_MAX 0xFFFFFFFFu
    #if defined(FAT_KIND_NONE)
      #undef FAT_KIND_NONE
    #endif
    #define FAT_KIND_NONE 0x00u
    #if defined(FAT_KIND_VOLUME)
      #undef FAT_KIND_VOLUME
    #endif
    #define FAT_KIND_VOLUME 0xA7u
    #if defined(FAT_KIND_FILE)
      #undef FAT_KIND_FILE
    #endif
    #define FAT_KIND_FILE 0xA8u
    #if defined(FAT_KIND_DIR)
      #undef FAT_KIND_DIR
    #endif
    #define FAT_KIND_DIR 0xA9u
    #if defined(__FATObjectIsValid__)
      #undef __FATObjectIsValid__
    #endif
    #define __FATObjectIsValid__(obj_, kind_) \
            (__PointerIsNotNull__(obj_) && OK(__KernelObjectCheck__((const volatile Addr_t *) (obj_))) && (OBJECT_VALID == (obj_)->valid) && \
            ((kind_) == (obj_)->kind))
    #ifdef __cplusplus
      extern "C" {
    #endif
    HalfWord_t __ReadLE16__(const Byte_t *data_);
    Word_t __ReadLE32__(const Byte_t *data_);
    void __WriteLE16__(Byte_t *data_, HalfWord_t value_);
    void __WriteLE32__(Byte_t *data_, Word_t value_);
    Return_t __ReadSector__(const Volume_t *vol_, Word_t sector_, Byte_t **data_);
    Return_t __WriteSector__(const Volume_t *vol_, Word_t sector_, const Byte_t *data_);
    Return_t __GetFATEntry__(const Volume_t *vol_, Word_t cluster_, Word_t *nextCluster_);
    Return_t __SetFATEntry__(const Volume_t *vol_, Word_t cluster_, Word_t value_);
    Return_t __FindFreeCluster__(const Volume_t *vol_, Word_t startHint_, Word_t *freeCluster_);
    Return_t __FreeClusters__(const Volume_t *vol_, Word_t startCluster_);
    Word_t __ClusterToSector__(const Volume_t *vol_, Word_t cluster_);
    Base_t __IsDeviceMounted__(const HalfWord_t blockDeviceUID_);
    Return_t __AddMountedDevice__(const HalfWord_t blockDeviceUID_);
    Return_t __RemoveMountedDevice__(const HalfWord_t blockDeviceUID_);
    Base_t __ByteCompare__(const Byte_t *s1_, const Byte_t *s2_, Word_t len_);
    Base_t __FATCharIsIllegal__(const Byte_t c_);
    Return_t __NameToFAT83__(const Byte_t *name_, const Word_t length_, Byte_t *fat83_);
    Return_t __ConvertToFAT83__(const Byte_t *path_, Byte_t *fat83_);
    Base_t __ClusterIsValid__(const Volume_t *vol_, const Word_t cluster_);
    Word_t __EntryCluster__(const FAT32DirEntry_t *entry_);
    void __SetEntryCluster__(FAT32DirEntry_t *entry_, const Word_t cluster_);
    Base_t __EntryIsDirectory__(const FAT32DirEntry_t *entry_);
    Base_t __EntryIsListed__(const FAT32DirEntry_t *entry_);
    Base_t __EntryIsDot__(const FAT32DirEntry_t *entry_);
    void __FillDirEntry__(DirEntry_t *dirEntry_, const FAT32DirEntry_t *fatEntry_);
    Return_t __FindDirEntry__(const Volume_t *vol_, Word_t dirCluster_, const Byte_t *name83_, FAT32DirEntry_t *entry_, Word_t *entryCluster_, Word_t *
      entryOffset_);
    Return_t __ResolvePath__(const Volume_t *vol_, const Byte_t *path_, FATPath_t *result_);
    Return_t __CreateDirEntry__(const Volume_t *vol_, Word_t parentCluster_, const FAT32DirEntry_t *entry_, Word_t *entryCluster_, Word_t *entryOffset_);
    Return_t __ModifyDirEntry__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_, const Base_t delete_, const Word_t firstCluster_,
      const Word_t size_);
    Return_t __UpdateDirEntry__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_, const Word_t firstCluster_, const Word_t size_);
    Return_t __DeleteDirEntry__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_);
    Return_t __InitCluster__(const Volume_t *vol_, const Word_t cluster_, const FAT32DirEntry_t *entry_, const Word_t parentCluster_);
    Return_t __DirIsEmpty__(const Volume_t *vol_, const Word_t dirCluster_, Base_t *empty_);
    Return_t __FATLocate__(const Volume_t *vol_, const Word_t cluster_, Word_t *sector_, Word_t *offset_);
    Return_t __ScanFAT__(const Volume_t *vol_, const Word_t start_, const Word_t span_, const Base_t first_, Word_t *result_);
    Return_t __CountFreeClusters__(const Volume_t *vol_, Word_t *freeClusters_);
    Return_t __AllocateCluster__(const Volume_t *vol_, const Word_t hint_, Word_t *cluster_);
    Return_t __FileClusterAt__(File_t *file_, const Word_t index_, const Base_t extend_);
    Return_t __FileTrimChain__(File_t *file_, const Word_t size_);
    Return_t __FileWriteRange__(File_t *file_, const Word_t start_, const Word_t end_, const Byte_t *data_);
    Return_t __ParseBootSector__(Volume_t *vol_, const Byte_t *sector_);
    Return_t __FormatCheck__(const FATFormat_t *format_);
    Return_t __FormatBootSector__(const FATFormat_t *format_, const Byte_t *volumeLabel_, Byte_t **sector_, Volume_t *vol_);
    Return_t __DeviceHoldsVolume__(const HalfWord_t blockDeviceUID_, const Word_t bytesPerSector_, const Word_t totalSectors_);
    Return_t __FormatVolume__(const FATFormat_t *format_, const Byte_t *volumeLabel_);
    Return_t __FillVolumeInfo__(const Volume_t *vol_, const Word_t freeClusters_, VolumeInfo_t *info_);
    Return_t __VolumeCheck__(const Volume_t *vol_);
    Return_t __FileCheck__(const File_t *file_);
    Return_t __DirCheck__(const Dir_t *dir_);
    void __OpenFileAdd__(File_t *file_);
    void __OpenFileRemove__(const File_t *file_);
    Base_t __OpenFileConflict__(const Volume_t *vol_, const Word_t entryCluster_, const Word_t entryOffset_, const Base_t writer_);
    File_t *__OpenFileOnVolume__(const Volume_t *vol_);
    Return_t __OpenDirAdd__(Dir_t *dir_);
    Return_t __DirRelease__(Dir_t *dir_);
    Return_t __CloseDirsOnVolume__(const Volume_t *vol_);
    #if defined(POSIX_ARCH_OTHER)
      void __FSStateClear__(void);
    #endif
    #ifdef __cplusplus
      }
    #endif
  #endif /* if defined(CONFIG_ENABLE_IO_SUBSYSTEM) */
#endif /* ifndef FAT_H_ */