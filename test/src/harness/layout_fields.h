/*UNCRUSTIFY-OFF*/
/**
 * @file layout_fields.h
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Unit testing sources
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#ifndef LAYOUT_FIELDS_H_
  #define LAYOUT_FIELDS_H_

  /* Every field of every struct that HeliOS.h defines for applications. Applications see these structs through HeliOS.h and the kernel fills them in
   * through src/types.h, so the two definitions must agree field for field. layout_public.c expands this list against HeliOS.h and layout_harness.c
   * against types.h. */
  #define LAYOUT_FIELDS(X) \
          X(TaskNotification_t, valid) \
          X(TaskNotification_t, notificationBytes) \
          X(TaskNotification_t, notificationValue) \
          X(TaskRunTimeStats_t, valid) \
          X(TaskRunTimeStats_t, id) \
          X(TaskRunTimeStats_t, lastRunTime) \
          X(TaskRunTimeStats_t, totalRunTime) \
          X(MemoryRegionStats_t, valid) \
          X(MemoryRegionStats_t, largestFreeEntryInBytes) \
          X(MemoryRegionStats_t, smallestFreeEntryInBytes) \
          X(MemoryRegionStats_t, numberOfFreeBlocks) \
          X(MemoryRegionStats_t, availableSpaceInBytes) \
          X(MemoryRegionStats_t, successfulAllocations) \
          X(MemoryRegionStats_t, successfulFrees) \
          X(MemoryRegionStats_t, minimumEverFreeBytesRemaining) \
          X(TaskInfo_t, valid) \
          X(TaskInfo_t, id) \
          X(TaskInfo_t, name) \
          X(TaskInfo_t, state) \
          X(TaskInfo_t, lastRunTime) \
          X(TaskInfo_t, totalRunTime) \
          X(QueueMessage_t, valid) \
          X(QueueMessage_t, messageBytes) \
          X(QueueMessage_t, messageValue) \
          X(SystemInfo_t, valid) \
          X(SystemInfo_t, productName) \
          X(SystemInfo_t, majorVersion) \
          X(SystemInfo_t, minorVersion) \
          X(SystemInfo_t, patchVersion) \
          X(SystemInfo_t, numberOfTasks) \
          X(SystemInfo_t, littleEndian) \
          X(DirEntry_t, valid) \
          X(DirEntry_t, name) \
          X(DirEntry_t, size) \
          X(DirEntry_t, firstCluster) \
          X(DirEntry_t, isDirectory) \
          X(DirEntry_t, isReadOnly) \
          X(DirEntry_t, isHidden) \
          X(DirEntry_t, isSystem) \
          X(VolumeInfo_t, valid) \
          X(VolumeInfo_t, totalClusters) \
          X(VolumeInfo_t, freeClusters) \
          X(VolumeInfo_t, totalBytes) \
          X(VolumeInfo_t, freeBytes) \
          X(VolumeInfo_t, bytesPerSector) \
          X(VolumeInfo_t, sectorsPerCluster) \
          X(VolumeInfo_t, bytesPerCluster)

  #define LAYOUT_STRUCTS(X) \
          X(TaskNotification_t) \
          X(TaskRunTimeStats_t) \
          X(MemoryRegionStats_t) \
          X(TaskInfo_t) \
          X(QueueMessage_t) \
          X(SystemInfo_t) \
          X(DirEntry_t) \
          X(VolumeInfo_t)

  /* Two numbers per field (its offset and its size), and one per struct (its size). */
  #define LAYOUT_FIELD_ENTRY(type_, field_) (unsigned long) offsetof(type_, field_), (unsigned long) sizeof(((type_ *) 0)->field_),
  #define LAYOUT_STRUCT_ENTRY(type_) (unsigned long) sizeof(type_),
  #define LAYOUT_FIELD_NAME(type_, field_) #type_ "." #field_,
  #define LAYOUT_STRUCT_NAME(type_) #type_,

  #ifdef __cplusplus
    extern "C" {
  #endif /* ifdef __cplusplus */
  extern const unsigned long layoutPublicFields[];
  extern const unsigned long layoutPublicStructs[];

  #ifdef __cplusplus
    }
  #endif /* ifdef __cplusplus */
#endif /* ifndef LAYOUT_FIELDS_H_ */
