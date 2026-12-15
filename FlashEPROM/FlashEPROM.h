#ifndef FLASHEPROM_H_
#define FLASHEPROM_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#if !defined(FLASH_EEPROM_HOST_TEST)
#include "main.h"
#endif

/**
 * @brief Return status used by all SyntropicOS / portable flash functions.
 */
typedef enum {
    SYN_OK = 0,               /**< Operation completed successfully */
    SYN_ERROR = -1,           /**< Generic error */
    SYN_BUSY = -2,            /**< Resource is busy */
    SYN_TIMEOUT = -3,         /**< Operation timed out */
    SYN_INVALID_PARAM = -4,   /**< Invalid parameter passed */
    SYN_NOT_IMPLEMENTED = -5, /**< Function not implemented by port */
    SYN_NOT_FOUND = -6,       /**< Requested item not found */
} SYN_Status;

/**
 * @brief Default minimum programmable flash write width in bytes (1, 2, 4, or 8).
 *
 * - 1 (8-bit), 2 (16-bit), 4 (32-bit), 8 (64-bit ECC doubleword, e.g. STM32U3/U5/G4/L4)
 * Override at compile time with -DFLASH_EEPROM_WRITE_WIDTH=<1|2|4|8> or at runtime
 * with FlashEEPROM_init_ex().
 */
#ifndef FLASH_EEPROM_WRITE_WIDTH
#if defined(STM32U385xx) || defined(STM32U5xx) || defined(STM32G4xx) || \
    defined(STM32L4xx) || defined(STM32C0xx) || defined(STM32G0xx)
#define FLASH_EEPROM_WRITE_WIDTH 8U
#else
#define FLASH_EEPROM_WRITE_WIDTH 4U
#endif
#endif

#define _DATAWIDTH FLASH_EEPROM_WRITE_WIDTH

#define CRC_CONTROL_ACTIVE   1U /* checksum calculation & verification enabled  */
#define CRC_CONTROL_DEACTIVE 0U /* checksum calculation disabled                */

typedef struct {
    uint32_t START_SECTOR;
    uint32_t SECTORS_AMOUNT;

    uint32_t *data;           /* Pointer to user register array / struct */
    uint32_t data_regs_size;  /* User payload size in bytes */
    uint8_t CRC_control_flag; /* CRC_CONTROL_ACTIVE or CRC_CONTROL_DEACTIVE */

    uint32_t _start_addr;          /* Start address of EEPROM flash region */
    uint32_t _start_addr_2nd_page; /* Start address of 2nd sector (0 if 1 sector) */
    uint32_t _end_addr;            /* Inclusive last byte address of EEPROM region */
    uint32_t _res_addr;            /* Next aligned write address */

    uint32_t _write_width;          /* Program width in bytes (1, 2, 4, or 8) */
    uint32_t _payload_aligned_size; /* data_regs_size rounded up to _write_width */
    uint32_t _record_size;          /* Total flash slot size (aligned payload + 16-byte trailer) */
    uint32_t _sector_size;          /* Cached sector size in bytes */
    uint32_t _last_seq;             /* Monotonic sequence number of latest valid record */
    uint32_t _last_valid_addr;      /* Flash address of latest valid record */
    bool _has_valid_record;         /* True when a valid record exists in flash */
    bool _scanned;                  /* True after initial flash scan */
} FLASH_EEPROM_h;

/* Optional sector table lookup helpers (when FlashSectors.h is used) */
uint32_t _flash_sector_start_addr(uint32_t sector_num);
uint32_t _flash_sector_end_addr(uint32_t sector_num);

/**
 * @brief Initialize virtual EEPROM using sector index from FlashSectors.h
 *        and default FLASH_EEPROM_WRITE_WIDTH.
 */
void FlashEEPROM_init(FLASH_EEPROM_h *h, uint32_t start_flash_sector, uint32_t sectors_amount,
                      uint32_t *flash_data, uint32_t data_size_byte, uint32_t CRC_control_flag);

/**
 * @brief Portable MCU-agnostic virtual EEPROM initializer using base flash address
 *        and explicit write width (1, 2, 4, or 8 bytes).
 */
SYN_Status FlashEEPROM_init_ex(FLASH_EEPROM_h *h, uint32_t start_addr, uint32_t sectors_amount,
                               void *flash_data, uint32_t data_size_byte,
                               uint32_t write_width, uint8_t crc_control_flag);

/**
 * @brief Read the newest valid virtual EEPROM record into h->data.
 *
 * @return 0 on success,
 *         1 if newest record was corrupted and an older valid record was recovered,
 *         2 if no valid record exists (h->data is filled with 0xFF).
 */
uint32_t read_data_from_FlashEEPROM(FLASH_EEPROM_h *h);

/**
 * @brief Append a new virtual EEPROM record to flash (with wear leveling & safe rollover).
 */
SYN_Status write_to_FlashEEPROM(FLASH_EEPROM_h *h);

/**
 * @brief Write to flash only if h->data differs from the latest stored record (or flash is empty).
 */
SYN_Status write_to_FlashEEPROM_if_new_data(FLASH_EEPROM_h *h);

/**
 * @brief Erase a flash sector.
 *
 * @param addr  Start address of the sector (must be sector-aligned).
 * @return SYN_OK on success.
 */
SYN_Status syn_port_flash_erase(uint32_t addr);

/**
 * @brief Read from flash.
 *
 * @param addr  Source address in flash.
 * @param buf   Destination buffer.
 * @param len   Number of bytes to read.
 * @return SYN_OK on success.
 */
SYN_Status syn_port_flash_read(uint32_t addr, void *buf, size_t len);

/**
 * @brief Write to flash.
 *
 * Flash must be erased before writing (writes can only clear bits).
 * The implementation handles the target MCU's write-width alignment (8/16/32/64-bit).
 *
 * @param addr  Destination address in flash.
 * @param buf   Source data.
 * @param len   Number of bytes to write.
 * @return SYN_OK on success.
 */
SYN_Status syn_port_flash_write(uint32_t addr, const void *buf, size_t len);

/**
 * @brief Get the sector size for the given address.
 *
 * @param addr  Address within the sector.
 * @return Sector size in bytes.
 */
uint32_t syn_port_flash_sector_size(uint32_t addr);

#endif /* FLASHEPROM_H_ */
