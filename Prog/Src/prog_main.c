/****************************************************************************************
* Demo user application (Prog) for STM32U385RGTxQ OpenBLT.
*   - Flash base: 0x08010000 (960 KB available, Bank 1 + Bank 2)
*   - LED2 (PA5) blinks every 500 ms (vs. 100 ms in Boot)
*   - Listens on USART1 (PA9/PA10, 115200 8N1) for XCP CONNECT to re-enter Boot
****************************************************************************************/
#include "prog_boot.h"

#define PROG_VECTOR_TABLE_BASE  (0x08010000UL)
#define LED2_GPIO_PORT          GPIOA
#define LED2_GPIO_PIN           GPIO_PIN_5

static void SystemClock_Config(void);
static void LedInit(void);
void Error_Handler(void);

int main(void)
{
  uint32_t last_toggle_ms;

  /* Relocate vector table to the user application base address. */
  SCB->VTOR = PROG_VECTOR_TABLE_BASE;
  __DSB();
  __ISB();

  (void)HAL_Init();
  SystemClock_Config();
  LedInit();
  BootComInit();

  last_toggle_ms = HAL_GetTick();

  while (1)
  {
    if ((HAL_GetTick() - last_toggle_ms) >= 500U)
    {
      last_toggle_ms = HAL_GetTick();
      HAL_GPIO_TogglePin(LED2_GPIO_PORT, LED2_GPIO_PIN);
    }

    BootComCheckActivationRequest();
  }
}

static void LedInit(void)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  HAL_GPIO_WritePin(LED2_GPIO_PORT, LED2_GPIO_PIN, GPIO_PIN_RESET);

  gpio.Pin   = LED2_GPIO_PIN;
  gpio.Mode  = GPIO_MODE_OUTPUT_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED2_GPIO_PORT, &gpio);
}

void HAL_MspInit(void)
{
  __HAL_RCC_PWR_CLK_ENABLE();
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

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_MSIS;
  RCC_OscInitStruct.MSISState      = RCC_MSI_ON;
  RCC_OscInitStruct.MSISSource     = RCC_MSI_RC0;
  RCC_OscInitStruct.MSISDiv        = RCC_MSI_DIV1;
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
