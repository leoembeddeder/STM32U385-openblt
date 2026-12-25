/************************************************************************************//**
* \file         Source/ARMCM33_STM32U3/cpu.c
* \brief        Bootloader CPU module source file for STM32U385 (Cortex-M33).
* \ingroup      Target_ARMCM33_STM32U3
****************************************************************************************/

/****************************************************************************************
* Include files
****************************************************************************************/
#include "boot.h"                                /* bootloader generic header          */
#include "stm32u3xx_hal.h"                       /* STM32U3 CPU and HAL header         */


/****************************************************************************************
* Macro definitions
****************************************************************************************/
/** \brief Pointer to the user program's reset vector. */
#define CPU_USER_PROGRAM_STARTADDR_PTR    ((blt_addr)(NvmGetUserProgBaseAddress() + 0x00000004U))
/** \brief Pointer to the user program's vector table. */
#define CPU_USER_PROGRAM_VECTABLE_OFFSET  ((blt_int32u)NvmGetUserProgBaseAddress())


/****************************************************************************************
* Hook functions
****************************************************************************************/
#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
extern blt_bool CpuUserProgramStartHook(void);
#endif


/************************************************************************************//**
** \brief     Initializes the CPU module.
** \return    none.
****************************************************************************************/
void CpuInit(void)
{
  /* Bootloader runs in polling mode so disable global interrupts for safety. */
  CpuIrqDisable();
#if defined(HAL_ICACHE_MODULE_ENABLED)
  /* Ensure instruction cache is enabled for faster execution. */
  if (HAL_ICACHE_IsEnabled() == 0U)
  {
    (void)HAL_ICACHE_ConfigAssociativityMode(ICACHE_1WAY);
    (void)HAL_ICACHE_Enable();
  }
#endif
} /*** end of CpuInit ***/


/************************************************************************************//**
** \brief     Starts the user program, if one is present. In this case this function
**            does not return.
** \return    none.
****************************************************************************************/
void CpuStartUserProgram(void)
{
  void (*pProgResetHandler)(void);
  blt_int32u progBase;
  blt_int32u progMsp;

#if (ADDON_ROLLBACK_MOD_ENABLE > 0)
  RollbackManager();
#endif

  /* Verify user program checksum before jumping. */
  if (NvmVerifyChecksum() == BLT_FALSE)
  {
#if (BOOT_COM_DEFERRED_INIT_ENABLE > 0) && (BOOT_COM_ENABLE > 0)
    ComDeferredInit();
#endif
#if (BOOT_EVENTS_ENABLE > 0)
    EventsProcess(EVENT_ID_ON_SUPPRESS, BLT_NULL);
#endif
    return;
  }
#if (BOOT_CPU_USER_PROGRAM_START_HOOK > 0)
  if (CpuUserProgramStartHook() == BLT_FALSE)
  {
#if (BOOT_COM_DEFERRED_INIT_ENABLE > 0) && (BOOT_COM_ENABLE > 0)
    ComDeferredInit();
#endif
#if (BOOT_EVENTS_ENABLE > 0)
    EventsProcess(EVENT_ID_ON_SUPPRESS, BLT_NULL);
#endif
    return;
  }
#endif
#if (BOOT_COM_ENABLE > 0)
  ComFree();
#endif
#if (BOOT_EVENTS_ENABLE > 0)
  EventsProcess(EVENT_ID_ON_EXIT, BLT_NULL);
#endif
  /* Reset HAL peripherals and clocks before jumping to user firmware. */
  (void)HAL_DeInit();
#if defined(HAL_ICACHE_MODULE_ENABLED)
  (void)HAL_ICACHE_Disable();
#endif
  TimerReset();

  /* Remap vector table and load the user application's MSP and Reset_Handler. */
  progBase = (blt_int32u)NvmGetUserProgBaseAddress();
  progMsp = *(volatile blt_int32u *)progBase;
  pProgResetHandler = (void (*)(void))(*(volatile blt_addr *)CPU_USER_PROGRAM_STARTADDR_PTR);

  SCB->VTOR = CPU_USER_PROGRAM_VECTABLE_OFFSET & (blt_int32u)0x1FFFFF80U;
  __DSB();
  __ISB();
  __set_MSP(progMsp);
  CpuIrqEnable();
  pProgResetHandler();

#if (BOOT_COM_DEFERRED_INIT_ENABLE > 0) && (BOOT_COM_ENABLE > 0)
  ComDeferredInit();
#endif
} /*** end of CpuStartUserProgram ***/


/************************************************************************************//**
** \brief     Copies data from the source to the destination address.
****************************************************************************************/
void CpuMemCopy(blt_addr dest, blt_addr src, blt_int16u len)
{
  blt_int8u *from = (blt_int8u *)src;
  blt_int8u *to   = (blt_int8u *)dest;

  while (len-- > 0U)
  {
    *to++ = *from++;
    CopService();
  }
} /*** end of CpuMemCopy ***/


/************************************************************************************//**
** \brief     Sets the bytes at the destination address to the specified value.
****************************************************************************************/
void CpuMemSet(blt_addr dest, blt_int8u value, blt_int16u len)
{
  blt_int8u *to = (blt_int8u *)dest;

  while (len-- > 0U)
  {
    *to++ = value;
    CopService();
  }
} /*** end of CpuMemSet ***/

/*********************************** end of cpu.c **************************************/
