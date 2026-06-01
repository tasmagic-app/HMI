/*---------------------------------------------------------------------------/
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
/  FatFs Functional Configurations (R0.16)
/---------------------------------------------------------------------------*/

#ifndef FFCONF_DEF
#define FFCONF_DEF 80386   /* Revision ID - MUST match ff.h */


#define FF_SFN_BUF     12   /* Size of short file name buffer (must be >= 12) */
#define FF_LFN_BUF     256  /* Size of long file name buffer (must be >= 12) */

/*---------------------------------------------------------------------------/
/ Function Configurations
/---------------------------------------------------------------------------*/

#define FF_FS_READONLY   0  /* 0:Read/Write or 1:Read-only */
#define FF_FS_MINIMIZE   0  /* 0:Normal or 1:Minimal code */
#define FF_USE_STRFUNC   1  /* 0:Disable or 1:Enable */
#define FF_FS_NORTC      1      // No RTC – use fixed timestamp
#define FF_NORTC_YEAR    2024   // Default year (1980..2107)
#define FF_NORTC_MON     1      // Default month (1..12)
#define FF_NORTC_MDAY    1      // Default day (1..31)
#define FF_USE_FIND      1  /* 0:Disable or 1:Enable f_findfirst/findnext */
#define FF_USE_MKFS      0  /* 0:Disable or 1:Enable f_mkfs */
#define FF_USE_FASTSEEK  0  /* 0:Disable or 1:Enable fast seek */
#define FF_USE_EXPAND    0  /* 0:Disable or 1:Enable f_expand */
#define FF_USE_CHMOD     0  /* 0:Disable or 1:Enable f_chmod */
#define FF_USE_LABEL     0  /* 0:Disable or 1:Enable f_getlabel/setlabel */
#define FF_USE_FORWARD   0  /* 0:Disable or 1:Enable f_forward */

/*---------------------------------------------------------------------------/
/ Locale and Namespace Configurations
/---------------------------------------------------------------------------*/

#define FF_CODE_PAGE     437
#define FF_USE_LFN       1   /* 0:Disable or 1:Enable LFN with dynamic working buffer */
#define FF_MAX_LFN       255 /* Maximum LFN length */
#define FF_LFN_UNICODE   0   /* 0:ANSI/ASCII or 1:Unicode */
#define FF_STRF_ENCODE   3   /* 0:ANSI/ASCII, 1:UTF-16LE, 2:UTF-16BE, 3:UTF-8 */
#define FF_FS_RPATH      0   /* 0:Disable or 1:Enable relative path */

/*---------------------------------------------------------------------------/
/ Drive/Physical Drive Configurations
/---------------------------------------------------------------------------*/

#define FF_VOLUMES       1   /* Number of volumes (1-10) */
#define FF_STR_VOLUME_ID 0   /* 0:Use only number ID or 1:Use string ID */
#define FF_MULTI_PARTITION 0 /* 0:Single partition per drive or 1:Multiple partitions */
#define FF_MIN_SS        512 /* Sector size (512, 1024, 2048, or 4096) */
#define FF_MAX_SS        512 /* 512, 1024, 2048, or 4096 */
#define FF_USE_TRIM      0   /* 0:Disable or 1:Enable TRIM support */
#define FF_FS_NOFSINFO   0   /* 0:Use FSInfo or 1:Ignore FSInfo */

/*---------------------------------------------------------------------------/
/ System Configurations
/---------------------------------------------------------------------------*/

#define FF_FS_TINY       0   /* 0:Normal or 1:Tiny cluster chain */
#define FF_FS_EXFAT      0   /* 0:Disable or 1:Enable exFAT */
#define FF_FS_NOFAT12    0   /* 0:Enable or 1:Disable FAT12 */
#define FF_FS_NOFAT16    0   /* 0:Enable or 1:Disable FAT16 */
#define FF_FS_NOFAT32    0   /* 0:Enable or 1:Disable FAT32 */

/*---------------------------------------------------------------------------/
/ Namespace and Locale Options
/---------------------------------------------------------------------------*/

#define FF_USE_FIND      1   /* Enable f_findfirst/findnext */
#define FF_FS_RPATH      0   /* Relative path */

/*---------------------------------------------------------------------------/
/ File Lock and Synchronization Options
/---------------------------------------------------------------------------*/

#define FF_USE_LOCK      0   /* 0:Disable or 1:Enable file lock */
#define FF_LOCK_TIMEOUT  50  /* Milliseconds */
#define FF_SYNC_t        UINT

/*---------------------------------------------------------------------------/
/ Floating Point Options
/---------------------------------------------------------------------------*/

#define FF_PRINT_LLI     0   /* %I64 on Windows (do not enable on embedded systems) */
#define FF_PRINT_FLOAT   0   /* %f, %e (requires float in printf) */

/*---------------------------------------------------------------------------/
/ Miscellaneous Options
/---------------------------------------------------------------------------*/

#define FF_NORTC         0   /* 0:Use RTC or 1:Do not use RTC */
#define FF_MEMINIT       0   /* 0:Do not initialize or 1:Initialize */

#endif /* FFCONF_DEF */