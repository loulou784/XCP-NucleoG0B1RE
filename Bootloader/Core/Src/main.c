/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "crc.h"
#include "fdcan.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "xcp_can.h"
#include "boot_handoff.h"
#include "crc32.h"
#include "xcp_flash.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

typedef void (*pFunction)(void);

static void JumpToApplication(void)
{
  uint32_t app_msp    = *(volatile uint32_t *)(APP_START_ADDRESS);
  uint32_t app_reset  = *(volatile uint32_t *)(APP_START_ADDRESS + 4U);

  /* De-initialize HAL */
  HAL_DeInit();

  /* Stop SysTick and clear its pending exception */
  SysTick->CTRL = 0U;
  SCB->ICSR |= SCB_ICSR_PENDSTCLR_Msk;

  /* Disable every NVIC interrupt line and clear any pending state.
   * Do NOT touch PRIMASK so the application can use interrupts
   * from the very first instruction of its Reset_Handler. */
  for (uint32_t i = 0U; i < sizeof(NVIC->ICER) / sizeof(NVIC->ICER[0]); i++)
  {
    NVIC->ICER[i] = 0xFFFFFFFFUL;
    NVIC->ICPR[i] = 0xFFFFFFFFUL;
  }

  /* Relocate the vector table to the application */
  SCB->VTOR = APP_START_ADDRESS;

  /* Set the application stack pointer and jump */
  __set_MSP(app_msp);
  ((pFunction)app_reset)();

  /* Should never reach here */
  while (1) {}
}

/* Reads the [length][crc32] trailer at the end of the app partition and
   recomputes the CRC over exactly that many bytes. A never-flashed
   (all-0xFF) or corrupt/partial image fails closed, so the bootloader never
   jumps into it - see lib/XcpBasic/boot_handoff.h for the layout. */
static int AppCrc_Validate(void)
{
  uint32_t length = *(volatile uint32_t *)APP_TRAILER_LENGTH_ADDR;
  uint32_t storedCrc = *(volatile uint32_t *)APP_TRAILER_CRC_ADDR;
  uint32_t maxLength = APP_TRAILER_LENGTH_ADDR - APP_START_ADDRESS;

  if ((length == 0xFFFFFFFFUL) || (length > maxLength))
  {
    return 0;
  }

  return Crc32_Compute((const void *)APP_START_ADDRESS, length) == storedCrc;
}

/* Non-blocking double-blink repeating on LED_GREEN: the visual signal that
   the bootloader is resident with no application running. Polled from the
   main loop alongside XcpFlash_Poll() so it never blocks XCP/reset
   handling. */
typedef struct
{
  uint32_t durationMs;
  uint8_t  ledOn;
} BlinkStep;

static const BlinkStep BOOTLOADER_BLINK[] = {
  {150U, 1U}, /* blink 1 on */
  {150U, 0U}, /* blink 1 off */
  {150U, 1U}, /* blink 2 on */
  {150U, 0U}, /* blink 2 off */
  {900U, 0U}, /* pause before repeating */
};
#define BLINK_STEP_COUNT (sizeof(BOOTLOADER_BLINK) / sizeof(BOOTLOADER_BLINK[0]))

static uint32_t s_blinkStepStart;
static uint8_t  s_blinkStepIndex;

static void BootBlink_Start(void)
{
  s_blinkStepIndex = 0U;
  s_blinkStepStart = HAL_GetTick();
  HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, GPIO_PIN_SET);
}

static void BootBlink_Poll(void)
{
  if ((HAL_GetTick() - s_blinkStepStart) >= BOOTLOADER_BLINK[s_blinkStepIndex].durationMs)
  {
    s_blinkStepIndex = (uint8_t)((s_blinkStepIndex + 1U) % BLINK_STEP_COUNT);
    s_blinkStepStart = HAL_GetTick();
    HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin,
                       BOOTLOADER_BLINK[s_blinkStepIndex].ledOn ? GPIO_PIN_SET : GPIO_PIN_RESET);
  }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_FDCAN1_Init();

  /* USER CODE BEGIN 2 */
  MX_CRC_Init();
  XcpCan_Init(&hfdcan1);

  {
    int enterRequested = BootFlag_IsSet();
    BootFlag_Clear(); /* consume it so a later warm reset doesn't loop */

    if (!enterRequested && AppCrc_Validate())
    {
      JumpToApplication();
    }
    /* Else: no valid/requested application to run - stay resident, LED
       double-blinking on loop so it's visually obvious, while XCP (already
       up via XcpCan_Init above) accepts a reflash. */
    BootBlink_Start();
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    XcpFlash_Poll();
    BootBlink_Poll();
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSIDiv = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
  RCC_OscInitStruct.PLL.PLLN = 8;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM15 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM15)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
