#ifndef __FLASH_SECTORS_H
#define __FLASH_SECTORS_H

#include <stdint.h>

#if !defined(FLASH_EEPROM_HOST_TEST)
#include "main.h"
#endif

// Structure for storing information about flash memory sectors
typedef struct {
    uint32_t start_addr;    // Sector start address
    uint32_t end_addr;      // Sector end address (inclusive)
    uint32_t size_kb;       // Sector size in Kb
} FlashSectorInfo;

// ==================== STM32U385xx series ====================
#if defined(STM32U385xx)

static const FlashSectorInfo sector_info[] = {
    // each Sector  4 KBytes 
	// Bank 1 (512 KBytes 128Pages)
	{0x08000000, 0x08000FFF, 4},// Sector 0    4 KBytes
	{0x08001000, 0x08001FFF, 4},// Sector 1    4 KBytes
	{0x08002000, 0x08002FFF, 4},// Sector 2    4 KBytes
	{0x08003000, 0x08003FFF, 4},// Sector 3    4 KBytes
	{0x08004000, 0x08004FFF, 4},// Sector 4    4 KBytes
	{0x08005000, 0x08005FFF, 4},// Sector 5    4 KBytes
	{0x08006000, 0x08006FFF, 4},// Sector 6    4 KBytes
	{0x08007000, 0x08007FFF, 4},// Sector 7    4 KBytes
	{0x08008000, 0x08008FFF, 4},// Sector 8    4 KBytes
	{0x08009000, 0x08009FFF, 4},// Sector 9    4 KBytes
	{0x0800A000, 0x0800AFFF, 4},// Sector 10   4 KBytes
	{0x0800B000, 0x0800BFFF, 4},// Sector 11   4 KBytes
	{0x0800C000, 0x0800CFFF, 4},// Sector 12   4 KBytes
	{0x0800D000, 0x0800DFFF, 4},// Sector 13   4 KBytes
	{0x0800E000, 0x0800EFFF, 4},// Sector 14   4 KBytes
	{0x0800F000, 0x0800FFFF, 4},// Sector 15   4 KBytes
	{0x08010000, 0x08010FFF, 4},// Sector 16   4 KBytes
	{0x08011000, 0x08011FFF, 4},// Sector 17   4 KBytes
	{0x08012000, 0x08012FFF, 4},// Sector 18   4 KBytes
	{0x08013000, 0x08013FFF, 4},// Sector 19   4 KBytes
	{0x08014000, 0x08014FFF, 4},// Sector 20   4 KBytes
	{0x08015000, 0x08015FFF, 4},// Sector 21   4 KBytes
	{0x08016000, 0x08016FFF, 4},// Sector 22   4 KBytes
	{0x08017000, 0x08017FFF, 4},// Sector 23   4 KBytes
	{0x08018000, 0x08018FFF, 4},// Sector 24   4 KBytes
	{0x08019000, 0x08019FFF, 4},// Sector 25   4 KBytes
	{0x0801A000, 0x0801AFFF, 4},// Sector 26   4 KBytes
	{0x0801B000, 0x0801BFFF, 4},// Sector 27   4 KBytes
	{0x0801C000, 0x0801CFFF, 4},// Sector 28   4 KBytes
	{0x0801D000, 0x0801DFFF, 4},// Sector 29   4 KBytes
	{0x0801E000, 0x0801EFFF, 4},// Sector 30   4 KBytes
	{0x0801F000, 0x0801FFFF, 4},// Sector 31   4 KBytes
	{0x08020000, 0x08020FFF, 4},// Sector 32   4 KBytes
	{0x08021000, 0x08021FFF, 4},// Sector 33   4 KBytes
	{0x08022000, 0x08022FFF, 4},// Sector 34   4 KBytes
	{0x08023000, 0x08023FFF, 4},// Sector 35   4 KBytes
	{0x08024000, 0x08024FFF, 4},// Sector 36   4 KBytes
	{0x08025000, 0x08025FFF, 4},// Sector 37   4 KBytes
	{0x08026000, 0x08026FFF, 4},// Sector 38   4 KBytes
	{0x08027000, 0x08027FFF, 4},// Sector 39   4 KBytes
	{0x08028000, 0x08028FFF, 4},// Sector 40   4 KBytes
	{0x08029000, 0x08029FFF, 4},// Sector 41   4 KBytes
	{0x0802A000, 0x0802AFFF, 4},// Sector 42   4 KBytes
	{0x0802B000, 0x0802BFFF, 4},// Sector 43   4 KBytes
	{0x0802C000, 0x0802CFFF, 4},// Sector 44   4 KBytes
	{0x0802D000, 0x0802DFFF, 4},// Sector 45   4 KBytes
	{0x0802E000, 0x0802EFFF, 4},// Sector 46   4 KBytes
	{0x0802F000, 0x0802FFFF, 4},// Sector 47   4 KBytes
	{0x08030000, 0x08030FFF, 4},// Sector 48   4 KBytes
	{0x08031000, 0x08031FFF, 4},// Sector 49   4 KBytes
	{0x08032000, 0x08032FFF, 4},// Sector 50   4 KBytes
	{0x08033000, 0x08033FFF, 4},// Sector 51   4 KBytes
	{0x08034000, 0x08034FFF, 4},// Sector 52   4 KBytes
	{0x08035000, 0x08035FFF, 4},// Sector 53   4 KBytes
	{0x08036000, 0x08036FFF, 4},// Sector 54   4 KBytes
	{0x08037000, 0x08037FFF, 4},// Sector 55   4 KBytes
	{0x08038000, 0x08038FFF, 4},// Sector 56   4 KBytes
	{0x08039000, 0x08039FFF, 4},// Sector 57   4 KBytes
	{0x0803A000, 0x0803AFFF, 4},// Sector 58   4 KBytes
	{0x0803B000, 0x0803BFFF, 4},// Sector 59   4 KBytes
	{0x0803C000, 0x0803CFFF, 4},// Sector 60   4 KBytes
	{0x0803D000, 0x0803DFFF, 4},// Sector 61   4 KBytes
	{0x0803E000, 0x0803EFFF, 4},// Sector 62   4 KBytes
	{0x0803F000, 0x0803FFFF, 4},// Sector 63   4 KBytes
	{0x08040000, 0x08040FFF, 4},// Sector 64   4 KBytes
	{0x08041000, 0x08041FFF, 4},// Sector 65   4 KBytes
	{0x08042000, 0x08042FFF, 4},// Sector 66   4 KBytes
	{0x08043000, 0x08043FFF, 4},// Sector 67   4 KBytes
	{0x08044000, 0x08044FFF, 4},// Sector 68   4 KBytes
	{0x08045000, 0x08045FFF, 4},// Sector 69   4 KBytes
	{0x08046000, 0x08046FFF, 4},// Sector 70   4 KBytes
	{0x08047000, 0x08047FFF, 4},// Sector 71   4 KBytes
	{0x08048000, 0x08048FFF, 4},// Sector 72   4 KBytes
	{0x08049000, 0x08049FFF, 4},// Sector 73   4 KBytes
	{0x0804A000, 0x0804AFFF, 4},// Sector 74   4 KBytes
	{0x0804B000, 0x0804BFFF, 4},// Sector 75   4 KBytes
	{0x0804C000, 0x0804CFFF, 4},// Sector 76   4 KBytes
	{0x0804D000, 0x0804DFFF, 4},// Sector 77   4 KBytes
	{0x0804E000, 0x0804EFFF, 4},// Sector 78   4 KBytes
	{0x0804F000, 0x0804FFFF, 4},// Sector 79   4 KBytes
	{0x08050000, 0x08050FFF, 4},// Sector 80   4 KBytes
	{0x08051000, 0x08051FFF, 4},// Sector 81   4 KBytes
	{0x08052000, 0x08052FFF, 4},// Sector 82   4 KBytes
	{0x08053000, 0x08053FFF, 4},// Sector 83   4 KBytes
	{0x08054000, 0x08054FFF, 4},// Sector 84   4 KBytes
	{0x08055000, 0x08055FFF, 4},// Sector 85   4 KBytes
	{0x08056000, 0x08056FFF, 4},// Sector 86   4 KBytes
	{0x08057000, 0x08057FFF, 4},// Sector 87   4 KBytes
	{0x08058000, 0x08058FFF, 4},// Sector 88   4 KBytes
	{0x08059000, 0x08059FFF, 4},// Sector 89   4 KBytes
	{0x0805A000, 0x0805AFFF, 4},// Sector 90   4 KBytes
	{0x0805B000, 0x0805BFFF, 4},// Sector 91   4 KBytes
	{0x0805C000, 0x0805CFFF, 4},// Sector 92   4 KBytes
	{0x0805D000, 0x0805DFFF, 4},// Sector 93   4 KBytes
	{0x0805E000, 0x0805EFFF, 4},// Sector 94   4 KBytes
	{0x0805F000, 0x0805FFFF, 4},// Sector 95   4 KBytes
	{0x08060000, 0x08060FFF, 4},// Sector 96   4 KBytes
	{0x08061000, 0x08061FFF, 4},// Sector 97   4 KBytes
	{0x08062000, 0x08062FFF, 4},// Sector 98   4 KBytes
	{0x08063000, 0x08063FFF, 4},// Sector 99   4 KBytes
	{0x08064000, 0x08064FFF, 4},// Sector 100  4 KBytes
	{0x08065000, 0x08065FFF, 4},// Sector 101  4 KBytes
	{0x08066000, 0x08066FFF, 4},// Sector 102  4 KBytes
	{0x08067000, 0x08067FFF, 4},// Sector 103  4 KBytes
	{0x08068000, 0x08068FFF, 4},// Sector 104  4 KBytes
	{0x08069000, 0x08069FFF, 4},// Sector 105  4 KBytes
	{0x0806A000, 0x0806AFFF, 4},// Sector 106  4 KBytes
	{0x0806B000, 0x0806BFFF, 4},// Sector 107  4 KBytes
	{0x0806C000, 0x0806CFFF, 4},// Sector 108  4 KBytes
	{0x0806D000, 0x0806DFFF, 4},// Sector 109  4 KBytes
	{0x0806E000, 0x0806EFFF, 4},// Sector 110  4 KBytes
	{0x0806F000, 0x0806FFFF, 4},// Sector 111  4 KBytes
	{0x08070000, 0x08070FFF, 4},// Sector 112  4 KBytes
	{0x08071000, 0x08071FFF, 4},// Sector 113  4 KBytes
	{0x08072000, 0x08072FFF, 4},// Sector 114  4 KBytes
	{0x08073000, 0x08073FFF, 4},// Sector 115  4 KBytes
	{0x08074000, 0x08074FFF, 4},// Sector 116  4 KBytes
	{0x08075000, 0x08075FFF, 4},// Sector 117  4 KBytes
	{0x08076000, 0x08076FFF, 4},// Sector 118  4 KBytes
	{0x08077000, 0x08077FFF, 4},// Sector 119  4 KBytes
	{0x08078000, 0x08078FFF, 4},// Sector 120  4 KBytes
	{0x08079000, 0x08079FFF, 4},// Sector 121  4 KBytes
	{0x0807A000, 0x0807AFFF, 4},// Sector 122  4 KBytes
	{0x0807B000, 0x0807BFFF, 4},// Sector 123  4 KBytes
	{0x0807C000, 0x0807CFFF, 4},// Sector 124  4 KBytes
	{0x0807D000, 0x0807DFFF, 4},// Sector 125  4 KBytes
	{0x0807E000, 0x0807EFFF, 4},// Sector 126  4 KBytes
	{0x0807F000, 0x0807FFFF, 4} // Sector 127  4 KBytes
};

#define FLASH_SECTOR_COUNT ((uint32_t)(sizeof(sector_info) / sizeof(sector_info[0])))

#endif



#endif // __FLASH_SECTORS_H
