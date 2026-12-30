/************************************************************************************//**
* \file         Source/ARMCM33_STM32U3/flash.c
* \brief        Bootloader flash driver source file for STM32U385RGTxQ.
*               1 MB dual-bank Flash (2 x 512 KB), 4 KB pages, 64-bit ECC doubleword.
* \ingroup      Target_ARMCM33_STM32U3
****************************************************************************************/

/****************************************************************************************
* Include files
****************************************************************************************/
#include "boot.h"                                /* bootloader generic header          */
#include <string.h>                              /* memcpy                             */
#if !defined(OPENBLT_FLASH_HOST_TEST)
#include "stm32u3xx_hal.h"                       /* STM32U3 CPU and HAL header         */
#if (BOOT_COM_USB_ENABLE > 0)
#include "../usb.h"
#endif
#endif

static void FlashServiceBackground(void)
{
  CopService();
#if !defined(OPENBLT_FLASH_HOST_TEST) && (BOOT_COM_USB_ENABLE > 0)
  UsbPoll();
#endif
}


/****************************************************************************************
* Macro definitions
****************************************************************************************/
/** \brief Value for an invalid sector entry index into flashLayout[]. */
#define FLASH_INVALID_SECTOR_IDX        (0xffU)
/** \brief Value for an invalid flash address. */
#define FLASH_INVALID_ADDRESS           (0xffffffffUL)
/** \brief Programming block buffer size in bytes (multiple of 8-byte doubleword). */
#define FLASH_WRITE_BLOCK_SIZE          (1024U)
/** \brief Minimum programmable ECC unit size on STM32U3 (64-bit doubleword = 8 bytes). */
#define FLASH_DOUBLEWORD_SIZE           (8U)
/** \brief Total number of sectors in array flashLayout[]. */
#define FLASH_TOTAL_SECTORS             (sizeof(flashLayout) / sizeof(flashLayout[0]))
/** \brief End address of the last sector managed by this driver. */
#define FLASH_END_ADDRESS               (flashLayout[FLASH_TOTAL_SECTORS - 1U].sector_start + \
                                         flashLayout[FLASH_TOTAL_SECTORS - 1U].sector_size - 1U)

#ifndef BOOT_FLASH_VECTOR_TABLE_CS_OFFSET
/** \brief Offset right after the 141-entry STM32U385 vector table (141 * 4 = 0x234). */
#define BOOT_FLASH_VECTOR_TABLE_CS_OFFSET    (0x234U)
#endif

#if (BOOT_FLASH_VECTOR_TABLE_CS_OFFSET >= FLASH_WRITE_BLOCK_SIZE)
#error "BOOT_FLASH_VECTOR_TABLE_CS_OFFSET is set too high. It must lie in the first writable block."
#endif
#if ((BOOT_FLASH_VECTOR_TABLE_CS_OFFSET % 4U) != 0U)
#error "BOOT_FLASH_VECTOR_TABLE_CS_OFFSET must be 4-byte aligned."
#endif


/****************************************************************************************
* Pluggable platform helpers for host unit testing
****************************************************************************************/
#if !defined(OPENBLT_FLASH_HOST_TEST)
static blt_addr FlashHostReadWord(blt_addr addr)
{
  return *(volatile blt_int32u *)(uintptr_t)addr;
}
#else
extern uint32_t TestFlashReadWord(uint32_t addr);
static blt_addr FlashHostReadWord(blt_addr addr)
{
  return (blt_addr)TestFlashReadWord((uint32_t)addr);
}
#endif


/****************************************************************************************
* Type definitions
****************************************************************************************/
typedef struct
{
  blt_addr   sector_start;
  blt_int32u sector_size;
} tFlashSector;

typedef struct
{
  blt_addr   base_addr;
  blt_int8u  data[FLASH_WRITE_BLOCK_SIZE];
} tFlashBlockInfo;


/****************************************************************************************
* Function prototypes
****************************************************************************************/
static blt_bool   FlashInitBlock(tFlashBlockInfo *block, blt_addr address);
static tFlashBlockInfo *FlashSwitchBlock(tFlashBlockInfo *block, blt_addr base_addr);
static blt_bool   FlashAddToBlock(tFlashBlockInfo *block, blt_addr address,
                                  blt_int8u *data, blt_int32u len);
static blt_bool   FlashWriteBlock(tFlashBlockInfo *block);
static blt_bool   FlashEraseSectors(blt_int8u first_sector_idx,
                                    blt_int8u last_sector_idx);
static blt_bool   FlashEmptyCheck(blt_addr base_addr, blt_int32u len);
static blt_bool   FlashBufferEmptyCheck(const blt_int8u *buf, blt_int32u len);
static blt_int8u  FlashGetSectorIdx(blt_addr address);
static uint32_t   FlashGetBank(blt_addr address);
static uint32_t   FlashGetPage(blt_addr address);


/****************************************************************************************
* Local constant declarations
****************************************************************************************/
#if (BOOT_FLASH_CUSTOM_LAYOUT_ENABLE == 0)
/* Default STM32U385RGTxQ (1 MB dual-bank, 4 KB pages) user-application layout.
 *   Bootloader reserved: 0x08000000 - 0x0800FFFF (64 KB, Bank 1 pages 0..15)
 *   Bank 1 user app:     0x08010000 - 0x0807FFFF (448 KB, Bank 1 pages 16..127)
 *   Bank 2 user app:     0x08080000 - 0x080FFFFF (512 KB, Bank 2 pages 0..127)
 * No sector crosses the Bank 1 / Bank 2 boundary (0x08080000).
 */
static const tFlashSector flashLayout[] =
{
  /* Bank 1 (512 KB total: 0x08000000 - 0x0807FFFF) */
  { 0x08010000UL, 0x00010000UL },   /*  64 KB: pages  16.. 31 */
  { 0x08020000UL, 0x00020000UL },   /* 128 KB: pages  32.. 63 */
  { 0x08040000UL, 0x00020000UL },   /* 128 KB: pages  64.. 95 */
  { 0x08060000UL, 0x00020000UL },   /* 128 KB: pages  96..127 */
  /* Bank 2 (512 KB total: 0x08080000 - 0x080FFFFF) */
  { 0x08080000UL, 0x00020000UL },   /* 128 KB: pages   0.. 31 */
  { 0x080A0000UL, 0x00020000UL },   /* 128 KB: pages  32.. 63 */
  { 0x080C0000UL, 0x00020000UL },   /* 128 KB: pages  64.. 95 */
  { 0x080E0000UL, 0x00020000UL },   /* 128 KB: pages  96..127 */
};
#else
#include "flash_layout.c"
#endif /* BOOT_FLASH_CUSTOM_LAYOUT_ENABLE == 0 */


/****************************************************************************************
* Local data declarations
****************************************************************************************/
static tFlashBlockInfo blockInfo;
static tFlashBlockInfo bootBlockInfo;


/************************************************************************************//**
** \brief     Initializes the flash driver.
** \return    none.
****************************************************************************************/
void FlashInit(void)
{
  blockInfo.base_addr = FLASH_INVALID_ADDRESS;
  bootBlockInfo.base_addr = FLASH_INVALID_ADDRESS;
} /*** end of FlashInit ***/


/************************************************************************************//**
** \brief     Reinitializes the flash driver.
** \return    none.
****************************************************************************************/
void FlashReinit(void)
{
  blockInfo.base_addr = FLASH_INVALID_ADDRESS;
  bootBlockInfo.base_addr = FLASH_INVALID_ADDRESS;
} /*** end of FlashReinit ***/


/************************************************************************************//**
** \brief     Writes the data to flash through the block manager.
** \return    BLT_TRUE if successful, BLT_FALSE otherwise.
****************************************************************************************/
blt_bool FlashWrite(blt_addr addr, blt_int32u len, blt_int8u *data)
{
  blt_bool result = BLT_TRUE;
  blt_addr base_addr;

  if (len == 0U)
  {
    return BLT_TRUE;
  }

  if (data == BLT_NULL)
  {
    return BLT_FALSE;
  }

  /* Verify start and end addresses fall within the managed flashLayout[] table. */
  if ((FlashGetSectorIdx(addr) == FLASH_INVALID_SECTOR_IDX) ||
      (FlashGetSectorIdx(addr + len - 1U) == FLASH_INVALID_SECTOR_IDX))
  {
    return BLT_FALSE;
  }

  /* Ensure the block info structs are initialized for the target address. */
  base_addr = (addr / FLASH_WRITE_BLOCK_SIZE) * FLASH_WRITE_BLOCK_SIZE;
  if (base_addr == flashLayout[0].sector_start)
  {
    if (bootBlockInfo.base_addr == FLASH_INVALID_ADDRESS)
    {
      if (FlashInitBlock(&bootBlockInfo, base_addr) == BLT_FALSE)
      {
        return BLT_FALSE;
      }
    }
    result = FlashAddToBlock(&bootBlockInfo, addr, data, len);
  }
  else
  {
    if (blockInfo.base_addr == FLASH_INVALID_ADDRESS)
    {
      if (FlashInitBlock(&blockInfo, base_addr) == BLT_FALSE)
      {
        return BLT_FALSE;
      }
    }
    result = FlashAddToBlock(&blockInfo, addr, data, len);
  }

  return result;
} /*** end of FlashWrite ***/


/************************************************************************************//**
** \brief     Erases the flash sectors covering [addr, addr + len - 1].
** \return    BLT_TRUE if successful, BLT_FALSE otherwise.
****************************************************************************************/
blt_bool FlashErase(blt_addr addr, blt_int32u len)
{
  blt_int8u first_sector_idx;
  blt_int8u last_sector_idx;

  if (len == 0U)
  {
    return BLT_TRUE;
  }

  first_sector_idx = FlashGetSectorIdx(addr);
  last_sector_idx  = FlashGetSectorIdx(addr + len - 1U);
  if ((first_sector_idx == FLASH_INVALID_SECTOR_IDX) ||
      (last_sector_idx == FLASH_INVALID_SECTOR_IDX))
  {
    return BLT_FALSE;
  }

  return FlashEraseSectors(first_sector_idx, last_sector_idx);
} /*** end of FlashErase ***/


/************************************************************************************//**
** \brief     Writes the OpenBLT 2's-complement vector table checksum at
**            flashLayout[0].sector_start + BOOT_FLASH_VECTOR_TABLE_CS_OFFSET.
** \return    BLT_TRUE if successful, BLT_FALSE otherwise.
****************************************************************************************/
blt_bool FlashWriteChecksum(void)
{
  blt_int32u signature_checksum = 0U;
  blt_bool   result;

  if (bootBlockInfo.base_addr == FLASH_INVALID_ADDRESS)
  {
    if (FlashInitBlock(&bootBlockInfo, flashLayout[0].sector_start) == BLT_FALSE)
    {
      return BLT_FALSE;
    }
  }

#if (BOOT_FLASH_CRYPTO_HOOKS_ENABLE > 0)
  if (FlashCryptoDecryptDataHook(bootBlockInfo.base_addr, bootBlockInfo.data,
                                 FLASH_WRITE_BLOCK_SIZE) == BLT_FALSE)
  {
    return BLT_FALSE;
  }
#endif

  /* Sum the first 7 Cortex-M vector entries (0x00 .. 0x18). */
  signature_checksum += *(volatile blt_int32u *)(&bootBlockInfo.data[0x00U]);
  signature_checksum += *(volatile blt_int32u *)(&bootBlockInfo.data[0x04U]);
  signature_checksum += *(volatile blt_int32u *)(&bootBlockInfo.data[0x08U]);
  signature_checksum += *(volatile blt_int32u *)(&bootBlockInfo.data[0x0CU]);
  signature_checksum += *(volatile blt_int32u *)(&bootBlockInfo.data[0x10U]);
  signature_checksum += *(volatile blt_int32u *)(&bootBlockInfo.data[0x14U]);
  signature_checksum += *(volatile blt_int32u *)(&bootBlockInfo.data[0x18U]);
  signature_checksum = ~signature_checksum;
  signature_checksum += 1U;

  result = FlashWrite(flashLayout[0].sector_start + BOOT_FLASH_VECTOR_TABLE_CS_OFFSET,
                      sizeof(blt_int32u), (blt_int8u *)&signature_checksum);
  return result;
} /*** end of FlashWriteChecksum ***/


/************************************************************************************//**
** \brief     Verifies the OpenBLT vector table checksum in flash.
** \return    BLT_TRUE if valid user program is present, BLT_FALSE otherwise.
****************************************************************************************/
blt_bool FlashVerifyChecksum(void)
{
  blt_int32u signature_checksum = 0U;
  blt_addr   base = flashLayout[0].sector_start;

  signature_checksum += (blt_int32u)FlashHostReadWord(base + 0x00U);
  signature_checksum += (blt_int32u)FlashHostReadWord(base + 0x04U);
  signature_checksum += (blt_int32u)FlashHostReadWord(base + 0x08U);
  signature_checksum += (blt_int32u)FlashHostReadWord(base + 0x0CU);
  signature_checksum += (blt_int32u)FlashHostReadWord(base + 0x10U);
  signature_checksum += (blt_int32u)FlashHostReadWord(base + 0x14U);
  signature_checksum += (blt_int32u)FlashHostReadWord(base + 0x18U);
  signature_checksum += (blt_int32u)FlashHostReadWord(base + BOOT_FLASH_VECTOR_TABLE_CS_OFFSET);

  return (signature_checksum == 0U) ? BLT_TRUE : BLT_FALSE;
} /*** end of FlashVerifyChecksum ***/


/************************************************************************************//**
** \brief     Flushes any buffered blocks to flash at the end of programming.
** \return    BLT_TRUE if successful, BLT_FALSE otherwise.
****************************************************************************************/
blt_bool FlashDone(void)
{
  if (blockInfo.base_addr != FLASH_INVALID_ADDRESS)
  {
    if (FlashWriteBlock(&blockInfo) == BLT_FALSE)
    {
      return BLT_FALSE;
    }
    blockInfo.base_addr = FLASH_INVALID_ADDRESS;
  }

  if (bootBlockInfo.base_addr != FLASH_INVALID_ADDRESS)
  {
    if (FlashWriteBlock(&bootBlockInfo) == BLT_FALSE)
    {
      return BLT_FALSE;
    }
    bootBlockInfo.base_addr = FLASH_INVALID_ADDRESS;
  }

  return BLT_TRUE;
} /*** end of FlashDone ***/


/************************************************************************************//**
** \brief     Returns base address of the user application.
****************************************************************************************/
blt_addr FlashGetUserProgBaseAddress(void)
{
  return flashLayout[0].sector_start;
} /*** end of FlashGetUserProgBaseAddress ***/


/************************************************************************************//**
** \brief     Returns last address managed by the flash layout.
****************************************************************************************/
blt_addr FlashGetUserProgLastAddress(void)
{
  return FLASH_END_ADDRESS;
} /*** end of FlashGetUserProgLastAddress ***/


/************************************************************************************//**
** \brief     Initializes a RAM block buffer from flash contents.
****************************************************************************************/
static blt_bool FlashInitBlock(tFlashBlockInfo *block, blt_addr address)
{
  blt_int32u i;

  if ((address % FLASH_WRITE_BLOCK_SIZE) != 0U)
  {
    return BLT_FALSE;
  }

  if (FlashGetSectorIdx(address) == FLASH_INVALID_SECTOR_IDX)
  {
    return BLT_FALSE;
  }

  block->base_addr = address;
#if !defined(OPENBLT_FLASH_HOST_TEST)
  CpuMemCopy((blt_addr)block->data, address, FLASH_WRITE_BLOCK_SIZE);
#else
  for (i = 0U; i < (FLASH_WRITE_BLOCK_SIZE / 4U); i++)
  {
    blt_int32u w = (blt_int32u)FlashHostReadWord(address + (i * 4U));
    memcpy(&block->data[i * 4U], &w, 4U);
  }
#endif
  (void)i;
  return BLT_TRUE;
} /*** end of FlashInitBlock ***/


/************************************************************************************//**
** \brief     Flushes the active block and loads the block containing base_addr.
****************************************************************************************/
static tFlashBlockInfo *FlashSwitchBlock(tFlashBlockInfo *block, blt_addr base_addr)
{
  tFlashBlockInfo *new_block = block;

  /* Wait for bootBlockInfo flush until FlashDone() so checksum can be patched in RAM. */
  if (block != &bootBlockInfo)
  {
    if (FlashWriteBlock(block) == BLT_FALSE)
    {
      return BLT_NULL;
    }
  }

  if (base_addr == flashLayout[0].sector_start)
  {
    if (bootBlockInfo.base_addr == FLASH_INVALID_ADDRESS)
    {
      if (FlashInitBlock(&bootBlockInfo, base_addr) == BLT_FALSE)
      {
        return BLT_NULL;
      }
    }
    new_block = &bootBlockInfo;
  }
  else
  {
    if (FlashInitBlock(&blockInfo, base_addr) == BLT_FALSE)
    {
      return BLT_NULL;
    }
    new_block = &blockInfo;
  }

  return new_block;
} /*** end of FlashSwitchBlock ***/


/************************************************************************************//**
** \brief     Copies data into the block buffer, flushing/switching as needed.
****************************************************************************************/
static blt_bool FlashAddToBlock(tFlashBlockInfo *block, blt_addr address,
                                blt_int8u *data, blt_int32u len)
{
  blt_addr   current_base_addr;
  blt_int32u offset;
  blt_int32u i;

  for (i = 0U; i < len; i++)
  {
    current_base_addr = ((address + i) / FLASH_WRITE_BLOCK_SIZE) * FLASH_WRITE_BLOCK_SIZE;
    if (current_base_addr != block->base_addr)
    {
      block = FlashSwitchBlock(block, current_base_addr);
      if (block == BLT_NULL)
      {
        return BLT_FALSE;
      }
    }
    offset = (address + i) - block->base_addr;
    block->data[offset] = data[i];
  }

  return BLT_TRUE;
} /*** end of FlashAddToBlock ***/


/************************************************************************************//**
** \brief     Programs FLASH_WRITE_BLOCK_SIZE bytes in 64-bit doublewords (STM32U3 ECC).
****************************************************************************************/
static blt_bool FlashWriteBlock(tFlashBlockInfo *block)
{
  blt_bool   result = BLT_TRUE;
  blt_addr   prog_addr;
  blt_int32u dword_cnt;
  blt_int32u word_cnt;
  uint64_t   dword_buf;
#if !defined(OPENBLT_FLASH_HOST_TEST) && defined(HAL_ICACHE_MODULE_ENABLED)
  uint32_t   icache_was_enabled = 0U;
#endif

  if (FlashGetSectorIdx(block->base_addr) == FLASH_INVALID_SECTOR_IDX)
  {
    return BLT_FALSE;
  }

#if (BOOT_FLASH_CRYPTO_HOOKS_ENABLE > 0)
  #if (BOOT_NVM_CHECKSUM_HOOKS_ENABLE == 0)
  if (block != &bootBlockInfo)
  #endif
  {
    if (FlashCryptoDecryptDataHook(block->base_addr, block->data,
                                   FLASH_WRITE_BLOCK_SIZE) == BLT_FALSE)
    {
      return BLT_FALSE;
    }
  }
#endif

  /* Skip programming if the entire block matches the erased state (all 0xFF). */
  if (FlashBufferEmptyCheck(block->data, FLASH_WRITE_BLOCK_SIZE) == BLT_TRUE)
  {
    return BLT_TRUE;
  }

#if !defined(OPENBLT_FLASH_HOST_TEST) && defined(HAL_ICACHE_MODULE_ENABLED)
  icache_was_enabled = HAL_ICACHE_IsEnabled();
  if (icache_was_enabled != 0U)
  {
    (void)HAL_ICACHE_Disable();
  }
#endif

  (void)HAL_FLASH_Unlock();
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

  for (dword_cnt = 0U; dword_cnt < (FLASH_WRITE_BLOCK_SIZE / FLASH_DOUBLEWORD_SIZE); dword_cnt++)
  {
    prog_addr = block->base_addr + (dword_cnt * FLASH_DOUBLEWORD_SIZE);
    /* Copy into an 8-byte aligned uint64_t buffer; STM32U3 HAL takes a RAM pointer. */
    memcpy(&dword_buf, &block->data[dword_cnt * FLASH_DOUBLEWORD_SIZE], FLASH_DOUBLEWORD_SIZE);
    if ((dword_cnt & 0x07U) == 0U)
    {
      FlashServiceBackground();
    }
    else
    {
      CopService();
    }
    /* Skip erased doublewords to preserve flash endurance and avoid redundant programming. */
    if (dword_buf == UINT64_MAX)
    {
      continue;
    }
    if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, prog_addr,
                          (uint32_t)(uintptr_t)&dword_buf) != HAL_OK)
    {
      result = BLT_FALSE;
      break;
    }
  }

  (void)HAL_FLASH_Lock();

#if !defined(OPENBLT_FLASH_HOST_TEST) && defined(HAL_ICACHE_MODULE_ENABLED)
  (void)HAL_ICACHE_Invalidate();
  if (icache_was_enabled != 0U)
  {
    (void)HAL_ICACHE_Enable();
  }
#endif

  if (result == BLT_TRUE)
  {
    CopService();
    for (word_cnt = 0U; word_cnt < (FLASH_WRITE_BLOCK_SIZE / sizeof(blt_int32u)); word_cnt++)
    {
      blt_addr   word_addr = block->base_addr + (word_cnt * sizeof(blt_int32u));
      blt_int32u expected;
      memcpy(&expected, &block->data[word_cnt * sizeof(blt_int32u)], sizeof(expected));
      if ((blt_int32u)FlashHostReadWord(word_addr) != expected)
      {
        result = BLT_FALSE;
        break;
      }
    }
  }

  return result;
} /*** end of FlashWriteBlock ***/


/************************************************************************************//**
** \brief     Erases flashLayout[first_sector_idx .. last_sector_idx].
****************************************************************************************/
static blt_bool FlashEraseSectors(blt_int8u first_sector_idx, blt_int8u last_sector_idx)
{
  blt_bool               result = BLT_TRUE;
  blt_int8u              sectorIdx;
  blt_addr               sectorBaseAddr;
  blt_int32u             sectorSize;
  FLASH_EraseInitTypeDef eraseInitStruct;
  uint32_t               pageEraseError = 0U;
#if !defined(OPENBLT_FLASH_HOST_TEST) && defined(HAL_ICACHE_MODULE_ENABLED)
  uint32_t               icache_was_enabled = 0U;
#endif

  if ((first_sector_idx > last_sector_idx) || (last_sector_idx >= FLASH_TOTAL_SECTORS))
  {
    return BLT_FALSE;
  }

#if !defined(OPENBLT_FLASH_HOST_TEST) && defined(HAL_ICACHE_MODULE_ENABLED)
  icache_was_enabled = HAL_ICACHE_IsEnabled();
  if (icache_was_enabled != 0U)
  {
    (void)HAL_ICACHE_Disable();
  }
#endif

  (void)HAL_FLASH_Unlock();
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

  for (sectorIdx = first_sector_idx; sectorIdx <= last_sector_idx; sectorIdx++)
  {
    CopService();
    sectorBaseAddr = flashLayout[sectorIdx].sector_start;
    sectorSize     = flashLayout[sectorIdx].sector_size;

    if ((sectorBaseAddr == FLASH_INVALID_ADDRESS) || (sectorSize == 0U))
    {
      result = BLT_FALSE;
      break;
    }

    /* Enforce page alignment and prevent crossing Bank 1 / Bank 2 boundary. */
    if (((sectorBaseAddr % FLASH_PAGE_SIZE) != 0U) ||
        ((sectorSize % FLASH_PAGE_SIZE) != 0U) ||
        (FlashGetBank(sectorBaseAddr) != FlashGetBank(sectorBaseAddr + sectorSize - 1U)))
    {
      result = BLT_FALSE;
      break;
    }

    /* Erase one 4 KB page at a time so USB polling and watchdog stay responsive. */
    {
      uint32_t num_pages = sectorSize / FLASH_PAGE_SIZE;
      uint32_t first_page = FlashGetPage(sectorBaseAddr);
      uint32_t bank = FlashGetBank(sectorBaseAddr);
      uint32_t page_idx;

      for (page_idx = 0U; page_idx < num_pages; page_idx++)
      {
        blt_addr page_addr = sectorBaseAddr + (page_idx * FLASH_PAGE_SIZE);
        FlashServiceBackground();

        if (FlashEmptyCheck(page_addr, FLASH_PAGE_SIZE) == BLT_FALSE)
        {
          memset(&eraseInitStruct, 0, sizeof(eraseInitStruct));
          eraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;
          eraseInitStruct.Banks     = bank;
          eraseInitStruct.Page      = first_page + page_idx;
          eraseInitStruct.NbPages   = 1U;

          if (HAL_FLASHEx_Erase(&eraseInitStruct, &pageEraseError) != HAL_OK)
          {
            result = BLT_FALSE;
            break;
          }
        }
      }
      if (result == BLT_FALSE)
      {
        break;
      }
    }
  }

  (void)HAL_FLASH_Lock();

#if !defined(OPENBLT_FLASH_HOST_TEST) && defined(HAL_ICACHE_MODULE_ENABLED)
  (void)HAL_ICACHE_Invalidate();
  if (icache_was_enabled != 0U)
  {
    (void)HAL_ICACHE_Enable();
  }
#endif

  return result;
} /*** end of FlashEraseSectors ***/


/************************************************************************************//**
** \brief     Checks if a RAM buffer [buf, buf + len) is all 0xFF.
****************************************************************************************/
static blt_bool FlashBufferEmptyCheck(const blt_int8u *buf, blt_int32u len)
{
  blt_int32u i;

  for (i = 0U; i < len; i++)
  {
    if ((i % 128U) == 0U)
    {
      CopService();
    }
    if (buf[i] != 0xFFU)
    {
      return BLT_FALSE;
    }
  }

  return BLT_TRUE;
} /*** end of FlashBufferEmptyCheck ***/


/************************************************************************************//**
** \brief     Checks if flash range [base_addr, base_addr + len) is all 0xFF.
****************************************************************************************/
static blt_bool FlashEmptyCheck(blt_addr base_addr, blt_int32u len)
{
  blt_int32u wordCnt;
  blt_int32u totalWords;
  blt_int32u remBytes;

  totalWords = len / sizeof(blt_int32u);
  remBytes   = len % sizeof(blt_int32u);

  for (wordCnt = 0U; wordCnt < totalWords; wordCnt++)
  {
    blt_int32u val;
    if ((wordCnt % 32U) == 0U)
    {
      CopService();
    }
    val = (blt_int32u)FlashHostReadWord(base_addr + (wordCnt * 4U));
#if !defined(OPENBLT_FLASH_HOST_TEST)
    if ((FLASH->ECCDR & FLASH_ECCDR_ECCD) != 0U)
    {
      FLASH->ECCDR = FLASH_ECCDR_ECCD;
      __DSB();
      return BLT_FALSE;
    }
#endif
    if (val != 0xFFFFFFFFUL)
    {
      return BLT_FALSE;
    }
  }

  if (remBytes != 0U)
  {
    blt_int32u w = (blt_int32u)FlashHostReadWord(base_addr + (totalWords * 4U));
    for (blt_int32u i = 0U; i < remBytes; i++)
    {
      if (((w >> (i * 8U)) & 0xFFU) != 0xFFU)
      {
        return BLT_FALSE;
      }
    }
  }

  return BLT_TRUE;
} /*** end of FlashEmptyCheck ***/


/************************************************************************************//**
** \brief     Determines flashLayout[] index containing address.
****************************************************************************************/
static blt_int8u FlashGetSectorIdx(blt_addr address)
{
  blt_int8u sectorIdx;

  for (sectorIdx = 0U; sectorIdx < FLASH_TOTAL_SECTORS; sectorIdx++)
  {
    if ((address >= flashLayout[sectorIdx].sector_start) &&
        (address < (flashLayout[sectorIdx].sector_start + flashLayout[sectorIdx].sector_size)))
    {
      return sectorIdx;
    }
  }

  return FLASH_INVALID_SECTOR_IDX;
} /*** end of FlashGetSectorIdx ***/


/************************************************************************************//**
** \brief     Gets the STM32U3 flash bank for a given address (honors SWAP_BANK).
****************************************************************************************/
static uint32_t FlashGetBank(blt_addr address)
{
  uint32_t in_lower_half = (address < (FLASH_BASE + FLASH_BANK_SIZE)) ? 1U : 0U;
#if defined(FLASH_OPTR_SWAP_BANK) && !defined(OPENBLT_FLASH_HOST_TEST)
  uint32_t swapped = (READ_BIT(FLASH->OPTR, FLASH_OPTR_SWAP_BANK) != 0U) ? 1U : 0U;
  return (in_lower_half ^ swapped) ? FLASH_BANK_1 : FLASH_BANK_2;
#else
  return (in_lower_half != 0U) ? FLASH_BANK_1 : FLASH_BANK_2;
#endif
} /*** end of FlashGetBank ***/


/************************************************************************************//**
** \brief     Gets the 0-based page number within its bank (0..127 for 4 KB pages).
****************************************************************************************/
static uint32_t FlashGetPage(blt_addr address)
{
  return ((address - FLASH_BASE) % FLASH_BANK_SIZE) / FLASH_PAGE_SIZE;
} /*** end of FlashGetPage ***/

/*********************************** end of flash.c ************************************/
