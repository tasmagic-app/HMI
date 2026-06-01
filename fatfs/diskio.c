/*-----------------------------------------------------------------------/
 *                   GNU GENERAL PUBLIC LICENSE
 *                     Version 3, 29 June 2007
 *
 * Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 * Everyone is permitted to copy and distribute verbatim copies
 * of this license document, but changing it is not allowed.
 * cnc_backend.c — GRBL 1.1 / FluidNC UART Driver
/  Low Level Disk I/O Module for FatFs - RP2350 SD Card Bridge
/-----------------------------------------------------------------------*/

#include <string.h>
#include "diskio.h"
#include "ff.h"
#include "../sd_card/sd_card.h"

static sd_card_type_t card_type = SD_CARD_NONE;

DSTATUS disk_initialize(BYTE pdrv) {
    if (pdrv != 0) return STA_NODISK;
    card_type = sd_init();
    if (card_type == SD_CARD_NONE || card_type == SD_CARD_ERROR)
        return STA_NODISK | STA_NOINIT;
    return 0;
}

DSTATUS disk_status(BYTE pdrv) {
    if (pdrv != 0) return STA_NODISK;
    return (card_type == SD_CARD_NONE || card_type == SD_CARD_ERROR) ? STA_NOINIT : 0;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || buff == NULL || count == 0) return RES_ERROR;
    if (card_type == SD_CARD_NONE || card_type == SD_CARD_ERROR) return RES_NOTRDY;
    hmi_err_t res = sd_read_blocks((uint32_t)sector, buff, count);
    return (res == HMI_OK) ? RES_OK : RES_ERROR;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || buff == NULL || count == 0) return RES_ERROR;
    if (card_type == SD_CARD_NONE || card_type == SD_CARD_ERROR) return RES_NOTRDY;
    hmi_err_t res = sd_write_blocks((uint32_t)sector, buff, count);
    return (res == HMI_OK) ? RES_OK : RES_ERROR;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    if (pdrv != 0) return RES_ERROR;
    if (card_type == SD_CARD_NONE || card_type == SD_CARD_ERROR) return RES_NOTRDY;
    switch (cmd) {
        case CTRL_SYNC:        return RES_OK;
        case GET_SECTOR_COUNT: *(DWORD*)buff = sd_capacity_blocks(); return RES_OK;
        case GET_SECTOR_SIZE:  *(WORD*)buff = 512; return RES_OK;
        case GET_BLOCK_SIZE:   *(DWORD*)buff = 128; return RES_OK;
        case CTRL_TRIM:        return RES_OK;
        default:               return RES_ERROR;
    }
}
