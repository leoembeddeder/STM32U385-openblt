/************************************************************************************//**
* \file         Source/ARMCM33_STM32U3/usb.c
* \brief        Bootloader USB_DRD_FS (PA11/PA12) driver for STM32U385 using TinyUSB.
* \ingroup      Target_ARMCM33_STM32U3
****************************************************************************************/

/****************************************************************************************
* Include files
****************************************************************************************/
#include "boot.h"                                /* bootloader generic header          */
#if (BOOT_COM_USB_ENABLE > 0)
#include "../usb.h"                                 /* USB bootloader driver              */
#include "tusb.h"                                /* TinyUSB stack                      */
#include "stm32u3xx_hal.h"                       /* STM32U3 CPU and HAL header         */


/****************************************************************************************
* Configuration macros
****************************************************************************************/
#ifndef BOOT_COM_USB_BACKDOOR_EXTENSION_MS
#define BOOT_COM_USB_BACKDOOR_EXTENSION_MS   (2000U)
#endif

#if (CFG_TUSB_POLLING_ENABLED <= 0)
#error "CFG_TUSB_POLLING_ENABLED must be > 0 for OpenBLT polling mode."
#endif


/****************************************************************************************
* Function prototypes
****************************************************************************************/
static blt_bool UsbReceiveByte(blt_int8u *data);


/************************************************************************************//**
** \brief     Initializes STM32U385 USB_DRD_FS (PA11/PA12, 48 MHz from ICLK/2)
**            and starts TinyUSB in polling mode (no USB_FS_IRQn enabled).
** \return    none.
****************************************************************************************/
void UsbInit(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

  /* Enable VDDUSB power supply before configuring the USB_DRD_FS transceiver. */
  __HAL_RCC_PWR_CLK_ENABLE();
  HAL_PWREx_EnableVddUSB();

  /* Match STM32U385-openblt.ioc: ICLK = SYSCLK (96 MHz), USB1 = ICLK / 2 (48 MHz). */
  PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_ICLK | RCC_PERIPHCLK_USB1;
  PeriphClkInit.IclkClockSelection   = RCC_ICLKCLKSOURCE_SYSCLK;
  PeriphClkInit.Usb1ClockSelection   = RCC_USB1CLKSOURCE_ICLK_DIV2;
  (void)HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit);

  /* Configure PA11 (USB_DM) and PA12 (USB_DP) as AF10_USB. */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  GPIO_InitStruct.Pin       = GPIO_PIN_11 | GPIO_PIN_12;
  GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull      = GPIO_NOPULL;
  GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF10_USB;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* Cleanly reset and clock USB_DRD_FS; keep USB_FS_IRQn disabled (polling mode). */
  __HAL_RCC_USB1_CLK_ENABLE();
  __HAL_RCC_USB1_FORCE_RESET();
  __HAL_RCC_USB1_RELEASE_RESET();
  HAL_NVIC_DisableIRQ(USB_FS_IRQn);

  /* Initialize TinyUSB device stack on BOARD_TUD_RHPORT (0 for USB_DRD_FS). */
  (void)tud_init(BOARD_TUD_RHPORT);

#if (BOOT_BACKDOOR_HOOKS_ENABLE == 0)
  if (BackDoorGetExtension() < BOOT_COM_USB_BACKDOOR_EXTENSION_MS)
  {
    BackDoorSetExtension(BOOT_COM_USB_BACKDOOR_EXTENSION_MS);
  }
#endif
} /*** end of UsbInit ***/


/************************************************************************************//**
** \brief     Disconnects and releases USB_DRD_FS before jumping to the user app.
** \return    none.
****************************************************************************************/
void UsbFree(void)
{
  blt_int32u start_ms;

  (void)tud_disconnect();

  /* Allow host to detect D+ pull-up release before resetting USB1 peripheral. */
  start_ms = TimerGet();
  while ((TimerGet() - start_ms) < 10U)
  {
    CopService();
  }

  __HAL_RCC_USB1_FORCE_RESET();
  __HAL_RCC_USB1_RELEASE_RESET();
  __HAL_RCC_USB1_CLK_DISABLE();
  HAL_NVIC_DisableIRQ(USB_FS_IRQn);
  HAL_GPIO_DeInit(GPIOA, GPIO_PIN_11 | GPIO_PIN_12);
  HAL_PWREx_DisableVddUSB();
} /*** end of UsbFree ***/


/************************************************************************************//**
** \brief     Transmits a packet over TinyUSB vendor class (WinUSB).
****************************************************************************************/
void UsbTransmitPacket(blt_int8u *data, blt_int8u len)
{
  blt_int32u result;

  ASSERT_RT(len <= BOOT_COM_USB_TX_MAX_DATA);

  result = tud_vendor_write(&len, 1U);
  ASSERT_RT(result == 1U);
  result = tud_vendor_write(data, len);
  ASSERT_RT(result == len);
  (void)tud_vendor_flush();
} /*** end of UsbTransmitPacket ***/


/************************************************************************************//**
** \brief     Polls USB_DRD_FS hardware and receives a complete XCP CTO packet.
****************************************************************************************/
blt_bool UsbReceivePacket(blt_int8u *data, blt_int8u *len)
{
  static blt_int8u xcpCtoReqPacket[BOOT_COM_USB_RX_MAX_DATA + 1U];
  static blt_int8u xcpCtoRxLength;
  static blt_bool  xcpCtoRxInProgress = BLT_FALSE;

  tud_int_handler(BOARD_TUD_RHPORT);
  tud_task();

  if (xcpCtoRxInProgress == BLT_FALSE)
  {
    if (UsbReceiveByte(&xcpCtoReqPacket[0]) == BLT_TRUE)
    {
      if ((xcpCtoReqPacket[0] > 0U) &&
          (xcpCtoReqPacket[0] <= BOOT_COM_USB_RX_MAX_DATA))
      {
        xcpCtoRxInProgress = BLT_TRUE;
        xcpCtoRxLength = 0U;
      }
    }
  }
  else
  {
    if (UsbReceiveByte(&xcpCtoReqPacket[xcpCtoRxLength + 1U]) == BLT_TRUE)
    {
      xcpCtoRxLength++;

      if (xcpCtoRxLength == xcpCtoReqPacket[0])
      {
        CpuMemCopy((blt_addr)data, (blt_addr)&xcpCtoReqPacket[1], xcpCtoRxLength);
        xcpCtoRxInProgress = BLT_FALSE;
        *len = xcpCtoRxLength;
        return BLT_TRUE;
      }
    }
  }

  return BLT_FALSE;
} /*** end of UsbReceivePacket ***/


/************************************************************************************//**
** \brief     Receives one byte from the TinyUSB vendor FIFO if available.
****************************************************************************************/
static blt_bool UsbReceiveByte(blt_int8u *data)
{
  if (tud_vendor_available() > 0U)
  {
    if (tud_vendor_read(data, 1U) == 1U)
    {
      return BLT_TRUE;
    }
  }
  return BLT_FALSE;
} /*** end of UsbReceiveByte ***/


/************************************************************************************//**
** \brief     TinyUSB device callbacks forwarded to OpenBLT hooks.
****************************************************************************************/
void tud_mount_cb(void)
{
  UsbConnectHook(BLT_TRUE);
}

void tud_umount_cb(void)
{
  UsbConnectHook(BLT_FALSE);
}

void tud_suspend_cb(bool remote_wakeup_en)
{
  (void)remote_wakeup_en;
  UsbEnterLowPowerModeHook();
}

void tud_resume_cb(void)
{
  UsbLeaveLowPowerModeHook();
}
#endif /* BOOT_COM_USB_ENABLE > 0 */

/*********************************** end of usb.c **************************************/
