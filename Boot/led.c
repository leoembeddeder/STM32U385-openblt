/****************************************************************************************
* LED driver for STM32U385 LD2 on PA5 (active-high user LED).
****************************************************************************************/
#include "led.h"
#include "stm32u3xx_hal.h"

#define LED2_GPIO_PORT  GPIOA
#define LED2_GPIO_PIN   GPIO_PIN_5

static blt_int16u ledBlinkIntervalMs = 0U;
static blt_int32u ledLastToggleMs    = 0U;

void LedBlinkInit(blt_int16u interval_ms)
{
  GPIO_InitTypeDef gpio = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  HAL_GPIO_WritePin(LED2_GPIO_PORT, LED2_GPIO_PIN, GPIO_PIN_RESET);

  gpio.Pin   = LED2_GPIO_PIN;
  gpio.Mode  = GPIO_MODE_OUTPUT_PP;
  gpio.Pull  = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LED2_GPIO_PORT, &gpio);

  ledBlinkIntervalMs = interval_ms;
  ledLastToggleMs    = TimerGet();
}

void LedBlinkTask(void)
{
  blt_int32u now;

  if (ledBlinkIntervalMs == 0U)
  {
    return;
  }

  now = TimerGet();
  if ((now - ledLastToggleMs) >= ledBlinkIntervalMs)
  {
    ledLastToggleMs = now;
    HAL_GPIO_TogglePin(LED2_GPIO_PORT, LED2_GPIO_PIN);
  }
}

void LedBlinkExit(void)
{
  HAL_GPIO_WritePin(LED2_GPIO_PORT, LED2_GPIO_PIN, GPIO_PIN_RESET);
  HAL_GPIO_DeInit(LED2_GPIO_PORT, LED2_GPIO_PIN);
  ledBlinkIntervalMs = 0U;
}
