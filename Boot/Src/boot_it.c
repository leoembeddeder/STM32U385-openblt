/****************************************************************************************
* Minimal Cortex-M33 exception handlers for OpenBLT Boot (polling mode).
****************************************************************************************/
#include "stm32u3xx_hal.h"

void NMI_Handler(void)
{
  /* Recover cleanly from double-bit ECC errors caused by interrupted flash writes. */
  if ((FLASH->ECCDR & FLASH_ECCDR_ECCD) != 0U)
  {
    FLASH->ECCDR = FLASH_ECCDR_ECCD;
    __DSB();
    return;
  }

  while (1) {}
}

void HardFault_Handler(void)
{
  while (1) {}
}

void MemManage_Handler(void)
{
  while (1) {}
}

void BusFault_Handler(void)
{
  while (1) {}
}

void UsageFault_Handler(void)
{
  while (1) {}
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
  /* Advance HAL uwTick during early SystemClock_Config() before BootInit()
   * disables interrupts and switches HAL_GetTick() over to TIM1. */
  HAL_IncTick();
}
