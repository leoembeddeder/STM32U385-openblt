/************************************************************************************//**
* \file         Source/ARMCM33_STM32U3/mbrtu.c
* \brief        Bootloader Modbus RTU communication interface source file for STM32U385.
* \ingroup      Target_ARMCM33_STM32U3
****************************************************************************************/

/****************************************************************************************
* Include files
****************************************************************************************/
#include "boot.h"                                /* bootloader generic header          */
#if (BOOT_COM_MBRTU_ENABLE > 0)
#include "stm32u3xx_hal.h"                       /* STM32U3 CPU and HAL header         */
#include "stm32u3xx_ll_usart.h"                  /* STM32U3 LL USART inline helpers    */


/****************************************************************************************
* Macro definitions
****************************************************************************************/
/** \brief Timeout for transmitting a single byte in milliseconds. */
#define MBRTU_BYTE_TX_TIMEOUT_MS         (10U)
/** \brief Fixed T3_5 silent interval in 10 us ticks for baudrates > 19200 bps. */
#define MBRTU_T3_5_FIXED_TICKS           (175U)
/** \brief Minimum valid XCP-over-Modbus-RTU frame size (node + fc + len + crc16). */
#define MBRTU_MIN_XCP_FRAME_LEN          (5U)

#if (BOOT_COM_MBRTU_CHANNEL_INDEX == 0)
#define USART_CHANNEL   USART1
#elif (BOOT_COM_MBRTU_CHANNEL_INDEX == 2)
#define USART_CHANNEL   USART3
#elif (BOOT_COM_MBRTU_CHANNEL_INDEX == 3)
#define USART_CHANNEL   UART4
#elif (BOOT_COM_MBRTU_CHANNEL_INDEX == 4)
#define USART_CHANNEL   UART5
#else
#error "Unsupported BOOT_COM_MBRTU_CHANNEL_INDEX for STM32U385 (use 0 for USART1)."
#endif


/****************************************************************************************
* Local data declarations
****************************************************************************************/
static UART_HandleTypeDef mbRtuUartHandle;
static blt_int16u         mbRtuT3_5Ticks;


/****************************************************************************************
* Function prototypes
****************************************************************************************/
static blt_bool MbRtuReceiveByte(blt_int8u *data);
static void     MbRtuTransmitByte(blt_int8u data, blt_bool end_of_packet);
static void     MbRtuCopyBytes(blt_int8u *dst, blt_int8u const *src, blt_int16u len);


/************************************************************************************//**
** \brief     Initializes the Modbus RTU communication interface (USART1 by default).
** \attention TimerInit() must already have started TIM1 at 100 kHz (10 us/tick).
** \return    none.
****************************************************************************************/
void MbRtuInit(void)
{
  GPIO_InitTypeDef         GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit   = {0};
  blt_int16u               startTimeTicks;
  blt_int16u               deltaTimeTicks;
  blt_int16u               currentTimeTicks;
  blt_int8u                rxDummy;

  ASSERT_CT((BOOT_COM_MBRTU_CHANNEL_INDEX == 0) ||
            (BOOT_COM_MBRTU_CHANNEL_INDEX == 2) ||
            (BOOT_COM_MBRTU_CHANNEL_INDEX == 3) ||
            (BOOT_COM_MBRTU_CHANNEL_INDEX == 4));

  /* Calculate T3_5 in 10 us ticks (fixed 1750 us for baudrates > 19200 bps). */
  if (BOOT_COM_MBRTU_BAUDRATE > 19200U)
  {
    mbRtuT3_5Ticks = MBRTU_T3_5_FIXED_TICKS;
  }
  else
  {
    /* T3_5 [10 us ticks] = ceil(3.5 * 11 * 100000 / baudrate) + 1 tick margin. */
    mbRtuT3_5Ticks = (blt_int16u)(((3850000UL + (BOOT_COM_MBRTU_BAUDRATE - 1U)) /
                                   BOOT_COM_MBRTU_BAUDRATE) + 1U);
  }

  if (USART_CHANNEL == USART1)
  {
    PeriphClkInit.PeriphClockSelection = RCC_PERIPHCLK_USART1;
    PeriphClkInit.Usart1ClockSelection = RCC_USART1CLKSOURCE_PCLK2;
    (void)HAL_RCCEx_PeriphCLKConfig(&PeriphClkInit);

    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitStruct.Pin       = GPIO_PIN_9 | GPIO_PIN_10;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_PULLUP;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
  }

  /* Use HAL_UART_Init (already linked in openblt_boot); FIFO disabled. */
  mbRtuUartHandle.Instance                    = USART_CHANNEL;
  mbRtuUartHandle.Init.BaudRate               = BOOT_COM_MBRTU_BAUDRATE;
#if (BOOT_COM_MBRTU_STOPBITS == 1)
  mbRtuUartHandle.Init.StopBits               = UART_STOPBITS_1;
#else
  mbRtuUartHandle.Init.StopBits               = UART_STOPBITS_2;
#endif
#if (BOOT_COM_MBRTU_PARITY == 0)
  mbRtuUartHandle.Init.Parity                 = UART_PARITY_NONE;
  mbRtuUartHandle.Init.WordLength             = UART_WORDLENGTH_8B;
#elif (BOOT_COM_MBRTU_PARITY == 1)
  mbRtuUartHandle.Init.Parity                 = UART_PARITY_ODD;
  mbRtuUartHandle.Init.WordLength             = UART_WORDLENGTH_9B;
#else
  mbRtuUartHandle.Init.Parity                 = UART_PARITY_EVEN;
  mbRtuUartHandle.Init.WordLength             = UART_WORDLENGTH_9B;
#endif
  mbRtuUartHandle.Init.Mode                   = UART_MODE_TX_RX;
  mbRtuUartHandle.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
  mbRtuUartHandle.Init.OverSampling           = UART_OVERSAMPLING_16;
  mbRtuUartHandle.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
  mbRtuUartHandle.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
  mbRtuUartHandle.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  mbRtuUartHandle.FifoMode                    = UART_FIFOMODE_DISABLE;
  (void)HAL_UART_Init(&mbRtuUartHandle);
  (void)HAL_UARTEx_DisableFifoMode(&mbRtuUartHandle);

  /* Clear any stale error flags before polling starts. */
  LL_USART_ClearFlag_ORE(USART_CHANNEL);
  LL_USART_ClearFlag_FE(USART_CHANNEL);
  LL_USART_ClearFlag_NE(USART_CHANNEL);
  LL_USART_ClearFlag_PE(USART_CHANNEL);

  /* Keep transceiver in receive mode (no-op on full-duplex ST-LINK VCP). */
  MbRtuDriverOutputControlHook(BLT_FALSE);

  /* Wait for an idle line of at least T3_5 ticks before accepting packets. */
  startTimeTicks = MbRtuFreeRunningCounterGet();
  do
  {
    CopService();
    currentTimeTicks = MbRtuFreeRunningCounterGet();
    if (MbRtuReceiveByte(&rxDummy) == BLT_TRUE)
    {
      startTimeTicks = currentTimeTicks;
    }
    deltaTimeTicks = (blt_int16u)(currentTimeTicks - startTimeTicks);
  }
  while (deltaTimeTicks < mbRtuT3_5Ticks);
} /*** end of MbRtuInit ***/


/************************************************************************************//**
** \brief     Transmits an XCP packet embedded in a Modbus RTU frame.
** \param     data Pointer to XCP payload bytes.
** \param     len  Number of XCP payload bytes.
** \return    none.
****************************************************************************************/
void MbRtuTransmitPacket(blt_int8u *data, blt_int8u len)
{
  blt_int16u       dataIndex;
  blt_int16u       frameLen;
  blt_int16u       checksum;
  blt_bool         endOfPacket = BLT_FALSE;
  static blt_int8u txPacket[BOOT_COM_MBRTU_TX_MAX_DATA + 5U];

  ASSERT_RT(len <= BOOT_COM_MBRTU_TX_MAX_DATA);

  txPacket[0] = (blt_int8u)BOOT_COM_MBRTU_NODE_ID;
  txPacket[1] = (blt_int8u)BOOT_COM_MBRTU_FCT_CODE_USER_XCP;
  txPacket[2] = len;
  MbRtuCopyBytes(&txPacket[3], data, len);

  checksum = MbRtuCrcCalculate(&txPacket[0], (blt_int16u)((blt_int16u)len + 3U));
  txPacket[(blt_int16u)len + 3U] = (blt_int8u)(checksum & 0xFFU);
  txPacket[(blt_int16u)len + 4U] = (blt_int8u)(checksum >> 8U);

  frameLen = (blt_int16u)((blt_int16u)len + 5U);

  MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_ENABLE_DELAY_US);
  MbRtuDriverOutputControlHook(BLT_TRUE);
  MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_ENABLE_DELAY_US);

  for (dataIndex = 0U; dataIndex < frameLen; dataIndex++)
  {
    CopService();
    if (dataIndex == (blt_int16u)(frameLen - 1U))
    {
      endOfPacket = BLT_TRUE;
    }
    MbRtuTransmitByte(txPacket[dataIndex], endOfPacket);
  }

  MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_DISABLE_DELAY_US);
  MbRtuDriverOutputControlHook(BLT_FALSE);
  MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_DISABLE_DELAY_US);
} /*** end of MbRtuTransmitPacket ***/


/************************************************************************************//**
** \brief     Receives an XCP packet embedded in a Modbus RTU frame if complete.
** \param     data Pointer to buffer where extracted XCP payload will be stored.
** \param     len  Pointer where extracted XCP payload length will be stored.
** \return    BLT_TRUE if a valid XCP packet was received, BLT_FALSE otherwise.
****************************************************************************************/
blt_bool MbRtuReceivePacket(blt_int8u *data, blt_int8u *len)
{
  blt_bool         result = BLT_FALSE;
  blt_int8u        rxByte;
  blt_int16u       currentTimeTicks;
  blt_int16u       deltaTimeTicks;
  blt_int16u       checksumCalculated;
  blt_int16u       checksumReceived;
  blt_int16u       payloadLen;
  static blt_int8u rxPacket[BOOT_COM_MBRTU_RX_MAX_DATA + 5U];
  static blt_int16u rxLength           = 0U;
  static blt_bool  packetRxInProgress  = BLT_FALSE;
  static blt_bool  rxOverrun           = BLT_FALSE;
  static blt_int16u lastRxByteTimeTicks = 0U;

  currentTimeTicks = MbRtuFreeRunningCounterGet();

  if (MbRtuReceiveByte(&rxByte) == BLT_TRUE)
  {
    lastRxByteTimeTicks = currentTimeTicks;
    if (packetRxInProgress == BLT_FALSE)
    {
      rxLength           = 0U;
      rxOverrun          = BLT_FALSE;
      packetRxInProgress = BLT_TRUE;
    }

    if (rxOverrun == BLT_FALSE)
    {
      if (rxLength < (blt_int16u)(sizeof(rxPacket) / sizeof(rxPacket[0])))
      {
        rxPacket[rxLength] = rxByte;
        rxLength++;
      }
      else
      {
        /* Absorb remaining bytes of the oversized frame until T3_5 silence. */
        rxOverrun = BLT_TRUE;
      }
    }
  }

  if (packetRxInProgress == BLT_TRUE)
  {
    deltaTimeTicks = (blt_int16u)(currentTimeTicks - lastRxByteTimeTicks);
    if (deltaTimeTicks >= mbRtuT3_5Ticks)
    {
      if ((rxOverrun == BLT_FALSE) && (rxLength >= MBRTU_MIN_XCP_FRAME_LEN))
      {
        checksumCalculated = MbRtuCrcCalculate(&rxPacket[0], (blt_int16u)(rxLength - 2U));
        checksumReceived   = (blt_int16u)((blt_int16u)rxPacket[rxLength - 2U] |
                                          ((blt_int16u)rxPacket[rxLength - 1U] << 8U));
        if ((checksumCalculated == checksumReceived) &&
            (rxPacket[0] == (blt_int8u)BOOT_COM_MBRTU_NODE_ID) &&
            (rxPacket[1] == (blt_int8u)BOOT_COM_MBRTU_FCT_CODE_USER_XCP))
        {
          payloadLen = (blt_int16u)(rxLength - 5U);
          if ((payloadLen <= (blt_int16u)BOOT_COM_MBRTU_RX_MAX_DATA) &&
              (rxPacket[2] == (blt_int8u)payloadLen))
          {
            MbRtuCopyBytes(data, &rxPacket[3], payloadLen);
            *len   = (blt_int8u)payloadLen;
            result = BLT_TRUE;
          }
        }
      }

      packetRxInProgress = BLT_FALSE;
      rxOverrun          = BLT_FALSE;
      rxLength           = 0U;
    }
  }

  return result;
} /*** end of MbRtuReceivePacket ***/


/************************************************************************************//**
** \brief     Polls for one received byte and clears any sticky UART RX error flags.
****************************************************************************************/
static blt_bool MbRtuReceiveByte(blt_int8u *data)
{
  if (LL_USART_IsActiveFlag_ORE(USART_CHANNEL) != 0U)
  {
    LL_USART_ClearFlag_ORE(USART_CHANNEL);
  }
  if ((LL_USART_IsActiveFlag_FE(USART_CHANNEL) != 0U) ||
      (LL_USART_IsActiveFlag_NE(USART_CHANNEL) != 0U) ||
      (LL_USART_IsActiveFlag_PE(USART_CHANNEL) != 0U))
  {
    LL_USART_ClearFlag_FE(USART_CHANNEL);
    LL_USART_ClearFlag_NE(USART_CHANNEL);
    LL_USART_ClearFlag_PE(USART_CHANNEL);
    if (LL_USART_IsActiveFlag_RXNE_RXFNE(USART_CHANNEL) != 0U)
    {
      (void)LL_USART_ReceiveData8(USART_CHANNEL);
    }
    return BLT_FALSE;
  }

  if (LL_USART_IsActiveFlag_RXNE_RXFNE(USART_CHANNEL) != 0U)
  {
    *data = LL_USART_ReceiveData8(USART_CHANNEL);
    return BLT_TRUE;
  }

  return BLT_FALSE;
} /*** end of MbRtuReceiveByte ***/


/************************************************************************************//**
** \brief     Transmits one byte in polling mode and waits for TXE (or TC on last byte).
****************************************************************************************/
static void MbRtuTransmitByte(blt_int8u data, blt_bool end_of_packet)
{
  blt_int32u timeout = TimerGet() + MBRTU_BYTE_TX_TIMEOUT_MS;

  while (LL_USART_IsActiveFlag_TXE_TXFNF(USART_CHANNEL) == 0U)
  {
    CopService();
    if (TimerGet() > timeout)
    {
      return;
    }
  }
  LL_USART_TransmitData8(USART_CHANNEL, data);

  if (end_of_packet == BLT_TRUE)
  {
    timeout = TimerGet() + MBRTU_BYTE_TX_TIMEOUT_MS;
    while (LL_USART_IsActiveFlag_TC(USART_CHANNEL) == 0U)
    {
      CopService();
      if (TimerGet() > timeout)
      {
        return;
      }
    }
  }
} /*** end of MbRtuTransmitByte ***/


/************************************************************************************//**
** \brief     Copies len bytes from src to dst without pointer-to-integer casts.
****************************************************************************************/
static void MbRtuCopyBytes(blt_int8u *dst, blt_int8u const *src, blt_int16u len)
{
  blt_int16u idx;

  for (idx = 0U; idx < len; idx++)
  {
    dst[idx] = src[idx];
  }
} /*** end of MbRtuCopyBytes ***/


/************************************************************************************//**
** \brief     Returns the 100 kHz (10 us/tick) free-running TIM1 counter value.
** \return    Current 16-bit counter value.
****************************************************************************************/
blt_int16u MbRtuFreeRunningCounterGet(void)
{
  return (blt_int16u)TIM1->CNT;
} /*** end of MbRtuFreeRunningCounterGet ***/
#endif /* BOOT_COM_MBRTU_ENABLE > 0 */

/*********************************** end of mbrtu.c ************************************/
