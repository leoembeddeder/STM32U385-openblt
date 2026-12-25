/************************************************************************************//**
* \file         Source/ARMCM33_STM32U3/timer.c
* \brief        Bootloader polling 1 ms timer driver source file for STM32U385.
* \ingroup      Target_ARMCM33_STM32U3
****************************************************************************************/

/****************************************************************************************
* Include files
****************************************************************************************/
#include "boot.h"                                /* bootloader generic header          */
#include "stm32u3xx_hal.h"                       /* STM32U3 CPU and HAL header         */
#include "stm32u3xx_ll_bus.h"                    /* STM32U3 LL BUS header              */
#include "stm32u3xx_ll_rcc.h"                    /* STM32U3 LL RCC header              */


/****************************************************************************************
* Macro definitions
****************************************************************************************/
/** \brief Frequency of the TIM1 free running counter in Hz (100 kHz = 10 us/tick). */
#define TIMER_COUNTER_FREQ_HZ     (100000U)
/** \brief Number of free running counter counts that equal one millisecond. */
#define TIMER_COUNTS_PER_MS       (TIMER_COUNTER_FREQ_HZ / 1000U)


/****************************************************************************************
* Local data declarations
****************************************************************************************/
static blt_int32u millisecond_counter;
static blt_int16u free_running_counter_last;
static blt_bool   timer_initialized = BLT_FALSE;

/* Provided by stm32u3xx_hal.c; used before TimerInit() enables TIM1. */
extern __IO uint32_t uwTick;


/************************************************************************************//**
** \brief     Initializes the polling-based millisecond timer driver using TIM1.
** \return    none.
****************************************************************************************/
void TimerInit(void)
{
  blt_int8u  tim_multiplier;
  blt_int32u pclk_frequency;
  blt_int32u pclk_tim_frequency;
  blt_int32u prescaler;

  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM1);
  pclk_frequency = __LL_RCC_CALC_PCLK2_FREQ(SystemCoreClock, LL_RCC_GetAPB2Prescaler());
  tim_multiplier = (LL_RCC_GetAPB2Prescaler() == LL_RCC_APB2_HCLK_DIV_1) ? 1U : 2U;
  pclk_tim_frequency = pclk_frequency * tim_multiplier;

  prescaler = (pclk_tim_frequency / TIMER_COUNTER_FREQ_HZ);
  if (prescaler > 0U)
  {
    prescaler -= 1U;
  }

  TIM1->CR1 = 0U;
  TIM1->ARR = 65535U;
  TIM1->PSC = prescaler;
  TIM1->EGR = TIM_EGR_UG;
  TIM1->CNT = 0U;
  TIM1->CR1 = TIM_CR1_CEN;

  millisecond_counter = 0U;
  free_running_counter_last = (blt_int16u)TIM1->CNT;
  timer_initialized = BLT_TRUE;
} /*** end of TimerInit ***/


/************************************************************************************//**
** \brief     Resets TIM1 and SysTick back to their default reset state.
** \return    none.
****************************************************************************************/
void TimerReset(void)
{
  timer_initialized = BLT_FALSE;
  LL_APB2_GRP1_ForceReset(LL_APB2_GRP1_PERIPH_TIM1);
  LL_APB2_GRP1_ReleaseReset(LL_APB2_GRP1_PERIPH_TIM1);
  LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM1);

  SysTick->CTRL = 0U;
  SysTick->LOAD = 0U;
  SysTick->VAL  = 0U;
  SCB->ICSR     = SCB_ICSR_PENDSTCLR_Msk;
} /*** end of TimerReset ***/


/************************************************************************************//**
** \brief     Updates the millisecond timer.
** \return    none.
****************************************************************************************/
void TimerUpdate(void)
{
  blt_int16u free_running_counter_now;
  blt_int16u delta_counts;
  blt_int16u ms_counts;

  if (timer_initialized == BLT_FALSE)
  {
    return;
  }

  free_running_counter_now = (blt_int16u)TIM1->CNT;
  delta_counts = (blt_int16u)(free_running_counter_now - free_running_counter_last);

  if (delta_counts >= TIMER_COUNTS_PER_MS)
  {
    ms_counts = (blt_int16u)(delta_counts / TIMER_COUNTS_PER_MS);
    millisecond_counter += ms_counts;
    free_running_counter_last = (blt_int16u)(free_running_counter_last + (ms_counts * TIMER_COUNTS_PER_MS));
  }
} /*** end of TimerUpdate ***/


/************************************************************************************//**
** \brief     Obtains the counter value of the millisecond timer.
** \return    Current millisecond count.
****************************************************************************************/
blt_int32u TimerGet(void)
{
  TimerUpdate();
  return millisecond_counter;
} /*** end of TimerGet ***/


/************************************************************************************//**
** \brief     Overrides HAL_GetTick() so HAL delays/timeouts work with IRQs disabled.
** \return    Current millisecond count.
****************************************************************************************/
uint32_t HAL_GetTick(void)
{
  return (timer_initialized == BLT_TRUE) ? (uint32_t)TimerGet() : uwTick;
} /*** end of HAL_GetTick ***/

/*********************************** end of timer.c ************************************/
