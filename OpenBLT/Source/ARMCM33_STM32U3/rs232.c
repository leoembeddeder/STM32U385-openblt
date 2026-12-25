/************************************************************************************//**
* \file         Source/ARMCM33_STM32U3/rs232.c
* \brief        Bootloader RS232/UART communication driver for STM32U385 (USART1).
* \ingroup      Target_ARMCM33_STM32U3
****************************************************************************************/

/****************************************************************************************
* Include files
****************************************************************************************/
#include "boot.h"                                /* bootloader generic header          */
#if (BOOT_COM_RS232_ENABLE > 0)
#include "stm32u3xx_hal.h"                       /* STM32U3 CPU and HAL header         */
#include "stm32u3xx_ll_usart.h"                  /* STM32U3 LL USART inline helpers    */


/****************************************************************************************
* Macro definitions
****************************************************************************************/
#define RS232_CTO_RX_PACKET_TIMEOUT_MS (200U)

#if (BOOT_COM_RS232_CHANNEL_INDEX == 0)
#define USART_CHANNEL   USART1
#elif (BOOT_COM_RS232_CHANNEL_INDEX == 2)
#define USART_CHANNEL   USART3
#elif (BOOT_COM_RS232_CHANNEL_INDEX == 3)
#define USART_CHANNEL   UART4
#elif (BOOT_COM_RS232_CHANNEL_INDEX == 4)
#define USART_CHANNEL   UART5
#else
#error "Unsupported BOOT_COM_RS232_CHANNEL_INDEX for STM32U385 (use 0 for USART1)."
#endif


/****************************************************************************************
* Local data declarations
****************************************************************************************/
static UART_HandleTypeDef rs232UartHandle;


/****************************************************************************************
* Function prototypes
****************************************************************************************/
static blt_bool Rs232ReceiveByte(blt_int8u *data);
static void     Rs232TransmitByte(blt_int8u data);


/************************************************************************************//**
** \brief     Initializes USART1 (PA9 TX / PA10 RX) for polling OpenBLT XCP comms.
** \return    none.
****************************************************************************************/
void Rs232Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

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

  /* Use HAL_UART_Init (linked from stm32u3xx_hal_uart.c); FIFO disabled. */
  rs232UartHandle.Instance                    = USART_CHANNEL;
  rs232UartHandle.Init.BaudRate               = BOOT_COM_RS232_BAUDRATE;
  rs232UartHandle.Init.WordLength             = UART_WORDLENGTH_8B;
  rs232UartHandle.Init.StopBits               = UART_STOPBITS_1;
  rs232UartHandle.Init.Parity                 = UART_PARITY_NONE;
  rs232UartHandle.Init.Mode                   = UART_MODE_TX_RX;
  rs232UartHandle.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
  rs232UartHandle.Init.OverSampling           = UART_OVERSAMPLING_16;
  rs232UartHandle.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
  rs232UartHandle.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
  rs232UartHandle.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  rs232UartHandle.FifoMode                    = UART_FIFOMODE_DISABLE;
  (void)HAL_UART_Init(&rs232UartHandle);
  (void)HAL_UARTEx_DisableFifoMode(&rs232UartHandle);

  /* Clear any stale error flags before polling starts. */
  LL_USART_ClearFlag_ORE(USART_CHANNEL);
  LL_USART_ClearFlag_FE(USART_CHANNEL);
  LL_USART_ClearFlag_NE(USART_CHANNEL);
  LL_USART_ClearFlag_PE(USART_CHANNEL);
} /*** end of Rs232Init ***/


/************************************************************************************//**
** \brief     Transmits a packet formatted for the OpenBLT RS232 protocol.
****************************************************************************************/
void Rs232TransmitPacket(blt_int8u *data, blt_int8u len)
{
  blt_int16u data_index;
#if (BOOT_COM_RS232_CS_TYPE == 1)
  blt_int8u csByte = len;
#endif

  ASSERT_RT(len <= BOOT_COM_RS232_TX_MAX_DATA);

  Rs232TransmitByte(len);
  for (data_index = 0U; data_index < len; data_index++)
  {
    Rs232TransmitByte(data[data_index]);
#if (BOOT_COM_RS232_CS_TYPE == 1)
    csByte += data[data_index];
#endif
  }
#if (BOOT_COM_RS232_CS_TYPE == 1)
  Rs232TransmitByte(csByte);
#endif
} /*** end of Rs232TransmitPacket ***/


/************************************************************************************//**
** \brief     Receives an OpenBLT RS232 packet if one is complete.
****************************************************************************************/
blt_bool Rs232ReceivePacket(blt_int8u *data, blt_int8u *len)
{
  static blt_int8u  xcpCtoReqPacket[BOOT_COM_RS232_RX_MAX_DATA + 3U];
  static blt_int8u  xcpCtoRxLength;
  static blt_bool   xcpCtoRxInProgress = BLT_FALSE;
  static blt_int32u xcpCtoRxStartTime = 0U;
#if (BOOT_COM_RS232_CS_TYPE == 1)
  blt_int8u  csLen = 1U;
  blt_int8u  csByte;
  blt_int16u csIdx;
#else
  blt_int8u  csLen = 0U;
#endif
  blt_bool   csCorrect = BLT_TRUE;

  if (xcpCtoRxInProgress == BLT_FALSE)
  {
    if (Rs232ReceiveByte(&xcpCtoReqPacket[0]) == BLT_TRUE)
    {
      if ((xcpCtoReqPacket[0] > 0U) &&
          (xcpCtoReqPacket[0] <= BOOT_COM_RS232_RX_MAX_DATA))
      {
        xcpCtoRxStartTime = TimerGet();
        xcpCtoRxInProgress = BLT_TRUE;
        xcpCtoRxLength = 0U;
      }
    }
  }
  else
  {
    if (Rs232ReceiveByte(&xcpCtoReqPacket[xcpCtoRxLength + 1U]) == BLT_TRUE)
    {
      xcpCtoRxLength++;

      if (xcpCtoRxLength == (blt_int8u)(xcpCtoReqPacket[0] + csLen))
      {
        xcpCtoRxInProgress = BLT_FALSE;
#if (BOOT_COM_RS232_CS_TYPE == 1)
        csByte = 0U;
        for (csIdx = 0U; csIdx < xcpCtoRxLength; csIdx++)
        {
          csByte += xcpCtoReqPacket[csIdx];
        }
        if (csByte != xcpCtoReqPacket[xcpCtoRxLength])
        {
          csCorrect = BLT_FALSE;
        }
#endif
        if (csCorrect == BLT_FALSE)
        {
          return BLT_FALSE;
        }

        xcpCtoRxLength = (blt_int8u)(xcpCtoRxLength - csLen);
        CpuMemCopy((blt_addr)data, (blt_addr)&xcpCtoReqPacket[1], xcpCtoRxLength);
        *len = xcpCtoRxLength;
        return BLT_TRUE;
      }
    }
    else
    {
      if (TimerGet() > (xcpCtoRxStartTime + RS232_CTO_RX_PACKET_TIMEOUT_MS))
      {
        xcpCtoRxInProgress = BLT_FALSE;
      }
    }
  }

  return BLT_FALSE;
} /*** end of Rs232ReceivePacket ***/


/************************************************************************************//**
** \brief     Polls for one received byte and clears any sticky UART RX errors.
****************************************************************************************/
static blt_bool Rs232ReceiveByte(blt_int8u *data)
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
} /*** end of Rs232ReceiveByte ***/


/************************************************************************************//**
** \brief     Transmits one byte in polling mode and waits for completion.
****************************************************************************************/
static void Rs232TransmitByte(blt_int8u data)
{
  blt_int32u timeout = TimerGet() + 50U;

  while (LL_USART_IsActiveFlag_TXE_TXFNF(USART_CHANNEL) == 0U)
  {
    CopService();
    if (TimerGet() > timeout)
    {
      return;
    }
  }
  LL_USART_TransmitData8(USART_CHANNEL, data);

  while (LL_USART_IsActiveFlag_TC(USART_CHANNEL) == 0U)
  {
    CopService();
    if (TimerGet() > timeout)
    {
      return;
    }
  }
} /*** end of Rs232TransmitByte ***/
#endif /* BOOT_COM_RS232_ENABLE > 0 */

/*********************************** end of rs232.c ************************************/
