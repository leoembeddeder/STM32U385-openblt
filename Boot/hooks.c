/****************************************************************************************
* OpenBLT application hooks for STM32U385RGTxQ bootloader.
****************************************************************************************/
#include "boot.h"
#include "led.h"

#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
blt_bool CpuUserProgramStartHook(void)
{
  /* Turn off bootloader status LED before handing off to user firmware. */
  LedBlinkExit();
  return BLT_TRUE;
}
#endif

#if (BOOT_COP_HOOKS_ENABLE > 0)
void CopInitHook(void)
{
  /* Fast 100 ms blink indicates bootloader mode is active (Prog uses 500 ms). */
  LedBlinkInit(100U);
}

void CopServiceHook(void)
{
  LedBlinkTask();
}
#endif

#if (BOOT_COM_USB_ENABLE > 0)
void UsbConnectHook(blt_bool connect)
{
  (void)connect;
}

void UsbEnterLowPowerModeHook(void)
{
}

void UsbLeaveLowPowerModeHook(void)
{
}
#endif
