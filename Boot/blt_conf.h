#ifndef BLT_CONF_H
#define BLT_CONF_H

/****************************************************************************************
*   C P U   D R I V E R   C O N F I G U R A T I O N
****************************************************************************************/
/** \brief Frequency of the internal MSIS oscillator (96 MHz). */
#define BOOT_CPU_XTAL_SPEED_KHZ          (96000)
/** \brief Desired system speed (96 MHz SYSCLK). */
#define BOOT_CPU_SYSTEM_SPEED_KHZ        (96000)
/** \brief Little endian byte ordering (ARM Cortex-M33). */
#define BOOT_CPU_BYTE_ORDER_MOTOROLA     (0)
/** \brief Invoke CpuUserProgramStartHook() right before jumping to user firmware. */
#define BOOT_CPU_USER_PROGRAM_START_HOOK (1)

/****************************************************************************************
*   C O M M U N I C A T I O N   I N T E R F A C E   C O N F I G U R A T I O N
****************************************************************************************/
/** \brief Enable USB_DRD_FS (PA11/PA12) WinUSB transport via TinyUSB. */
#define BOOT_COM_USB_ENABLE              (1)

/** \brief Enable XCP on Modbus RTU over USART1 (PA9/PA10, 115200 8N1, ST-LINK VCP).
 *  To switch back to XCP on RS232, set BOOT_COM_MBRTU_ENABLE to (0) and
 *  BOOT_COM_RS232_ENABLE to (1). Both cannot share USART1 simultaneously. */
#define BOOT_COM_MBRTU_ENABLE            (1)
#define BOOT_COM_MBRTU_BAUDRATE          (115200)
#define BOOT_COM_MBRTU_STOPBITS          (1)
#define BOOT_COM_MBRTU_PARITY            (0)
#define BOOT_COM_MBRTU_CHANNEL_INDEX     (0)
#define BOOT_COM_MBRTU_NODE_ID           (0x01)

/** \brief XCP on RS232 over USART1 (PA9/PA10, 115200 8N1). Disabled by default
 *  while Modbus RTU owns USART1. */
#define BOOT_COM_RS232_ENABLE            (0)
#define BOOT_COM_RS232_BAUDRATE          (115200)
#define BOOT_COM_RS232_CHANNEL_INDEX     (0)

#if (BOOT_COM_RS232_ENABLE > 0) && (BOOT_COM_MBRTU_ENABLE > 0) && \
    (BOOT_COM_RS232_CHANNEL_INDEX == BOOT_COM_MBRTU_CHANNEL_INDEX)
#error "BOOT_COM_RS232_ENABLE and BOOT_COM_MBRTU_ENABLE cannot share the same USART channel."
#endif

/** \brief Unused communication interfaces on this board. */
#define BOOT_COM_CAN_ENABLE              (0)
#define BOOT_COM_NET_ENABLE              (0)

/****************************************************************************************
*   B A C K D O O R   E N T R Y   C O N F I G U R A T I O N
****************************************************************************************/
/** \brief Use OpenBLT timed backdoor (extended to 2000 ms automatically by USB). */
#define BOOT_BACKDOOR_HOOKS_ENABLE       (0)

/****************************************************************************************
*   N O N - V O L A T I L E   M E M O R Y   D R I V E R   C O N F I G U R A T I O N
****************************************************************************************/
/** \brief Total internal flash size of STM32U385RGTxQ (1 MB = 1024 KB). */
#define BOOT_NVM_SIZE_KB                 (1024)
#define BOOT_NVM_HOOKS_ENABLE            (0)
#define BOOT_NVM_CHECKSUM_HOOKS_ENABLE   (0)
/** \brief Use Boot/flash_layout.c for explicit dual-bank 4 KB-page sector layout. */
#define BOOT_FLASH_CUSTOM_LAYOUT_ENABLE  (1)
/** \brief Vector table checksum offset (end of 141-entry STM32U385 vector table). */
#define BOOT_FLASH_VECTOR_TABLE_CS_OFFSET (0x234U)

/****************************************************************************************
*   W A T C H D O G   &   L E D   H O O K   C O N F I G U R A T I O N
****************************************************************************************/
/** \brief Enable COP hooks to blink LD2 (PA5) smoothly even during flash erase. */
#define BOOT_COP_HOOKS_ENABLE            (1)

/****************************************************************************************
*   E V E N T S   &   S E C U R I T Y   C O N F I G U R A T I O N
****************************************************************************************/
#define BOOT_EVENTS_ENABLE               (0)
#define BOOT_XCP_SEED_KEY_ENABLE         (0)

#endif /* BLT_CONF_H */
