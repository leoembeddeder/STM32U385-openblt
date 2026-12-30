/****************************************************************************************
* Bootloader entry point for STM32U385RGTxQ (OpenBLT Boot project).
*
* Clocks match STM32U385-openblt.ioc:
*   - PWR SMPS supply + EPOD booster + Voltage Scaling Range 1
*   - MSIS RC0 = 96 MHz -> SYSCLK / HCLK / PCLK1 / PCLK2 / PCLK3 = 96 MHz
*   - USB_DRD_FS receives 48 MHz (ICLK/2) inside UsbInit()
****************************************************************************************/
#include "boot.h"
#include "stm32u3xx_hal.h"

static void SystemClock_Config(void);
void Error_Handler(void);

int main(void)
{
  /* Initialize HAL flash interface; OpenBLT TimerInit() replaces SysTick tick source. */
  (void)HAL_Init();

  /* Configure 96 MHz MSIS system clock matching CubeMX .ioc. */
  SystemClock_Config();

  /* Initialize OpenBLT modules (CPU, LED, Timer, NVM, RS232 USART1, USB_DRD_FS). */
  BootInit();

  while (1)
  {
    BootTask();
  }
}

void HAL_MspInit(void)
{
  __HAL_RCC_PWR_CLK_ENABLE();
}

void HAL_MspDeInit(void)
{
  HAL_GPIO_DeInit(GPIOA, GPIO_PIN_5 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12);
  __HAL_RCC_USART1_CLK_DISABLE();
  __HAL_RCC_GPIOA_CLK_DISABLE();
  (void)HAL_RCC_DeInit();
  __HAL_RCC_PWR_CLK_DISABLE();
}

static void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();

  if (HAL_PWREx_ConfigSupply(PWR_SMPS_SUPPLY) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_RCCEx_EpodBoosterClkConfig(RCC_EPODBOOSTER_SOURCE_MSIS, RCC_EPODBOOSTER_DIV1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_PWREx_EnableEpodBooster() != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1) != HAL_OK)
  {
    Error_Handler();
  }

  __HAL_FLASH_SET_LATENCY(FLASH_LATENCY_2);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSIS | RCC_OSCILLATORTYPE_HSI48;
  RCC_OscInitStruct.MSISState      = RCC_MSI_ON;
  RCC_OscInitStruct.MSISSource     = RCC_MSI_RC0;
  RCC_OscInitStruct.MSISDiv        = RCC_MSI_DIV1;
  RCC_OscInitStruct.HSI48State     = RCC_HSI48_ON;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                                     RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2 |
                                     RCC_CLOCKTYPE_PCLK3;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_MSIS;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}
