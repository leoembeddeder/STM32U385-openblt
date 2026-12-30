# STM32U385RGTxQ OpenBLT Bootloader & Demo Application

Independent Keil MDK-ARM (ArmClang AC6) port of [OpenBLT](https://www.feaser.com/openblt/) for the **STM32U385RGTxQ** (Cortex-M33, 1 MB dual-bank Flash, 4 KB pages, 64-bit ECC doubleword programming, 256 KB SRAM).

## Projects (Separated Boot & Prog)

Open `stm32u385_openblt.uvmpw` in Keil µVision to view both **completely independent** projects side by side:

| Project | Target | Flash Region | Vector Offset | Output |
| :--- | :--- | :--- | :--- | :--- |
| `Boot/MDK-ARM/openblt_boot.uvprojx` | `openblt_boot` | `0x08000000` – `0x0800FFFF` (64 KB, Bank 1 pages 0..15) | `0x08000000` | `openblt_boot.axf` / `.hex` |
| `Prog/MDK-ARM/openblt_prog.uvprojx` | `openblt_prog` | `0x08010000` – `0x080FFFFF` (960 KB, Bank 1 + Bank 2) | `0x08010000` | `openblt_prog.axf` / `.hex` / `.srec` |

`openblt_prog` runs a post-build `fromelf --m32combined` step generating `Prog/MDK-ARM/openblt_prog/openblt_prog.srec` for `MicroBoot.exe` / `BootCommander.exe`.

## Hardware Mapping (`STM32U385-openblt.ioc`)

| Peripheral | Pins | Notes |
| :--- | :--- | :--- |
| **System Clock** | MSIS RC0 | `96 MHz` SYSCLK/HCLK/PCLK1/PCLK2/PCLK3 (SMPS + EPOD Booster + VOS1) |
| **LED2** | `PA5` | Active-high; Boot blinks **100 ms**, Prog blinks **500 ms** |
| **USART1 (Modbus RTU default)** | `PA9` (TX), `PA10` (RX) | `115200 8N1`, Node ID `1`, function code `109`, onboard ST-LINK VCP / USB-C UART; toggle to XCP on RS232 in `Boot/blt_conf.h` & `Prog/Inc/prog_boot.h` |
| **USB (`USB_DRD_FS`)** | `PA11` (DM), `PA12` (DP) | `48 MHz` (`HSI48` + CRS SOF sync), Full-Speed WinUSB (`VID 0x1D50` / `PID 0x60AC`) via TinyUSB (`OPT_MCU_STM32U3`) polling mode |

## Flash Memory Map

```text
0x08000000 - 0x0800FFFF   64 KB   Bootloader (Bank 1, pages  0.. 15)
0x08010000 - 0x0801FFFF   64 KB   User App Sector 0 (Bank 1, pages 16.. 31)  [OpenBLT checksum @ 0x08010234]
0x08020000 - 0x0803FFFF  128 KB   User App Sector 1 (Bank 1, pages 32.. 63)
0x08040000 - 0x0805FFFF  128 KB   User App Sector 2 (Bank 1, pages 64.. 95)
0x08060000 - 0x0807FFFF  128 KB   User App Sector 3 (Bank 1, pages 96..127)
0x08080000 - 0x0809FFFF  128 KB   User App Sector 4 (Bank 2, pages  0.. 31)
0x080A0000 - 0x080BFFFF  128 KB   User App Sector 5 (Bank 2, pages 32.. 63)
0x080C0000 - 0x080DFFFF  128 KB   User App Sector 6 (Bank 2, pages 64.. 95)
0x080E0000 - 0x080FFFFF  128 KB   User App Sector 7 (Bank 2, pages 96..127)
```

> **Note:** No sector crosses the Bank 1 / Bank 2 boundary (`0x08080000`). If you also keep `FlashEEPROM` in Bank 1 Sectors `123..127` (`0x0807B000`–`0x0807FFFF`), shorten Sector 3 in `Boot/flash_layout.c` to `0x0001B000` so OpenBLT does not erase your EEPROM storage.

## Quick Start

1. Open `stm32u385_openblt.uvmpw` in Keil µVision (requires `Keil.STM32U3xx_DFP.1.0.0` + ArmClang AC6).
2. Build **`openblt_boot`** and flash it via ST-Link to `0x08000000`. (`LD2` blinks fast at `100 ms`.)
3. Build **`openblt_prog`** to produce `Prog/MDK-ARM/openblt_prog/openblt_prog.srec`.
4. Launch **`MicroBoot.exe`** (or `BootCommander.exe`):
   - **USB mode**: Select `OpenBLT USB` (`VID 0x1D50` / `PID 0x60AC`, WinUSB auto-binds on Windows via MS OS 2.0 descriptor).
   - **Modbus RTU mode (default UART)**: Select `XCP on Modbus RTU`, onboard ST-LINK VCP / USB-C COM port, `115200 8N1`, Stopbits `1`, Parity `None`, Node ID `1`. (To switch back to `XCP on RS232`, set `BOOT_COM_MBRTU_ENABLE (0)` and `BOOT_COM_RS232_ENABLE (1)` in both `Boot/blt_conf.h` and `Prog/Inc/prog_boot.h`.)
5. Upload `openblt_prog.srec`. After programming finishes and the OpenBLT checksum at `0x08010234` is verified, the bootloader jumps to `openblt_prog` (`LD2` blinks slow at `500 ms`).
