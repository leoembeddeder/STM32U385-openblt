/*
 * Portable Multi-Sector Flash-Emulated EEPROM with Wear Leveling
 *
 * Supports 8-bit (1B), 16-bit (2B), 32-bit (4B), and 64-bit (8B) flash write widths
 * across any MCU platform via the 4 portable hardware abstraction functions:
 *   - syn_port_flash_erase()
 *   - syn_port_flash_read()
 *   - syn_port_flash_write()
 *   - syn_port_flash_sector_size()
 */

#include "FlashEPROM.h"
#include "FlashSectors.h"

#include <string.h>

#define FLASH_EEPROM_TRAILER_MAGIC 0xA55A5AA5UL
#define FLASH_EEPROM_TRAILER_SIZE  16U
#define FLASH_EEPROM_CHUNK_SIZE    64U

typedef struct {
    uint32_t seq;     /* Monotonic write sequence number (>= 1) */
    uint32_t crc32;   /* IEEE CRC-32 over user data_regs_size bytes */
    uint32_t inv_crc; /* ~crc32 (for dual-word trailer integrity) */
    uint32_t magic;   /* 0xA55A5AA5 (written last; never 0xFFFFFFFF) */
} FlashEepromTrailer;

/* ============================================================================
 * Platform Flash Port Implementation (STM32U385 64-bit Doubleword / 4 KB Page)
 * Define FLASH_EEPROM_EXTERNAL_PORT or FLASH_EEPROM_HOST_TEST to supply your own
 * syn_port_flash_* implementation for NXP, Infineon, STM32F4/F1/H7, or host tests.
 * ============================================================================ */
#if !defined(FLASH_EEPROM_HOST_TEST) && !defined(FLASH_EEPROM_EXTERNAL_PORT)

#define STM32U3_FLASH_BASE      0x08000000UL
#define STM32U3_BANK1_SIZE      0x00080000UL /* 512 KB (128 x 4 KB pages) */
#define STM32U3_BANK2_SIZE      0x00080000UL /* 512 KB (128 x 4 KB pages) */
#define STM32U3_PAGE_SIZE       4096UL       /* 4 KB per page on STM32U385 */

uint32_t syn_port_flash_sector_size(uint32_t addr)
{
    (void)addr;
    return STM32U3_PAGE_SIZE;
}

SYN_Status syn_port_flash_erase(uint32_t addr)
{
    if ((addr < STM32U3_FLASH_BASE) ||
        (addr >= (STM32U3_FLASH_BASE + STM32U3_BANK1_SIZE + STM32U3_BANK2_SIZE)) ||
        ((addr % STM32U3_PAGE_SIZE) != 0U)) {
        return SYN_INVALID_PARAM;
    }

    uint32_t offset = addr - STM32U3_FLASH_BASE;
    uint32_t bank   = FLASH_BANK_1;
    uint32_t page   = offset / STM32U3_PAGE_SIZE;

    if (offset >= STM32U3_BANK1_SIZE) {
        bank = FLASH_BANK_2;
        page = (offset - STM32U3_BANK1_SIZE) / STM32U3_PAGE_SIZE;
    }

    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

    FLASH_EraseInitTypeDef erase_init;
    memset(&erase_init, 0, sizeof(erase_init));
    erase_init.TypeErase = FLASH_TYPEERASE_PAGES;
    erase_init.Banks     = bank;
    erase_init.Page      = page;
    erase_init.NbPages   = 1U;

    uint32_t page_error      = 0U;
    HAL_StatusTypeDef status = HAL_FLASHEx_Erase(&erase_init, &page_error);

    HAL_FLASH_Lock();

#if defined(HAL_ICACHE_MODULE_ENABLED)
    (void)HAL_ICACHE_Invalidate();
#endif

    return (status == HAL_OK) ? SYN_OK : SYN_ERROR;
}

SYN_Status syn_port_flash_write(uint32_t addr, const void *buf, size_t len)
{
    if (buf == NULL) {
        return SYN_INVALID_PARAM;
    }
    if (len == 0U) {
        return SYN_OK;
    }

    const uint8_t *data = (const uint8_t *)buf;
    size_t i            = 0U;

#if (FLASH_EEPROM_WRITE_WIDTH == 8U)
    if ((addr % 8U) != 0U) {
        return SYN_INVALID_PARAM;
    }
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

    while ((i + 8U) <= len) {
        uint64_t dword_val;
        memcpy(&dword_val, &data[i], 8U);
        /* STM32U3 HAL expects a RAM pointer (uint32_t)&dword_val */
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr + (uint32_t)i,
                              (uint32_t)(uintptr_t)&dword_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
        i += 8U;
    }
    if (i < len) {
        uint64_t dword_val = 0xFFFFFFFFFFFFFFFFULL;
        memcpy(&dword_val, &data[i], len - i);
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr + (uint32_t)i,
                              (uint32_t)(uintptr_t)&dword_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
    }
    HAL_FLASH_Lock();
#elif (FLASH_EEPROM_WRITE_WIDTH == 4U)
    if ((addr % 4U) != 0U) {
        return SYN_INVALID_PARAM;
    }
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
    while ((i + 4U) <= len) {
        uint32_t word_val;
        memcpy(&word_val, &data[i], 4U);
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + (uint32_t)i, word_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
        i += 4U;
    }
    if (i < len) {
        uint32_t word_val = 0xFFFFFFFFUL;
        memcpy(&word_val, &data[i], len - i);
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr + (uint32_t)i, word_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
    }
    HAL_FLASH_Lock();
#elif (FLASH_EEPROM_WRITE_WIDTH == 2U)
    if ((addr % 2U) != 0U) {
        return SYN_INVALID_PARAM;
    }
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
    while ((i + 2U) <= len) {
        uint16_t hw_val;
        memcpy(&hw_val, &data[i], 2U);
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr + (uint32_t)i, hw_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
        i += 2U;
    }
    if (i < len) {
        uint16_t hw_val = (uint16_t)(0xFF00U | (uint16_t)data[i]);
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, addr + (uint32_t)i, hw_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
    }
    HAL_FLASH_Lock();
#elif (FLASH_EEPROM_WRITE_WIDTH == 1U)
    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
    while (i < len) {
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_BYTE, addr + (uint32_t)i, data[i]) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
        i += 1U;
    }
    HAL_FLASH_Lock();
#else
#error "Unsupported FLASH_EEPROM_WRITE_WIDTH (must be 1, 2, 4, or 8)"
#endif

#if defined(HAL_ICACHE_MODULE_ENABLED)
    (void)HAL_ICACHE_Invalidate();
#endif

    return SYN_OK;
}

SYN_Status syn_port_flash_read(uint32_t addr, void *buf, size_t len)
{
    if (buf == NULL) {
        return SYN_INVALID_PARAM;
    }
    if (len == 0U) {
        return SYN_OK;
    }
    memcpy(buf, (const void *)(uintptr_t)addr, len);
    return SYN_OK;
}

#endif /* !FLASH_EEPROM_HOST_TEST && !FLASH_EEPROM_EXTERNAL_PORT */

/* ============================================================================
 * Sector Table Helpers
 * ============================================================================ */

uint32_t _flash_sector_start_addr(uint32_t sector_num)
{
#if defined(STM32U385xx)
    if (sector_num < FLASH_SECTOR_COUNT) {
        return sector_info[sector_num].start_addr;
    }
    return 0U;
#else
    (void)sector_num;
    return 0U;
#endif
}

uint32_t _flash_sector_end_addr(uint32_t sector_num)
{
#if defined(STM32U385xx)
    if (sector_num < FLASH_SECTOR_COUNT) {
        return sector_info[sector_num].end_addr;
    }
    return 0U;
#else
    (void)sector_num;
    return 0U;
#endif
}

/* ============================================================================
 * Portable CRC-32 & Record Verification Helpers (MCU-Independent)
 * ============================================================================ */

static uint32_t eeprom_align_up(uint32_t val, uint32_t align)
{
    return ((val + align - 1U) / align) * align;
}

static bool eeprom_is_valid_width(uint32_t w)
{
    return (w == 1U) || (w == 2U) || (w == 4U) || (w == 8U);
}

static uint32_t eeprom_crc32_flash(uint32_t addr, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFUL;
    uint8_t buf[FLASH_EEPROM_CHUNK_SIZE];
    uint32_t rem = len;
    uint32_t cur = addr;

    while (rem > 0U) {
        uint32_t chunk = (rem > sizeof(buf)) ? (uint32_t)sizeof(buf) : rem;
        if (syn_port_flash_read(cur, buf, chunk) != SYN_OK) {
            return 0U;
        }
        for (uint32_t i = 0U; i < chunk; i++) {
            crc ^= (uint32_t)buf[i];
            for (uint8_t bit = 0U; bit < 8U; bit++) {
                crc = ((crc & 1U) != 0U) ? ((crc >> 1U) ^ 0xEDB88320UL) : (crc >> 1U);
            }
        }
        cur += chunk;
        rem -= chunk;
    }
    return ~crc;
}

static uint32_t eeprom_crc32_mem(const uint8_t *data, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFUL;
    for (uint32_t i = 0U; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++) {
            crc = ((crc & 1U) != 0U) ? ((crc >> 1U) ^ 0xEDB88320UL) : (crc >> 1U);
        }
    }
    return ~crc;
}

static bool eeprom_range_is_blank(uint32_t addr, uint32_t len)
{
    uint8_t buf[FLASH_EEPROM_CHUNK_SIZE];
    uint32_t rem = len;
    uint32_t cur = addr;

    while (rem > 0U) {
        uint32_t chunk = (rem > sizeof(buf)) ? (uint32_t)sizeof(buf) : rem;
        if (syn_port_flash_read(cur, buf, chunk) != SYN_OK) {
            return false;
        }
        for (uint32_t i = 0U; i < chunk; i++) {
            if (buf[i] != 0xFFU) {
                return false;
            }
        }
        cur += chunk;
        rem -= chunk;
    }
    return true;
}

static bool eeprom_slot_is_valid(const FLASH_EEPROM_h *h, uint32_t slot_addr, uint32_t *seq_out)
{
    FlashEepromTrailer tr;
    uint32_t trailer_addr = slot_addr + h->_payload_aligned_size;

    if (syn_port_flash_read(trailer_addr, &tr, sizeof(tr)) != SYN_OK) {
        return false;
    }
    if ((tr.magic != FLASH_EEPROM_TRAILER_MAGIC) || (tr.seq == 0U) ||
        (tr.seq == 0xFFFFFFFFUL) || (tr.inv_crc != (~tr.crc32))) {
        return false;
    }
    if (h->CRC_control_flag != CRC_CONTROL_DEACTIVE) {
        uint32_t calc_crc = eeprom_crc32_flash(slot_addr, h->data_regs_size);
        if (calc_crc != tr.crc32) {
            return false;
        }
    }
    if (seq_out != NULL) {
        *seq_out = tr.seq;
    }
    return true;
}

static uint32_t eeprom_sector_base(const FLASH_EEPROM_h *h, uint32_t sec_idx)
{
    return h->_start_addr + (sec_idx * h->_sector_size);
}

static uint32_t eeprom_slots_per_sector(const FLASH_EEPROM_h *h)
{
    if ((h->_record_size == 0U) || (h->_sector_size < h->_record_size)) {
        return 0U;
    }
    return h->_sector_size / h->_record_size;
}

static void eeprom_scan_flash(FLASH_EEPROM_h *h, bool *saw_corrupt_tail_out)
{
    uint32_t slots_per_sec = eeprom_slots_per_sector(h);
    uint32_t best_seq      = 0U;
    uint32_t best_addr     = 0U;
    uint32_t best_sec      = 0U;
    bool found_valid       = false;
    bool saw_corrupt       = false;

    /* Per-sector summary: track highest sequence record & last non-blank slot */
    for (uint32_t sec = 0U; sec < h->SECTORS_AMOUNT; sec++) {
        uint32_t sec_base    = eeprom_sector_base(h, sec);
        int32_t last_occ_idx = -1;

        for (int32_t k = (int32_t)slots_per_sec - 1; k >= 0; k--) {
            uint32_t slot_addr = sec_base + ((uint32_t)k * h->_record_size);
            if (!eeprom_range_is_blank(slot_addr, h->_record_size)) {
                last_occ_idx = k;
                break;
            }
        }

        if (last_occ_idx < 0) {
            continue;
        }

        int32_t sec_valid_idx = -1;
        uint32_t sec_valid_seq = 0U;
        for (int32_t k = last_occ_idx; k >= 0; k--) {
            uint32_t slot_addr = sec_base + ((uint32_t)k * h->_record_size);
            uint32_t seq       = 0U;
            if (eeprom_slot_is_valid(h, slot_addr, &seq)) {
                sec_valid_idx = k;
                sec_valid_seq = seq;
                break;
            }
        }

        if ((sec_valid_idx >= 0) && (!found_valid || (sec_valid_seq > best_seq))) {
            found_valid = true;
            best_seq    = sec_valid_seq;
            best_addr   = sec_base + ((uint32_t)sec_valid_idx * h->_record_size);
            best_sec    = sec;
            saw_corrupt = (last_occ_idx > sec_valid_idx);
        } else if ((sec_valid_idx < 0) && !found_valid) {
            saw_corrupt = true;
        }
    }

    h->_has_valid_record = found_valid;
    h->_last_seq         = best_seq;
    h->_last_valid_addr  = best_addr;
    h->_scanned          = true;

    if (saw_corrupt_tail_out != NULL) {
        *saw_corrupt_tail_out = saw_corrupt;
    }

    if (!found_valid) {
        h->_res_addr = h->_start_addr;
        return;
    }

    /* Advance write pointer strictly past the last non-blank slot in best_sec */
    uint32_t best_sec_base = eeprom_sector_base(h, best_sec);
    int32_t last_occ       = -1;
    for (int32_t k = (int32_t)slots_per_sec - 1; k >= 0; k--) {
        uint32_t slot_addr = best_sec_base + ((uint32_t)k * h->_record_size);
        if (!eeprom_range_is_blank(slot_addr, h->_record_size)) {
            last_occ = k;
            break;
        }
    }

    uint32_t next_slot_idx = (uint32_t)(last_occ + 1);
    if (next_slot_idx < slots_per_sec) {
        h->_res_addr = best_sec_base + (next_slot_idx * h->_record_size);
    } else {
        uint32_t next_sec = (best_sec + 1U) % h->SECTORS_AMOUNT;
        h->_res_addr      = eeprom_sector_base(h, next_sec);
    }
}

/* ============================================================================
 * Public Wear-Leveling API
 * ============================================================================ */

SYN_Status FlashEEPROM_init_ex(FLASH_EEPROM_h *h, uint32_t start_addr, uint32_t sectors_amount,
                               void *flash_data, uint32_t data_size_byte,
                               uint32_t write_width, uint8_t crc_control_flag)
{
    if ((h == NULL) || (flash_data == NULL) || (sectors_amount == 0U) ||
        (data_size_byte == 0U) || !eeprom_is_valid_width(write_width)) {
        return SYN_INVALID_PARAM;
    }

    uint32_t sec_sz = syn_port_flash_sector_size(start_addr);
    if ((sec_sz == 0U) || ((start_addr % sec_sz) != 0U)) {
        return SYN_INVALID_PARAM;
    }

    uint32_t aligned_payload = eeprom_align_up(data_size_byte, write_width);
    uint32_t rec_size        = aligned_payload + FLASH_EEPROM_TRAILER_SIZE;
    if (rec_size > sec_sz) {
        return SYN_INVALID_PARAM;
    }

    memset(h, 0, sizeof(*h));
    h->START_SECTOR          = 0U;
    h->SECTORS_AMOUNT        = sectors_amount;
    h->data                  = (uint32_t *)flash_data;
    h->data_regs_size        = data_size_byte;
    h->CRC_control_flag      = (crc_control_flag != 0U) ? CRC_CONTROL_ACTIVE : CRC_CONTROL_DEACTIVE;
    h->_start_addr           = start_addr;
    h->_start_addr_2nd_page  = (sectors_amount > 1U) ? (start_addr + sec_sz) : 0U;
    h->_end_addr             = start_addr + (sectors_amount * sec_sz) - 1U;
    h->_res_addr             = 0U;
    h->_write_width          = write_width;
    h->_payload_aligned_size = aligned_payload;
    h->_record_size          = rec_size;
    h->_sector_size          = sec_sz;
    h->_last_seq             = 0U;
    h->_last_valid_addr      = 0U;
    h->_has_valid_record     = false;
    h->_scanned              = false;
    return SYN_OK;
}

void FlashEEPROM_init(FLASH_EEPROM_h *h, uint32_t start_flash_sector, uint32_t sectors_amount,
                      uint32_t *flash_data, uint32_t data_size_byte, uint32_t CRC_control_flag)
{
    uint32_t start_addr = _flash_sector_start_addr(start_flash_sector);
    if (FlashEEPROM_init_ex(h, start_addr, sectors_amount, flash_data, data_size_byte,
                            FLASH_EEPROM_WRITE_WIDTH, (uint8_t)CRC_control_flag) == SYN_OK) {
        h->START_SECTOR = start_flash_sector;
    }
}

uint32_t read_data_from_FlashEEPROM(FLASH_EEPROM_h *h)
{
    if ((h == NULL) || (h->data == NULL) || (h->data_regs_size == 0U) ||
        (h->_sector_size == 0U)) {
        return 2U;
    }

    bool saw_corrupt = false;
    eeprom_scan_flash(h, &saw_corrupt);

    if (!h->_has_valid_record) {
        memset(h->data, 0xFF, h->data_regs_size);
        return 2U; /* No valid record found */
    }

    if (syn_port_flash_read(h->_last_valid_addr, h->data, h->data_regs_size) != SYN_OK) {
        memset(h->data, 0xFF, h->data_regs_size);
        return 2U;
    }

    return saw_corrupt ? 1U : 0U;
}

SYN_Status write_to_FlashEEPROM(FLASH_EEPROM_h *h)
{
    if ((h == NULL) || (h->data == NULL) || (h->data_regs_size == 0U) ||
        (h->_sector_size == 0U)) {
        return SYN_INVALID_PARAM;
    }

    if (!h->_scanned) {
        eeprom_scan_flash(h, NULL);
    }

    uint32_t slots_per_sec = eeprom_slots_per_sector(h);
    if (slots_per_sec == 0U) {
        return SYN_INVALID_PARAM;
    }

    uint32_t write_addr = h->_res_addr;
    if ((write_addr < h->_start_addr) || (write_addr > h->_end_addr)) {
        write_addr = h->_start_addr;
    }

    uint32_t cur_sec  = (write_addr - h->_start_addr) / h->_sector_size;
    uint32_t sec_base = eeprom_sector_base(h, cur_sec);
    uint32_t slot_idx = (write_addr - sec_base) / h->_record_size;

    if (slot_idx >= slots_per_sec) {
        cur_sec    = (cur_sec + 1U) % h->SECTORS_AMOUNT;
        sec_base   = eeprom_sector_base(h, cur_sec);
        slot_idx   = 0U;
        write_addr = sec_base;
    }

    /* Guarantee target slot (or full sector when starting at slot 0) is erased */
    if ((slot_idx == 0U) && !eeprom_range_is_blank(sec_base, h->_sector_size)) {
        SYN_Status er = syn_port_flash_erase(sec_base);
        if (er != SYN_OK) {
            return er;
        }
    } else if (!eeprom_range_is_blank(write_addr, h->_record_size)) {
        /* Advance across any pre-programmed slot; erase next sector if this sector is full */
        bool found_slot = false;
        for (uint32_t k = slot_idx + 1U; k < slots_per_sec; k++) {
            uint32_t cand = sec_base + (k * h->_record_size);
            if (eeprom_range_is_blank(cand, h->_record_size)) {
                write_addr = cand;
                slot_idx   = k;
                found_slot = true;
                break;
            }
        }
        if (!found_slot) {
            cur_sec    = (cur_sec + 1U) % h->SECTORS_AMOUNT;
            sec_base   = eeprom_sector_base(h, cur_sec);
            slot_idx   = 0U;
            write_addr = sec_base;
            if (!eeprom_range_is_blank(sec_base, h->_sector_size)) {
                SYN_Status er = syn_port_flash_erase(sec_base);
                if (er != SYN_OK) {
                    return er;
                }
            }
        }
    }

    /* Program user payload in write_width-aligned units (last partial unit padded with 0xFF) */
    const uint8_t *src = (const uint8_t *)h->data;
    uint32_t w         = h->_write_width;
    uint32_t full_len  = (h->data_regs_size / w) * w;
    uint32_t rem_len   = h->data_regs_size - full_len;

    if (full_len > 0U) {
        SYN_Status st = syn_port_flash_write(write_addr, src, full_len);
        if (st != SYN_OK) {
            return st;
        }
    }
    if (rem_len > 0U) {
        uint8_t pad_unit[8];
        memset(pad_unit, 0xFF, sizeof(pad_unit));
        memcpy(pad_unit, &src[full_len], rem_len);
        SYN_Status st = syn_port_flash_write(write_addr + full_len, pad_unit, w);
        if (st != SYN_OK) {
            return st;
        }
    }

    /* Program 16-byte trailer LAST so magic commits the record atomically */
    uint32_t next_seq = h->_last_seq + 1U;
    if (next_seq == 0U) {
        next_seq = 1U;
    }

    FlashEepromTrailer tr;
    tr.seq     = next_seq;
    tr.crc32   = eeprom_crc32_mem(src, h->data_regs_size);
    tr.inv_crc = ~tr.crc32;
    tr.magic   = FLASH_EEPROM_TRAILER_MAGIC;

    SYN_Status tr_st = syn_port_flash_write(write_addr + h->_payload_aligned_size, &tr, sizeof(tr));
    if (tr_st != SYN_OK) {
        return tr_st;
    }

    h->_last_seq         = next_seq;
    h->_last_valid_addr  = write_addr;
    h->_has_valid_record = true;

    if ((slot_idx + 1U) < slots_per_sec) {
        h->_res_addr = sec_base + ((slot_idx + 1U) * h->_record_size);
    } else {
        uint32_t next_sec = (cur_sec + 1U) % h->SECTORS_AMOUNT;
        h->_res_addr      = eeprom_sector_base(h, next_sec);
    }

    /* Pre-erase old wraparound sector once data is safely committed in the newer sector */
    if ((h->SECTORS_AMOUNT > 1U) && (slot_idx == 2U)) {
        uint32_t prev_sec      = (cur_sec + h->SECTORS_AMOUNT - 1U) % h->SECTORS_AMOUNT;
        uint32_t prev_sec_base = eeprom_sector_base(h, prev_sec);
        if (!eeprom_range_is_blank(prev_sec_base, h->_sector_size)) {
            (void)syn_port_flash_erase(prev_sec_base);
        }
    }

    return SYN_OK;
}

SYN_Status write_to_FlashEEPROM_if_new_data(FLASH_EEPROM_h *h)
{
    if ((h == NULL) || (h->data == NULL) || (h->data_regs_size == 0U) ||
        (h->_sector_size == 0U)) {
        return SYN_INVALID_PARAM;
    }

    if (!h->_scanned) {
        eeprom_scan_flash(h, NULL);
    }

    if (!h->_has_valid_record) {
        return write_to_FlashEEPROM(h);
    }

    const uint8_t *ram_bytes = (const uint8_t *)h->data;
    uint8_t flash_buf[FLASH_EEPROM_CHUNK_SIZE];
    uint32_t rem = h->data_regs_size;
    uint32_t off = 0U;
    bool differs = false;

    while (rem > 0U) {
        uint32_t chunk = (rem > sizeof(flash_buf)) ? (uint32_t)sizeof(flash_buf) : rem;
        if (syn_port_flash_read(h->_last_valid_addr + off, flash_buf, chunk) != SYN_OK) {
            differs = true;
            break;
        }
        if (memcmp(&ram_bytes[off], flash_buf, chunk) != 0) {
            differs = true;
            break;
        }
        off += chunk;
        rem -= chunk;
    }

    if (differs) {
        return write_to_FlashEEPROM(h);
    }
    return SYN_OK;
}
