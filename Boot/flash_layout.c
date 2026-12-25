/****************************************************************************************
* STM32U385RGTxQ (1 MB dual-bank Flash, 4 KB pages) custom OpenBLT sector layout.
*
*   Bootloader region:  0x08000000 - 0x0800FFFF ( 64 KB, Bank 1 pages  0.. 15)
*   User App (Bank 1):  0x08010000 - 0x0807FFFF (448 KB, Bank 1 pages 16..127)
*   User App (Bank 2):  0x08080000 - 0x080FFFFF (512 KB, Bank 2 pages  0..127)
*
* No sector crosses the Bank 1 / Bank 2 boundary (0x08080000).
* Note: If you also use FlashEEPROM in Sectors 123..127 (0x0807B000..0x0807FFFF),
* shrink the last Bank 1 entry below so OpenBLT does not overwrite EEPROM data.
****************************************************************************************/
static const tFlashSector flashLayout[] =
{
  /* Bank 1 (512 KB: 0x08000000 - 0x0807FFFF) */
  { 0x08010000UL, 0x00010000UL },   /*  64 KB: Bank 1 pages  16.. 31 */
  { 0x08020000UL, 0x00020000UL },   /* 128 KB: Bank 1 pages  32.. 63 */
  { 0x08040000UL, 0x00020000UL },   /* 128 KB: Bank 1 pages  64.. 95 */
  { 0x08060000UL, 0x00020000UL },   /* 128 KB: Bank 1 pages  96..127 */
  /* Bank 2 (512 KB: 0x08080000 - 0x080FFFFF) */
  { 0x08080000UL, 0x00020000UL },   /* 128 KB: Bank 2 pages   0.. 31 */
  { 0x080A0000UL, 0x00020000UL },   /* 128 KB: Bank 2 pages  32.. 63 */
  { 0x080C0000UL, 0x00020000UL },   /* 128 KB: Bank 2 pages  64.. 95 */
  { 0x080E0000UL, 0x00020000UL },   /* 128 KB: Bank 2 pages  96..127 */
};
