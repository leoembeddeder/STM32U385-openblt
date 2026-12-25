#ifndef PROG_BOOT_H
#define PROG_BOOT_H

#include "stm32u3xx_hal.h"

#define BOOT_COM_RS232_ENABLE    (1)
#define BOOT_COM_RS232_BAUDRATE  (115200U)
#define BOOT_COM_RS232_CS_TYPE   (0)

void BootComInit(void);
void BootComCheckActivationRequest(void);
void BootActivate(void);

#endif /* PROG_BOOT_H */
