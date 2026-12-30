/****************************************************************************************
* OpenBLT application hooks for STM32U385RGTxQ bootloader.
****************************************************************************************/
#include "boot.h"
#include "led.h"
#include "stm32u3xx_hal.h"

#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
static blt_bool IsForceBootButtonPressed(void)
{
  GPIO_InitTypeDef gpio = {0};
  volatile uint32_t settle;
  blt_bool pressed;

  /* NUCLEO-U385RG-Q (MB1841) user button B1 is on PC13 (active-HIGH; R48 pulldown is DNF). */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  gpio.Pin   = GPIO_PIN_13;
  gpio.Mode  = GPIO_MODE_INPUT;
  gpio.Pull  = GPIO_PULLDOWN;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &gpio);

  for (settle = 0U; settle < 2000U; settle++)
  {
    __NOP();
  }

  pressed = (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_SET) ? BLT_TRUE : BLT_FALSE;
  HAL_GPIO_DeInit(GPIOC, GPIO_PIN_13);
  return pressed;
}

blt_bool CpuUserProgramStartHook(void)
{
  /* Stay in bootloader mode if user button B1 (PC13) is held down at reset. */
  if (IsForceBootButtonPressed() == BLT_TRUE)
  {
    return BLT_FALSE;
  }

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

#if (BOOT_COM_MBRTU_ENABLE > 0)
void MbRtuDriverOutputControlHook(blt_bool enable)
{
  /* Full-duplex ST-LINK VCP / USB-C UART (USART1) requires no RS485 DE/nRE pin.
   * Toggle a transceiver DE/nRE GPIO here if using half-duplex RS485. */
  (void)enable;
}
#endif
