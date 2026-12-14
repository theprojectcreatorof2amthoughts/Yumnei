#ifndef YUMNEI_ATA64_H
#define YUMNEI_ATA64_H
#include <stddef.h>
#include <stdint.h>
int yn_ata64_init(void);
uint32_t yn_ata64_sector_count(void);
int yn_ata64_read(uint32_t lba, uint32_t sectors, void *buffer);
int yn_ata64_write(uint32_t lba, uint32_t sectors, const void *buffer);
#endif
