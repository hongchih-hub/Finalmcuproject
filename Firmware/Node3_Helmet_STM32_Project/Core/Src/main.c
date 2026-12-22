/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : LumiScout 安全帽接收顯示端主程式（STM32 NUCLEO-G474RE）
  ******************************************************************************
  */
/* USER CODE END Header */

#include "main.h"

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim3;
UART_HandleTypeDef huart1;

/* USER CODE BEGIN PV */ // 使用者全域變數區起始
volatile uint8_t uartRxByte = 0; // 序列埠中斷單一位元組接收緩衝
volatile uint8_t currentCmd = 0x40; // 儲存最新有效Bitmask控制指令預設為待機0x40
volatile uint8_t hasRxStarted = 0; // 標記開機後是否曾收到有效無線封包
volatile uint32_t lastRxTick = 0; // 記錄最後收到指令的系統毫秒數

const uint32_t COMM_TIMEOUT_MS = 500; // 通訊斷線與車頭熄火保護門檻500毫秒
const uint32_t TURN_BLINK_MS = 300; // 方向燈標準閃爍半週期300毫秒

const uint16_t PWM_OFF = 0; // 燈條完全熄滅對應佔空比0
const uint16_t PWM_STANDBY = 200; // 待機夜間示寬對應佔空比20百分比
const uint16_t PWM_FULL = 1000; // 煞車與方向燈全亮對應佔空比100百分比

uint8_t prevLeft = 0; // 記錄上次左側方向燈狀態用於偵測剛切入左轉瞬間
uint8_t prevRight = 0; // 記錄上次右側方向燈狀態用於偵測剛切入右轉瞬間
uint32_t lastBlinkTick = 0; // 記錄上次閃爍切換的系統毫秒數
uint8_t blinkFlag = 1; // 記錄目前閃爍亮滅旗標預設從亮開始
/* USER CODE END PV */ // 使用者全域變數區結束

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM3_Init(void);
static void MX_USART1_UART_Init(void);

/* USER CODE BEGIN 0 */ // 使用者回呼與輔助函式區起始
void Set_Helmet_Lights(uint16_t centerPwm, uint16_t leftPwm, uint16_t rightPwm) // 統一更新三組IRLIZ44N MOSFET驅動COB燈條PWM輸出函式（3.3V高電位觸發）
{ // 進入燈條設定函式
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, centerPwm); // 更新PA6中間紅光煞車燈佔空比
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_2, leftPwm); // 更新PA7左側黃光方向燈佔空比
  __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_3, rightPwm); // 更新PB0右側黃光方向燈佔空比
} // 結束燈條設定函式

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart) // 序列埠接收完成中斷回呼函式
{ // 進入接收回呼函式
  if (huart->Instance == USART1) // 確認觸發來源為連接ESP32的USART1
  { // 進入USART1處理區塊
    if ((uartRxByte & 0xF8) == 0x40) // 檢查是否為合法Bitmask位元狀態封包(0x40至0x47)
    { // 進入合法字元處理區塊
      currentCmd = uartRxByte; // 更新目前執行指令
      lastRxTick = HAL_GetTick(); // 重置斷線超時計時器
      hasRxStarted = 1; // 標記已建立連線
    } // 結束合法字元檢查
    HAL_UART_Receive_IT(&huart1, (uint8_t *)&uartRxByte, 1); // 重新啟動下一次單字元中斷接收
  } // 結束USART1來源判斷
} // 結束接收回呼函式

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) // 序列埠異常錯誤恢復回呼函式
{ // 進入錯誤恢復函式
  if (huart->Instance == USART1) // 確認異常來源為USART1
  { // 進入USART1錯誤處理區塊
    __HAL_UART_CLEAR_OREFLAG(huart); // 清除溢位錯誤旗標避免接收中斷卡死
    __HAL_UART_CLEAR_FEFLAG(huart); // 清除幀格式錯誤旗標防止上電雜訊卡死
    __HAL_UART_CLEAR_NEFLAG(huart); // 清除雜訊錯誤旗標確保穩定重連
    __HAL_UART_CLEAR_PEFLAG(huart); // 清除校驗錯誤旗標
    HAL_UART_Receive_IT(&huart1, (uint8_t *)&uartRxByte, 1); // 強制重啟序列埠中斷接收
  } // 結束來源判斷
} // 結束錯誤恢復函式
/* USER CODE END 0 */ // 使用者回呼與輔助函式區結束

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_TIM3_Init();
  MX_USART1_UART_Init();

  /* USER CODE BEGIN 2 */ // 主程式啟動初始化區起始
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1); // 啟動中間紅光煞車燈PWM輸出
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_2); // 啟動左側黃光方向燈PWM輸出
  HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_3); // 啟動右側黃光方向燈PWM輸出
  Set_Helmet_Lights(PWM_OFF, PWM_OFF, PWM_OFF); // 開機預設全燈條安全熄滅
  lastRxTick = HAL_GetTick(); // 初始化開機時間基準
  HAL_UART_Receive_IT(&huart1, (uint8_t *)&uartRxByte, 1); // 啟動第一次序列埠中斷接收
  /* USER CODE END 2 */ // 主程式啟動初始化區結束

  /* USER CODE BEGIN WHILE */ // 主迴圈狀態機起始
  while (1) // 無窮主迴圈
  { // 進入主迴圈
    uint32_t now = HAL_GetTick(); // 取得目前系統運行毫秒數
    uint8_t cmd = currentCmd; // 讀取目前指令快照避免中斷同時改寫

    if (!hasRxStarted || ((now - lastRxTick) > COMM_TIMEOUT_MS)) // 未連線或超時500毫秒
    { // 進入通訊斷線與車頭熄火安全熄滅模式（Safe-Off）
      prevLeft = 0; // 清除上次左轉狀態記錄
      prevRight = 0; // 清除上次右轉狀態記錄
      Set_Helmet_Lights(PWM_OFF, PWM_OFF, PWM_OFF); // 三組燈條全面歸零不干擾後方用路人
      if (huart1.RxState == HAL_UART_STATE_READY) // 自我修復檢查：若UART接收中斷異常停止則自動重啟
      { // 進入自動重啟接收區塊
        HAL_UART_Receive_IT(&huart1, (uint8_t *)&uartRxByte, 1); // 重新掛載單字元中斷接收
      } // 結束自我修復檢查
    } // 結束斷線安全熄滅模式
    else // 正常連線時執行三路獨立雙控並行狀態機
    { // 進入三路獨立控制模式
      uint8_t isBrake = (cmd & 0x01) ? 1 : 0; // 獨立解析bit 0煞車狀態旗標
      uint8_t isLeft = (cmd & 0x02) ? 1 : 0; // 獨立解析bit 1左轉狀態旗標
      uint8_t isRight = (cmd & 0x04) ? 1 : 0; // 獨立解析bit 2右轉狀態旗標

      uint16_t centerPwm = isBrake ? PWM_FULL : PWM_STANDBY; // 中間紅光煞車燈獨立控制不受方向燈影響

      if ((isLeft && !prevLeft) || (isRight && !prevRight)) // 偵測剛切換進入左轉或右轉瞬間
      { // 立即重置閃爍基準讓第一下立刻點亮
        blinkFlag = 1; // 強制第一段為亮燈狀態
        lastBlinkTick = now; // 更新閃爍計時基準
      } // 結束剛切換處理
      else if ((isLeft || isRight) && ((now - lastBlinkTick) >= TURN_BLINK_MS)) // 檢查是否達到300毫秒閃爍間隔
      { // 進入閃爍狀態切換
        lastBlinkTick = now; // 更新閃爍計時器
        blinkFlag = !blinkFlag; // 反轉閃爍旗標
      } // 結束間隔檢查

      prevLeft = isLeft; // 更新左轉狀態記錄
      prevRight = isRight; // 更新右轉狀態記錄

      uint16_t leftPwm = isLeft ? (blinkFlag ? PWM_FULL : PWM_OFF) : PWM_OFF; // 獨立計算左側黃光方向燈輸出
      uint16_t rightPwm = isRight ? (blinkFlag ? PWM_FULL : PWM_OFF) : PWM_OFF; // 獨立計算右側黃光方向燈輸出

      Set_Helmet_Lights(centerPwm, leftPwm, rightPwm); // 三路獨立雙控並行更新三組燈條PWM輸出
    } // 結束三路獨立控制模式
    /* USER CODE END WHILE */ // 主迴圈使用者程式結束
  }
}

/**
  * @brief 系統時脈設定：HSI (16 MHz) 經 PLL 倍頻至 170 MHz
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV4;
  RCC_OscInitStruct.PLL.PLLN = 85;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV2;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                              | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM3 初始化：Prescaler = 169, Period = 999 -> 170 MHz / 170 / 1000 = 1 kHz PWM
  */
static void MX_TIM3_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 169;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 999;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }

  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;

  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_TIM_MspPostInit(&htim3);
}

/**
  * @brief USART1 初始化：115200 bps, 8N1, Asynchronous
  */
static void MX_USART1_UART_Init(void)
{
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart1, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart1, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief GPIO 基礎時脈初始化
  */
static void MX_GPIO_Init(void)
{
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
}

/**
  * @brief 錯誤處理函式（強制所有燈條進入 Safe-Off 安全熄滅）
  */
void Error_Handler(void)
{
  __disable_irq();
  Set_Helmet_Lights(PWM_OFF, PWM_OFF, PWM_OFF);
  while (1)
  {
  }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
  (void)file;
  (void)line;
  while (1)
  {
  }
}
#endif
