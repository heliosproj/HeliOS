/*UNCRUSTIFY-OFF*/
/**
 * @file fs_contract_harness.c
 * @author Manny Peterson <manny@heliosproj.org>
 * @brief Contract tests for the FAT32 filesystem syscalls
 * @details
 * Every expected result in this file comes from the syscall documentation in
 * src/HeliOS.h, from src/config.h and README.md, or from the Microsoft FAT32
 * file system specification that xFSFormat() claims compatibility with. None
 * of them were copied from what the kernel happens to do, so a failing test
 * here means the kernel breaks a documented promise.
 *
 * The harness checks the volume with its own reader: raw sectors come from
 * the public device API (xDeviceConfigDevice() and xDeviceRead()), not from
 * the kernel's FAT code, and ct_fsck() walks the directory tree and the FAT
 * the way a FAT32 checker would.
 *
 * @copyright
 * HeliOS Embedded Operating System Copyright (C) 2020-2026 Manny Peterson <manny@heliosproj.org>
 *
 *  SPDX-License-Identifier: GPL-2.0-or-later
 *
 *
 */
/*UNCRUSTIFY-ON*/
#include "fs_contract_harness.h"
#include "../../src/fs.h"
#include "block_driver.h"


/* Devices, as in the README "Using the Filesystem" example */
#define CT_RAMDISK_UID 0x0100u
#define CT_BLOCKDEV_UID CONFIG_FS_BLOCK_DEVICE_UID
#define CT_DEVICE_BLOCKS (CONFIG_RAMDISK_SIZE_BYTES / CONFIG_DEFAULT_SECTOR_SIZE)


/* Volume geometry that xFSFormat() lays out from config.h */
#define CT_SECTOR_BYTES CONFIG_FS_FORMAT_BYTES_PER_SECTOR
#define CT_SPC CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER
#define CT_CLUSTER_BYTES (CONFIG_FS_FORMAT_BYTES_PER_SECTOR * CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER)
#define CT_FAT_START CONFIG_FS_FORMAT_RESERVED_SECTORS
#define CT_FAT_SECTORS CONFIG_FS_FORMAT_SECTORS_PER_FAT
#define CT_DATA_START (CONFIG_FS_FORMAT_RESERVED_SECTORS + (CONFIG_FS_FORMAT_NUM_FATS * CONFIG_FS_FORMAT_SECTORS_PER_FAT))
#define CT_ROOT CONFIG_FS_FORMAT_ROOT_CLUSTER


/* FAT32 specification: CountofClusters = (TotSec - first data sector) /
 * SecPerClus, and valid data clusters are numbered 2..CountofClusters+1 */
#define CT_DATA_CLUSTERS ((CONFIG_FAT_DEFAULT_TOTAL_SECTORS - CT_DATA_START) / CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER)
#define CT_LAST_CLUSTER (CT_DATA_CLUSTERS + 1u)
#define CT_FREE_AFTER_FORMAT (CT_DATA_CLUSTERS - 1u) /* root uses one */
#define CT_FAT_ENTRIES ((CONFIG_FS_FORMAT_SECTORS_PER_FAT * CONFIG_FS_FORMAT_BYTES_PER_SECTOR) / 4u)
#define CT_EOC_MIN 0x0FFFFFF8u
#define CT_BAD_CLUSTER 0x0FFFFFF7u
#define CT_ENTRY_MASK 0x0FFFFFFFu
#define CT_DIR_ENTRY 32u


/* Boot sector offsets from the FAT32 specification */
#define CT_BS_JMP 0u
#define CT_BS_BYTES_PER_SEC 11u
#define CT_BS_SEC_PER_CLUS 13u
#define CT_BS_RSVD 14u
#define CT_BS_NUM_FATS 16u
#define CT_BS_ROOT_ENT_CNT 17u
#define CT_BS_TOT_SEC16 19u
#define CT_BS_MEDIA 21u
#define CT_BS_FAT_SZ16 22u
#define CT_BS_TOT_SEC32 32u
#define CT_BS_FAT_SZ32 36u
#define CT_BS_FS_VER 42u
#define CT_BS_ROOT_CLUS 44u
#define CT_BS_FS_INFO 48u
#define CT_BS_BK_BOOT 50u
#define CT_BS_BOOT_SIG 66u
#define CT_BS_VOL_LAB 71u
#define CT_BS_FS_TYPE 82u
#define CT_BS_SIG 510u


/* Harness limits and sentinels */
#define CT_LABEL "CONTRACT   "
#define CT_NONE 0xFFFFFFFFu
#define CT_BIG (10u * CT_CLUSTER_BYTES)
#define CT_LIST_CAP 400u
#define CT_MAX_DIRS 64u
#define CT_CHUNK 3001u /* coprime with the cluster size: chunk ends never meet a cluster boundary */
#define CT_PATH(p_) ((const Byte_t *) (p_))
#define CT_CLUSTERS(n_) (((n_) + CT_CLUSTER_BYTES - 1u) / CT_CLUSTER_BYTES)


/* ct_ls() results */
#define CT_LS_FAILED 0
#define CT_LS_ENDED 1
#define CT_LS_CAPPED 2


/* ct_fsck() results */
#define CT_FSCK_OK 0
#define CT_FSCK_IO 1
#define CT_FSCK_FAT_COPY 2
#define CT_FSCK_RANGE 3
#define CT_FSCK_CROSS 4
#define CT_FSCK_LENGTH 5
#define CT_FSCK_CHAIN 6
#define CT_FSCK_LOST 7
#define CT_FSCK_BEYOND 8
#define CT_FSCK_DOT 9
#define CT_FSCK_DOTDOT 10
#define CT_FSCK_EMPTY_CLUSTER 11
#define CT_FSCK_DIR_SIZE 12
#define CT_FSCK_NAME 13
#define CT_FSCK_DEPTH 14
#define CT_FSCK_DUPLICATE 15
#define CT_FSCK_RESERVED 16


typedef struct CtSnap_s {
  Word_t hash;
  Word_t heap;
  Word_t kernel;
} CtSnap_t;
typedef struct CtEntry_s {
  char name[16];
  Base_t isDir;
  Word_t size;
} CtEntry_t;


/* Driver registration functions and the suite's state reset (test.c) */
extern Return_t RAMDISK0_self_register(void);
extern Return_t BLOCKDEV_self_register(void);
extern void reset(void);


static Byte_t ct_sector[CT_SECTOR_BYTES];
static Byte_t ct_sector2[CT_SECTOR_BYTES];
static Byte_t ct_a[CT_BIG];
static Byte_t ct_b[CT_BIG];
static Word_t ct_fat[CT_FAT_ENTRIES];
static Byte_t ct_mark[CT_FAT_ENTRIES];
static Word_t ct_dir_cluster[CT_MAX_DIRS];
static Word_t ct_dir_parent[CT_MAX_DIRS];
static Byte_t ct_names[CT_LIST_CAP][11];
static CtEntry_t ct_ls_entries[CT_LIST_CAP];
static Word_t ct_ls_count = 0u;
static char ct_path[640];


/* ============================================================================
 * HELPERS
 * ============================================================================
 */
static Word_t ct_le16(const Byte_t *p_) {
  return((Word_t) p_[0] | ((Word_t) p_[1] << 8));
}


static Word_t ct_le32(const Byte_t *p_) {
  return((Word_t) p_[0] | ((Word_t) p_[1] << 8) | ((Word_t) p_[2] << 16) | ((Word_t) p_[3] << 24));
}


static void ct_put16(Byte_t *p_, Word_t v_) {
  p_[0] = (Byte_t) (v_ & 0xFFu);
  p_[1] = (Byte_t) ((v_ >> 8) & 0xFFu);
}


static void ct_put32(Byte_t *p_, Word_t v_) {
  ct_put16(p_, v_ & 0xFFFFu);
  ct_put16(p_ + 2, (v_ >> 16) & 0xFFFFu);
}


/* Pseudo-random bytes that do not repeat every 256 or every cluster, so a
 * byte that lands at the wrong offset is always noticed */
static void ct_fill(Byte_t *buf_, Word_t len_, Word_t seed_) {
  Word_t x = (seed_ * 2654435761u) + 1u;
  Word_t i = 0u;


  for(i = 0u; i < len_; i++) {
    x = (x * 1103515245u) + 12345u;
    buf_[i] = (Byte_t) (x >> 16);
  }
}


/* Points BLOCKDEV at the RAM disk with a block size and a block count */
static Base_t ct_config(Word_t blockSize_, Word_t blocks_) {
  BlockDeviceConfig_t *cfg = null;
  Size_t size = sizeof(BlockDeviceConfig_t);
  Base_t ok = false;


  if(OK(xMemAlloc((volatile Addr_t **) &cfg, sizeof(BlockDeviceConfig_t)))) {
    cfg->command = BLOCK_CMD_CONFIG;
    cfg->ioDriverUID = CT_RAMDISK_UID;
    cfg->protocol = BLOCK_PROTOCOL_RAW;
    cfg->blockSize = (HalfWord_t) blockSize_;
    cfg->totalBlocks = blocks_;

    if(OK(xDeviceConfigDevice(CT_BLOCKDEV_UID, &size, (Addr_t *) cfg))) {
      ok = true;
    }

    (void) xMemFree((Addr_t *) cfg);
  }

  return(ok);
}


static Base_t ct_devices(void) {
  return(OK(xDeviceRegisterDevice(RAMDISK0_self_register)) && OK(xDeviceInitDevice(CT_RAMDISK_UID)) && OK(xDeviceRegisterDevice(BLOCKDEV_self_register)) &&
    OK(xDeviceInitDevice(CT_BLOCKDEV_UID)) && ct_config(CONFIG_DEFAULT_SECTOR_SIZE, CT_DEVICE_BLOCKS));
}


/* Clean kernel, registered devices, freshly formatted but unmounted volume */
static Base_t ct_fresh_unmounted(void) {
  reset();

  return(ct_devices() && OK(xFSFormat(CT_PATH(CT_LABEL))));
}


/* Clean kernel and a freshly formatted, mounted volume */
static Base_t ct_fresh(Volume_t **vol_) {
  *vol_ = null;

  return(ct_fresh_unmounted() && OK(xFSMount(vol_)) && (null != *vol_));
}


/* Raw sector I/O through the public device API, bypassing fat.c */
static Base_t ct_address(Word_t sector_) {
  BlockDeviceCommand_t cmd;
  Size_t size = sizeof(BlockDeviceCommand_t);


  memset(&cmd, 0, sizeof(cmd));
  cmd.command = BLOCK_CMD_SET_ADDRESS;
  cmd.blockNumber = sector_;
  cmd.blockCount = 0x1u;
  cmd.transferMode = BLOCK_IO_MODE_BLOCKING;

  return(OK(xDeviceConfigDevice(CT_BLOCKDEV_UID, &size, (Addr_t *) &cmd)));
}


static Base_t ct_raw_read(Word_t sector_, Byte_t *out_) {
  Size_t size = CT_SECTOR_BYTES;
  Byte_t *data = null;
  Base_t ok = false;


  if(ct_address(sector_) && OK(xDeviceRead(CT_BLOCKDEV_UID, &size, (Addr_t **) &data)) && (null != data)) {
    if(CT_SECTOR_BYTES == size) {
      memcpy(out_, data, CT_SECTOR_BYTES);
      ok = true;
    }

    (void) xMemFree((Addr_t *) data);
  }

  return(ok);
}


static Base_t ct_raw_write(Word_t sector_, const Byte_t *in_) {
  Size_t size = CT_SECTOR_BYTES;


  return(ct_address(sector_) && OK(xDeviceWrite(CT_BLOCKDEV_UID, &size, (Addr_t *) in_)));
}


/* Read-modify-write of bytes inside one sector */
static Base_t ct_patch(Word_t sector_, Word_t offset_, const Byte_t *bytes_, Word_t len_) {
  if(ct_raw_read(sector_, ct_sector)) {
    memcpy(&ct_sector[offset_], bytes_, len_);

    return(ct_raw_write(sector_, ct_sector));
  }

  return(false);
}


static Base_t ct_patch16(Word_t sector_, Word_t offset_, Word_t value_) {
  Byte_t b[2];


  ct_put16(b, value_);

  return(ct_patch(sector_, offset_, b, 2u));
}


static Base_t ct_patch32(Word_t sector_, Word_t offset_, Word_t value_) {
  Byte_t b[4];


  ct_put32(b, value_);

  return(ct_patch(sector_, offset_, b, 4u));
}


/* FNV-1a over every sector of the device: any byte a call changes shows up */
static Word_t ct_disk_hash(void) {
  Word_t h = 2166136261u;
  Word_t s = 0u;
  Word_t i = 0u;


  for(s = 0u; s < CT_DEVICE_BLOCKS; s++) {
    if(!ct_raw_read(s, ct_sector2)) {
      return(0u);
    }

    for(i = 0u; i < CT_SECTOR_BYTES; i++) {
      h ^= ct_sector2[i];
      h *= 16777619u;
    }
  }

  return(h);
}


static Word_t ct_heap_free(void) {
  MemoryRegionStats_t *stats = null;
  Word_t v = 0u;


  if(OK(xMemGetHeapStats(&stats)) && (null != stats)) {
    v = stats->availableSpaceInBytes;
    (void) xMemFree((Addr_t *) stats);
  }

  return(v);
}


static Word_t ct_kernel_free(void) {
  MemoryRegionStats_t *stats = null;
  Word_t v = 0u;


  if(OK(xMemGetKernelStats(&stats)) && (null != stats)) {
    v = stats->availableSpaceInBytes;
    (void) xMemFree((Addr_t *) stats);
  }

  return(v);
}


/* Disk contents plus heap and kernel free space: a rejected call must leave
 * all three exactly as they were */
static void ct_snap(CtSnap_t *s_) {
  s_->hash = ct_disk_hash();
  s_->heap = ct_heap_free();
  s_->kernel = ct_kernel_free();
}


#define ct_assert_unchanged(before_) \
        do { \
          CtSnap_t after_; \
          ct_snap(&after_); \
          unit_assert_equal(after_.hash, (before_).hash); \
          unit_assert_equal(after_.heap, (before_).heap); \
          unit_assert_equal(after_.kernel, (before_).kernel); \
        } while(0)


/* Create a new file holding len_ bytes (one write call) */
static Base_t ct_put(Volume_t *vol_, const char *path_, const Byte_t *data_, Word_t len_) {
  File_t *f = null;
  Base_t ok = false;


  if(OK(xFileOpen(&f, vol_, CT_PATH(path_), FS_MODE_CREATE | FS_MODE_WRITE)) && (null != f)) {
    ok = true;

    if((0u < len_) && ERROR(xFileWrite(f, len_, data_))) {
      ok = false;
    }

    if(ERROR(xFileClose(f))) {
      ok = false;
    }
  }

  return(ok);
}


/* Open read-only and compare size and every byte. Large files are read in
 * CT_CHUNK pieces, whose ends never fall on a cluster boundary. */
static Base_t ct_check(Volume_t *vol_, const char *path_, const Byte_t *expect_, Word_t len_) {
  File_t *f = null;
  Byte_t *d = null;
  Word_t size = CT_NONE;
  Word_t done = 0u;
  Word_t n = 0u;
  Word_t pos = 0u;
  Base_t ok = false;


  if(OK(xFileOpen(&f, vol_, CT_PATH(path_), FS_MODE_READ)) && (null != f)) {
    if(OK(xFileGetSize(f, &size)) && (size == len_)) {
      ok = true;

      while(ok && (done < len_)) {
        n = len_ - done;

        if(n > CT_CHUNK) {
          n = CT_CHUNK;
        }

        d = null;

        if(OK(xFileRead(f, n, &d)) && (null != d) && OK(xFileTell(f, &pos)) && (pos == (done + n))) {
          ok = (0 == memcmp(d, expect_ + done, n));
        } else {
          ok = false;
        }

        if(null != d) {
          (void) xMemFree((Addr_t *) d);
        }

        done += n;
      }
    }

    (void) xFileClose(f);
  }

  return(ok);
}


/* Size from the directory entry (xFileGetInfo), CT_NONE if not found */
static Word_t ct_info_size(Volume_t *vol_, const char *path_) {
  DirEntry_t *e = null;
  Word_t v = CT_NONE;


  if(OK(xFileGetInfo(vol_, CT_PATH(path_), &e)) && (null != e)) {
    v = e->size;
    (void) xMemFree((Addr_t *) e);
  }

  return(v);
}


/* 1 directory, 0 file, -1 not found */
static int ct_info_isdir(Volume_t *vol_, const char *path_) {
  DirEntry_t *e = null;
  int v = -1;


  if(OK(xFileGetInfo(vol_, CT_PATH(path_), &e)) && (null != e)) {
    v = e->isDirectory ? 1 : 0;
    (void) xMemFree((Addr_t *) e);
  }

  return(v);
}


static Base_t ct_exists(Volume_t *vol_, const char *path_) {
  Base_t exists = false;


  if(ERROR(xFileExists(vol_, CT_PATH(path_), &exists))) {
    return(false);
  }

  return(exists ? true : false);
}


static Word_t ct_free(Volume_t *vol_) {
  VolumeInfo_t *info = null;
  Word_t v = CT_NONE;


  if(OK(xFSGetVolumeInfo(vol_, &info)) && (null != info)) {
    v = info->freeClusters;
    (void) xMemFree((Addr_t *) info);
  }

  return(v);
}


static Base_t ct_ieq(const char *a_, const char *b_) {
  char x = 0;
  char y = 0;


  while(('\0' != *a_) && ('\0' != *b_)) {
    x = *a_;
    y = *b_;

    if((x >= 'a') && (x <= 'z')) {
      x = (char) (x - 'a' + 'A');
    }

    if((y >= 'a') && (y <= 'z')) {
      y = (char) (y - 'a' + 'A');
    }

    if(x != y) {
      return(false);
    }

    a_++;
    b_++;
  }

  return(*a_ == *b_);
}


/* List a directory into ct_ls_entries, reading at most CT_LIST_CAP entries
 * so a directory that never ends cannot hang the suite */
static int ct_ls(Volume_t *vol_, const char *path_) {
  Dir_t *dir = null;
  DirEntry_t *e = null;
  Word_t i = 0u;
  int result = CT_LS_FAILED;


  ct_ls_count = 0u;

  if(OK(xDirOpen(&dir, vol_, CT_PATH(path_))) && (null != dir)) {
    result = CT_LS_CAPPED;

    while(ct_ls_count < CT_LIST_CAP) {
      e = null;

      if(ERROR(xDirRead(dir, &e)) || (null == e)) {
        result = CT_LS_ENDED;
        break;
      }

      for(i = 0u; (i < 15u) && ('\0' != e->name[i]); i++) {
        ct_ls_entries[ct_ls_count].name[i] = (char) e->name[i];
      }

      ct_ls_entries[ct_ls_count].name[i] = '\0';
      ct_ls_entries[ct_ls_count].isDir = e->isDirectory ? true : false;
      ct_ls_entries[ct_ls_count].size = e->size;
      ct_ls_count++;
      (void) xMemFree((Addr_t *) e);
    }

    (void) xDirClose(dir);
  }

  return(result);
}


/* How many listed entries carry this name (case-insensitive: 8.3 names are
 * stored in upper case) */
static Word_t ct_ls_has(const char *name_) {
  Word_t i = 0u;
  Word_t n = 0u;


  for(i = 0u; i < ct_ls_count; i++) {
    if(ct_ieq(ct_ls_entries[i].name, name_)) {
      n++;
    }
  }

  return(n);
}


/* Listed entries other than "." and ".." */
static Word_t ct_ls_real(void) {
  return(ct_ls_count - ct_ls_has(".") - ct_ls_has(".."));
}


/* Entries whose name is empty or starts with a space: never valid in FAT */
static Word_t ct_ls_blank(void) {
  Word_t i = 0u;
  Word_t n = 0u;


  for(i = 0u; i < ct_ls_count; i++) {
    if(('\0' == ct_ls_entries[i].name[0]) || (' ' == ct_ls_entries[i].name[0]) || ('.' == ct_ls_entries[i].name[0] && '\0' != ct_ls_entries[i].name[1] &&
      '.' != ct_ls_entries[i].name[1])) {
      n++;
    }
  }

  return(n);
}


/* ============================================================================
 * INDEPENDENT FAT32 CHECKER
 * ============================================================================
 */
static Base_t ct_load_fat(void) {
  Word_t s = 0u;
  Word_t i = 0u;


  for(s = 0u; s < CT_FAT_SECTORS; s++) {
    if(!ct_raw_read(CT_FAT_START + s, ct_sector)) {
      return(false);
    }

    for(i = 0u; i < (CT_SECTOR_BYTES / 4u); i++) {
      ct_fat[(s * (CT_SECTOR_BYTES / 4u)) + i] = ct_le32(&ct_sector[i * 4u]) & CT_ENTRY_MASK;
    }
  }

  return(true);
}


/* Free data clusters according to the on-disk FAT */
static Word_t ct_fat_free(void) {
  Word_t c = 0u;
  Word_t n = 0u;


  if(!ct_load_fat()) {
    return(CT_NONE);
  }

  for(c = 2u; c <= CT_LAST_CLUSTER; c++) {
    if(0u == ct_fat[c]) {
      n++;
    }
  }

  return(n);
}


/* Allocated FAT entries for clusters that do not exist on the volume */
static Word_t ct_fat_beyond(void) {
  Word_t c = 0u;
  Word_t n = 0u;


  if(!ct_load_fat()) {
    return(CT_NONE);
  }

  for(c = CT_LAST_CLUSTER + 1u; c < CT_FAT_ENTRIES; c++) {
    if(0u != ct_fat[c]) {
      n++;
    }
  }

  return(n);
}


static int ct_chain(Word_t first_, Word_t *count_) {
  Word_t c = first_;
  Word_t n = 0u;


  for(;;) {
    if((c < 2u) || (c > CT_LAST_CLUSTER)) {
      return(CT_FSCK_RANGE);
    }

    if(0u != ct_mark[c]) {
      return(CT_FSCK_CROSS);
    }

    ct_mark[c] = 1u;
    n++;

    if(ct_fat[c] >= CT_EOC_MIN) {
      break;
    }

    if((ct_fat[c] < 2u) || (CT_BAD_CLUSTER == ct_fat[c])) {
      return(CT_FSCK_CHAIN);
    }

    c = ct_fat[c];
  }

  *count_ = n;

  return(CT_FSCK_OK);
}


static Base_t ct_name_ok(const Byte_t *n_) {
  static const char illegal[] = "\"*+,./:;<=>?[\\]|";
  Word_t i = 0u;
  Byte_t c = 0u;


  if(' ' == n_[0]) {
    return(false);
  }

  for(i = 0u; i < 11u; i++) {
    c = n_[i];

    if((c < 0x20u) && !((0u == i) && (0x05u == c))) {
      return(false);
    }

    if(((c >= 'a') && (c <= 'z')) || ((c >= 0x20u) && (null != strchr(illegal, (int) c)))) {
      return(false);
    }
  }

  return(true);
}


/* Walks the FAT and every directory from the root. Returns CT_FSCK_OK or the
 * first problem found: chains that are too long or too short for the file
 * size, cross-linked or lost clusters, clusters outside the volume, FAT copies
 * that differ, bad "." and ".." entries, invalid or duplicate names. */
static int ct_fsck(void) {
  Word_t sp = 0u;
  Word_t f = 0u;
  Word_t s = 0u;
  Word_t i = 0u;
  Word_t n = 0u;
  Word_t c = 0u;
  Word_t dir = 0u;
  Word_t parent = 0u;
  Word_t names = 0u;
  Word_t cnt = 0u;
  Word_t media = 0u;
  Base_t done = false;
  int rc = CT_FSCK_OK;


  if(!ct_raw_read(0u, ct_sector)) {
    return(CT_FSCK_IO);
  }

  media = ct_sector[CT_BS_MEDIA];

  if(!ct_load_fat()) {
    return(CT_FSCK_IO);
  }

  if(ct_fat[0] != (0x0FFFFF00u | media)) {
    return(CT_FSCK_RESERVED);
  }

  for(f = 1u; f < CONFIG_FS_FORMAT_NUM_FATS; f++) {
    for(s = 0u; s < CT_FAT_SECTORS; s++) {
      if(!ct_raw_read(CT_FAT_START + s, ct_sector) || !ct_raw_read(CT_FAT_START + (f * CT_FAT_SECTORS) + s, ct_sector2)) {
        return(CT_FSCK_IO);
      }

      if(0 != memcmp(ct_sector, ct_sector2, CT_SECTOR_BYTES)) {
        return(CT_FSCK_FAT_COPY);
      }
    }
  }

  memset(ct_mark, 0, sizeof(ct_mark));
  ct_dir_cluster[0] = CT_ROOT;
  ct_dir_parent[0] = 0u;
  sp = 1u;

  while(0u < sp) {
    sp--;
    dir = ct_dir_cluster[sp];
    parent = ct_dir_parent[sp];
    rc = ct_chain(dir, &cnt);

    if(CT_FSCK_OK != rc) {
      return(rc);
    }

    names = 0u;
    done = false;
    c = dir;

    while(!done) {
      for(s = 0u; (s < CT_SPC) && !done; s++) {
        if(!ct_raw_read(CT_DATA_START + ((c - 2u) * CT_SPC) + s, ct_sector)) {
          return(CT_FSCK_IO);
        }

        for(i = 0u; (i < CT_SECTOR_BYTES) && !done; i += CT_DIR_ENTRY) {
          const Byte_t *e = &ct_sector[i];
          Byte_t attr = e[11];
          Word_t ecl = (ct_le16(&e[20]) << 16) | ct_le16(&e[26]);
          Word_t esz = ct_le32(&e[28]);


          if(0x00u == e[0]) {
            done = true;
          } else if((0xE5u == e[0]) || (0x0Fu == (attr & 0x0Fu)) || (0u != (attr & 0x08u))) {
            /* deleted, long-name or volume-label entry */
          } else if(0 == memcmp(e, ".          ", 11)) {
            if((CT_ROOT == dir) || (ecl != dir)) {
              return(CT_FSCK_DOT);
            }
          } else if(0 == memcmp(e, "..         ", 11)) {
            /* FAT32 wants 0 for a parent that is the root; the root cluster
             * number is tolerated here and checked by its own test */
            if((CT_ROOT == dir) || ((CT_ROOT == parent) && (0u != ecl) && (CT_ROOT != ecl)) || ((CT_ROOT != parent) && (ecl != parent))) {
              return(CT_FSCK_DOTDOT);
            }
          } else {
            if(!ct_name_ok(e)) {
              return(CT_FSCK_NAME);
            }

            for(n = 0u; n < names; n++) {
              if(0 == memcmp(ct_names[n], e, 11)) {
                return(CT_FSCK_DUPLICATE);
              }
            }

            if(names < CT_LIST_CAP) {
              memcpy(ct_names[names], e, 11);
              names++;
            }

            if(0u != (attr & 0x10u)) {
              if(0u != esz) {
                return(CT_FSCK_DIR_SIZE);
              }

              if(sp >= CT_MAX_DIRS) {
                return(CT_FSCK_DEPTH);
              }

              ct_dir_cluster[sp] = ecl;
              ct_dir_parent[sp] = dir;
              sp++;
            } else if(0u == esz) {
              if(0u != ecl) {
                return(CT_FSCK_EMPTY_CLUSTER);
              }
            } else {
              rc = ct_chain(ecl, &cnt);

              if(CT_FSCK_OK != rc) {
                return(rc);
              }

              if(cnt != CT_CLUSTERS(esz)) {
                return(CT_FSCK_LENGTH);
              }
            }
          }
        }
      }

      if(!done) {
        if(ct_fat[c] >= CT_EOC_MIN) {
          done = true;
        } else {
          c = ct_fat[c];
        }
      }
    }
  }

  for(c = 2u; c < CT_FAT_ENTRIES; c++) {
    if(0u != ct_fat[c]) {
      if(c > CT_LAST_CLUSTER) {
        return(CT_FSCK_BEYOND);
      }

      if(0u == ct_mark[c]) {
        return(CT_FSCK_LOST);
      }
    }
  }

  return(CT_FSCK_OK);
}


/* "/dl000001/dl000002/..." followed by a short file name, exactly len_ bytes
 * long. dirs_ receives the number of directory components. */
static void ct_long_path(Word_t len_, Word_t *dirs_) {
  Word_t k = (len_ - 2u) / 9u;
  Word_t fl = len_ - 1u - (9u * k);
  Word_t i = 0u;
  char *p = ct_path;


  for(i = 1u; i <= k; i++) {
    sprintf(p, "/dl%06lu", (unsigned long) i);
    p += 9;
  }

  *p++ = '/';

  /* the file part is 1..9 bytes; nine is written "fffff.fff" to stay 8.3 */
  for(i = 0u; i < fl; i++) {
    *p++ = ((9u == fl) && (5u == i)) ? '.' : 'f';
  }

  *p = '\0';
  *dirs_ = k;
}


/* ============================================================================
 * RAW DIRECTORY BUILDER
 *
 * Builds directories and entries straight on the disk, so the path tests do
 * not depend on xDirMake() and the listing tests can hold entries the kernel
 * never writes (long-name and volume-label entries).
 * ============================================================================
 */
static Word_t ct_cluster_sector(Word_t cluster_) {
  return(CT_DATA_START + ((cluster_ - 2u) * CT_SPC));
}


static Base_t ct_raw_set_fat(Word_t cluster_, Word_t value_) {
  Word_t f = 0u;
  Word_t sector = CT_FAT_START + ((cluster_ * 4u) / CT_SECTOR_BYTES);
  Word_t offset = (cluster_ * 4u) % CT_SECTOR_BYTES;


  for(f = 0u; f < CONFIG_FS_FORMAT_NUM_FATS; f++) {
    if(!ct_raw_read(sector + (f * CT_FAT_SECTORS), ct_sector2)) {
      return(false);
    }

    ct_put32(&ct_sector2[offset], value_);

    if(!ct_raw_write(sector + (f * CT_FAT_SECTORS), ct_sector2)) {
      return(false);
    }
  }

  return(true);
}


static void ct_make_entry(Byte_t *e_, const char *name83_, Byte_t attr_, Word_t cluster_, Word_t size_) {
  memset(e_, 0, CT_DIR_ENTRY);
  memcpy(e_, name83_, 11);
  e_[11] = attr_;
  ct_put16(&e_[20], (cluster_ >> 16) & 0xFFFFu);
  ct_put16(&e_[26], cluster_ & 0xFFFFu);
  ct_put32(&e_[28], size_);
}


/* Put a 32-byte entry in the first free slot of a one-cluster directory */
static Base_t ct_raw_add_entry(Word_t dir_, const Byte_t *entry_) {
  Word_t s = 0u;
  Word_t i = 0u;


  for(s = 0u; s < CT_SPC; s++) {
    if(!ct_raw_read(ct_cluster_sector(dir_) + s, ct_sector2)) {
      return(false);
    }

    for(i = 0u; i < CT_SECTOR_BYTES; i += CT_DIR_ENTRY) {
      if((0x00u == ct_sector2[i]) || (0xE5u == ct_sector2[i])) {
        memcpy(&ct_sector2[i], entry_, CT_DIR_ENTRY);

        return(ct_raw_write(ct_cluster_sector(dir_) + s, ct_sector2));
      }
    }
  }

  return(false);
}


/* A FAT32 directory made by hand: one cluster, "." and "..", an entry in
 * the parent. Returns its cluster, 0 on failure. */
static Word_t ct_raw_mkdir(Word_t parent_, const char *name83_) {
  Byte_t e[CT_DIR_ENTRY];
  Word_t c = 0u;
  Word_t s = 0u;


  if(!ct_load_fat()) {
    return(0u);
  }

  for(c = 3u; (c <= CT_LAST_CLUSTER) && (0u != ct_fat[c]); c++) {
    /* first free cluster */
  }

  if((c > CT_LAST_CLUSTER) || !ct_raw_set_fat(c, CT_ENTRY_MASK)) {
    return(0u);
  }

  memset(ct_sector2, 0, CT_SECTOR_BYTES);

  for(s = 1u; s < CT_SPC; s++) {
    if(!ct_raw_write(ct_cluster_sector(c) + s, ct_sector2)) {
      return(0u);
    }
  }

  ct_make_entry(ct_sector2, ".          ", 0x10u, c, 0u);
  ct_make_entry(ct_sector2 + CT_DIR_ENTRY, "..         ", 0x10u, (CT_ROOT == parent_) ? 0u : parent_, 0u);

  if(!ct_raw_write(ct_cluster_sector(c), ct_sector2)) {
    return(0u);
  }

  ct_make_entry(e, name83_, 0x10u, c, 0u);

  return(ct_raw_add_entry(parent_, e) ? c : 0u);
}


/* "/dl000001/dl000002/..." depth_ levels deep, matching ct_long_path() */
static Word_t ct_raw_deep(Word_t depth_) {
  char n[16];
  Word_t i = 0u;
  Word_t parent = CT_ROOT;


  for(i = 1u; (i <= depth_) && (0u != parent); i++) {
    sprintf(n, "DL%06lu   ", (unsigned long) i);
    parent = ct_raw_mkdir(parent, n);
  }

  return(parent);
}


/* Look an 8.3 name up in a directory's cluster chain on the disk */
static Base_t ct_raw_find(Word_t dir_, const char *name83_, Word_t *cluster_, Word_t *size_) {
  Word_t c = dir_;
  Word_t s = 0u;
  Word_t i = 0u;
  Word_t hops = 0u;


  if(!ct_load_fat()) {
    return(false);
  }

  while((c >= 2u) && (c <= CT_LAST_CLUSTER) && (hops < CT_DATA_CLUSTERS)) {
    for(s = 0u; s < CT_SPC; s++) {
      if(!ct_raw_read(ct_cluster_sector(c) + s, ct_sector2)) {
        return(false);
      }

      for(i = 0u; i < CT_SECTOR_BYTES; i += CT_DIR_ENTRY) {
        if(0x00u == ct_sector2[i]) {
          return(false);
        }

        if((0xE5u != ct_sector2[i]) && (0x0Fu != (ct_sector2[i + 11u] & 0x0Fu)) && (0 == memcmp(&ct_sector2[i], name83_, 11))) {
          if(null != cluster_) {
            *cluster_ = (ct_le16(&ct_sector2[i + 20u]) << 16) | ct_le16(&ct_sector2[i + 26u]);
          }

          if(null != size_) {
            *size_ = ct_le32(&ct_sector2[i + 28u]);
          }

          return(true);
        }
      }
    }

    if(ct_fat[c] >= CT_EOC_MIN) {
      break;
    }

    c = ct_fat[c];
    hops++;
  }

  return(false);
}


/* Open with CREATE|WRITE and, if that works, write one byte and close */
static Return_t ct_try_create(Volume_t *vol_, const char *path_) {
  File_t *f = null;
  Return_t r = xFileOpen(&f, vol_, CT_PATH(path_), FS_MODE_CREATE | FS_MODE_WRITE);


  if(OK(r) && (null != f)) {
    (void) xFileWrite(f, 1u, CT_PATH("x"));
    (void) xFileClose(f);
  }

  return(r);
}


/* Write len_ bytes in chunk_-sized writes through one handle */
static Base_t ct_put_chunks(Volume_t *vol_, const char *path_, const Byte_t *data_, Word_t len_, Word_t chunk_) {
  File_t *f = null;
  Word_t done = 0u;
  Word_t n = 0u;
  Base_t ok = false;


  if(OK(xFileOpen(&f, vol_, CT_PATH(path_), FS_MODE_CREATE | FS_MODE_WRITE)) && (null != f)) {
    ok = true;

    while(ok && (done < len_)) {
      n = ((len_ - done) > chunk_) ? chunk_ : (len_ - done);
      ok = OK(xFileWrite(f, n, data_ + done));
      done += n;
    }

    if(ERROR(xFileClose(f))) {
      ok = false;
    }
  }

  return(ok);
}


/* Read len_ bytes in chunk_-sized reads through one handle into ct_b and
 * compare with expect_ */
static Base_t ct_get_chunks(Volume_t *vol_, const char *path_, const Byte_t *expect_, Word_t len_, Word_t chunk_) {
  File_t *f = null;
  Byte_t *d = null;
  Word_t done = 0u;
  Word_t n = 0u;
  Base_t ok = false;


  if(OK(xFileOpen(&f, vol_, CT_PATH(path_), FS_MODE_READ)) && (null != f)) {
    ok = true;

    while(ok && (done < len_)) {
      n = ((len_ - done) > chunk_) ? chunk_ : (len_ - done);
      d = null;
      ok = OK(xFileRead(f, n, &d)) && (null != d);

      if(null != d) {
        memcpy(&ct_b[done], d, n);
        (void) xMemFree((Addr_t *) d);
      }

      done += n;
    }

    (void) xFileClose(f);
  }

  return(ok && (0 == memcmp(ct_b, expect_, len_)));
}


/* Read n_ bytes at the current position and compare */
static Base_t ct_read_eq(File_t *f_, Word_t n_, const Byte_t *expect_) {
  Byte_t *d = null;
  Base_t ok = false;


  if(OK(xFileRead(f_, n_, &d)) && (null != d)) {
    ok = (0 == memcmp(d, expect_, n_));
  }

  if(null != d) {
    (void) xMemFree((Addr_t *) d);
  }

  return(ok);
}


static Word_t ct_tell(File_t *f_) {
  Word_t pos = CT_NONE;


  if(ERROR(xFileTell(f_, &pos))) {
    return(CT_NONE);
  }

  return(pos);
}


static Word_t ct_size(File_t *f_) {
  Word_t size = CT_NONE;


  if(ERROR(xFileGetSize(f_, &size))) {
    return(CT_NONE);
  }

  return(size);
}


static int ct_eof(File_t *f_) {
  Base_t eof = false;


  if(ERROR(xFileEOF(f_, &eof))) {
    return(-1);
  }

  return(eof ? 1 : 0);
}


/* ============================================================================
 * xFSFormat()
 * ============================================================================
 */
static void ct_section_format(void) {
  Volume_t *vol = null;
  CtSnap_t before;
  Word_t i = 0u;
  Word_t c = 0u;
  Word_t k0 = 0u;
  Word_t h0 = 0u;
  Base_t ok = false;


  unit_print("--- FS contract: xFSFormat ---");


  /* HeliOS.h xFSFormat @param volumeLabel_: "Must not be null." */
  unit_begin("xFSFormat - rejects a null label and writes nothing");
  reset();
  unit_assert_true(ct_devices());
  ct_snap(&before);
  unit_assert_not_ok(xFSFormat(null));
  ct_assert_unchanged(before);
  unit_end();


  /* FAT32 spec: bytes 510-511 of the boot sector are 0x55 0xAA */
  unit_begin("xFSFormat - boot sector ends with the 0x55AA signature");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  unit_assert_equal(ct_sector[CT_BS_SIG], 0x55u);
  unit_assert_equal(ct_sector[CT_BS_SIG + 1u], 0xAAu);
  unit_end();


  unit_begin("xFSFormat - BPB holds the CONFIG_FS_FORMAT geometry");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  unit_assert_equal(ct_le16(&ct_sector[CT_BS_BYTES_PER_SEC]), CONFIG_FS_FORMAT_BYTES_PER_SECTOR);
  unit_assert_equal(ct_sector[CT_BS_SEC_PER_CLUS], CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER);
  unit_assert_equal(ct_le16(&ct_sector[CT_BS_RSVD]), CONFIG_FS_FORMAT_RESERVED_SECTORS);
  unit_assert_equal(ct_sector[CT_BS_NUM_FATS], CONFIG_FS_FORMAT_NUM_FATS);
  unit_assert_equal(ct_le32(&ct_sector[CT_BS_FAT_SZ32]), CONFIG_FS_FORMAT_SECTORS_PER_FAT);
  unit_assert_equal(ct_le32(&ct_sector[CT_BS_ROOT_CLUS]), CONFIG_FS_FORMAT_ROOT_CLUSTER);
  unit_assert_equal(ct_le32(&ct_sector[CT_BS_TOT_SEC32]), CONFIG_FAT_DEFAULT_TOTAL_SECTORS);
  unit_end();


  /* FAT32 spec: BPB_RootEntCnt, BPB_TotSec16, BPB_FATSz16 and BPB_FSVer are 0 */
  unit_begin("xFSFormat - FAT12/16-only BPB fields are zero");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  unit_assert_equal(ct_le16(&ct_sector[CT_BS_ROOT_ENT_CNT]), 0u);
  unit_assert_equal(ct_le16(&ct_sector[CT_BS_TOT_SEC16]), 0u);
  unit_assert_equal(ct_le16(&ct_sector[CT_BS_FAT_SZ16]), 0u);
  unit_assert_equal(ct_le16(&ct_sector[CT_BS_FS_VER]), 0u);
  unit_end();


  /* FAT32 spec: BS_jmpBoot is EB ?? 90 or E9 ?? ?? */
  unit_begin("xFSFormat - jump instruction is EB xx 90 or E9 xx xx");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  unit_assert_true(((0xEBu == ct_sector[CT_BS_JMP]) && (0x90u == ct_sector[CT_BS_JMP + 2u])) || (0xE9u == ct_sector[CT_BS_JMP]));
  unit_end();


  /* HeliOS.h xFSFormat: "The label is stored in the boot sector." */
  unit_begin("xFSFormat - stores the label, FAT32 type and boot sig");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  unit_assert_equal(memcmp(&ct_sector[CT_BS_VOL_LAB], CT_LABEL, 11), 0);
  unit_assert_equal(memcmp(&ct_sector[CT_BS_FS_TYPE], "FAT32   ", 8), 0);
  unit_assert_equal(ct_sector[CT_BS_BOOT_SIG], 0x29u);
  unit_end();


  /* FAT32 spec: FAT[0] holds BPB_Media in its low byte, FAT[1] is EOC */
  unit_begin("xFSFormat - FAT[0] carries the media byte, FAT[1] is EOC");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  c = ct_sector[CT_BS_MEDIA];
  unit_assert_true(ct_load_fat());
  unit_assert_equal(ct_fat[0], 0x0FFFFF00u | c);
  unit_assert_true(ct_fat[1] >= CT_EOC_MIN);
  unit_end();


  unit_begin("xFSFormat - root directory is one zeroed EOC cluster");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_load_fat());
  unit_assert_true(ct_fat[CT_ROOT] >= CT_EOC_MIN);
  ok = true;

  for(i = 0u; i < CT_SPC; i++) {
    if(!ct_raw_read(CT_DATA_START + ((CT_ROOT - 2u) * CT_SPC) + i, ct_sector)) {
      ok = false;
    }

    for(c = 0u; c < CT_SECTOR_BYTES; c++) {
      if(0u != ct_sector[c]) {
        ok = false;
      }
    }
  }

  unit_assert_true(ok);
  unit_end();


  unit_begin("xFSFormat - every data cluster but the root is free");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_assert_equal(ct_fat_beyond(), 0u);
  unit_end();


  unit_begin("xFSFormat - all FAT copies are identical");
  unit_assert_true(ct_fresh_unmounted());
  ok = true;

  for(i = 0u; i < CT_FAT_SECTORS; i++) {
    for(c = 1u; c < CONFIG_FS_FORMAT_NUM_FATS; c++) {
      if(!ct_raw_read(CT_FAT_START + i, ct_sector) || !ct_raw_read(CT_FAT_START + (c * CT_FAT_SECTORS) + i, ct_sector2) || (0 != memcmp(ct_sector,
        ct_sector2, CT_SECTOR_BYTES))) {
        ok = false;
      }
    }
  }

  unit_assert_true(ok);
  unit_end();


  unit_begin("xFSFormat - volume fits on the device and in the FAT");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  unit_assert_true(ct_le32(&ct_sector[CT_BS_TOT_SEC32]) <= CT_DEVICE_BLOCKS);
  unit_assert_true(CT_FAT_ENTRIES >= (CT_DATA_CLUSTERS + 2u));
  unit_end();


  /* FAT32 spec: BPB_FSInfo names a sector holding FSI_LeadSig 0x41615252,
   * FSI_StrucSig 0x61417272 at 484 and FSI_TrailSig 0xAA550000 at 508 */
  unit_begin("xFSFormat - writes the FSInfo sector named by BPB_FSInfo");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector));
  c = ct_le16(&ct_sector[CT_BS_FS_INFO]);
  unit_assert_true(ct_raw_read(c, ct_sector));
  unit_assert_equal(ct_le32(&ct_sector[0]), 0x41615252u);
  unit_assert_equal(ct_le32(&ct_sector[484]), 0x61417272u);
  unit_assert_equal(ct_le32(&ct_sector[508]), 0xAA550000u);
  unit_end();


  /* FAT32 spec: BPB_BkBootSec names a sector holding a copy of the boot
   * sector */
  unit_begin("xFSFormat - writes the backup boot sector at BPB_BkBootSec");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_true(ct_raw_read(0u, ct_sector2));
  c = ct_le16(&ct_sector2[CT_BS_BK_BOOT]);
  unit_assert_true(ct_raw_read(c, ct_sector));
  unit_assert_equal(memcmp(ct_sector, ct_sector2, CT_SECTOR_BYTES), 0);
  unit_end();


  /* HeliOS.h xFSFormat: "All existing data on the block device will be
   * permanently lost." */
  unit_begin("xFSFormat - reformatting erases every file and directory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 1u);
  unit_assert_true(ct_put(vol, "/old.txt", ct_a, 5000u));
  unit_assert_ok(xDirMake(vol, CT_PATH("/olddir")));
  unit_assert_ok(xFSUnmount(vol));
  unit_assert_ok(xFSFormat(CT_PATH(CT_LABEL)));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 0u);
  unit_assert_false(ct_exists(vol, "/old.txt"));
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_end();


  /* HeliOS.h xFSFormat @return: ReturnError when the "device not available" */
  unit_begin("xFSFormat - fails without a block device, leaks nothing");
  reset();
  k0 = ct_kernel_free();
  h0 = ct_heap_free();
  unit_assert_not_ok(xFSFormat(CT_PATH(CT_LABEL)));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_heap_free(), h0);
  unit_end();


  unit_begin("xFSFormat - a formatted volume passes fsck");
  unit_assert_true(ct_fresh_unmounted());
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* HeliOS.h xFSFormat: a volume on the device is mounted, so the call is
   * refused and the volume, its files and its handle are left as they were */
  unit_begin("xFSFormat - refuses a mounted volume, whose files survive");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 31u);
  unit_assert_true(ct_put(vol, "/keep.bin", ct_a, 5000u));
  unit_assert_ok(xDirMake(vol, CT_PATH("/kdir")));
  ct_snap(&before);
  unit_assert_not_ok(xFSFormat(CT_PATH(CT_LABEL)));
  ct_assert_unchanged(before);
  unit_assert_true(ct_check(vol, "/keep.bin", ct_a, 5000u));
  unit_assert_equal(ct_info_isdir(vol, "/kdir"), 1);
  unit_assert_ok(xFSUnmount(vol));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* HeliOS.h xFSFormat: the device must have at least
   * CONFIG_FAT_DEFAULT_TOTAL_SECTORS blocks. The RAM disk is configured one
   * block short, and is configured back to its full size to compare it. */
  unit_begin("xFSFormat - refuses a device smaller than the volume, writes nothing");
  reset();
  unit_assert_true(ct_devices());
  h0 = ct_disk_hash();
  unit_assert_true(ct_config(CT_SECTOR_BYTES, CONFIG_FAT_DEFAULT_TOTAL_SECTORS - 1u));
  k0 = ct_kernel_free();
  c = ct_heap_free();
  unit_assert_not_ok(xFSFormat(CT_PATH(CT_LABEL)));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_heap_free(), c);
  unit_assert_true(ct_config(CT_SECTOR_BYTES, CT_DEVICE_BLOCKS));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* HeliOS.h xFSFormat: the device's block size must equal the sector size */
  unit_begin("xFSFormat - refuses a device whose blocks are not sectors, writes nothing");
  reset();
  unit_assert_true(ct_devices());
  h0 = ct_disk_hash();
  unit_assert_true(ct_config(CT_SECTOR_BYTES / 2u, 2u * CT_DEVICE_BLOCKS));
  k0 = ct_kernel_free();
  c = ct_heap_free();
  unit_assert_not_ok(xFSFormat(CT_PATH(CT_LABEL)));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_heap_free(), c);
  unit_assert_true(ct_config(CT_SECTOR_BYTES, CT_DEVICE_BLOCKS));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();
}


/* ============================================================================
 * xFSMount()
 * ============================================================================
 */
static void ct_mount_rejects_patch(const char *name_, Word_t offset_, Word_t width_, Word_t value_) {
  Volume_t *vol = null;
  Word_t k0 = 0u;
  Base_t patched = false;
  Byte_t b = 0u;


  unit_begin(name_);
  unit_assert_true(ct_fresh_unmounted());

  if(1u == width_) {
    b = (Byte_t) value_;
    patched = ct_patch(0u, offset_, &b, 1u);
  } else if(2u == width_) {
    patched = ct_patch16(0u, offset_, value_);
  } else {
    patched = ct_patch32(0u, offset_, value_);
  }

  unit_assert_true(patched);
  k0 = ct_kernel_free();
  unit_assert_not_ok(xFSMount(&vol));
  unit_assert_null(vol);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();
}


static void ct_section_mount(void) {
  Volume_t *vol = null;
  Volume_t *vol2 = null;
  CtSnap_t before;
  Word_t k0 = 0u;


  unit_print("--- FS contract: xFSMount ---");


  unit_begin("xFSMount - rejects a null handle pointer");
  unit_assert_true(ct_fresh_unmounted());
  ct_snap(&before);
  unit_assert_not_ok(xFSMount(null));
  ct_assert_unchanged(before);
  unit_assert_ok(xFSMount(&vol));
  unit_assert_not_null(vol);
  unit_end();


  unit_begin("xFSMount - mounts a formatted volume");
  unit_assert_true(ct_fresh_unmounted());
  k0 = ct_kernel_free();
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_not_null(vol);
  unit_assert_true(ct_kernel_free() < k0);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_end();


  /* HeliOS.h xFSMount: "Attempting to mount an already-mounted device will
   * fail." */
  unit_begin("xFSMount - second mount fails and allocates nothing");
  unit_assert_true(ct_fresh(&vol));
  k0 = ct_kernel_free();
  vol2 = null;
  unit_assert_not_ok(xFSMount(&vol2));
  unit_assert_null(vol2);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_end();


  unit_begin("xFSMount - mounts again after xFSUnmount");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_not_null(vol);
  unit_end();


  /* HeliOS.h xFSMount: "Attempting to mount an unformatted or corrupted
   * device will fail." */
  unit_begin("xFSMount - rejects an unformatted device");
  reset();
  unit_assert_true(ct_devices());
  k0 = ct_kernel_free();
  vol = null;
  unit_assert_not_ok(xFSMount(&vol));
  unit_assert_null(vol);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  unit_begin("xFSMount - a rejected mount leaves the device mountable");
  reset();
  unit_assert_true(ct_devices());
  vol = null;
  unit_assert_not_ok(xFSMount(&vol));
  unit_assert_ok(xFSFormat(CT_PATH(CT_LABEL)));
  unit_assert_ok(xFSMount(&vol));
  unit_assert_not_null(vol);
  unit_end();


  unit_begin("xFSMount - fails when no block device is registered");
  reset();
  k0 = ct_kernel_free();
  vol = null;
  unit_assert_not_ok(xFSMount(&vol));
  unit_assert_null(vol);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  /* HeliOS.h xFSMount step 3: "Validates FAT32 boot sector signature and
   * parameters"; each value below is invalid in the FAT32 spec */
  ct_mount_rejects_patch("xFSMount - rejects a boot sector without 0x55AA", CT_BS_SIG, 2u, 0x0000u);
  ct_mount_rejects_patch("xFSMount - rejects a boot sector with zero FATs", CT_BS_NUM_FATS, 1u, 0u);
  ct_mount_rejects_patch("xFSMount - rejects a FAT size of zero sectors", CT_BS_FAT_SZ32, 4u, 0u);
  ct_mount_rejects_patch("xFSMount - rejects zero sectors per cluster", CT_BS_SEC_PER_CLUS, 1u, 0u);
  ct_mount_rejects_patch("xFSMount - rejects 3 sectors per cluster", CT_BS_SEC_PER_CLUS, 1u, 3u);
  ct_mount_rejects_patch("xFSMount - rejects 768 bytes per sector", CT_BS_BYTES_PER_SEC, 2u, 0x300u);
  ct_mount_rejects_patch("xFSMount - rejects a root cluster below 2", CT_BS_ROOT_CLUS, 4u, 1u);
  ct_mount_rejects_patch("xFSMount - rejects a root cluster past the volume", CT_BS_ROOT_CLUS, 4u, CT_LAST_CLUSTER + 100u);
}


/* ============================================================================
 * xFSUnmount() and use of an unmounted volume
 * ============================================================================
 */
#define CT_STALE_OPEN 0
#define CT_STALE_DIROPEN 1
#define CT_STALE_EXISTS 2
#define CT_STALE_INFO 3
#define CT_STALE_UNLINK 4
#define CT_STALE_RENAME 5
#define CT_STALE_MKDIR 6
#define CT_STALE_RMDIR 7
#define CT_STALE_VOLINFO 8


static void ct_stale_volume(int which_, const char *name_) {
  Volume_t *vol = null;
  File_t *f = null;
  Dir_t *d = null;
  DirEntry_t *e = null;
  VolumeInfo_t *info = null;
  Base_t exists = false;
  Word_t h0 = 0u;
  Word_t k0 = 0u;
  Return_t r = ReturnOK;


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 7u);
  unit_assert_true(ct_put(vol, "/keep.txt", ct_a, 100u));
  unit_assert_ok(xDirMake(vol, CT_PATH("/kdir")));
  h0 = ct_disk_hash();
  unit_assert_ok(xFSUnmount(vol));
  k0 = ct_kernel_free();

  switch(which_) {
    case CT_STALE_OPEN:
      r = xFileOpen(&f, vol, CT_PATH("/keep.txt"), FS_MODE_READ);
      break;

    case CT_STALE_DIROPEN:
      r = xDirOpen(&d, vol, CT_PATH("/"));
      break;

    case CT_STALE_EXISTS:
      r = xFileExists(vol, CT_PATH("/keep.txt"), &exists);
      break;

    case CT_STALE_INFO:
      r = xFileGetInfo(vol, CT_PATH("/keep.txt"), &e);
      break;

    case CT_STALE_UNLINK:
      r = xFileUnlink(vol, CT_PATH("/keep.txt"));
      break;

    case CT_STALE_RENAME:
      r = xFileRename(vol, CT_PATH("/keep.txt"), CT_PATH("/moved.txt"));
      break;

    case CT_STALE_MKDIR:
      r = xDirMake(vol, CT_PATH("/newdir"));
      break;

    case CT_STALE_RMDIR:
      r = xDirRemove(vol, CT_PATH("/kdir"));
      break;

    default:
      r = xFSGetVolumeInfo(vol, &info);
      break;
  }

  /* HeliOS.h xFSUnmount: "Attempting to use an unmounted volume will result
   * in ReturnError." */
  unit_assert_not_ok(r);
  unit_assert_null(f);
  unit_assert_null(d);
  unit_assert_null(e);
  unit_assert_null(info);
  unit_assert_false(exists);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();
}


static void ct_section_unmount(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Dir_t *d = null;
  Dir_t *d2 = null;
  DirEntry_t *e = null;
  CtSnap_t before;
  Word_t k0 = 0u;
  Word_t h0 = 0u;


  unit_print("--- FS contract: xFSUnmount ---");


  unit_begin("xFSUnmount - rejects null without side effects");
  unit_assert_true(ct_fresh(&vol));
  ct_snap(&before);
  unit_assert_not_ok(xFSUnmount(null));
  ct_assert_unchanged(before);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_end();


  /* HeliOS.h xFSUnmount: "Unmounting frees kernel memory allocated during
   * xFSMount()." */
  unit_begin("xFSUnmount - returns the kernel memory xFSMount took");
  unit_assert_true(ct_fresh_unmounted());
  k0 = ct_kernel_free();
  unit_assert_ok(xFSMount(&vol));
  unit_assert_ok(xFSUnmount(vol));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  /* An unmount with a file still open commits the file and ends the handle */
  unit_begin("xFSUnmount - commits and ends a file left open");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 16u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/open.bin"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_ok(xFileWrite(f, 5000u, ct_a));
  unit_assert_ok(xFSUnmount(vol));
  unit_assert_not_ok(xFileClose(f));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_true(ct_check(vol, "/open.bin", ct_a, 5000u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFSUnmount - rejects a second unmount of the handle");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xFSUnmount(vol));
  k0 = ct_kernel_free();
  unit_assert_not_ok(xFSUnmount(vol));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  /* HeliOS.h xFSUnmount: directory handles left open are ended with the
   * volume, and their memory goes back with the rest of the mount's */
  unit_begin("xFSUnmount - ends the directory handles left open");
  unit_assert_true(ct_fresh_unmounted());
  k0 = ct_kernel_free();
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/sub")));
  d = null;
  d2 = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  unit_assert_ok(xDirOpen(&d2, vol, CT_PATH("/sub")));
  unit_assert_ok(xFSUnmount(vol));
  unit_assert_equal(ct_kernel_free(), k0);
  h0 = ct_disk_hash();
  e = null;
  unit_assert_not_ok(xDirRead(d2, &e));
  unit_assert_null(e);
  unit_assert_not_ok(xDirRewind(d));
  unit_assert_not_ok(xDirClose(d));
  unit_assert_not_ok(xDirClose(d2));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* A directory handle from before an unmount stays ended after the device
   * is mounted again */
  unit_begin("xDirRead - rejects a handle from before an unmount and a mount");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 5u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  d = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  ct_snap(&before);
  e = null;
  unit_assert_not_ok(xDirRead(d, &e));
  unit_assert_null(e);
  unit_assert_not_ok(xDirRewind(d));
  unit_assert_not_ok(xDirClose(d));
  ct_assert_unchanged(before);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 1u);
  unit_assert_true(ct_check(vol, "/a.txt", ct_a, 100u));
  unit_end();


  ct_stale_volume(CT_STALE_OPEN, "xFileOpen - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_DIROPEN, "xDirOpen - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_EXISTS, "xFileExists - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_INFO, "xFileGetInfo - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_UNLINK, "xFileUnlink - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_RENAME, "xFileRename - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_MKDIR, "xDirMake - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_RMDIR, "xDirRemove - rejects an unmounted volume");
  ct_stale_volume(CT_STALE_VOLINFO, "xFSGetVolumeInfo - rejects an unmounted volume");
}


/* ============================================================================
 * xFSGetVolumeInfo()
 * ============================================================================
 */
static void ct_volinfo_delta(const char *name_, Word_t size_) {
  Volume_t *vol = null;
  Word_t f0 = 0u;


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_free(vol);
  ct_fill(ct_a, size_, size_);
  unit_assert_true(ct_put(vol, "/delta.bin", ct_a, size_));
  unit_assert_equal(f0 - ct_free(vol), CT_CLUSTERS(size_));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/delta.bin")));
  unit_assert_equal(ct_free(vol), f0);
  unit_end();
}


static void ct_section_volinfo(void) {
  Volume_t *vol = null;
  VolumeInfo_t *info = null;
  CtSnap_t before;
  Word_t f0 = 0u;
  Word_t h0 = 0u;
  Byte_t spc = 0u;


  unit_print("--- FS contract: xFSGetVolumeInfo ---");


  unit_begin("xFSGetVolumeInfo - rejects null arguments, no side effects");
  unit_assert_true(ct_fresh(&vol));
  ct_snap(&before);
  unit_assert_not_ok(xFSGetVolumeInfo(null, &info));
  unit_assert_null(info);
  unit_assert_not_ok(xFSGetVolumeInfo(vol, null));
  ct_assert_unchanged(before);
  unit_end();


  unit_begin("xFSGetVolumeInfo - geometry matches the formatted BPB");
  unit_assert_true(ct_fresh(&vol));
  info = null;
  unit_assert_ok(xFSGetVolumeInfo(vol, &info));
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->bytesPerSector, CONFIG_FS_FORMAT_BYTES_PER_SECTOR);
    unit_assert_equal(info->sectorsPerCluster, CONFIG_FS_FORMAT_SECTORS_PER_CLUSTER);
    unit_assert_equal(info->bytesPerCluster, CT_CLUSTER_BYTES);
    unit_assert_equal(info->totalBytes, info->totalClusters * info->bytesPerCluster);
    unit_assert_equal(info->freeBytes, info->freeClusters * info->bytesPerCluster);
    (void) xMemFree((Addr_t *) info);
  }

  unit_end();


  /* FAT32 spec: the volume has (TotSec32 - first data sector) / SecPerClus
   * clusters; HeliOS.h: "Total and free space in clusters and bytes" */
  unit_begin("xFSGetVolumeInfo - totalClusters is the FAT32 cluster count");
  unit_assert_true(ct_fresh(&vol));
  info = null;
  unit_assert_ok(xFSGetVolumeInfo(vol, &info));
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->totalClusters, CT_DATA_CLUSTERS);
    (void) xMemFree((Addr_t *) info);
  }

  unit_end();


  unit_begin("xFSGetVolumeInfo - totalBytes fits on the block device");
  unit_assert_true(ct_fresh(&vol));
  info = null;
  unit_assert_ok(xFSGetVolumeInfo(vol, &info));
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_true(info->totalBytes <= CONFIG_RAMDISK_SIZE_BYTES);
    (void) xMemFree((Addr_t *) info);
  }

  unit_end();


  unit_begin("xFSGetVolumeInfo - fresh volume: all but root cluster free");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_equal(ct_free(vol), CT_FREE_AFTER_FORMAT);
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_end();


  unit_begin("xFSGetVolumeInfo - free count agrees with the on-disk FAT");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3u * CT_CLUSTER_BYTES, 9u);
  unit_assert_true(ct_put(vol, "/a.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_equal(ct_free(vol), ct_fat_free());
  unit_end();


  ct_volinfo_delta("xFSGetVolumeInfo - a 1-byte file uses one cluster", 1u);
  ct_volinfo_delta("xFSGetVolumeInfo - a one-cluster file uses one cluster", CT_CLUSTER_BYTES);
  ct_volinfo_delta("xFSGetVolumeInfo - cluster size + 1 bytes uses two", CT_CLUSTER_BYTES + 1u);
  ct_volinfo_delta("xFSGetVolumeInfo - a ten-cluster file uses ten", 10u * CT_CLUSTER_BYTES);


  unit_begin("xFSGetVolumeInfo - query changes neither disk nor memory");
  unit_assert_true(ct_fresh(&vol));
  ct_snap(&before);
  f0 = ct_free(vol);
  unit_assert_true(CT_NONE != f0);
  ct_assert_unchanged(before);
  unit_end();


  unit_begin("xFSGetVolumeInfo - an empty created file uses no cluster");
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_free(vol);
  unit_assert_true(ct_put(vol, "/empty.txt", ct_a, 0u));
  unit_assert_equal(ct_free(vol), f0);
  unit_end();


  unit_begin("xFSGetVolumeInfo - xDirMake uses exactly one cluster");
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_free(vol);
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  unit_assert_equal(f0 - ct_free(vol), 1u);
  unit_assert_ok(xDirRemove(vol, CT_PATH("/dir")));
  unit_assert_equal(ct_free(vol), f0);
  unit_end();


  unit_begin("xFSGetVolumeInfo - same free space after remount");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 9000u, 3u);
  unit_assert_true(ct_put(vol, "/r.bin", ct_a, 9000u));
  f0 = ct_free(vol);
  h0 = ct_disk_hash();
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_equal(ct_free(vol), f0);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* HeliOS.h VolumeInfo_t: totalBytes and freeBytes stop at 0xFFFFFFFF on a
   * volume of 4 GiB or more, and the cluster counts stay exact. The boot
   * sector is patched to describe a 5 GiB volume of 32 KiB clusters; the FAT
   * sectors xFSGetVolumeInfo() reads all lie on the RAM disk. */
  unit_begin("xFSGetVolumeInfo - byte counts of a 5 GiB volume saturate");
  unit_assert_true(ct_fresh_unmounted());
  spc = 64u;
  unit_assert_true(ct_patch(0u, CT_BS_SEC_PER_CLUS, &spc, 1u));
  unit_assert_true(ct_patch32(0u, CT_BS_FAT_SZ32, 1300u));
  unit_assert_true(ct_patch32(0u, CT_BS_TOT_SEC32, 10485760u));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  info = null;
  unit_assert_ok(xFSGetVolumeInfo(vol, &info));
  unit_assert_not_null(info);

  if(null != info) {
    unit_assert_equal(info->bytesPerSector, 512u);
    unit_assert_equal(info->sectorsPerCluster, 64u);
    unit_assert_equal(info->bytesPerCluster, 32768u);
    unit_assert_equal(info->totalClusters, (10485760u - CT_FAT_START - (2u * 1300u)) / 64u);
    unit_assert_true(info->totalClusters > (0xFFFFFFFFu / info->bytesPerCluster));
    unit_assert_equal(info->totalBytes, 0xFFFFFFFFu);
    unit_assert_equal(info->freeClusters, CONFIG_FS_VOL_INFO_CLUSTER_LIMIT - 1u);
    unit_assert_equal(info->freeBytes, info->freeClusters * info->bytesPerCluster);
    (void) xMemFree((Addr_t *) info);
  }

  unit_assert_ok(xFSUnmount(vol));
  unit_end();
}


/* ============================================================================
 * Null pointers: every pointer argument of every syscall
 * ============================================================================
 */
#define CT_NULL_OPEN 0
#define CT_NULL_CLOSE 1
#define CT_NULL_READ 2
#define CT_NULL_WRITE 3
#define CT_NULL_SEEK 4
#define CT_NULL_TELL 5
#define CT_NULL_SIZE 6
#define CT_NULL_SYNC 7
#define CT_NULL_TRUNCATE 8
#define CT_NULL_EOF 9
#define CT_NULL_EXISTS 10
#define CT_NULL_INFO 11
#define CT_NULL_UNLINK 12
#define CT_NULL_RENAME 13
#define CT_NULL_DIROPEN 14
#define CT_NULL_DIRCLOSE 15
#define CT_NULL_DIRREAD 16
#define CT_NULL_REWIND 17
#define CT_NULL_MKDIR 18
#define CT_NULL_RMDIR 19


static void ct_null_case(int which_, const char *name_) {
  Volume_t *vol = null;
  File_t *f = null;
  File_t *f2 = null;
  Dir_t *d = null;
  Dir_t *d2 = null;
  DirEntry_t *e = null;
  Byte_t *data = null;
  Base_t flag = false;
  Word_t w = 0u;
  Word_t accepted = 0u;
  CtSnap_t before;


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 21u);
  unit_assert_true(ct_put(vol, "/n.txt", ct_a, 100u));
  unit_assert_ok(xDirMake(vol, CT_PATH("/nd")));
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/n.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  ct_snap(&before);

  switch(which_) {
    case CT_NULL_OPEN:
      accepted += OK(xFileOpen(null, vol, CT_PATH("/n.txt"), FS_MODE_READ)) ? 1u : 0u;
      accepted += OK(xFileOpen(&f2, null, CT_PATH("/n.txt"), FS_MODE_READ)) ? 1u : 0u;
      accepted += OK(xFileOpen(&f2, vol, null, FS_MODE_READ | FS_MODE_CREATE)) ? 1u : 0u;
      break;

    case CT_NULL_CLOSE:
      accepted += OK(xFileClose(null)) ? 1u : 0u;
      break;

    case CT_NULL_READ:
      accepted += OK(xFileRead(null, 10u, &data)) ? 1u : 0u;
      accepted += OK(xFileRead(f, 10u, null)) ? 1u : 0u;
      break;

    case CT_NULL_WRITE:
      accepted += OK(xFileWrite(null, 10u, ct_a)) ? 1u : 0u;
      accepted += OK(xFileWrite(f, 10u, null)) ? 1u : 0u;
      break;

    case CT_NULL_SEEK:
      accepted += OK(xFileSeek(null, 10u, FS_SEEK_SET)) ? 1u : 0u;
      break;

    case CT_NULL_TELL:
      accepted += OK(xFileTell(null, &w)) ? 1u : 0u;
      accepted += OK(xFileTell(f, null)) ? 1u : 0u;
      break;

    case CT_NULL_SIZE:
      accepted += OK(xFileGetSize(null, &w)) ? 1u : 0u;
      accepted += OK(xFileGetSize(f, null)) ? 1u : 0u;
      break;

    case CT_NULL_SYNC:
      accepted += OK(xFileSync(null)) ? 1u : 0u;
      break;

    case CT_NULL_TRUNCATE:
      accepted += OK(xFileTruncate(null, 0u)) ? 1u : 0u;
      break;

    case CT_NULL_EOF:
      accepted += OK(xFileEOF(null, &flag)) ? 1u : 0u;
      accepted += OK(xFileEOF(f, null)) ? 1u : 0u;
      break;

    case CT_NULL_EXISTS:
      accepted += OK(xFileExists(null, CT_PATH("/n.txt"), &flag)) ? 1u : 0u;
      accepted += OK(xFileExists(vol, null, &flag)) ? 1u : 0u;
      accepted += OK(xFileExists(vol, CT_PATH("/n.txt"), null)) ? 1u : 0u;
      break;

    case CT_NULL_INFO:
      accepted += OK(xFileGetInfo(null, CT_PATH("/n.txt"), &e)) ? 1u : 0u;
      accepted += OK(xFileGetInfo(vol, null, &e)) ? 1u : 0u;
      accepted += OK(xFileGetInfo(vol, CT_PATH("/n.txt"), null)) ? 1u : 0u;
      break;

    case CT_NULL_UNLINK:
      accepted += OK(xFileUnlink(null, CT_PATH("/n.txt"))) ? 1u : 0u;
      accepted += OK(xFileUnlink(vol, null)) ? 1u : 0u;
      break;

    case CT_NULL_RENAME:
      accepted += OK(xFileRename(null, CT_PATH("/n.txt"), CT_PATH("/m.txt"))) ? 1u : 0u;
      accepted += OK(xFileRename(vol, null, CT_PATH("/m.txt"))) ? 1u : 0u;
      accepted += OK(xFileRename(vol, CT_PATH("/n.txt"), null)) ? 1u : 0u;
      break;

    case CT_NULL_DIROPEN:
      accepted += OK(xDirOpen(null, vol, CT_PATH("/"))) ? 1u : 0u;
      accepted += OK(xDirOpen(&d2, null, CT_PATH("/"))) ? 1u : 0u;
      accepted += OK(xDirOpen(&d2, vol, null)) ? 1u : 0u;
      break;

    case CT_NULL_DIRCLOSE:
      accepted += OK(xDirClose(null)) ? 1u : 0u;
      break;

    case CT_NULL_DIRREAD:
      accepted += OK(xDirRead(null, &e)) ? 1u : 0u;
      accepted += OK(xDirRead(d, null)) ? 1u : 0u;
      break;

    case CT_NULL_REWIND:
      accepted += OK(xDirRewind(null)) ? 1u : 0u;
      break;

    case CT_NULL_MKDIR:
      accepted += OK(xDirMake(null, CT_PATH("/x"))) ? 1u : 0u;
      accepted += OK(xDirMake(vol, null)) ? 1u : 0u;
      break;

    default:
      accepted += OK(xDirRemove(null, CT_PATH("/nd"))) ? 1u : 0u;
      accepted += OK(xDirRemove(vol, null)) ? 1u : 0u;
      break;
  }

  unit_assert_equal(accepted, 0u);
  unit_assert_null(f2);
  unit_assert_null(d2);
  unit_assert_null(e);
  unit_assert_null(data);
  ct_assert_unchanged(before);
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_ok(xFileClose(f));
  unit_assert_ok(xDirClose(d));
  unit_assert_true(ct_check(vol, "/n.txt", ct_a, 100u));
  unit_end();
}


static void ct_section_nulls(void) {
  unit_print("--- FS contract: null pointer arguments ---");
  ct_null_case(CT_NULL_OPEN, "xFileOpen - rejects each null pointer argument");
  ct_null_case(CT_NULL_CLOSE, "xFileClose - rejects a null handle");
  ct_null_case(CT_NULL_READ, "xFileRead - rejects each null pointer argument");
  ct_null_case(CT_NULL_WRITE, "xFileWrite - rejects each null pointer argument");
  ct_null_case(CT_NULL_SEEK, "xFileSeek - rejects a null handle");
  ct_null_case(CT_NULL_TELL, "xFileTell - rejects each null pointer argument");
  ct_null_case(CT_NULL_SIZE, "xFileGetSize - rejects each null pointer argument");
  ct_null_case(CT_NULL_SYNC, "xFileSync - rejects a null handle");
  ct_null_case(CT_NULL_TRUNCATE, "xFileTruncate - rejects a null handle");
  ct_null_case(CT_NULL_EOF, "xFileEOF - rejects each null pointer argument");
  ct_null_case(CT_NULL_EXISTS, "xFileExists - rejects each null pointer argument");
  ct_null_case(CT_NULL_INFO, "xFileGetInfo - rejects each null pointer argument");
  ct_null_case(CT_NULL_UNLINK, "xFileUnlink - rejects each null pointer argument");
  ct_null_case(CT_NULL_RENAME, "xFileRename - rejects each null pointer argument");
  ct_null_case(CT_NULL_DIROPEN, "xDirOpen - rejects each null pointer argument");
  ct_null_case(CT_NULL_DIRCLOSE, "xDirClose - rejects a null handle");
  ct_null_case(CT_NULL_DIRREAD, "xDirRead - rejects each null pointer argument");
  ct_null_case(CT_NULL_REWIND, "xDirRewind - rejects a null handle");
  ct_null_case(CT_NULL_MKDIR, "xDirMake - rejects each null pointer argument");
  ct_null_case(CT_NULL_RMDIR, "xDirRemove - rejects each null pointer argument");
}


/* ============================================================================
 * Stale handles: HeliOS.h xFileClose(): "Attempting to use a closed file
 * will result in ReturnError."; xDirClose(): the handle "becomes invalid"
 * ============================================================================
 */
#define CT_STALE_FREAD 0
#define CT_STALE_FWRITE 1
#define CT_STALE_FSEEK 2
#define CT_STALE_FTELL 3
#define CT_STALE_FSIZE 4
#define CT_STALE_FSYNC 5
#define CT_STALE_FTRUNC 6
#define CT_STALE_FEOF 7
#define CT_STALE_FCLOSE 8
#define CT_STALE_DREAD 9
#define CT_STALE_DREWIND 10
#define CT_STALE_DCLOSE 11


static void ct_stale_handle(int which_, const char *name_) {
  Volume_t *vol = null;
  File_t *f = null;
  Dir_t *d = null;
  DirEntry_t *e = null;
  Byte_t *data = null;
  Word_t w = 0u;
  Base_t b = false;
  Word_t h0 = 0u;
  Word_t k0 = 0u;
  Return_t r = ReturnOK;


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 22u);
  unit_assert_true(ct_put(vol, "/s.txt", ct_a, 100u));
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/s.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  h0 = ct_disk_hash();

  if(which_ < CT_STALE_DREAD) {
    unit_assert_ok(xFileClose(f));
  } else {
    unit_assert_ok(xDirClose(d));
  }

  k0 = ct_kernel_free();

  switch(which_) {
    case CT_STALE_FREAD:
      r = xFileRead(f, 10u, &data);
      break;

    case CT_STALE_FWRITE:
      r = xFileWrite(f, 10u, ct_a);
      break;

    case CT_STALE_FSEEK:
      r = xFileSeek(f, 10u, FS_SEEK_SET);
      break;

    case CT_STALE_FTELL:
      r = xFileTell(f, &w);
      break;

    case CT_STALE_FSIZE:
      r = xFileGetSize(f, &w);
      break;

    case CT_STALE_FSYNC:
      r = xFileSync(f);
      break;

    case CT_STALE_FTRUNC:
      r = xFileTruncate(f, 0u);
      break;

    case CT_STALE_FEOF:
      r = xFileEOF(f, &b);
      break;

    case CT_STALE_FCLOSE:
      r = xFileClose(f);
      break;

    case CT_STALE_DREAD:
      r = xDirRead(d, &e);
      break;

    case CT_STALE_DREWIND:
      r = xDirRewind(d);
      break;

    default:
      r = xDirClose(d);
      break;
  }

  unit_assert_not_ok(r);
  unit_assert_null(data);
  unit_assert_null(e);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_disk_hash(), h0);

  if(which_ < CT_STALE_DREAD) {
    unit_assert_ok(xDirClose(d));
  } else {
    unit_assert_ok(xFileClose(f));
  }

  unit_assert_true(ct_check(vol, "/s.txt", ct_a, 100u));
  unit_end();
}


/* HeliOS.h Volume_t, File_t, Dir_t: a handle of one type passed where
 * another is expected is refused, and both handles keep working */
#define CT_WRONG_DREWIND_VOL 0
#define CT_WRONG_DCLOSE_VOL 1
#define CT_WRONG_UNMOUNT_FILE 2


static void ct_wrong_handle(int which_, const char *name_) {
  Volume_t *vol = null;
  File_t *f = null;
  Dir_t *d = null;
  Word_t h0 = 0u;
  Word_t k0 = 0u;
  Return_t r = ReturnOK;


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 41u);
  unit_assert_true(ct_put(vol, "/w.txt", ct_a, 100u));
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/w.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 100u, FS_SEEK_SET));
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  h0 = ct_disk_hash();
  k0 = ct_kernel_free();

  switch(which_) {
    case CT_WRONG_DREWIND_VOL:
      r = xDirRewind((Dir_t *) vol);
      break;

    case CT_WRONG_DCLOSE_VOL:
      r = xDirClose((Dir_t *) vol);
      break;

    default:
      r = xFSUnmount((Volume_t *) f);
      break;
  }

  unit_assert_not_ok(r);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_ok(xDirRewind(d));
  unit_assert_ok(xDirClose(d));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/w.txt", ct_a, 100u));
  unit_assert_ok(xFSUnmount(vol));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


static void ct_section_stale(void) {
  unit_print("--- FS contract: closed handles ---");
  ct_stale_handle(CT_STALE_FREAD, "xFileRead - rejects a closed handle");
  ct_stale_handle(CT_STALE_FWRITE, "xFileWrite - rejects a closed handle");
  ct_stale_handle(CT_STALE_FSEEK, "xFileSeek - rejects a closed handle");
  ct_stale_handle(CT_STALE_FTELL, "xFileTell - rejects a closed handle");
  ct_stale_handle(CT_STALE_FSIZE, "xFileGetSize - rejects a closed handle");
  ct_stale_handle(CT_STALE_FSYNC, "xFileSync - rejects a closed handle");
  ct_stale_handle(CT_STALE_FTRUNC, "xFileTruncate - rejects a closed handle");
  ct_stale_handle(CT_STALE_FEOF, "xFileEOF - rejects a closed handle");
  ct_stale_handle(CT_STALE_FCLOSE, "xFileClose - rejects a second close");
  ct_stale_handle(CT_STALE_DREAD, "xDirRead - rejects a closed handle");
  ct_stale_handle(CT_STALE_DREWIND, "xDirRewind - rejects a closed handle");
  ct_stale_handle(CT_STALE_DCLOSE, "xDirClose - rejects a second close");
  ct_wrong_handle(CT_WRONG_DREWIND_VOL, "xDirRewind - rejects a Volume_t handle");
  ct_wrong_handle(CT_WRONG_DCLOSE_VOL, "xDirClose - rejects a Volume_t handle");
  ct_wrong_handle(CT_WRONG_UNMOUNT_FILE, "xFSUnmount - rejects a File_t handle");
}


/* ============================================================================
 * xFileOpen(): modes
 * ============================================================================
 */
static void ct_section_open_modes(void) {
  Volume_t *vol = null;
  File_t *f = null;
  File_t *g = null;
  Word_t f0 = 0u;
  Word_t k0 = 0u;
  Word_t h0 = 0u;


  unit_print("--- FS contract: xFileOpen modes ---");


  unit_begin("xFileOpen - READ on a missing file fails and leaks nothing");
  unit_assert_true(ct_fresh(&vol));
  k0 = ct_kernel_free();
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileOpen(&f, vol, CT_PATH("/none.txt"), FS_MODE_READ));
  unit_assert_null(f);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* HeliOS.h xFileOpen @note: "File position starts at 0 for READ and WRITE
   * modes" */
  unit_begin("xFileOpen - READ starts at position 0 with the stored size");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 31u);
  unit_assert_true(ct_put(vol, "/r.bin", ct_a, 5000u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/r.bin"), FS_MODE_READ));
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_equal(ct_size(f), 5000u);
  unit_assert_equal(ct_eof(f), 0);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* FS_MODE_CREATE: "Create file if it doesn't exist" */
  unit_begin("xFileOpen - CREATE then close makes an empty file");
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_fat_free();
  unit_assert_true(ct_put(vol, "/empty.txt", ct_a, 0u));
  unit_assert_true(ct_exists(vol, "/empty.txt"));
  unit_assert_equal(ct_info_size(vol, "/empty.txt"), 0u);
  unit_assert_equal(ct_fat_free(), f0);
  unit_end();


  unit_begin("xFileOpen - CREATE in an existing subdirectory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 700u, 32u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/sub")));
  unit_assert_true(ct_put(vol, "/sub/in.txt", ct_a, 700u));
  unit_assert_true(ct_check(vol, "/sub/in.txt", ct_a, 700u));
  unit_assert_false(ct_exists(vol, "/in.txt"));
  unit_assert_equal(ct_ls(vol, "/sub"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("IN.TXT"), 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* FS_MODE_WRITE: "Open for writing. Truncates existing file to zero
   * length." @warning: "truncates the file to zero length immediately" */
  unit_begin("xFileOpen - WRITE truncates the file to zero immediately");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 33u);
  unit_assert_true(ct_put(vol, "/t.bin", ct_a, 5000u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/t.bin"), FS_MODE_WRITE));
  unit_assert_equal(ct_size(f), 0u);
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/t.bin"), 0u);
  unit_end();


  unit_begin("xFileOpen - WRITE truncation returns the file's clusters");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3u * CT_CLUSTER_BYTES, 34u);
  unit_assert_true(ct_put(vol, "/t.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/t.bin"), FS_MODE_WRITE));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* xFileWrite @warning: "The first write starts at position 0, replacing
   * all previous content." */
  unit_begin("xFileOpen - WRITE then a short write leaves only new data");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 35u);
  ct_fill(ct_b, 10u, 36u);
  unit_assert_true(ct_put(vol, "/t.bin", ct_a, 5000u));
  unit_assert_true(ct_put(vol, "/t.bin", ct_b, 10u));
  unit_assert_equal(ct_info_size(vol, "/t.bin"), 10u);
  unit_assert_true(ct_check(vol, "/t.bin", ct_b, 10u));
  unit_end();


  /* "Use FS_MODE_READ | FS_MODE_WRITE if you need to modify existing content
   * without truncation." */
  unit_begin("xFileOpen - READ|WRITE keeps the existing content");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 37u);
  unit_assert_true(ct_put(vol, "/rw.bin", ct_a, 5000u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/rw.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_equal(ct_size(f), 5000u);
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/rw.bin", ct_a, 5000u));
  unit_end();


  /* FS_MODE_APPEND: "Open for appending. Positions at end of file." */
  unit_begin("xFileOpen - APPEND starts at the end and adds to it");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 150u, 38u);
  unit_assert_true(ct_put(vol, "/ap.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/ap.txt"), FS_MODE_APPEND));
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_ok(xFileWrite(f, 50u, ct_a + 100));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/ap.txt", ct_a, 150u));
  unit_end();


  unit_begin("xFileOpen - APPEND to a file of exactly one cluster");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, CT_CLUSTER_BYTES + 10u, 39u);
  unit_assert_true(ct_put(vol, "/ap.bin", ct_a, CT_CLUSTER_BYTES));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/ap.bin"), FS_MODE_APPEND));
  unit_assert_equal(ct_tell(f), CT_CLUSTER_BYTES);
  unit_assert_ok(xFileWrite(f, 10u, ct_a + CT_CLUSTER_BYTES));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/ap.bin", ct_a, CT_CLUSTER_BYTES + 10u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* "Append: FS_MODE_APPEND | FS_MODE_CREATE" (log file example) */
  unit_begin("xFileOpen - CREATE|APPEND creates, then appends");
  unit_assert_true(ct_fresh(&vol));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sys.log"), FS_MODE_APPEND | FS_MODE_CREATE));
  unit_assert_ok(xFileWrite(f, 3u, CT_PATH("abc")));
  unit_assert_ok(xFileClose(f));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sys.log"), FS_MODE_APPEND | FS_MODE_CREATE));
  unit_assert_ok(xFileWrite(f, 3u, CT_PATH("def")));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/sys.log", CT_PATH("abcdef"), 6u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("SYS.LOG"), 1u);
  unit_end();


  unit_begin("xFileOpen - CREATE on an existing name opens it, no copy");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 40u);
  unit_assert_true(ct_put(vol, "/dup.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/dup.txt"), FS_MODE_CREATE | FS_MODE_READ));
  unit_assert_equal(ct_size(f), 100u);
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/dup.txt", ct_a, 100u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("DUP.TXT"), 1u);
  unit_end();


  /* Opening the same file twice: any number of read-only handles, or one
   * handle with FS_MODE_WRITE or FS_MODE_APPEND and no other handle */
  unit_begin("xFileOpen - two read handles: own positions, disk unchanged");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 300u, 41u);
  unit_assert_true(ct_put(vol, "/two.txt", ct_a, 300u));
  h0 = ct_disk_hash();
  f = null;
  g = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/two.txt"), FS_MODE_READ));
  unit_assert_ok(xFileOpen(&g, vol, CT_PATH("/two.txt"), FS_MODE_READ));
  unit_assert_not_null(g);

  if(null != g) {
    unit_assert_true(ct_read_eq(f, 100u, ct_a));
    unit_assert_true(ct_read_eq(g, 50u, ct_a));
    unit_assert_true(ct_read_eq(f, 100u, ct_a + 100));
    unit_assert_equal(ct_tell(g), 50u);
    unit_assert_ok(xFileClose(g));
  }

  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileOpen - a writer is refused while a reader is open");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 300u, 44u);
  unit_assert_true(ct_put(vol, "/two.txt", ct_a, 300u));
  h0 = ct_disk_hash();
  f = null;
  g = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/two.txt"), FS_MODE_READ));
  k0 = ct_kernel_free();
  unit_assert_not_ok(xFileOpen(&g, vol, CT_PATH("/two.txt"), FS_MODE_WRITE));
  unit_assert_null(g);
  unit_assert_not_ok(xFileOpen(&g, vol, CT_PATH("/two.txt"), FS_MODE_READ | FS_MODE_APPEND));
  unit_assert_null(g);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_true(ct_read_eq(f, 300u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileOpen - a reader is refused while a writer is open");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 300u, 45u);
  unit_assert_true(ct_put(vol, "/two.txt", ct_a, 300u));
  f = null;
  g = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/two.txt"), FS_MODE_READ | FS_MODE_WRITE));
  k0 = ct_kernel_free();
  unit_assert_not_ok(xFileOpen(&g, vol, CT_PATH("/two.txt"), FS_MODE_READ));
  unit_assert_null(g);
  unit_assert_not_ok(xFileOpen(&g, vol, CT_PATH("/two.txt"), FS_MODE_CREATE | FS_MODE_READ));
  unit_assert_null(g);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/two.txt", ct_a, 300u));
  unit_end();


  unit_begin("xFileOpen - a second writer is refused, the first keeps working");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 300u, 46u);
  f = null;
  g = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/two.txt"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_not_ok(xFileOpen(&g, vol, CT_PATH("/two.txt"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_null(g);
  unit_assert_ok(xFileWrite(f, 300u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/two.txt", ct_a, 300u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileOpen - a writer opens once the other handle is closed");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 300u, 47u);
  unit_assert_true(ct_put(vol, "/two.txt", ct_a, 300u));
  f = null;
  g = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/two.txt"), FS_MODE_READ));
  unit_assert_ok(xFileClose(f));
  unit_assert_ok(xFileOpen(&g, vol, CT_PATH("/two.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_not_null(g);

  if(null != g) {
    unit_assert_ok(xFileClose(g));
  }

  unit_end();
}


/* ============================================================================
 * xFileOpen(): paths
 * ============================================================================
 */
static void ct_alias_case(const char *name_, const char *first_, const char *second_) {
  Volume_t *vol = null;
  File_t *f = null;
  Base_t ok1 = false;
  Return_t r = ReturnError;


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 50u, 42u);
  ct_fill(ct_b, 50u, 43u);
  ok1 = ct_put(vol, first_, ct_a, 50u);
  r = xFileOpen(&f, vol, CT_PATH(second_), FS_MODE_CREATE | FS_MODE_WRITE);

  if(OK(r) && (null != f)) {
    (void) xFileWrite(f, 50u, ct_b);
    (void) xFileClose(f);
  }

  /* each name either was refused or names its own file */
  if(ok1) {
    unit_assert_true(ct_check(vol, first_, ct_a, 50u));
  }

  if(OK(r)) {
    unit_assert_true(ct_check(vol, second_, ct_b, 50u));
  }

  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


static void ct_section_open_paths(void) {
  static const char illegal[] = "*?:<>|\"+,;=[]\\\001";
  Volume_t *vol = null;
  File_t *f = null;
  Word_t h0 = 0u;
  Word_t dirs = 0u;
  Word_t i = 0u;
  Word_t n = 0u;
  char p[64];
  char accepted[32];
  Return_t r = ReturnOK;


  unit_print("--- FS contract: xFileOpen paths ---");


  /* @param path_: "Path is relative to volume root." */
  unit_begin("xFileOpen - a path without a leading slash is root-relative");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 51u);
  unit_assert_true(ct_put(vol, "rel.txt", ct_a, 64u));
  unit_assert_true(ct_check(vol, "/rel.txt", ct_a, 64u));
  unit_end();


  unit_begin("xFileOpen - full 8.3 name round trips");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 52u);
  unit_assert_true(ct_put(vol, "/abcdefgh.ijk", ct_a, 64u));
  unit_assert_true(ct_check(vol, "/abcdefgh.ijk", ct_a, 64u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("ABCDEFGH.IJK"), 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileOpen - name without an extension round trips");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 53u);
  unit_assert_true(ct_put(vol, "/readme", ct_a, 64u));
  unit_assert_true(ct_check(vol, "/readme", ct_a, 64u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("README"), 1u);
  unit_end();


  unit_begin("xFileOpen - one-character names round trip");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 54u);
  ct_fill(ct_b, 64u, 55u);
  unit_assert_true(ct_put(vol, "/a", ct_a, 64u));
  unit_assert_true(ct_put(vol, "/b.c", ct_b, 64u));
  unit_assert_true(ct_check(vol, "/a", ct_a, 64u));
  unit_assert_true(ct_check(vol, "/b.c", ct_b, 64u));
  unit_end();


  ct_alias_case("xFileOpen - nine-character names never share a file", "/abcdefgh1.txt", "/abcdefgh2.txt");
  ct_alias_case("xFileOpen - four-character extensions never share a file", "/name.txt1", "/name.txt2");
  ct_alias_case("xFileOpen - 'a.b.c' never shares a file with 'a.c'", "/a.c", "/a.b.c");


  unit_begin("xFileOpen - '.txt' is refused or stored validly");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  r = ct_try_create(vol, "/.txt");

  if(ERROR(r)) {
    unit_assert_equal(ct_disk_hash(), h0);
  } else {
    unit_assert_true(ct_exists(vol, "/.txt"));
  }

  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* FAT32 spec: these characters are not allowed in a short name;
   * xFileOpen @return: ReturnError for an "invalid path" */
  unit_begin("xFileOpen - refuses every character FAT forbids in names");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  n = 0u;

  for(i = 0u; '\0' != illegal[i]; i++) {
    sprintf(p, "/a%cb.txt", illegal[i]);

    if(OK(ct_try_create(vol, p))) {
      accepted[n++] = ((illegal[i] < 0x20) ? '^' : illegal[i]);
    }
  }

  accepted[n] = '\0';

  if(0u < n) {
    sprintf(p, "accepted: %s", accepted);
    unit_print(p);
  }

  unit_assert_equal(n, 0u);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @note: "parent directories must already exist" */
  unit_begin("xFileOpen - CREATE with a missing parent fails, makes nothing");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  unit_assert_not_ok(ct_try_create(vol, "/nodir/x.txt"));
  unit_assert_false(ct_exists(vol, "/x.txt"));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileOpen - CREATE below a file fails, file intact");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 56u);
  unit_assert_true(ct_put(vol, "/f.bin", ct_a, 5000u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(ct_try_create(vol, "/f.bin/x.txt"));
  unit_assert_true(ct_check(vol, "/f.bin", ct_a, 5000u));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* xDirOpen: "The path must refer to a directory, not a file"; the converse
   * holds for files: a file handle on a directory would rewrite its entries */
  unit_begin("xFileOpen - refuses to open a directory for reading");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  f = null;
  r = xFileOpen(&f, vol, CT_PATH("/d"), FS_MODE_READ);
  unit_assert_not_ok(r);
  unit_assert_null(f);

  if(null != f) {
    (void) xFileClose(f);
  }

  unit_end();


  unit_begin("xFileOpen - writing through a directory path is refused");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 57u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/d/in.txt", ct_a, 64u));
  f = null;
  r = xFileOpen(&f, vol, CT_PATH("/d"), FS_MODE_READ | FS_MODE_WRITE);

  if(OK(r) && (null != f)) {
    memset(ct_b, 'Z', 128u);
    (void) xFileWrite(f, 128u, ct_b);
    (void) xFileClose(f);
  }

  unit_assert_not_ok(r);
  unit_assert_true(ct_check(vol, "/d/in.txt", ct_a, 64u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileOpen - '/' is refused and the root stays intact");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 58u);
  unit_assert_true(ct_put(vol, "/first.txt", ct_a, 64u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(ct_try_create(vol, "/"));
  unit_assert_true(ct_check(vol, "/first.txt", ct_a, 64u));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileOpen - an empty path is refused, root intact");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 59u);
  unit_assert_true(ct_put(vol, "/first.txt", ct_a, 64u));
  h0 = ct_disk_hash();
  f = null;
  r = xFileOpen(&f, vol, CT_PATH(""), FS_MODE_READ);

  if(null != f) {
    (void) xFileClose(f);
  }

  unit_assert_not_ok(r);
  unit_assert_not_ok(ct_try_create(vol, ""));
  unit_assert_true(ct_check(vol, "/first.txt", ct_a, 64u));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* POSIX (which xFileOpen says its paths follow): a trailing slash names a
   * directory, so it never resolves to a file */
  unit_begin("xFileOpen - a file path with a trailing slash is refused");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 64u, 60u);
  unit_assert_true(ct_put(vol, "/f.txt", ct_a, 64u));
  f = null;
  r = xFileOpen(&f, vol, CT_PATH("/f.txt/"), FS_MODE_READ);

  if(null != f) {
    (void) xFileClose(f);
  }

  unit_assert_not_ok(r);
  unit_end();


  unit_begin("xFileOpen - CREATE with a trailing slash makes nothing");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  unit_assert_not_ok(ct_try_create(vol, "/new.txt/"));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* POSIX: "a//b" is "a/b", "a/./b" is "a/b" and "a/x/../b" is "a/b". Each
   * is either resolved that way or refused without changing anything. */
  unit_begin("xFileOpen - '//' acts as '/' or is refused");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  h0 = ct_disk_hash();
  r = ct_try_create(vol, "/d//x.txt");

  if(OK(r)) {
    unit_assert_true(ct_exists(vol, "/d/x.txt"));
    unit_assert_false(ct_exists(vol, "/x.txt"));
  } else {
    unit_assert_equal(ct_disk_hash(), h0);
  }

  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileOpen - a '.' component stays in the directory");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  h0 = ct_disk_hash();
  r = ct_try_create(vol, "/d/./x.txt");

  if(OK(r)) {
    unit_assert_true(ct_exists(vol, "/d/x.txt"));
    unit_assert_false(ct_exists(vol, "/x.txt"));
  } else {
    unit_assert_equal(ct_disk_hash(), h0);
  }

  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileOpen - a '..' component goes to the parent");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/e")));
  h0 = ct_disk_hash();
  r = ct_try_create(vol, "/d/../e/y.txt");

  if(OK(r)) {
    unit_assert_true(ct_exists(vol, "/e/y.txt"));
    unit_assert_false(ct_exists(vol, "/y.txt"));
  } else {
    unit_assert_equal(ct_disk_hash(), h0);
  }

  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* CONFIG_FS_MAX_PATH_LENGTH: the longest path the filesystem accepts.
   * The directories are built on the disk directly (see ct_raw_mkdir()). */
  unit_begin("xFileOpen - a path of exactly the maximum length works");
  unit_assert_true(ct_fresh(&vol));
  ct_long_path(CONFIG_FS_MAX_PATH_LENGTH, &dirs);
  unit_assert_equal(strlen(ct_path), CONFIG_FS_MAX_PATH_LENGTH);
  unit_assert_true(0u != ct_raw_deep(dirs));
  ct_fill(ct_a, 64u, 61u);
  unit_assert_true(ct_put(vol, ct_path, ct_a, 64u));
  unit_assert_true(ct_check(vol, ct_path, ct_a, 64u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileOpen - a path one byte too long is refused");
  unit_assert_true(ct_fresh(&vol));
  ct_long_path(CONFIG_FS_MAX_PATH_LENGTH + 1u, &dirs);
  unit_assert_equal(strlen(ct_path), CONFIG_FS_MAX_PATH_LENGTH + 1u);
  unit_assert_true(0u != ct_raw_deep(dirs));
  h0 = ct_disk_hash();
  unit_assert_not_ok(ct_try_create(vol, ct_path));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xDirMake - a path one byte too long is refused");
  unit_assert_true(ct_fresh(&vol));
  ct_long_path(CONFIG_FS_MAX_PATH_LENGTH + 1u, &dirs);
  unit_assert_true(0u != ct_raw_deep(dirs));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH(ct_path)));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* A path longer than CONFIG_FS_PATH_BUFFER_SIZE once overflowed a stack
   * buffer in xFileOpen() and xDirMake(); it must be refused cleanly */
  unit_begin("xFileOpen - a 400-byte path is refused without overflow");
  unit_assert_true(ct_fresh(&vol));
  ct_long_path(400u, &dirs);
  h0 = ct_disk_hash();
  f = null;
  unit_assert_not_ok(xFileOpen(&f, vol, CT_PATH(ct_path), FS_MODE_READ | FS_MODE_WRITE | FS_MODE_CREATE));
  unit_assert_null(f);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xDirMake - a 400-byte path is refused without overflow");
  unit_assert_true(ct_fresh(&vol));
  ct_long_path(400u, &dirs);
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH(ct_path)));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();
}


/* ============================================================================
 * xFileClose()
 * ============================================================================
 */
static void ct_section_close(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t k0 = 0u;
  Word_t h0 = 0u;


  unit_print("--- FS contract: xFileClose ---");


  unit_begin("xFileClose - returns the handle's kernel memory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 71u);
  unit_assert_true(ct_put(vol, "/c.txt", ct_a, 100u));
  k0 = ct_kernel_free();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/c.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_true(ct_kernel_free() < k0);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  unit_begin("xFileClose - a read-only handle writes nothing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 9000u, 72u);
  unit_assert_true(ct_put(vol, "/c.bin", ct_a, 9000u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/c.bin"), FS_MODE_READ));
  unit_assert_true(ct_read_eq(f, 5000u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @note: "Closing a file that was opened for writing commits the final
   * file size to the directory entry." */
  unit_begin("xFileClose - commits the final size to the directory entry");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 6000u, 73u);
  unit_assert_true(ct_put(vol, "/c.bin", ct_a, 1000u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/c.bin"), FS_MODE_APPEND));
  unit_assert_ok(xFileWrite(f, 5000u, ct_a + 1000));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/c.bin"), 6000u);
  unit_assert_true(ct_check(vol, "/c.bin", ct_a, 6000u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileClose - an unmodified READ|WRITE handle writes nothing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 74u);
  unit_assert_true(ct_put(vol, "/c.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/c.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 50u, FS_SEEK_SET));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();
}


/* ============================================================================
 * File sizes around the sector and cluster boundaries
 * ============================================================================
 */
static void ct_size_case(const char *name_, Word_t size_) {
  Volume_t *vol = null;
  Word_t f0 = 0u;


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_fat_free();
  ct_fill(ct_a, size_, size_ + 11u);
  unit_assert_true(ct_put(vol, "/size.bin", ct_a, size_));
  unit_assert_equal(ct_info_size(vol, "/size.bin"), size_);
  unit_assert_true(ct_check(vol, "/size.bin", ct_a, size_));
  unit_assert_equal(f0 - ct_fat_free(), CT_CLUSTERS(size_));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


static void ct_section_sizes(void) {
  static const Word_t sizes[] = {
    1u, 511u, 512u, 513u, 4095u, 4096u, 4097u, 8192u, 12289u
  };
  Volume_t *vol = null;
  Word_t i = 0u;
  Word_t ok = 0u;


  unit_print("--- FS contract: file sizes ---");
  ct_size_case("Round trip - 0 bytes", 0u);
  ct_size_case("Round trip - 1 byte", 1u);
  ct_size_case("Round trip - one sector minus one byte", CT_SECTOR_BYTES - 1u);
  ct_size_case("Round trip - exactly one sector", CT_SECTOR_BYTES);
  ct_size_case("Round trip - one sector plus one byte", CT_SECTOR_BYTES + 1u);
  ct_size_case("Round trip - one cluster minus one byte", CT_CLUSTER_BYTES - 1u);
  ct_size_case("Round trip - exactly one cluster", CT_CLUSTER_BYTES);
  ct_size_case("Round trip - one cluster plus one byte", CT_CLUSTER_BYTES + 1u);
  ct_size_case("Round trip - two clusters minus one byte", (2u * CT_CLUSTER_BYTES) - 1u);
  ct_size_case("Round trip - exactly two clusters", 2u * CT_CLUSTER_BYTES);
  ct_size_case("Round trip - two clusters plus one byte", (2u * CT_CLUSTER_BYTES) + 1u);
  ct_size_case("Round trip - three clusters plus one byte", (3u * CT_CLUSTER_BYTES) + 1u);
  ct_size_case("Round trip - ten clusters", CT_BIG);


  unit_begin("Round trip - every size survives unmount and remount");
  unit_assert_true(ct_fresh(&vol));

  for(i = 0u; i < (sizeof(sizes) / sizeof(sizes[0])); i++) {
    sprintf(ct_path, "/p%lu.bin", (unsigned long) i);
    ct_fill(ct_a, sizes[i], i + 200u);
    ok += ct_put(vol, ct_path, ct_a, sizes[i]) ? 1u : 0u;
  }

  unit_assert_equal(ok, sizeof(sizes) / sizeof(sizes[0]));
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  ok = 0u;

  for(i = 0u; i < (sizeof(sizes) / sizeof(sizes[0])); i++) {
    sprintf(ct_path, "/p%lu.bin", (unsigned long) i);
    ct_fill(ct_a, sizes[i], i + 200u);
    ok += ct_check(vol, ct_path, ct_a, sizes[i]) ? 1u : 0u;
  }

  unit_assert_equal(ok, sizeof(sizes) / sizeof(sizes[0]));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


/* ============================================================================
 * xFileWrite()
 * ============================================================================
 */
static void ct_section_write(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t f0 = 0u;
  Word_t h0 = 0u;
  Word_t i = 0u;
  Word_t ok = 0u;


  unit_print("--- FS contract: xFileWrite ---");


  /* @note: "After a successful write, the file position advances by size_
   * bytes." The next write continues there, in the next cluster. */
  unit_begin("xFileWrite - two cluster-sized writes keep both clusters");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 2u * CT_CLUSTER_BYTES, 81u);
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/w.bin"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_ok(xFileWrite(f, CT_CLUSTER_BYTES, ct_a));
  unit_assert_ok(xFileWrite(f, CT_CLUSTER_BYTES, ct_a + CT_CLUSTER_BYTES));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/w.bin", ct_a, 2u * CT_CLUSTER_BYTES));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileWrite - 512-byte writes across a cluster boundary");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 2u * CT_CLUSTER_BYTES, 82u);
  unit_assert_true(ct_put_chunks(vol, "/w.bin", ct_a, 2u * CT_CLUSTER_BYTES, CT_SECTOR_BYTES));
  unit_assert_true(ct_check(vol, "/w.bin", ct_a, 2u * CT_CLUSTER_BYTES));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileWrite - one-byte writes across a cluster boundary");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, CT_CLUSTER_BYTES + 4u, 83u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/w.bin"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_ok(xFileWrite(f, CT_CLUSTER_BYTES - 2u, ct_a));
  ok = 0u;

  for(i = 0u; i < 6u; i++) {
    ok += OK(xFileWrite(f, 1u, ct_a + CT_CLUSTER_BYTES - 2u + i)) ? 1u : 0u;
  }

  unit_assert_equal(ok, 6u);
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/w.bin", ct_a, CT_CLUSTER_BYTES + 4u));
  unit_end();


  unit_begin("xFileWrite - odd-sized writes fill ten clusters exactly");
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_fat_free();
  ct_fill(ct_a, CT_BIG, 84u);
  unit_assert_true(ct_put_chunks(vol, "/w.bin", ct_a, CT_BIG, CT_CHUNK));
  unit_assert_true(ct_check(vol, "/w.bin", ct_a, CT_BIG));
  unit_assert_equal(f0 - ct_fat_free(), CT_CLUSTERS(CT_BIG));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileWrite - overwrite in the middle across a boundary");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3u * CT_CLUSTER_BYTES, 85u);
  ct_fill(ct_b, 300u, 86u);
  unit_assert_true(ct_put(vol, "/w.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/w.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, CT_CLUSTER_BYTES - 96u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 300u, ct_b));
  unit_assert_equal(ct_tell(f), CT_CLUSTER_BYTES + 204u);
  unit_assert_equal(ct_size(f), 3u * CT_CLUSTER_BYTES);
  unit_assert_ok(xFileClose(f));
  memcpy(ct_a + CT_CLUSTER_BYTES - 96u, ct_b, 300u);
  unit_assert_true(ct_check(vol, "/w.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileWrite - overwrite ending on a boundary, then more");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3u * CT_CLUSTER_BYTES, 87u);
  ct_fill(ct_b, 196u, 88u);
  unit_assert_true(ct_put(vol, "/w.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/w.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, CT_CLUSTER_BYTES - 96u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 96u, ct_b));
  unit_assert_ok(xFileWrite(f, 100u, ct_b + 96));
  unit_assert_ok(xFileClose(f));
  memcpy(ct_a + CT_CLUSTER_BYTES - 96u, ct_b, 196u);
  unit_assert_true(ct_check(vol, "/w.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  unit_end();


  unit_begin("xFileWrite - leaves a neighbouring file untouched");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 89u);
  ct_fill(ct_b, 5000u, 90u);
  unit_assert_true(ct_put(vol, "/a.bin", ct_a, 5000u));
  unit_assert_true(ct_put(vol, "/b.bin", ct_b, 5000u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/a.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 1000u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 2000u, ct_a + 3000));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_END));
  unit_assert_ok(xFileWrite(f, 5000u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/b.bin", ct_b, 5000u));
  unit_assert_equal(ct_info_size(vol, "/a.bin"), 10000u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* xFileSeek @warning: "Seeking beyond the end of the file and then
   * writing creates a sparse file with undefined data in the gap." */
  unit_begin("xFileWrite - write after seeking past the end: valid file");
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_fat_free();
  ct_fill(ct_a, 100u, 91u);
  ct_fill(ct_b, 50u, 92u);
  unit_assert_true(ct_put(vol, "/g.bin", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/g.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 10000u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 50u, ct_b));
  unit_assert_equal(ct_size(f), 10050u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/g.bin"), 10050u);
  unit_assert_equal(f0 - ct_fat_free(), CT_CLUSTERS(10050u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/g.bin"), FS_MODE_READ));
  unit_assert_true(ct_read_eq(f, 100u, ct_a));
  unit_assert_ok(xFileSeek(f, 10000u, FS_SEEK_SET));
  unit_assert_true(ct_read_eq(f, 50u, ct_b));
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* The bytes between the old end and a write past it must not expose the
   * data another file left in the reused clusters */
  unit_begin("xFileWrite - the gap after seeking past the end reads as zeros");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3u * CT_CLUSTER_BYTES, 95u);
  unit_assert_true(ct_put(vol, "/old.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/old.bin")));
  memset(ct_b, 0, 10050u);
  ct_fill(ct_b, 10u, 96u);
  ct_fill(ct_b + 10000, 50u, 97u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/g.bin"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_ok(xFileWrite(f, 10u, ct_b));
  unit_assert_ok(xFileSeek(f, 10000u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 50u, ct_b + 10000));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/g.bin", ct_b, 10050u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @warning: "Attempting to write to a read-only file will fail." */
  unit_begin("xFileWrite - refused on a read-only handle");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 93u);
  unit_assert_true(ct_put(vol, "/ro.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/ro.txt"), FS_MODE_READ));
  unit_assert_not_ok(xFileWrite(f, 10u, ct_b));
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_equal(ct_size(f), 100u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @param file_: "opened with FS_MODE_WRITE or FS_MODE_APPEND permission" */
  unit_begin("xFileWrite - refused on a CREATE-only handle");
  unit_assert_true(ct_fresh(&vol));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/co.txt"), FS_MODE_CREATE));
  unit_assert_not_ok(xFileWrite(f, 10u, ct_b));
  unit_assert_equal(ct_size(f), 0u);
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileWrite - zero bytes changes neither file nor position");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 94u);
  unit_assert_true(ct_put(vol, "/z.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/z.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 40u, FS_SEEK_SET));
  (void) xFileWrite(f, 0u, ct_b);
  unit_assert_equal(ct_tell(f), 40u);
  unit_assert_equal(ct_size(f), 100u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @note: "The data_ buffer is not modified by xFileWrite()." */
  unit_begin("xFileWrite - does not modify the caller's buffer");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 9000u, 95u);
  ct_fill(ct_b, 9000u, 95u);
  unit_assert_true(ct_put(vol, "/buf.bin", ct_a, 9000u));
  unit_assert_equal(memcmp(ct_a, ct_b, 9000u), 0);
  unit_end();


  unit_begin("xFileWrite - position and size advance by exactly size_");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 4124u, 96u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/pos.bin"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_ok(xFileWrite(f, 123u, ct_a));
  unit_assert_equal(ct_tell(f), 123u);
  unit_assert_ok(xFileWrite(f, 4000u, ct_a + 123));
  unit_assert_equal(ct_tell(f), 4123u);
  unit_assert_ok(xFileWrite(f, 1u, ct_a + 4123));
  unit_assert_equal(ct_tell(f), 4124u);
  unit_assert_equal(ct_size(f), 4124u);
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/pos.bin", ct_a, 4124u));
  unit_end();
}


/* ============================================================================
 * xFileRead()
 * ============================================================================
 */
static void ct_section_read(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Byte_t *d = null;
  Word_t i = 0u;
  Word_t ok = 0u;
  Word_t h0 = 0u;
  Return_t r = ReturnOK;


  unit_print("--- FS contract: xFileRead ---");


  /* @note: "Reading 0 bytes or reading past EOF is not an error—it returns
   * ReturnOK with zero bytes allocated." */
  unit_begin("xFileRead - at end of file returns OK and no data");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 101u);
  unit_assert_true(ct_put(vol, "/r.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/r.txt"), FS_MODE_READ));
  unit_assert_true(ct_read_eq(f, 100u, ct_a));
  d = null;
  r = xFileRead(f, 10u, &d);

  if(null != d) {
    (void) xMemFree((Addr_t *) d);
  }

  unit_assert_ok(r);
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileRead - an empty file returns OK and no data");
  unit_assert_true(ct_fresh(&vol));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/e.txt"), FS_MODE_CREATE | FS_MODE_READ | FS_MODE_WRITE));
  d = null;
  r = xFileRead(f, 10u, &d);

  if(null != d) {
    (void) xMemFree((Addr_t *) d);
  }

  unit_assert_ok(r);
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileRead - zero bytes returns OK and moves nothing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 102u);
  unit_assert_true(ct_put(vol, "/r.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/r.txt"), FS_MODE_READ));
  d = null;
  r = xFileRead(f, 0u, &d);

  if(null != d) {
    (void) xMemFree((Addr_t *) d);
  }

  unit_assert_ok(r);
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_true(ct_read_eq(f, 10u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "the file position advances by the number of bytes read.
   * Subsequent reads continue from the new position." */
  unit_begin("xFileRead - cluster-sized reads return each cluster");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3u * CT_CLUSTER_BYTES, 103u);
  unit_assert_true(ct_put(vol, "/r.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  unit_assert_true(ct_get_chunks(vol, "/r.bin", ct_a, 3u * CT_CLUSTER_BYTES, CT_CLUSTER_BYTES));
  unit_end();


  unit_begin("xFileRead - 512-byte reads across a cluster boundary");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 2u * CT_CLUSTER_BYTES, 104u);
  unit_assert_true(ct_put(vol, "/r.bin", ct_a, 2u * CT_CLUSTER_BYTES));
  unit_assert_true(ct_get_chunks(vol, "/r.bin", ct_a, 2u * CT_CLUSTER_BYTES, CT_SECTOR_BYTES));
  unit_end();


  unit_begin("xFileRead - one-byte reads across a cluster boundary");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 2u * CT_CLUSTER_BYTES, 105u);
  unit_assert_true(ct_put(vol, "/r.bin", ct_a, 2u * CT_CLUSTER_BYTES));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/r.bin"), FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, CT_CLUSTER_BYTES - 2u, FS_SEEK_SET));
  ok = 0u;

  for(i = 0u; i < 4u; i++) {
    ok += ct_read_eq(f, 1u, ct_a + CT_CLUSTER_BYTES - 2u + i) ? 1u : 0u;
  }

  unit_assert_equal(ok, 4u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileRead - odd-sized reads return ten clusters");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, CT_BIG, 106u);
  unit_assert_true(ct_put(vol, "/r.bin", ct_a, CT_BIG));
  unit_assert_true(ct_get_chunks(vol, "/r.bin", ct_a, CT_BIG, 1000u));
  unit_end();


  /* @param size_: "Actual bytes read may be less if end-of-file is reached" */
  unit_begin("xFileRead - a read past the end returns the rest");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 107u);
  unit_assert_true(ct_put(vol, "/r.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/r.txt"), FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 90u, FS_SEEK_SET));
  d = null;
  unit_assert_ok(xFileRead(f, 50u, &d));
  unit_assert_not_null(d);

  if(null != d) {
    unit_assert_equal(memcmp(d, ct_a + 90, 10u), 0);
    (void) xMemFree((Addr_t *) d);
  }

  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @warning: "Attempting to read from a write-only file will fail." */
  unit_begin("xFileRead - refused on a write-only handle");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 108u);
  unit_assert_true(ct_put(vol, "/w.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/w.txt"), FS_MODE_WRITE));
  d = null;
  r = xFileRead(f, 10u, &d);

  if(null != d) {
    (void) xMemFree((Addr_t *) d);
  }

  unit_assert_not_ok(r);
  unit_assert_null(d);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileRead - refused on an append-only handle");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 109u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/a.txt"), FS_MODE_APPEND));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_SET));
  d = null;
  r = xFileRead(f, 10u, &d);

  if(null != d) {
    (void) xMemFree((Addr_t *) d);
  }

  unit_assert_not_ok(r);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @param data_: "Memory is allocated from user heap and must be freed with
   * xMemFree() after use." */
  unit_begin("xFileRead - the buffer is heap memory freed by xMemFree");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 110u);
  unit_assert_true(ct_put(vol, "/h.bin", ct_a, 5000u));
  h0 = ct_heap_free();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/h.bin"), FS_MODE_READ));
  d = null;
  unit_assert_ok(xFileRead(f, 5000u, &d));
  unit_assert_true(ct_heap_free() < h0);
  unit_assert_ok(xMemFree((Addr_t *) d));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_heap_free(), h0);
  unit_end();
}


/* ============================================================================
 * xFileSeek(), xFileTell(), xFileEOF() and xFileGetSize()
 * ============================================================================
 */
#define CT_SEEK_SIZE ((3u * CT_CLUSTER_BYTES) + 100u)


static Base_t ct_seek_file(Volume_t **vol_, File_t **f_, Byte_t mode_) {
  *f_ = null;
  ct_fill(ct_a, CT_SEEK_SIZE, 120u);

  return(ct_fresh(vol_) && ct_put(*vol_, "/s.bin", ct_a, CT_SEEK_SIZE) && OK(xFileOpen(f_, *vol_, CT_PATH("/s.bin"), mode_)) && (null != *f_));
}


static void ct_section_seek(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t h0 = 0u;
  Return_t r = ReturnOK;


  unit_print("--- FS contract: xFileSeek, xFileTell, xFileEOF, xFileGetSize ---");


  unit_begin("xFileSeek - SET 0 returns to the first byte");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_true(ct_read_eq(f, 500u, ct_a));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_SET));
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_true(ct_read_eq(f, 10u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSeek - SET to the middle reads from there");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 5000u, FS_SEEK_SET));
  unit_assert_equal(ct_tell(f), 5000u);
  unit_assert_true(ct_read_eq(f, 100u, ct_a + 5000));
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSeek - SET exactly to cluster boundaries");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, CT_CLUSTER_BYTES, FS_SEEK_SET));
  unit_assert_true(ct_read_eq(f, 10u, ct_a + CT_CLUSTER_BYTES));
  unit_assert_ok(xFileSeek(f, 2u * CT_CLUSTER_BYTES, FS_SEEK_SET));
  unit_assert_true(ct_read_eq(f, 10u, ct_a + (2u * CT_CLUSTER_BYTES)));
  unit_assert_ok(xFileSeek(f, 3u * CT_CLUSTER_BYTES, FS_SEEK_SET));
  unit_assert_true(ct_read_eq(f, 10u, ct_a + (3u * CT_CLUSTER_BYTES)));
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSeek - SET to the end: EOF true, size unchanged");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, CT_SEEK_SIZE, FS_SEEK_SET));
  unit_assert_equal(ct_tell(f), CT_SEEK_SIZE);
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_equal(ct_size(f), CT_SEEK_SIZE);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSeek - CUR moves forward from the position");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 1000u, FS_SEEK_SET));
  unit_assert_ok(xFileSeek(f, 3500u, FS_SEEK_CUR));
  unit_assert_equal(ct_tell(f), 4500u);
  unit_assert_true(ct_read_eq(f, 10u, ct_a + 4500));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_CUR));
  unit_assert_equal(ct_tell(f), 4510u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "For FS_SEEK_CUR, offset_ can be negative to move backwards" */
  unit_begin("xFileSeek - CUR moves backward with a negative offset");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 5000u, FS_SEEK_SET));
  unit_assert_ok(xFileSeek(f, (Word_t) (0u - 1000u), FS_SEEK_CUR));
  unit_assert_equal(ct_tell(f), 4000u);
  unit_assert_true(ct_read_eq(f, 10u, ct_a + 4000));
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSeek - END with a negative offset");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, (Word_t) (0u - 10u), FS_SEEK_END));
  unit_assert_equal(ct_tell(f), CT_SEEK_SIZE - 10u);
  unit_assert_true(ct_read_eq(f, 10u, ct_a + CT_SEEK_SIZE - 10u));
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @return: ReturnError for an "invalid origin value" */
  unit_begin("xFileSeek - an invalid origin is refused, position kept");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 700u, FS_SEEK_SET));
  unit_assert_not_ok(xFileSeek(f, 1u, 3u));
  unit_assert_not_ok(xFileSeek(f, 1u, 0xFFu));
  unit_assert_equal(ct_tell(f), 700u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @return: ReturnError if the "resulting position would be before start
   * of file" */
  unit_begin("xFileSeek - CUR before the start is refused");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 100u, FS_SEEK_SET));
  unit_assert_not_ok(xFileSeek(f, (Word_t) (0u - 200u), FS_SEEK_CUR));
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSeek - END before the start is refused");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 100u, FS_SEEK_SET));
  unit_assert_not_ok(xFileSeek(f, (Word_t) (0u - (CT_SEEK_SIZE + 1u)), FS_SEEK_END));
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSeek - before the start on a READ|WRITE handle");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 100u, FS_SEEK_SET));
  unit_assert_not_ok(xFileSeek(f, (Word_t) (0u - 200u), FS_SEEK_CUR));
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/s.bin", ct_a, CT_SEEK_SIZE));
  unit_end();


  /* @note: "After a seek operation, the next read or write occurs at the new
   * position. The position indicator is updated immediately." A seek that
   * returns ReturnOK has moved to the position asked for. */
  unit_begin("xFileSeek - past the end on a read handle reports truly");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  r = xFileSeek(f, CT_SEEK_SIZE + 100u, FS_SEEK_SET);

  if(OK(r)) {
    unit_assert_equal(ct_tell(f), CT_SEEK_SIZE + 100u);
  } else {
    unit_assert_equal(ct_tell(f), 0u);
  }

  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "Seeking does not change the file size." */
  unit_begin("xFileSeek - seeking past the end does not change the size");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  h0 = ct_disk_hash();
  unit_assert_ok(xFileSeek(f, CT_SEEK_SIZE + 5000u, FS_SEEK_SET));
  unit_assert_equal(ct_size(f), CT_SEEK_SIZE);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/s.bin"), CT_SEEK_SIZE);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileSeek - END of a whole-cluster file, then write");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, (2u * CT_CLUSTER_BYTES) + 100u, 121u);
  unit_assert_true(ct_put(vol, "/e.bin", ct_a, 2u * CT_CLUSTER_BYTES));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/e.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_END));
  unit_assert_equal(ct_tell(f), 2u * CT_CLUSTER_BYTES);
  unit_assert_ok(xFileWrite(f, 100u, ct_a + (2u * CT_CLUSTER_BYTES)));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/e.bin", ct_a, (2u * CT_CLUSTER_BYTES) + 100u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileSeek - END of a partial-cluster file, then write");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5100u, 122u);
  unit_assert_true(ct_put(vol, "/e.bin", ct_a, 5000u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/e.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_END));
  unit_assert_ok(xFileWrite(f, 100u, ct_a + 5000));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/e.bin", ct_a, 5100u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileTell - follows every read, write and seek");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 123u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/t.bin"), FS_MODE_CREATE | FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_equal(ct_tell(f), 0u);
  unit_assert_ok(xFileWrite(f, 100u, ct_a));
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_ok(xFileSeek(f, 10u, FS_SEEK_SET));
  unit_assert_equal(ct_tell(f), 10u);
  unit_assert_true(ct_read_eq(f, 20u, ct_a + 10));
  unit_assert_equal(ct_tell(f), 30u);
  unit_assert_ok(xFileWrite(f, 5u, ct_a + 30));
  unit_assert_equal(ct_tell(f), 35u);
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_END));
  unit_assert_equal(ct_tell(f), 100u);
  unit_assert_ok(xFileSeek(f, (Word_t) (0u - 50u), FS_SEEK_CUR));
  unit_assert_equal(ct_tell(f), 50u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "When a file is first opened with FS_MODE_APPEND, xFileTell()
   * will return the file size" */
  unit_begin("xFileTell - APPEND open reports the file size");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 777u, 124u);
  unit_assert_true(ct_put(vol, "/t.bin", ct_a, 777u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/t.bin"), FS_MODE_APPEND));
  unit_assert_equal(ct_tell(f), 777u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "Position equals size when all data has been read." */
  unit_begin("xFileEOF - false until the last byte is read");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 125u);
  unit_assert_true(ct_put(vol, "/eof.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/eof.txt"), FS_MODE_READ));
  unit_assert_equal(ct_eof(f), 0);
  unit_assert_true(ct_read_eq(f, 99u, ct_a));
  unit_assert_equal(ct_eof(f), 0);
  unit_assert_true(ct_read_eq(f, 1u, ct_a + 99));
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: seeking back "will clear the EOF condition" */
  unit_begin("xFileEOF - seeking back clears it");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 126u);
  unit_assert_true(ct_put(vol, "/eof.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/eof.txt"), FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_END));
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_ok(xFileSeek(f, 50u, FS_SEEK_SET));
  unit_assert_equal(ct_eof(f), 0);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "For files opened with FS_MODE_APPEND, EOF is initially true" */
  unit_begin("xFileEOF - true at once for APPEND");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 127u);
  unit_assert_true(ct_put(vol, "/eof.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/eof.txt"), FS_MODE_APPEND));
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileEOF - true for a new empty file");
  unit_assert_true(ct_fresh(&vol));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/new.txt"), FS_MODE_CREATE | FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_equal(ct_eof(f), 1);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "For files open for writing, the size may increase as write
   * operations extend the file." */
  unit_begin("xFileGetSize - follows each write before close");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 150u, 128u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/gs.txt"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_equal(ct_size(f), 0u);
  unit_assert_ok(xFileWrite(f, 100u, ct_a));
  unit_assert_equal(ct_size(f), 100u);
  unit_assert_ok(xFileWrite(f, 50u, ct_a + 100));
  unit_assert_equal(ct_size(f), 150u);
  unit_assert_ok(xFileSeek(f, 10u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 10u, ct_a + 10));
  unit_assert_equal(ct_size(f), 150u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/gs.txt"), 150u);
  unit_end();


  /* @note: "You can get the size at any time without affecting the current
   * read/write position." */
  unit_begin("xFileGetSize - independent of seek, read and position");
  unit_assert_true(ct_seek_file(&vol, &f, FS_MODE_READ));
  unit_assert_ok(xFileSeek(f, 300u, FS_SEEK_SET));
  unit_assert_true(ct_read_eq(f, 100u, ct_a + 300));
  unit_assert_equal(ct_size(f), CT_SEEK_SIZE);
  unit_assert_equal(ct_tell(f), 400u);
  unit_assert_ok(xFileClose(f));
  unit_end();
}


/* ============================================================================
 * xFileSync()
 * ============================================================================
 */
static void ct_section_sync(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t cl = 0u;
  Word_t sz = 0u;
  Word_t h0 = 0u;
  Word_t s = 0u;
  Base_t same = false;


  unit_print("--- FS contract: xFileSync ---");


  /* @brief and @details: data, FAT and "Directory entry is updated", "Data
   * is persistent even if system crashes after sync" */
  unit_begin("xFileSync - a new file is on the disk after sync");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 131u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sy.txt"), FS_MODE_CREATE | FS_MODE_WRITE));
  unit_assert_ok(xFileWrite(f, 100u, ct_a));
  unit_assert_ok(xFileSync(f));
  unit_assert_true(ct_raw_find(CT_ROOT, "SY      TXT", &cl, &sz));
  unit_assert_equal(sz, 100u);
  unit_assert_true(ct_exists(vol, "/sy.txt"));
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileSync - an existing file's new size is on the disk");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 200u, 132u);
  unit_assert_true(ct_put(vol, "/sy.txt", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sy.txt"), FS_MODE_APPEND));
  unit_assert_ok(xFileWrite(f, 100u, ct_a + 100));
  unit_assert_ok(xFileSync(f));
  cl = 0u;
  sz = 0u;
  unit_assert_true(ct_raw_find(CT_ROOT, "SY      TXT", &cl, &sz));
  unit_assert_equal(sz, 200u);
  same = (cl >= 2u) && (cl <= CT_LAST_CLUSTER) && ct_raw_read(ct_cluster_sector(cl), ct_sector) && (0 == memcmp(ct_sector, ct_a, 200u));
  unit_assert_true(same);
  unit_assert_ok(xFileClose(f));
  unit_end();


  /* @note: "xFileSync() does NOT close the file." */
  unit_begin("xFileSync - the file stays usable after sync");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 200u, 133u);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sy.txt"), FS_MODE_CREATE | FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileWrite(f, 100u, ct_a));
  unit_assert_ok(xFileSync(f));
  unit_assert_ok(xFileWrite(f, 100u, ct_a + 100));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_SET));
  unit_assert_true(ct_read_eq(f, 200u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/sy.txt", ct_a, 200u));
  unit_end();


  unit_begin("xFileSync - with nothing pending writes nothing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 134u);
  unit_assert_true(ct_put(vol, "/sy.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sy.txt"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSync(f));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @note: "For read-only files, xFileSync() has no effect" (the @return
   * text contradicts the ReturnOK the note promises, so only "no effect" is
   * checked) */
  unit_begin("xFileSync - on a read-only handle writes nothing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 135u);
  unit_assert_true(ct_put(vol, "/sy.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sy.txt"), FS_MODE_READ));
  (void) xFileSync(f);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileSync - an appended file is consistent on disk");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 9100u, 136u);
  unit_assert_true(ct_put(vol, "/sy.bin", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/sy.bin"), FS_MODE_APPEND));
  unit_assert_ok(xFileWrite(f, 9000u, ct_a + 100));
  unit_assert_ok(xFileSync(f));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  same = ct_raw_find(CT_ROOT, "SY      BIN", &cl, &sz) && (9100u == sz);

  for(s = 0u; same && (s < 4u); s++) {
    same = ct_raw_read(ct_cluster_sector(cl) + s, ct_sector) && (0 == memcmp(ct_sector, ct_a + (s * CT_SECTOR_BYTES), CT_SECTOR_BYTES));
  }

  unit_assert_true(same);
  unit_assert_ok(xFileClose(f));
  unit_end();
}


/* ============================================================================
 * xFileTruncate()
 * ============================================================================
 */
#define CT_TRUNC_SIZE ((3u * CT_CLUSTER_BYTES) + 100u)


static Base_t ct_trunc_file(Volume_t **vol_, File_t **f_, Byte_t mode_) {
  *f_ = null;
  ct_fill(ct_a, CT_TRUNC_SIZE, 140u);

  return(ct_fresh(vol_) && ct_put(*vol_, "/t.bin", ct_a, CT_TRUNC_SIZE) && OK(xFileOpen(f_, *vol_, CT_PATH("/t.bin"), mode_)) && (null != *f_));
}


static void ct_section_truncate(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t f0 = 0u;
  Word_t h0 = 0u;


  unit_print("--- FS contract: xFileTruncate ---");


  /* @note: "Freed clusters are returned to the free pool" (@details) */
  unit_begin("xFileTruncate - shrinking mid-cluster keeps the prefix");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileTruncate(f, 5000u));
  unit_assert_equal(ct_size(f), 5000u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/t.bin"), 5000u);
  unit_assert_true(ct_check(vol, "/t.bin", ct_a, 5000u));
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT - CT_CLUSTERS(5000u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileTruncate - to the current size changes nothing");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  h0 = ct_disk_hash();
  unit_assert_ok(xFileTruncate(f, CT_TRUNC_SIZE));
  unit_assert_equal(ct_size(f), CT_TRUNC_SIZE);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileTruncate - to an exact cluster multiple");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileTruncate(f, 2u * CT_CLUSTER_BYTES));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/t.bin", ct_a, 2u * CT_CLUSTER_BYTES));
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT - 2u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @note: "Truncating to zero is an efficient way to clear a file" */
  unit_begin("xFileTruncate - to zero frees every cluster");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileTruncate(f, 0u));
  unit_assert_equal(ct_size(f), 0u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/t.bin"), 0u);
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @warning: "The file position is not changed by truncation unless it
   * exceeds the new file size, in which case it is clamped to the new size." */
  unit_begin("xFileTruncate - clamps the position to the new size");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 10000u, FS_SEEK_SET));
  unit_assert_ok(xFileTruncate(f, 5000u));
  unit_assert_equal(ct_tell(f), 5000u);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileTruncate - position below the new size is kept");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 1000u, FS_SEEK_SET));
  unit_assert_ok(xFileTruncate(f, 5000u));
  unit_assert_equal(ct_tell(f), 1000u);
  unit_assert_true(ct_read_eq(f, 100u, ct_a + 1000));
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileTruncate - later writes never touch freed clusters");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  ct_fill(ct_b, 2u * CT_CLUSTER_BYTES, 141u);
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_END));
  unit_assert_ok(xFileTruncate(f, 5000u));
  unit_assert_true(ct_put(vol, "/n.bin", ct_b, 2u * CT_CLUSTER_BYTES));
  unit_assert_ok(xFileWrite(f, 10u, ct_a + 5000));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/n.bin", ct_b, 2u * CT_CLUSTER_BYTES));
  unit_assert_true(ct_check(vol, "/t.bin", ct_a, 5010u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileTruncate - write at the new end after shrinking");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  ct_fill(ct_b, 8000u, 142u);
  unit_assert_ok(xFileTruncate(f, 5000u));
  unit_assert_ok(xFileSeek(f, 5000u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 8000u, ct_b));
  unit_assert_ok(xFileClose(f));
  memcpy(ct_a + 5000, ct_b, 8000u);
  unit_assert_true(ct_check(vol, "/t.bin", ct_a, 13000u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @note: "Extending a file with xFileTruncate() allocates disk space" */
  unit_begin("xFileTruncate - extending allocates the clusters");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 143u);
  unit_assert_true(ct_put(vol, "/x.bin", ct_a, 100u));
  f0 = ct_fat_free();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/x.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileTruncate(f, 10000u));
  unit_assert_equal(ct_size(f), 10000u);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_info_size(vol, "/x.bin"), 10000u);
  unit_assert_equal(f0 - ct_fat_free(), CT_CLUSTERS(10000u) - 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileTruncate - extending keeps the existing bytes");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 144u);
  unit_assert_true(ct_put(vol, "/x.bin", ct_a, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/x.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileTruncate(f, 10000u));
  unit_assert_ok(xFileSeek(f, 0u, FS_SEEK_SET));
  unit_assert_true(ct_read_eq(f, 100u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("xFileTruncate - the extension reads as zeros");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3u * CT_CLUSTER_BYTES, 148u);
  unit_assert_true(ct_put(vol, "/old.bin", ct_a, 3u * CT_CLUSTER_BYTES));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/old.bin")));
  memset(ct_b, 0, 10000u);
  ct_fill(ct_b, 100u, 149u);
  unit_assert_true(ct_put(vol, "/x.bin", ct_b, 100u));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/x.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileTruncate(f, 10000u));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/x.bin", ct_b, 10000u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @return: ReturnError when the "file not open for writing" */
  unit_begin("xFileTruncate - refused on a read-only handle");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileTruncate(f, 10u));
  unit_assert_equal(ct_size(f), CT_TRUNC_SIZE);
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/t.bin", ct_a, CT_TRUNC_SIZE));
  unit_end();


  unit_begin("xFileTruncate - the shrink survives remount");
  unit_assert_true(ct_trunc_file(&vol, &f, FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileTruncate(f, 6000u));
  unit_assert_ok(xFileClose(f));
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_true(ct_check(vol, "/t.bin", ct_a, 6000u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


/* ============================================================================
 * xFileExists() and xFileGetInfo()
 * ============================================================================
 */
static void ct_section_exists_info(void) {
  Volume_t *vol = null;
  DirEntry_t *e = null;
  DirEntry_t *e2 = null;
  Base_t exists = true;
  Word_t cl = 0u;
  Word_t sz = 0u;
  Word_t h0 = 0u;
  Word_t k0 = 0u;
  Word_t r1 = 0u;
  Word_t r2 = 0u;
  Return_t r = ReturnOK;


  unit_print("--- FS contract: xFileExists, xFileGetInfo ---");


  unit_begin("xFileExists - true for an existing file");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 151u);
  unit_assert_true(ct_put(vol, "/ex.txt", ct_a, 10u));
  exists = false;
  unit_assert_ok(xFileExists(vol, CT_PATH("/ex.txt"), &exists));
  unit_assert_true(exists);
  unit_end();


  /* @return: "ReturnOK if query succeeded (regardless of whether file
   * exists)" */
  unit_begin("xFileExists - false and ReturnOK for a missing file");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  exists = true;
  unit_assert_ok(xFileExists(vol, CT_PATH("/none.txt"), &exists));
  unit_assert_false(exists);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @param exists_: "zero (false) if not found or path refers to a
   * directory"; @note: "returns true only for files, not directories" */
  unit_begin("xFileExists - false for a directory");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  exists = true;
  unit_assert_ok(xFileExists(vol, CT_PATH("/dir"), &exists));
  unit_assert_false(exists);
  unit_end();


  unit_begin("xFileExists - false for the root directory");
  unit_assert_true(ct_fresh(&vol));
  exists = true;
  unit_assert_ok(xFileExists(vol, CT_PATH("/"), &exists));
  unit_assert_false(exists);
  unit_end();


  unit_begin("xFileExists - an empty path is not a file");
  unit_assert_true(ct_fresh(&vol));
  exists = false;
  r = xFileExists(vol, CT_PATH(""), &exists);

  if(OK(r)) {
    unit_assert_false(exists);
  } else {
    unit_assert_not_ok(r);
  }

  unit_end();


  unit_begin("xFileExists - false for a file path with a trailing slash");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 152u);
  unit_assert_true(ct_put(vol, "/ex.txt", ct_a, 10u));
  exists = true;
  r = xFileExists(vol, CT_PATH("/ex.txt/"), &exists);

  if(OK(r)) {
    unit_assert_false(exists);
  } else {
    unit_assert_not_ok(r);
  }

  unit_end();


  unit_begin("xFileExists - false when the parent directory is missing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 153u);
  unit_assert_true(ct_put(vol, "/ex.txt", ct_a, 10u));
  exists = true;
  unit_assert_ok(xFileExists(vol, CT_PATH("/nodir/ex.txt"), &exists));
  unit_assert_false(exists);
  unit_end();


  unit_begin("xFileExists - false after the file is unlinked");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 154u);
  unit_assert_true(ct_put(vol, "/ex.txt", ct_a, 10u));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/ex.txt")));
  exists = true;
  unit_assert_ok(xFileExists(vol, CT_PATH("/ex.txt"), &exists));
  unit_assert_false(exists);
  unit_end();


  unit_begin("xFileGetInfo - file fields match the file exactly");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 155u);
  unit_assert_true(ct_put(vol, "/info.txt", ct_a, 5000u));
  unit_assert_true(ct_raw_find(CT_ROOT, "INFO    TXT", &cl, &sz));
  e = null;
  unit_assert_ok(xFileGetInfo(vol, CT_PATH("/info.txt"), &e));
  unit_assert_not_null(e);

  if(null != e) {
    unit_assert_true(ct_ieq((const char *) e->name, "INFO.TXT"));
    unit_assert_equal(e->size, 5000u);
    unit_assert_equal(e->firstCluster, cl);
    unit_assert_false(e->isDirectory);
    unit_assert_false(e->isReadOnly);
    unit_assert_false(e->isHidden);
    unit_assert_false(e->isSystem);
    (void) xMemFree((Addr_t *) e);
  }

  unit_end();


  /* @note: "The size field is 0 for directories" */
  unit_begin("xFileGetInfo - a directory has isDirectory and size 0");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  e = null;
  unit_assert_ok(xFileGetInfo(vol, CT_PATH("/dir"), &e));
  unit_assert_not_null(e);

  if(null != e) {
    unit_assert_true(ct_ieq((const char *) e->name, "DIR"));
    unit_assert_true(e->isDirectory);
    unit_assert_equal(e->size, 0u);
    (void) xMemFree((Addr_t *) e);
  }

  unit_end();


  unit_begin("xFileGetInfo - a missing path fails and allocates nothing");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_heap_free();
  k0 = ct_kernel_free();
  e = null;
  unit_assert_not_ok(xFileGetInfo(vol, CT_PATH("/none.txt"), &e));
  unit_assert_null(e);
  unit_assert_equal(ct_heap_free(), h0);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  /* @note: "The entry_ structure is populated with a copy ... Changes to
   * this structure do not affect the file on disk." */
  unit_begin("xFileGetInfo - the entry is an independent copy");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 300u, 156u);
  unit_assert_true(ct_put(vol, "/cp.txt", ct_a, 300u));
  h0 = ct_disk_hash();
  e = null;
  e2 = null;
  unit_assert_ok(xFileGetInfo(vol, CT_PATH("/cp.txt"), &e));
  unit_assert_ok(xFileGetInfo(vol, CT_PATH("/cp.txt"), &e2));
  unit_assert_true((null != e) && (null != e2) && (e != e2));

  if((null != e) && (null != e2)) {
    e->size = 1u;
    e->name[0] = 'Z';
    unit_assert_equal(e2->size, 300u);
    unit_assert_equal(ct_info_size(vol, "/cp.txt"), 300u);
  }

  if(null != e) {
    (void) xMemFree((Addr_t *) e);
  }

  if(null != e2) {
    (void) xMemFree((Addr_t *) e2);
  }

  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileGetInfo - finds files in nested directories");
  unit_assert_true(ct_fresh(&vol));
  r1 = ct_raw_mkdir(CT_ROOT, "R1         ");
  r2 = ct_raw_mkdir(r1, "R2         ");
  unit_assert_true((0u != r1) && (0u != r2));
  ct_fill(ct_a, 4500u, 157u);
  unit_assert_true(ct_put(vol, "/r1/r2/deep.bin", ct_a, 4500u));
  unit_assert_equal(ct_info_size(vol, "/r1/r2/deep.bin"), 4500u);
  unit_assert_equal(ct_info_isdir(vol, "/r1/r2"), 1);
  unit_assert_true(ct_raw_find(r2, "DEEP    BIN", null, &sz));
  unit_assert_equal(sz, 4500u);
  unit_assert_true(ct_check(vol, "/r1/r2/deep.bin", ct_a, 4500u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


/* ============================================================================
 * xFileUnlink()
 * ============================================================================
 */
static void ct_section_unlink(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t f0 = 0u;
  Word_t h0 = 0u;
  Return_t r = ReturnOK;


  unit_print("--- FS contract: xFileUnlink ---");


  /* @note: "Deleting a file frees its disk space immediately" */
  unit_begin("xFileUnlink - frees exactly the file's clusters");
  unit_assert_true(ct_fresh(&vol));
  f0 = ct_fat_free();
  ct_fill(ct_a, 9000u, 161u);
  unit_assert_true(ct_put(vol, "/u.bin", ct_a, 9000u));
  unit_assert_equal(f0 - ct_fat_free(), CT_CLUSTERS(9000u));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/u.bin")));
  unit_assert_equal(ct_fat_free(), f0);
  unit_assert_false(ct_exists(vol, "/u.bin"));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @return: ReturnError when the "file not found" */
  unit_begin("xFileUnlink - a missing file fails, disk unchanged");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 162u);
  unit_assert_true(ct_put(vol, "/keep.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileUnlink(vol, CT_PATH("/none.txt")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @note: "You cannot delete directories with xFileUnlink()." */
  unit_begin("xFileUnlink - refuses a directory");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileUnlink(vol, CT_PATH("/dir")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_equal(ct_info_isdir(vol, "/dir"), 1);
  unit_end();


  unit_begin("xFileUnlink - refuses the root and an empty path");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 163u);
  unit_assert_true(ct_put(vol, "/keep.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileUnlink(vol, CT_PATH("/")));
  unit_assert_not_ok(xFileUnlink(vol, CT_PATH("")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @warning: "Deleting an open file will fail." */
  unit_begin("xFileUnlink - refuses a file that is open");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 164u);
  unit_assert_true(ct_put(vol, "/open.bin", ct_a, 5000u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/open.bin"), FS_MODE_READ));
  r = xFileUnlink(vol, CT_PATH("/open.bin"));
  unit_assert_not_ok(r);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_read_eq(f, 5000u, ct_a));
  unit_assert_ok(xFileClose(f));
  unit_assert_true(ct_check(vol, "/open.bin", ct_a, 5000u));
  unit_end();


  unit_begin("xFileUnlink - removes only the named file");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3000u, 165u);
  ct_fill(ct_b, 3000u, 166u);
  unit_assert_true(ct_put(vol, "/a.bin", ct_a, 3000u));
  unit_assert_true(ct_put(vol, "/b.bin", ct_b, 3000u));
  unit_assert_true(ct_put(vol, "/c.bin", ct_a, 1000u));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/b.bin")));
  unit_assert_true(ct_check(vol, "/a.bin", ct_a, 3000u));
  unit_assert_true(ct_check(vol, "/c.bin", ct_a, 1000u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 2u);
  unit_assert_equal(ct_ls_has("B.BIN"), 0u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileUnlink - in a subdirectory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 167u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/sub")));
  unit_assert_true(ct_put(vol, "/sub/x.txt", ct_a, 100u));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/sub/x.txt")));
  unit_assert_false(ct_exists(vol, "/sub/x.txt"));
  unit_assert_equal(ct_ls(vol, "/sub"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 0u);
  unit_assert_ok(xDirRemove(vol, CT_PATH("/sub")));
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_end();


  unit_begin("xFileUnlink - the name can be used again for a new file");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 9000u, 168u);
  ct_fill(ct_b, 70u, 169u);
  unit_assert_true(ct_put(vol, "/re.bin", ct_a, 9000u));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/re.bin")));
  unit_assert_true(ct_put(vol, "/re.bin", ct_b, 70u));
  unit_assert_true(ct_check(vol, "/re.bin", ct_b, 70u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("RE.BIN"), 1u);
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT - 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


/* ============================================================================
 * xFileRename()
 * ============================================================================
 */
static void ct_section_rename(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t f0 = 0u;
  Word_t h0 = 0u;
  Word_t c0 = 0u;
  Word_t c1 = 0u;


  unit_print("--- FS contract: xFileRename ---");


  /* @note: "Rename is very efficient since it only updates directory
   * entries"; "File attributes and content are preserved during rename." */
  unit_begin("xFileRename - in the root keeps data, cluster and space");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 9000u, 171u);
  unit_assert_true(ct_put(vol, "/old.bin", ct_a, 9000u));
  unit_assert_true(ct_raw_find(CT_ROOT, "OLD     BIN", &c0, null));
  f0 = ct_fat_free();
  unit_assert_ok(xFileRename(vol, CT_PATH("/old.bin"), CT_PATH("/new.bin")));
  unit_assert_true(ct_check(vol, "/new.bin", ct_a, 9000u));
  unit_assert_false(ct_exists(vol, "/old.bin"));
  unit_assert_true(ct_raw_find(CT_ROOT, "NEW     BIN", &c1, null));
  unit_assert_equal(c1, c0);
  unit_assert_equal(ct_fat_free(), f0);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileRename - inside a subdirectory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 172u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/d/a.txt", ct_a, 100u));
  unit_assert_ok(xFileRename(vol, CT_PATH("/d/a.txt"), CT_PATH("/d/b.txt")));
  unit_assert_true(ct_check(vol, "/d/b.txt", ct_a, 100u));
  unit_assert_false(ct_exists(vol, "/d/a.txt"));
  unit_assert_equal(ct_ls(vol, "/d"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 1u);
  unit_end();


  /* oldPath_ and newPath_ are full paths; @warning: "The destination
   * directory must exist. Create directories with xDirMake() before moving
   * files into them." */
  unit_begin("xFileRename - moves a file into a subdirectory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 173u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  unit_assert_ok(xFileRename(vol, CT_PATH("/a.txt"), CT_PATH("/d/a.txt")));
  unit_assert_true(ct_check(vol, "/d/a.txt", ct_a, 100u));
  unit_assert_false(ct_exists(vol, "/a.txt"));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileRename - moves a file out of a subdirectory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 174u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/d/a.txt", ct_a, 100u));
  unit_assert_ok(xFileRename(vol, CT_PATH("/d/a.txt"), CT_PATH("/b.txt")));
  unit_assert_true(ct_check(vol, "/b.txt", ct_a, 100u));
  unit_assert_false(ct_exists(vol, "/d/a.txt"));
  unit_assert_false(ct_exists(vol, "/d/b.txt"));
  unit_end();


  /* @warning: "If a file already exists at newPath_, the rename operation
   * will fail." */
  unit_begin("xFileRename - onto an existing file fails, both intact");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 175u);
  ct_fill(ct_b, 200u, 176u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  unit_assert_true(ct_put(vol, "/b.txt", ct_b, 200u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileRename(vol, CT_PATH("/a.txt"), CT_PATH("/b.txt")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/a.txt", ct_a, 100u));
  unit_assert_true(ct_check(vol, "/b.txt", ct_b, 200u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("B.TXT"), 1u);
  unit_end();


  unit_begin("xFileRename - onto an existing directory fails");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 177u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileRename(vol, CT_PATH("/a.txt"), CT_PATH("/d")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_equal(ct_info_isdir(vol, "/d"), 1);
  unit_end();


  unit_begin("xFileRename - into a missing directory fails");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 178u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileRename(vol, CT_PATH("/a.txt"), CT_PATH("/nodir/a.txt")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/a.txt", ct_a, 100u));
  unit_end();


  /* @warning: "Renaming an open file will fail." */
  unit_begin("xFileRename - refuses a file that is open");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 179u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/a.txt"), FS_MODE_READ));
  unit_assert_not_ok(xFileRename(vol, CT_PATH("/a.txt"), CT_PATH("/b.txt")));
  unit_assert_ok(xFileClose(f));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileRename - a missing source fails, disk unchanged");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileRename(vol, CT_PATH("/none.txt"), CT_PATH("/b.txt")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_false(ct_exists(vol, "/b.txt"));
  unit_end();


  unit_begin("xFileRename - refuses a new name with illegal characters");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 180u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xFileRename(vol, CT_PATH("/a.txt"), CT_PATH("/a*b.txt")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xFileRename - to its own name keeps the file");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 181u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 100u));
  (void) xFileRename(vol, CT_PATH("/a.txt"), CT_PATH("/a.txt"));
  unit_assert_true(ct_check(vol, "/a.txt", ct_a, 100u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("A.TXT"), 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xFileRename - the new name survives remount");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 182u);
  unit_assert_true(ct_put(vol, "/a.bin", ct_a, 5000u));
  unit_assert_ok(xFileRename(vol, CT_PATH("/a.bin"), CT_PATH("/z.bin")));
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_true(ct_check(vol, "/z.bin", ct_a, 5000u));
  unit_assert_false(ct_exists(vol, "/a.bin"));
  unit_end();
}


/* ============================================================================
 * xDirMake()
 * ============================================================================
 */
static void ct_section_mkdir(void) {
  static const char illegal[] = "*?:<>|\"+,;=[]\\";
  Volume_t *vol = null;
  Word_t cl = 0u;
  Word_t r1 = 0u;
  Word_t h0 = 0u;
  Word_t i = 0u;
  Word_t n = 0u;
  Word_t dot = 0u;
  Word_t dotdot = 0u;
  char p[32];
  Return_t r = ReturnOK;


  unit_print("--- FS contract: xDirMake ---");


  unit_begin("xDirMake - creates a directory in the root");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  unit_assert_equal(ct_info_isdir(vol, "/dir"), 1);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("DIR"), 1u);
  unit_assert_equal(ct_ls(vol, "/dir"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 0u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* FAT32 spec: "." holds the directory's own cluster and ".." holds the
   * parent's, with 0 standing for the root directory */
  unit_begin("xDirMake - '.' is itself and '..' of a root child is 0");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  unit_assert_true(ct_raw_find(CT_ROOT, "DIR        ", &cl, null));
  unit_assert_true(ct_raw_find(cl, ".          ", &dot, null));
  unit_assert_true(ct_raw_find(cl, "..         ", &dotdot, null));
  unit_assert_equal(dot, cl);
  unit_assert_equal(dotdot, 0u);
  unit_end();


  unit_begin("xDirMake - '..' of a nested directory is its parent");
  unit_assert_true(ct_fresh(&vol));
  r1 = ct_raw_mkdir(CT_ROOT, "R1         ");
  unit_assert_true(0u != r1);
  unit_assert_ok(xDirMake(vol, CT_PATH("/r1/x")));
  cl = 0u;
  dotdot = 0u;
  unit_assert_true(ct_raw_find(r1, "X          ", &cl, null));
  unit_assert_true(ct_raw_find(cl, "..         ", &dotdot, null));
  unit_assert_equal(dotdot, r1);
  unit_end();


  /* @warning: "Parent directory must exist. Create parent directories
   * first if needed." */
  unit_begin("xDirMake - creates a directory two levels deep");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/a")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/a/b")));
  unit_assert_equal(ct_info_isdir(vol, "/a/b"), 1);
  unit_assert_equal(ct_ls(vol, "/a"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("B"), 1u);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("B"), 0u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xDirMake - creates a directory three levels deep");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/a")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/a/b")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/a/b/c")));
  unit_assert_equal(ct_info_isdir(vol, "/a/b/c"), 1);
  ct_fill(ct_a, 100u, 191u);
  unit_assert_true(ct_put(vol, "/a/b/c/f.txt", ct_a, 100u));
  unit_assert_true(ct_check(vol, "/a/b/c/f.txt", ct_a, 100u));
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @return: ReturnError when the name "already exists" */
  unit_begin("xDirMake - fails when the directory already exists");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH("/dir")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("DIR"), 1u);
  unit_end();


  unit_begin("xDirMake - fails when a file has the name");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 192u);
  unit_assert_true(ct_put(vol, "/name", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH("/name")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/name", ct_a, 100u));
  unit_end();


  unit_begin("xDirMake - fails when the parent is missing");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH("/nodir/x")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xDirMake - fails when the parent is a file");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 193u);
  unit_assert_true(ct_put(vol, "/f.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH("/f.txt/x")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xDirMake - refuses the root and the empty path");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH("/")));
  unit_assert_not_ok(xDirMake(vol, CT_PATH("")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 0u);
  unit_end();


  unit_begin("xDirMake - a trailing slash never makes a nameless entry");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  r = xDirMake(vol, CT_PATH("/t/"));

  if(OK(r)) {
    unit_assert_equal(ct_info_isdir(vol, "/t"), 1);
  } else {
    unit_assert_equal(ct_disk_hash(), h0);
  }

  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_blank(), 0u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xDirMake - refuses every character FAT forbids in names");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  n = 0u;

  for(i = 0u; '\0' != illegal[i]; i++) {
    sprintf(p, "/d%cx", illegal[i]);
    n += OK(xDirMake(vol, CT_PATH(p))) ? 1u : 0u;
  }

  unit_assert_equal(n, 0u);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xDirMake - a file can be created inside the new directory");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 6000u, 194u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/dir")));
  unit_assert_true(ct_put(vol, "/dir/f.bin", ct_a, 6000u));
  unit_assert_true(ct_check(vol, "/dir/f.bin", ct_a, 6000u));
  unit_assert_equal(ct_ls(vol, "/dir"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xDirMake - directories survive remount");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d1")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d2")));
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_equal(ct_info_isdir(vol, "/d1"), 1);
  unit_assert_equal(ct_info_isdir(vol, "/d2"), 1);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 2u);
  unit_end();
}


/* ============================================================================
 * xDirOpen(), xDirRead(), xDirRewind() and xDirClose()
 * ============================================================================
 */
#define CT_BIG_DIR_FILES 130u


/* /big with CT_BIG_DIR_FILES one-byte files: more entries than one cluster
 * holds (CT_CLUSTER_BYTES / 32) */
static Base_t ct_big_dir(Volume_t **vol_) {
  Word_t i = 0u;
  Byte_t b = 0x5Au;


  if(!ct_fresh(vol_) || ERROR(xDirMake(*vol_, CT_PATH("/big")))) {
    return(false);
  }

  for(i = 0u; i < CT_BIG_DIR_FILES; i++) {
    sprintf(ct_path, "/big/f%03lu.txt", (unsigned long) i);

    if(!ct_put(*vol_, ct_path, &b, 1u)) {
      return(false);
    }
  }

  return(true);
}


static Word_t ct_ls_each_once(Word_t first_, Word_t count_, Word_t skip_) {
  Word_t i = 0u;
  Word_t ok = 0u;
  char n[32];


  for(i = first_; i < (first_ + count_); i++) {
    sprintf(n, "F%03lu.TXT", (unsigned long) i);

    if(ct_ls_has(n) == ((i == skip_) ? 0u : 1u)) {
      ok++;
    }
  }

  return(ok);
}


static Byte_t ct_lfn_checksum(const char *name83_) {
  Byte_t sum = 0u;
  Word_t i = 0u;


  for(i = 0u; i < 11u; i++) {
    sum = (Byte_t) ((((sum & 1u) << 7) | (sum >> 1)) + (Byte_t) name83_[i]);
  }

  return(sum);
}


static void ct_section_dirs(void) {
  Volume_t *vol = null;
  Dir_t *d = null;
  Dir_t *d2 = null;
  DirEntry_t *e = null;
  Byte_t raw[CT_DIR_ENTRY];
  Word_t r1 = 0u;
  Word_t r2 = 0u;
  Word_t k0 = 0u;
  Word_t h0 = 0u;
  Word_t i = 0u;
  Return_t r = ReturnOK;


  unit_print("--- FS contract: xDirOpen, xDirRead, xDirRewind, xDirClose ---");


  /* @warning: "Opening a file path as a directory will fail." */
  unit_begin("xDirOpen - refuses a file path");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 201u);
  unit_assert_true(ct_put(vol, "/f.txt", ct_a, 10u));
  k0 = ct_kernel_free();
  d = null;
  unit_assert_not_ok(xDirOpen(&d, vol, CT_PATH("/f.txt")));
  unit_assert_null(d);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  unit_begin("xDirOpen - refuses a missing path");
  unit_assert_true(ct_fresh(&vol));
  k0 = ct_kernel_free();
  d = null;
  unit_assert_not_ok(xDirOpen(&d, vol, CT_PATH("/none")));
  unit_assert_null(d);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  unit_begin("xDirOpen - opens nested directories");
  unit_assert_true(ct_fresh(&vol));
  r1 = ct_raw_mkdir(CT_ROOT, "R1         ");
  r2 = ct_raw_mkdir(r1, "R2         ");
  unit_assert_true((0u != r1) && (0u != r2));
  ct_fill(ct_a, 10u, 202u);
  unit_assert_true(ct_put(vol, "/r1/r2/x.txt", ct_a, 10u));
  unit_assert_equal(ct_ls(vol, "/r1/r2"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 1u);
  unit_assert_equal(ct_ls_has("X.TXT"), 1u);
  unit_assert_equal(ct_ls(vol, "/r1"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 1u);
  unit_assert_equal(ct_ls_has("R2"), 1u);
  unit_end();


  unit_begin("xDirOpen - a trailing slash still opens the directory");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/sub")));
  ct_fill(ct_a, 10u, 203u);
  unit_assert_true(ct_put(vol, "/sub/x.txt", ct_a, 10u));
  unit_assert_equal(ct_ls(vol, "/sub/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("X.TXT"), 1u);
  unit_end();


  unit_begin("xDirOpen - an empty path lists the root or is refused");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 204u);
  unit_assert_true(ct_put(vol, "/x.txt", ct_a, 10u));
  d = null;
  r = xDirOpen(&d, vol, CT_PATH(""));

  if(OK(r) && (null != d)) {
    (void) xDirClose(d);
    unit_assert_equal(ct_ls(vol, ""), CT_LS_ENDED);
    unit_assert_equal(ct_ls_count, 1u);
    unit_assert_equal(ct_ls_has("X.TXT"), 1u);
  } else {
    unit_assert_null(d);
  }

  unit_end();


  /* @details: "Entries are returned sequentially including both files and
   * subdirectories"; "Reading continues until all entries have been
   * retrieved." */
  unit_begin("xDirRead - the root lists each entry exactly once");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 205u);
  unit_assert_true(ct_put(vol, "/one.txt", ct_a, 1u));
  unit_assert_true(ct_put(vol, "/two.bin", ct_a, 5000u));
  unit_assert_true(ct_put(vol, "/three", ct_a, 30u));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d1")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d2")));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 5u);
  unit_assert_equal(ct_ls_has("ONE.TXT"), 1u);
  unit_assert_equal(ct_ls_has("TWO.BIN"), 1u);
  unit_assert_equal(ct_ls_has("THREE"), 1u);
  unit_assert_equal(ct_ls_has("D1"), 1u);
  unit_assert_equal(ct_ls_has("D2"), 1u);
  unit_end();


  unit_begin("xDirRead - sizes and types of entries are exact");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 206u);
  unit_assert_true(ct_put(vol, "/two.bin", ct_a, 5000u));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d1")));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 2u);

  for(i = 0u; i < ct_ls_count; i++) {
    if(ct_ieq(ct_ls_entries[i].name, "TWO.BIN")) {
      unit_assert_equal(ct_ls_entries[i].size, 5000u);
      unit_assert_false(ct_ls_entries[i].isDir);
    } else {
      unit_assert_true(ct_ieq(ct_ls_entries[i].name, "D1"));
      unit_assert_equal(ct_ls_entries[i].size, 0u);
      unit_assert_true(ct_ls_entries[i].isDir);
    }
  }

  unit_end();


  unit_begin("xDirRead - a subdirectory lists each entry exactly once");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 207u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/sub")));
  unit_assert_true(ct_put(vol, "/sub/a.txt", ct_a, 10u));
  unit_assert_true(ct_put(vol, "/sub/b.txt", ct_a, 10u));
  unit_assert_true(ct_put(vol, "/sub/c.txt", ct_a, 10u));
  unit_assert_equal(ct_ls(vol, "/sub"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 3u);
  unit_assert_equal(ct_ls_has("A.TXT"), 1u);
  unit_assert_equal(ct_ls_has("B.TXT"), 1u);
  unit_assert_equal(ct_ls_has("C.TXT"), 1u);
  unit_assert_true(ct_ls_has(".") <= 1u);
  unit_assert_true(ct_ls_has("..") <= 1u);
  unit_end();


  unit_begin("xDirRead - more entries than one cluster holds");
  unit_assert_true(ct_big_dir(&vol));
  unit_assert_equal(ct_ls(vol, "/big"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), CT_BIG_DIR_FILES);
  unit_assert_equal(ct_ls_each_once(0u, CT_BIG_DIR_FILES, CT_NONE), CT_BIG_DIR_FILES);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @details: "Use xDirRewind() to return to the beginning and re-read
   * entries if needed." Slots: ".", "..", f000..f125 fill the first cluster;
   * f125 is the last entry in it. */
  unit_begin("xDirRewind - restarts at the first cluster's first entry");
  unit_assert_true(ct_big_dir(&vol));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/big/f125.txt")));
  unit_assert_equal(ct_ls(vol, "/big"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_each_once(0u, CT_BIG_DIR_FILES, 125u), CT_BIG_DIR_FILES);
  d = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/big")));

  for(i = 0u; i < CT_LIST_CAP; i++) {
    e = null;

    if(ERROR(xDirRead(d, &e)) || (null == e)) {
      break;
    }

    (void) xMemFree((Addr_t *) e);
  }

  unit_assert_ok(xDirRewind(d));
  e = null;
  unit_assert_ok(xDirRead(d, &e));
  unit_assert_not_null(e);

  if(null != e) {
    unit_assert_true(ct_ieq((const char *) e->name, "."));
    (void) xMemFree((Addr_t *) e);
  }

  unit_assert_ok(xDirClose(d));
  unit_end();


  unit_begin("xDirRewind - restarts a one-cluster listing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 208u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 10u));
  unit_assert_true(ct_put(vol, "/b.txt", ct_a, 10u));
  d = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  e = null;
  unit_assert_ok(xDirRead(d, &e));
  unit_assert_true((null != e) && ct_ieq((const char *) e->name, "A.TXT"));

  if(null != e) {
    (void) xMemFree((Addr_t *) e);
  }

  e = null;
  unit_assert_ok(xDirRead(d, &e));

  if(null != e) {
    (void) xMemFree((Addr_t *) e);
  }

  unit_assert_ok(xDirRewind(d));
  e = null;
  unit_assert_ok(xDirRead(d, &e));
  unit_assert_true((null != e) && ct_ieq((const char *) e->name, "A.TXT"));

  if(null != e) {
    (void) xMemFree((Addr_t *) e);
  }

  unit_assert_ok(xDirClose(d));
  unit_end();


  /* A FAT32 directory may hold long-file-name entries written by other
   * systems; they are not files and must not end the listing */
  unit_begin("xDirRead - long-name entries do not end the listing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 209u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 10u));
  memset(raw, 0, sizeof(raw));
  raw[0] = 0x41u;
  raw[1] = 'b';
  raw[3] = '.';
  raw[5] = 't';
  raw[7] = 'x';
  raw[9] = 't';
  raw[11] = 0x0Fu;
  raw[13] = ct_lfn_checksum("B       TXT");
  memset(&raw[16], 0xFF, 10u);
  memset(&raw[28], 0xFF, 4u);
  unit_assert_true(ct_raw_add_entry(CT_ROOT, raw));
  ct_make_entry(raw, "B       TXT", 0x20u, 0u, 0u);
  unit_assert_true(ct_raw_add_entry(CT_ROOT, raw));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 2u);
  unit_assert_equal(ct_ls_has("A.TXT"), 1u);
  unit_assert_equal(ct_ls_has("B.TXT"), 1u);
  unit_end();


  unit_begin("xDirRead - does not return the volume label entry");
  unit_assert_true(ct_fresh(&vol));
  ct_make_entry(raw, CT_LABEL, 0x08u, 0u, 0u);
  unit_assert_true(ct_raw_add_entry(CT_ROOT, raw));
  ct_fill(ct_a, 10u, 210u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 10u));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 1u);
  unit_assert_equal(ct_ls_has("A.TXT"), 1u);
  unit_end();


  /* @note: "When xDirRead() returns ReturnError, it indicates the end of
   * the directory" */
  unit_begin("xDirRead - stays at the end once it is reached");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 211u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 10u));
  h0 = ct_heap_free();
  d = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  e = null;
  unit_assert_ok(xDirRead(d, &e));

  if(null != e) {
    (void) xMemFree((Addr_t *) e);
  }

  e = null;
  unit_assert_not_ok(xDirRead(d, &e));
  unit_assert_null(e);
  unit_assert_not_ok(xDirRead(d, &e));
  unit_assert_null(e);
  unit_assert_ok(xDirClose(d));
  unit_assert_equal(ct_heap_free(), h0);
  unit_end();


  unit_begin("xDirRead - two handles on one directory are independent");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 10u, 212u);
  unit_assert_true(ct_put(vol, "/a.txt", ct_a, 10u));
  unit_assert_true(ct_put(vol, "/b.txt", ct_a, 10u));
  d = null;
  d2 = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  unit_assert_ok(xDirOpen(&d2, vol, CT_PATH("/")));
  e = null;
  unit_assert_ok(xDirRead(d, &e));

  if(null != e) {
    (void) xMemFree((Addr_t *) e);
  }

  e = null;
  unit_assert_ok(xDirRead(d2, &e));
  unit_assert_true((null != e) && ct_ieq((const char *) e->name, "A.TXT"));

  if(null != e) {
    (void) xMemFree((Addr_t *) e);
  }

  unit_assert_ok(xDirClose(d));
  unit_assert_ok(xDirClose(d2));
  unit_end();


  unit_begin("xDirClose - returns the handle's kernel memory");
  unit_assert_true(ct_fresh(&vol));
  k0 = ct_kernel_free();
  d = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  unit_assert_true(ct_kernel_free() < k0);
  unit_assert_ok(xDirClose(d));
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();
}


/* ============================================================================
 * xDirRemove()
 * ============================================================================
 */
static void ct_section_rmdir(void) {
  Volume_t *vol = null;
  Word_t p = 0u;
  Word_t q = 0u;
  Word_t h0 = 0u;


  unit_print("--- FS contract: xDirRemove ---");


  unit_begin("xDirRemove - removes an empty directory, frees it");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_ok(xDirRemove(vol, CT_PATH("/d")));
  unit_assert_equal(ct_info_isdir(vol, "/d"), -1);
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 0u);
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  /* @warning: "Directory must be empty." */
  unit_begin("xDirRemove - refuses a directory holding a file");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 221u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/d/f.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirRemove(vol, CT_PATH("/d")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/d/f.txt", ct_a, 100u));
  unit_end();


  unit_begin("xDirRemove - refuses a directory holding a directory");
  unit_assert_true(ct_fresh(&vol));
  p = ct_raw_mkdir(CT_ROOT, "P          ");
  q = ct_raw_mkdir(p, "Q          ");
  unit_assert_true((0u != p) && (0u != q));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirRemove(vol, CT_PATH("/p")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xDirRemove - removes an empty nested directory");
  unit_assert_true(ct_fresh(&vol));
  p = ct_raw_mkdir(CT_ROOT, "P          ");
  q = ct_raw_mkdir(p, "Q          ");
  unit_assert_true((0u != p) && (0u != q));
  unit_assert_ok(xDirRemove(vol, CT_PATH("/p/q")));
  unit_assert_equal(ct_info_isdir(vol, "/p"), 1);
  unit_assert_equal(ct_info_isdir(vol, "/p/q"), -1);
  unit_assert_equal(ct_ls(vol, "/p"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_real(), 0u);
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT - 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xDirRemove - refuses a file");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 222u);
  unit_assert_true(ct_put(vol, "/f.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirRemove(vol, CT_PATH("/f.txt")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("xDirRemove - refuses a missing path");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirRemove(vol, CT_PATH("/none")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  /* @return: ReturnError if the directory "is root directory"; @warning:
   * "Cannot remove the root directory." */
  unit_begin("xDirRemove - refuses the root, root entries kept");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 223u);
  unit_assert_true(ct_put(vol, "/first.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirRemove(vol, CT_PATH("/")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/first.txt", ct_a, 100u));
  unit_end();


  unit_begin("xDirRemove - refuses the empty path, root entries kept");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 224u);
  unit_assert_true(ct_put(vol, "/first.txt", ct_a, 100u));
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirRemove(vol, CT_PATH("")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/first.txt", ct_a, 100u));
  unit_end();


  unit_begin("xDirRemove - refuses '.' inside a directory");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  h0 = ct_disk_hash();
  (void) xDirRemove(vol, CT_PATH("/d/."));
  unit_assert_equal(ct_info_isdir(vol, "/d"), 1);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xDirRemove - works once the directory is emptied");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 5000u, 225u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/d/a.bin", ct_a, 5000u));
  unit_assert_true(ct_put(vol, "/d/b.bin", ct_a, 100u));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/d/a.bin")));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/d/b.bin")));
  unit_assert_ok(xDirRemove(vol, CT_PATH("/d")));
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("xDirRemove - the name can be made again afterwards");
  unit_assert_true(ct_fresh(&vol));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_ok(xDirRemove(vol, CT_PATH("/d")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_has("D"), 1u);
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT - 1u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


/* ============================================================================
 * Persistence
 * ============================================================================
 */
static void ct_section_persistence(void) {
  Volume_t *vol = null;
  Word_t h0 = 0u;


  unit_print("--- FS contract: persistence ---");


  unit_begin("Persistence - a mixed workload survives remount");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 9000u, 231u);
  ct_fill(ct_b, 300u, 232u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d1")));
  unit_assert_ok(xDirMake(vol, CT_PATH("/d2")));
  unit_assert_true(ct_put(vol, "/a.txt", ct_b, 300u));
  unit_assert_true(ct_put(vol, "/d1/b.bin", ct_a, 9000u));
  unit_assert_true(ct_put(vol, "/d2/c.txt", ct_b, 200u));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/a.txt")));
  unit_assert_ok(xFileRename(vol, CT_PATH("/d1/b.bin"), CT_PATH("/d1/bb.bin")));
  h0 = ct_disk_hash();
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_assert_true(ct_check(vol, "/d1/bb.bin", ct_a, 9000u));
  unit_assert_true(ct_check(vol, "/d2/c.txt", ct_b, 200u));
  unit_assert_false(ct_exists(vol, "/a.txt"));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_equal(ct_ls_count, 2u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("Persistence - unmount writes nothing more to the disk");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3000u, 233u);
  unit_assert_true(ct_put(vol, "/a.bin", ct_a, 3000u));
  h0 = ct_disk_hash();
  unit_assert_ok(xFSUnmount(vol));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("Persistence - mount and listing write nothing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 3000u, 234u);
  unit_assert_true(ct_put(vol, "/a.bin", ct_a, 3000u));
  unit_assert_ok(xFSUnmount(vol));
  h0 = ct_disk_hash();
  vol = null;
  unit_assert_ok(xFSMount(&vol));
  unit_assert_equal(ct_ls(vol, "/"), CT_LS_ENDED);
  unit_assert_true(ct_check(vol, "/a.bin", ct_a, 3000u));
  unit_assert_equal(ct_info_size(vol, "/a.bin"), 3000u);
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();
}


/* ============================================================================
 * A full volume: xFileWrite @warning: "If insufficient disk space is
 * available, write will fail with ReturnError."
 * ============================================================================
 */
#define CT_FILL_CHUNK 3000u /* never ends on a cluster boundary before the volume is full */
#define CT_FILL_FITS ((CT_FREE_AFTER_FORMAT * CT_CLUSTER_BYTES) / CT_FILL_CHUNK)


/* Fill a fresh volume with /full.bin. Returns how many chunk writes
 * succeeded before the first failure (CT_NONE if none failed). */
static Word_t ct_fill_volume(Volume_t **vol_) {
  File_t *f = null;
  Word_t n = 0u;
  Word_t limit = (CONFIG_RAMDISK_SIZE_BYTES / CT_FILL_CHUNK) + 2u;


  if(!ct_fresh(vol_) || ERROR(xFileOpen(&f, *vol_, CT_PATH("/full.bin"), FS_MODE_CREATE | FS_MODE_WRITE))) {
    return(CT_NONE);
  }

  for(n = 0u; n < limit; n++) {
    ct_fill(ct_b, CT_FILL_CHUNK, n + 1u);

    if(ERROR(xFileWrite(f, CT_FILL_CHUNK, ct_b))) {
      break;
    }
  }

  (void) xFileClose(f);

  return((n < limit) ? n : CT_NONE);
}


static void ct_section_full(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Word_t n = 0u;
  Word_t i = 0u;
  Word_t ok = 0u;
  Word_t h0 = 0u;


  unit_print("--- FS contract: full volume ---");


  unit_begin("Full volume - the write that does not fit fails");
  n = ct_fill_volume(&vol);
  unit_assert_equal(n, CT_FILL_FITS);
  unit_end();


  unit_begin("Full volume - data written before the failure reads back");
  n = ct_fill_volume(&vol);
  unit_assert_true(CT_NONE != n);
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/full.bin"), FS_MODE_READ));
  unit_assert_true(ct_size(f) >= (n * CT_FILL_CHUNK));
  ok = 0u;

  for(i = 0u; (CT_NONE != n) && (i < n); i++) {
    ct_fill(ct_a, CT_FILL_CHUNK, i + 1u);
    ok += ct_read_eq(f, CT_FILL_CHUNK, ct_a) ? 1u : 0u;
  }

  unit_assert_equal(ok, n);
  unit_assert_ok(xFileClose(f));
  unit_end();


  unit_begin("Full volume - xFSGetVolumeInfo reports no free space");
  n = ct_fill_volume(&vol);
  unit_assert_true(CT_NONE != n);
  unit_assert_equal(ct_fat_free(), 0u);
  unit_assert_equal(ct_free(vol), 0u);
  unit_end();


  unit_begin("Full volume - nothing is allocated past the volume");
  n = ct_fill_volume(&vol);
  unit_assert_true(CT_NONE != n);
  unit_assert_equal(ct_fat_beyond(), 0u);
  unit_end();


  unit_begin("Full volume - the volume is consistent after the failure");
  n = ct_fill_volume(&vol);
  unit_assert_true(CT_NONE != n);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("Full volume - another file fails cleanly");
  n = ct_fill_volume(&vol);
  unit_assert_true(CT_NONE != n);
  ct_fill(ct_a, 100u, 241u);
  unit_assert_false(ct_put(vol, "/more.txt", ct_a, 100u));
  unit_assert_equal(ct_fat_beyond(), 0u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();


  unit_begin("Full volume - xDirMake fails and changes nothing");
  n = ct_fill_volume(&vol);
  unit_assert_true(CT_NONE != n);
  h0 = ct_disk_hash();
  unit_assert_not_ok(xDirMake(vol, CT_PATH("/newdir")));
  unit_assert_equal(ct_disk_hash(), h0);
  unit_end();


  unit_begin("Full volume - unlink gives every cluster back");
  n = ct_fill_volume(&vol);
  unit_assert_true(CT_NONE != n);
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/full.bin")));
  unit_assert_equal(ct_fat_free(), CT_FREE_AFTER_FORMAT);
  unit_assert_equal(ct_fat_beyond(), 0u);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  ct_fill(ct_a, 9000u, 242u);
  unit_assert_true(ct_put(vol, "/after.bin", ct_a, 9000u));
  unit_assert_true(ct_check(vol, "/after.bin", ct_a, 9000u));
  unit_end();
}


/* ============================================================================
 * Handles and memory
 * ============================================================================
 */
#define CT_HANDLE_CAP 4000u
#define CT_OPEN_FILES 16u


static File_t *ct_files[CT_HANDLE_CAP];
static Dir_t *ct_dirs[CT_HANDLE_CAP];


static void ct_section_handles(void) {
  Volume_t *vol = null;
  File_t *f = null;
  Dir_t *d = null;
  Word_t n = 0u;
  Word_t i = 0u;
  Word_t ok = 0u;
  Word_t k0 = 0u;
  Word_t k1 = 0u;
  Word_t h0 = 0u;
  Word_t clean = 0u;
  Word_t accepted = 0u;
  Base_t b = false;
  DirEntry_t *e = null;


  unit_print("--- FS contract: handles and memory ---");


  unit_begin("Handles - sixteen open files each read their own data");
  unit_assert_true(ct_fresh(&vol));
  ok = 0u;

  for(i = 0u; i < CT_OPEN_FILES; i++) {
    sprintf(ct_path, "/o%02lu.bin", (unsigned long) i);
    ct_fill(ct_a, 1000u + i, i + 300u);
    ok += ct_put(vol, ct_path, ct_a, 1000u + i) ? 1u : 0u;
  }

  unit_assert_equal(ok, CT_OPEN_FILES);
  k0 = ct_kernel_free();
  ok = 0u;

  for(i = 0u; i < CT_OPEN_FILES; i++) {
    sprintf(ct_path, "/o%02lu.bin", (unsigned long) i);
    ct_files[i] = null;
    ok += (OK(xFileOpen(&ct_files[i], vol, CT_PATH(ct_path), FS_MODE_READ)) && (null != ct_files[i])) ? 1u : 0u;
  }

  unit_assert_equal(ok, CT_OPEN_FILES);
  ok = 0u;

  for(i = 0u; i < CT_OPEN_FILES; i++) {
    ct_fill(ct_a, 1000u + i, i + 300u);
    ok += (ct_read_eq(ct_files[i], 500u, ct_a) && ct_read_eq(ct_files[i], 500u + i, ct_a + 500)) ? 1u : 0u;
  }

  unit_assert_equal(ok, CT_OPEN_FILES);

  for(i = 0u; i < CT_OPEN_FILES; i++) {
    (void) xFileClose(ct_files[i]);
  }

  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  /* xFileOpen @return: ReturnError for "too many open files" */
  unit_begin("Handles - running out of file handles fails cleanly");
  unit_assert_true(ct_fresh(&vol));
  k0 = ct_kernel_free();
  clean = 0u;

  for(n = 0u; n < CT_HANDLE_CAP; n++) {
    sprintf(ct_path, "/h%04lu.txt", (unsigned long) n);
    ct_files[n] = null;
    k1 = ct_kernel_free();

    if(ERROR(xFileOpen(&ct_files[n], vol, CT_PATH(ct_path), FS_MODE_CREATE | FS_MODE_READ))) {
      clean = ((null == ct_files[n]) && (ct_kernel_free() == k1)) ? 1u : 0u;
      break;
    }
  }

  unit_assert_true(n < CT_HANDLE_CAP);
  unit_assert_equal(clean, 1u);

  for(i = 0u; i < n; i++) {
    (void) xFileClose(ct_files[i]);
  }

  unit_assert_equal(ct_kernel_free(), k0);
  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  ct_fill(ct_a, 100u, 251u);
  unit_assert_true(ct_put(vol, "/later.txt", ct_a, 100u));
  unit_assert_true(ct_check(vol, "/later.txt", ct_a, 100u));
  unit_end();


  unit_begin("Handles - running out of directory handles fails cleanly");
  unit_assert_true(ct_fresh(&vol));
  k0 = ct_kernel_free();
  clean = 0u;

  for(n = 0u; n < CT_HANDLE_CAP; n++) {
    ct_dirs[n] = null;
    k1 = ct_kernel_free();

    if(ERROR(xDirOpen(&ct_dirs[n], vol, CT_PATH("/")))) {
      clean = ((null == ct_dirs[n]) && (ct_kernel_free() == k1)) ? 1u : 0u;
      break;
    }
  }

  unit_assert_true(n < CT_HANDLE_CAP);
  unit_assert_equal(clean, 1u);

  for(i = 0u; i < n; i++) {
    (void) xDirClose(ct_dirs[i]);
  }

  unit_assert_equal(ct_kernel_free(), k0);
  d = null;
  unit_assert_ok(xDirOpen(&d, vol, CT_PATH("/")));
  unit_assert_ok(xDirClose(d));
  unit_end();


  unit_begin("Leaks - a full workload returns every byte");
  unit_assert_true(ct_fresh(&vol));
  h0 = ct_heap_free();
  k0 = ct_kernel_free();
  ct_fill(ct_a, 9000u, 252u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/d/a.bin", ct_a, 9000u));
  unit_assert_true(ct_check(vol, "/d/a.bin", ct_a, 9000u));
  unit_assert_equal(ct_ls(vol, "/d"), CT_LS_ENDED);
  unit_assert_equal(ct_info_size(vol, "/d/a.bin"), 9000u);
  unit_assert_true(CT_NONE != ct_free(vol));
  unit_assert_true(ct_exists(vol, "/d/a.bin"));
  unit_assert_ok(xFileRename(vol, CT_PATH("/d/a.bin"), CT_PATH("/d/b.bin")));
  f = null;
  unit_assert_ok(xFileOpen(&f, vol, CT_PATH("/d/b.bin"), FS_MODE_READ | FS_MODE_WRITE));
  unit_assert_ok(xFileSeek(f, 100u, FS_SEEK_SET));
  unit_assert_ok(xFileWrite(f, 100u, ct_a));
  unit_assert_ok(xFileSync(f));
  unit_assert_ok(xFileTruncate(f, 5000u));
  unit_assert_ok(xFileEOF(f, &b));
  unit_assert_ok(xFileClose(f));
  unit_assert_ok(xFileUnlink(vol, CT_PATH("/d/b.bin")));
  unit_assert_ok(xDirRemove(vol, CT_PATH("/d")));
  unit_assert_equal(ct_heap_free(), h0);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();


  unit_begin("Leaks - rejected calls allocate nothing");
  unit_assert_true(ct_fresh(&vol));
  ct_fill(ct_a, 100u, 253u);
  unit_assert_ok(xDirMake(vol, CT_PATH("/d")));
  unit_assert_true(ct_put(vol, "/d/f.txt", ct_a, 100u));
  h0 = ct_heap_free();
  k0 = ct_kernel_free();
  accepted = 0u;
  f = null;
  d = null;
  e = null;
  accepted += OK(xFileOpen(&f, vol, CT_PATH("/none.txt"), FS_MODE_READ)) ? 1u : 0u;
  accepted += OK(xFileGetInfo(vol, CT_PATH("/none.txt"), &e)) ? 1u : 0u;
  accepted += OK(xFileUnlink(vol, CT_PATH("/none.txt"))) ? 1u : 0u;
  accepted += OK(xFileRename(vol, CT_PATH("/none.txt"), CT_PATH("/x.txt"))) ? 1u : 0u;
  accepted += OK(xDirOpen(&d, vol, CT_PATH("/d/f.txt"))) ? 1u : 0u;
  accepted += OK(xDirOpen(&d, vol, CT_PATH("/none"))) ? 1u : 0u;
  accepted += OK(xDirMake(vol, CT_PATH("/none/x"))) ? 1u : 0u;
  accepted += OK(xDirRemove(vol, CT_PATH("/d"))) ? 1u : 0u;
  accepted += OK(xDirRemove(vol, CT_PATH("/d/f.txt"))) ? 1u : 0u;
  unit_assert_equal(accepted, 0u);
  unit_assert_null(f);
  unit_assert_null(d);
  unit_assert_null(e);
  unit_assert_equal(ct_heap_free(), h0);
  unit_assert_equal(ct_kernel_free(), k0);
  unit_end();
}


/* ============================================================================
 * Model test: fixed-seed random operations checked against a plain model
 * ============================================================================
 */
#define CT_MODEL_FILES 6u
#define CT_MODEL_MAX 12000u
#define CT_MODEL_OPS 60u
#define CT_MODEL_MOVE 3000u


static Byte_t ct_model_data[CT_MODEL_FILES][CT_MODEL_MAX];
static Word_t ct_model_size[CT_MODEL_FILES];
static Base_t ct_model_exists[CT_MODEL_FILES];
static Word_t ct_rand_state = 1u;


static Word_t ct_rand(Word_t n_) {
  ct_rand_state = (ct_rand_state * 1103515245u) + 12345u;

  return((ct_rand_state >> 8) % n_);
}


static const char *ct_model_path(Word_t i_) {
  sprintf(ct_path, "/m%lu.bin", (unsigned long) i_);

  return(ct_path);
}


static Base_t ct_model_verify(Volume_t *vol_) {
  Word_t i = 0u;
  Word_t used = 0u;
  char path[32];


  for(i = 0u; i < CT_MODEL_FILES; i++) {
    sprintf(path, "/m%lu.bin", (unsigned long) i);

    if(ct_exists(vol_, path) != ct_model_exists[i]) {
      return(false);
    }

    if(ct_model_exists[i]) {
      if(!ct_check(vol_, path, ct_model_data[i], ct_model_size[i])) {
        return(false);
      }

      used += CT_CLUSTERS(ct_model_size[i]);
    }
  }

  return(ct_fat_free() == (CT_FREE_AFTER_FORMAT - used));
}


/* Applies one random operation to the volume and the model; returns false
 * if a call the model expects to work failed */
static Base_t ct_model_step(Volume_t *vol_, Word_t *kind_) {
  File_t *f = null;
  Word_t i = ct_rand(CT_MODEL_FILES);
  Word_t j = ct_rand(CT_MODEL_FILES);
  Word_t kind = ct_rand(6u);
  Word_t n = 0u;
  Word_t off = 0u;
  Base_t ok = true;
  char to[32];


  if(!ct_model_exists[i] || ((4u == kind) && (0u == ct_rand(2u))) || ((1u == kind) && (ct_model_size[i] >= CT_MODEL_MAX))) {
    kind = 0u;
  }

  if((5u == kind) && ((i == j) || ct_model_exists[j])) {
    kind = 2u;
  }

  *kind_ = kind;

  switch(kind) {
    case 0u: /* replace or create */
      if(ct_model_exists[i]) {
        ok = OK(xFileUnlink(vol_, CT_PATH(ct_model_path(i))));
      }

      n = 1u + ct_rand(CT_MODEL_MAX);
      ct_fill(ct_model_data[i], n, ct_rand(0x100000u) + 1u);
      ok = ok && ct_put(vol_, ct_model_path(i), ct_model_data[i], n);
      ct_model_exists[i] = true;
      ct_model_size[i] = n;
      break;

    case 1u: /* append */
      n = CT_MODEL_MAX - ct_model_size[i];
      n = 1u + ct_rand((n < CT_MODEL_MOVE) ? n : CT_MODEL_MOVE);
      ct_fill(ct_b, n, ct_rand(0x100000u) + 1u);
      ok = OK(xFileOpen(&f, vol_, CT_PATH(ct_model_path(i)), FS_MODE_APPEND)) && OK(xFileWrite(f, n, ct_b)) && OK(xFileClose(f));
      memcpy(&ct_model_data[i][ct_model_size[i]], ct_b, n);
      ct_model_size[i] += n;
      break;

    case 2u: /* overwrite inside */
      off = ct_rand(ct_model_size[i]);
      n = ct_model_size[i] - off;
      n = 1u + ct_rand((n < CT_MODEL_MOVE) ? n : CT_MODEL_MOVE);
      ct_fill(ct_b, n, ct_rand(0x100000u) + 1u);
      ok = OK(xFileOpen(&f, vol_, CT_PATH(ct_model_path(i)), FS_MODE_READ | FS_MODE_WRITE)) && OK(xFileSeek(f, off, FS_SEEK_SET)) && OK(xFileWrite(f, n,
        ct_b)) && OK(xFileClose(f));
      memcpy(&ct_model_data[i][off], ct_b, n);
      break;

    case 3u: /* shrink */
      n = 1u + ct_rand(ct_model_size[i]);
      ok = OK(xFileOpen(&f, vol_, CT_PATH(ct_model_path(i)), FS_MODE_READ | FS_MODE_WRITE)) && OK(xFileTruncate(f, n)) && OK(xFileClose(f));
      ct_model_size[i] = n;
      break;

    case 4u: /* unlink */
      ok = OK(xFileUnlink(vol_, CT_PATH(ct_model_path(i))));
      ct_model_exists[i] = false;
      break;

    default: /* rename */
      sprintf(to, "/m%lu.bin", (unsigned long) j);
      ok = OK(xFileRename(vol_, CT_PATH(ct_model_path(i)), CT_PATH(to)));
      memcpy(ct_model_data[j], ct_model_data[i], ct_model_size[i]);
      ct_model_size[j] = ct_model_size[i];
      ct_model_exists[j] = true;
      ct_model_exists[i] = false;
      break;
  }

  return(ok);
}


static void ct_model_case(const char *name_, Word_t seed_) {
  static const char *kinds[] = {
    "create", "append", "overwrite", "shrink", "unlink", "rename"
  };
  Volume_t *vol = null;
  Word_t op = 0u;
  Word_t bad = CT_NONE;
  Word_t kind = 0u;
  char msg[96];


  unit_begin(name_);
  unit_assert_true(ct_fresh(&vol));
  ct_rand_state = seed_;
  memset(ct_model_size, 0, sizeof(ct_model_size));
  memset(ct_model_exists, 0, sizeof(ct_model_exists));

  for(op = 0u; (op < CT_MODEL_OPS) && (CT_NONE == bad); op++) {
    if(!ct_model_step(vol, &kind) || !ct_model_verify(vol)) {
      bad = op;
      sprintf(msg, "model seed %lu: first mismatch after op %lu (%s)", (unsigned long) seed_, (unsigned long) op, kinds[kind]);
      unit_print(msg);
    }
  }

  unit_assert_equal(bad, CT_NONE);
  unit_assert_ok(xFSUnmount(vol));
  vol = null;
  unit_assert_ok(xFSMount(&vol));

  if(CT_NONE == bad) {
    unit_assert_true(ct_model_verify(vol));
  }

  unit_assert_equal(ct_fsck(), CT_FSCK_OK);
  unit_end();
}


static void ct_section_model(void) {
  unit_print("--- FS contract: model ---");
  ct_model_case("Model - seed 1: random operations match the model", 1u);
  ct_model_case("Model - seed 2: random operations match the model", 2u);
  ct_model_case("Model - seed 3: random operations match the model", 3u);
}


void fs_contract_harness(void) {
  ct_section_format();
  ct_section_mount();
  ct_section_unmount();
  ct_section_volinfo();
  ct_section_nulls();
  ct_section_stale();
  ct_section_open_modes();
  ct_section_open_paths();
  ct_section_close();
  ct_section_sizes();
  ct_section_write();
  ct_section_read();
  ct_section_seek();
  ct_section_sync();
  ct_section_truncate();
  ct_section_exists_info();
  ct_section_unlink();
  ct_section_rename();
  ct_section_mkdir();
  ct_section_dirs();
  ct_section_rmdir();
  ct_section_persistence();
  ct_section_full();
  ct_section_handles();
  ct_section_model();
  reset();

  return;
}
