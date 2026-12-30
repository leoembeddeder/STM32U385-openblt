/****************************************************************************************
* OpenBLT reactivation hook for STM32U385RGTxQ demo application (Prog).
* Listens on USART1 (PA9 TX / PA10 RX, 115200 8N1) for an XCP CONNECT packet
* (either XCP on Modbus RTU or XCP on RS232, matching Boot/blt_conf.h) and
* triggers NVIC_SystemReset() to re-enter the OpenBLT bootloader.
****************************************************************************************/
#include "prog_boot.h"
#include "stm32u3xx_ll_usart.h"

#if (BOOT_COM_RS232_ENABLE > 0) || (BOOT_COM_MBRTU_ENABLE > 0)
#define PROG_UART_RX_PACKET_TIMEOUT_MS (100U)
#define RS232_CTO_RX_MAX_DATA          (129U)

static UART_HandleTypeDef progUartHandle;

static unsigned char ProgUartReceiveByte(unsigned char *data);
#endif

#if (BOOT_COM_MBRTU_ENABLE > 0)
#define MBRTU_CONNECT_FRAME_LEN        (7U)

static unsigned short ProgMbRtuCrc16(unsigned char const *data, unsigned short len)
{
  unsigned short crc = 0xFFFFU;
  unsigned short i;
  unsigned char  bit;

  for (i = 0U; i < len; i++)
  {
    crc ^= (unsigned short)data[i];
    for (bit = 0U; bit < 8U; bit++)
    {
      if ((crc & 0x0001U) != 0U)
      {
        crc = (unsigned short)((crc >> 1U) ^ 0xA001U);
      }
      else
      {
        crc = (unsigned short)(crc >> 1U);
      }
    }
  }
  return crc;
}
#endif

void BootComInit(void)
{
#if (BOOT_COM_RS232_ENABLE > 0) || (BOOT_COM_MBRTU_ENABLE > 0)
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  RCC_PeriphCLKInitTypeDef PeriphClkInit = {0};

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

  progUartHandle.Instance                    = USART1;
#if (BOOT_COM_MBRTU_ENABLE > 0)
  progUartHandle.Init.BaudRate               = BOOT_COM_MBRTU_BAUDRATE;
#if (BOOT_COM_MBRTU_STOPBITS == 1)
  progUartHandle.Init.StopBits               = UART_STOPBITS_1;
#else
  progUartHandle.Init.StopBits               = UART_STOPBITS_2;
#endif
#if (BOOT_COM_MBRTU_PARITY == 0)
  progUartHandle.Init.Parity                 = UART_PARITY_NONE;
  progUartHandle.Init.WordLength             = UART_WORDLENGTH_8B;
#elif (BOOT_COM_MBRTU_PARITY == 1)
  progUartHandle.Init.Parity                 = UART_PARITY_ODD;
  progUartHandle.Init.WordLength             = UART_WORDLENGTH_9B;
#else
  progUartHandle.Init.Parity                 = UART_PARITY_EVEN;
  progUartHandle.Init.WordLength             = UART_WORDLENGTH_9B;
#endif
#else
  progUartHandle.Init.BaudRate               = BOOT_COM_RS232_BAUDRATE;
  progUartHandle.Init.WordLength             = UART_WORDLENGTH_8B;
  progUartHandle.Init.StopBits               = UART_STOPBITS_1;
  progUartHandle.Init.Parity                 = UART_PARITY_NONE;
#endif
  progUartHandle.Init.Mode                   = UART_MODE_TX_RX;
  progUartHandle.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
  progUartHandle.Init.OverSampling           = UART_OVERSAMPLING_16;
  progUartHandle.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
  progUartHandle.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
  progUartHandle.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  progUartHandle.FifoMode                    = UART_FIFOMODE_DISABLE;
  (void)HAL_UART_Init(&progUartHandle);
  (void)HAL_UARTEx_DisableFifoMode(&progUartHandle);

  LL_USART_ClearFlag_ORE(USART1);
  LL_USART_ClearFlag_FE(USART1);
  LL_USART_ClearFlag_NE(USART1);
  LL_USART_ClearFlag_PE(USART1);
#endif
}

void BootComCheckActivationRequest(void)
{
#if (BOOT_COM_MBRTU_ENABLE > 0)
  static const unsigned char mbPrefix[5] = {
    (unsigned char)BOOT_COM_MBRTU_NODE_ID,
    (unsigned char)BOOT_COM_MBRTU_FCT_CODE_USER_XCP,
    0x02U,
    0xFFU,
    0x00U
  };
  static unsigned char mbFrame[MBRTU_CONNECT_FRAME_LEN];
  static unsigned char mbRxIdx = 0U;
  static unsigned long mbLastRxTick = 0UL;
  unsigned char        rxByte;
  unsigned short       crcCalc;
  unsigned short       crcRecv;

  if (ProgUartReceiveByte(&rxByte) == 1U)
  {
    if ((mbRxIdx > 0U) && ((HAL_GetTick() - mbLastRxTick) > PROG_UART_RX_PACKET_TIMEOUT_MS))
    {
      mbRxIdx = 0U;
    }
    mbLastRxTick = HAL_GetTick();

    if (mbRxIdx < 5U)
    {
      if (rxByte == mbPrefix[mbRxIdx])
      {
        mbFrame[mbRxIdx] = rxByte;
        mbRxIdx++;
      }
      else
      {
        mbRxIdx = (rxByte == mbPrefix[0]) ? 1U : 0U;
        if (mbRxIdx == 1U)
        {
          mbFrame[0] = rxByte;
        }
      }
    }
    else
    {
      mbFrame[mbRxIdx] = rxByte;
      mbRxIdx++;
      if (mbRxIdx == MBRTU_CONNECT_FRAME_LEN)
      {
        mbRxIdx = 0U;
        crcCalc = ProgMbRtuCrc16(&mbFrame[0], 5U);
        crcRecv = (unsigned short)((unsigned short)mbFrame[5] |
                                   ((unsigned short)mbFrame[6] << 8U));
        if (crcCalc == crcRecv)
        {
          BootActivate();
        }
      }
    }
  }
  else if ((mbRxIdx > 0U) && ((HAL_GetTick() - mbLastRxTick) > PROG_UART_RX_PACKET_TIMEOUT_MS))
  {
    mbRxIdx = 0U;
  }
#elif (BOOT_COM_RS232_ENABLE > 0)
  static unsigned char xcpCtoReqPacket[RS232_CTO_RX_MAX_DATA + 3U];
  static unsigned char xcpCtoRxLength;
  static unsigned char xcpCtoRxInProgress = 0U;
  static unsigned long xcpCtoRxStartTime = 0UL;
#if (BOOT_COM_RS232_CS_TYPE == 1)
  unsigned char  csLen = 1U;
  unsigned char  csByte;
  unsigned short csIdx;
#else
  unsigned char  csLen = 0U;
#endif
  unsigned char  csCorrect = 1U;

  if (xcpCtoRxInProgress == 0U)
  {
    if (ProgUartReceiveByte(&xcpCtoReqPacket[0]) == 1U)
    {
      if ((xcpCtoReqPacket[0] > 0U) &&
          (xcpCtoReqPacket[0] <= RS232_CTO_RX_MAX_DATA))
      {
        xcpCtoRxStartTime  = HAL_GetTick();
        xcpCtoRxInProgress = 1U;
        xcpCtoRxLength     = 0U;
      }
    }
  }
  else
  {
    if (ProgUartReceiveByte(&xcpCtoReqPacket[xcpCtoRxLength + 1U]) == 1U)
    {
      xcpCtoRxLength++;

      if (xcpCtoRxLength == (unsigned char)(xcpCtoReqPacket[0] + csLen))
      {
        xcpCtoRxInProgress = 0U;
#if (BOOT_COM_RS232_CS_TYPE == 1)
        csByte = 0U;
        for (csIdx = 0U; csIdx < xcpCtoRxLength; csIdx++)
        {
          csByte += xcpCtoReqPacket[csIdx];
        }
        if (csByte != xcpCtoReqPacket[xcpCtoRxLength])
        {
          csCorrect = 0U;
        }
#endif
        if (csCorrect != 0U)
        {
          /* OpenBLT XCP CONNECT command: [len=2, 0xFF, 0x00] */
          if ((xcpCtoReqPacket[0] == 2U) &&
              (xcpCtoReqPacket[1] == 0xFFU) &&
              (xcpCtoReqPacket[2] == 0x00U))
          {
            BootActivate();
          }
        }
      }
    }
    else
    {
      if ((HAL_GetTick() - xcpCtoRxStartTime) > PROG_UART_RX_PACKET_TIMEOUT_MS)
      {
        xcpCtoRxInProgress = 0U;
      }
    }
  }
#endif
}

void BootActivate(void)
{
  NVIC_SystemReset();
}

#if (BOOT_COM_RS232_ENABLE > 0) || (BOOT_COM_MBRTU_ENABLE > 0)
static unsigned char ProgUartReceiveByte(unsigned char *data)
{
  if (LL_USART_IsActiveFlag_ORE(USART1) != 0U)
  {
    LL_USART_ClearFlag_ORE(USART1);
  }
  if ((LL_USART_IsActiveFlag_FE(USART1) != 0U) ||
      (LL_USART_IsActiveFlag_NE(USART1) != 0U) ||
      (LL_USART_IsActiveFlag_PE(USART1) != 0U))
  {
    LL_USART_ClearFlag_FE(USART1);
    LL_USART_ClearFlag_NE(USART1);
    LL_USART_ClearFlag_PE(USART1);
    if (LL_USART_IsActiveFlag_RXNE_RXFNE(USART1) != 0U)
    {
      (void)LL_USART_ReceiveData8(USART1);
    }
    return 0U;
  }

  if (LL_USART_IsActiveFlag_RXNE_RXFNE(USART1) != 0U)
  {
    *data = LL_USART_ReceiveData8(USART1);
    return 1U;
  }

  return 0U;
}
#endif
