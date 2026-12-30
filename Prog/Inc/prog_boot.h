#ifndef PROG_BOOT_H
#define PROG_BOOT_H

#include "stm32u3xx_hal.h"

/* Match Boot/blt_conf.h UART transport selection (cannot share USART1). */
#define BOOT_COM_MBRTU_ENABLE            (1)
#define BOOT_COM_MBRTU_BAUDRATE          (115200U)
#define BOOT_COM_MBRTU_STOPBITS          (1)
#define BOOT_COM_MBRTU_PARITY            (0)
#define BOOT_COM_MBRTU_NODE_ID           (0x01U)
#define BOOT_COM_MBRTU_FCT_CODE_USER_XCP (109U)

#define BOOT_COM_RS232_ENABLE            (0)
#define BOOT_COM_RS232_BAUDRATE          (115200U)
#define BOOT_COM_RS232_CS_TYPE           (0)

#if (BOOT_COM_RS232_ENABLE > 0) && (BOOT_COM_MBRTU_ENABLE > 0)
#error "BOOT_COM_RS232_ENABLE and BOOT_COM_MBRTU_ENABLE cannot share USART1."
#endif

void BootComInit(void);
void BootComCheckActivationRequest(void);
void BootActivate(void);

#endif /* PROG_BOOT_H */
