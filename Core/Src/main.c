#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include "stdio.h"
#include "string.h"
#define SLAVE_ADDRESS_LCD 0x4E 
#define Tong_ViTri 4  // 4 cho de xe
I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;

uint32_t thoi_gian_mo_vao = 0;
uint32_t thoi_gian_mo_ra = 0;
bool cong_vao_dang_mo = false;
bool cong_ra_dang_mo = false;
volatile uint32_t t_vao1 = 0, t_vao2 = 0, kc_vao = 100;
volatile uint32_t t_ra1 = 0, t_ra2 = 0, kc_ra = 100;

int vitri_trong_cu = -1; 
int vitri_trong = 4;
int vitri_coxe = 0;
char M[32]; 

// 4 cho de xe
bool TrangThai_ViTri[4] = {false, false, false, false};

volatile bool xevao = false;
volatile bool xera = false;
/* USER CODE END PV */

void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM1_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */
void delay_us(uint16_t us);
uint32_t Get_Distance(GPIO_TypeDef* T_Port, uint16_t T_Pin, GPIO_TypeDef* E_Port, uint16_t E_Pin);
void Lcd_Ghi_Lenh (char lenh);
void Lcd_Ghi_Dulieu (char data);
void lcd_init (void);
void Lcd_Ghi_Chuoi (char *str);
void Lcd_xoa_manhinh (void);
void LCD_Cursor(uint8_t dong, uint8_t cot);
void TrangThai_CamBien(void);
void set_goc_servo(uint8_t kenh, uint8_t goc);
void HienThi_TrangThai(void);
void DieuKhienCong(void);

// Ham tao tre micro giay dung Timer 1
void delay_us(uint16_t us) {
    uint16_t start = __HAL_TIM_GET_COUNTER(&htim1);
    while ((uint16_t)(__HAL_TIM_GET_COUNTER(&htim1) - start) < us);
}

// --- CAC HAM LCD ---
#define SLAVE_ADDRESS_LCD 0x4E 

void Lcd_Ghi_Lenh (char lenh)
{
    char data_u, data_l;
    uint8_t data_t[4];
    data_u = (lenh & 0xf0);
    data_l = ((lenh << 4) & 0xf0);
    // 0x0C: EN=1, RS=0, Backlight=1 | 0x08: EN=0, RS=0, Backlight=1
    data_t[0] = data_u | 0x0C;  
    data_t[1] = data_u | 0x08;  
    data_t[2] = data_l | 0x0C;  
    data_t[3] = data_l | 0x08;  
    HAL_I2C_Master_Transmit(&hi2c1, SLAVE_ADDRESS_LCD, (uint8_t *)data_t, 4, 100);
}

void Lcd_Ghi_Dulieu (char data)
{
    char data_u, data_l;
    uint8_t data_t[4];
    data_u = (data & 0xf0);
    data_l = ((data << 4) & 0xf0);
    // 0x0D: EN=1, RS=1, Backlight=1 | 0x09: EN=0, RS=1, Backlight=1
    data_t[0] = data_u | 0x0D;  
    data_t[1] = data_u | 0x09;  
    data_t[2] = data_l | 0x0D;  
    data_t[3] = data_l | 0x09;  
    HAL_I2C_Master_Transmit(&hi2c1, SLAVE_ADDRESS_LCD, (uint8_t *)data_t, 4, 100);
}

void lcd_init (void)
{
    HAL_Delay(50);
    Lcd_Ghi_Lenh(0x33); // Khoi tao
    HAL_Delay(5);
    Lcd_Ghi_Lenh(0x32); // Che do 4-bit
    HAL_Delay(5);
    Lcd_Ghi_Lenh(0x28); // 2 dòng, font 5x8
    HAL_Delay(5);
    Lcd_Ghi_Lenh(0x0C); // Bat màn hình, tat con tro
    HAL_Delay(5);
    Lcd_Ghi_Lenh(0x06); // Tang con tro
    HAL_Delay(5);
    Lcd_Ghi_Lenh(0x01); // Xóa màn hình
    HAL_Delay(5);
}

void Lcd_Ghi_Chuoi (char *str)
{
    while (*str) Lcd_Ghi_Dulieu (*str++);
}

void Lcd_xoa_manhinh (void)
{
    Lcd_Ghi_Lenh (0x01); //xoa man hinh
    HAL_Delay(2);
}

void LCD_Cursor(uint8_t dong, uint8_t cot) 
{
    uint8_t vitri;
    if (dong == 0) vitri = 0x80 + cot;
    else vitri = 0xC0 + cot;
    Lcd_Ghi_Lenh(vitri);
}

// --- HAM LOGIC BAI XE ---
void TrangThai_CamBien() 
{
    vitri_coxe = 0;
    
    // 1. Ðoc trang thái 4 cam bien (S1-S4)
    TrangThai_ViTri[0] = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_10) == GPIO_PIN_RESET);
    TrangThai_ViTri[1] = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_11) == GPIO_PIN_RESET);
    TrangThai_ViTri[2] = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_12) == GPIO_PIN_RESET);
    TrangThai_ViTri[3] = (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_15) == GPIO_PIN_RESET);

    // 2. Ðieu khien Ðèn LED cho tung vi trí
    // Vi trí 1: Ðo PB12, Xanh PB8
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, TrangThai_ViTri[0] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8,  TrangThai_ViTri[0] ? GPIO_PIN_RESET : GPIO_PIN_SET);

    // Vi trí 2: Ðo PB13, Xanh PB9
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, TrangThai_ViTri[1] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9,  TrangThai_ViTri[1] ? GPIO_PIN_RESET : GPIO_PIN_SET);

    // Vi trí 3: Ðo PB14, Xanh PC13
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, TrangThai_ViTri[2] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, TrangThai_ViTri[2] ? GPIO_PIN_RESET : GPIO_PIN_SET);

    // Vi trí 4: Ðo PB15, Xanh PC14
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, TrangThai_ViTri[3] ? GPIO_PIN_SET : GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_14, TrangThai_ViTri[3] ? GPIO_PIN_RESET : GPIO_PIN_SET);

    // 3. Tính toán so luong
    for (int i = 0; i < 4; i++) 
    {
        if (TrangThai_ViTri[i]) vitri_coxe++;
    }
    vitri_trong = Tong_ViTri - vitri_coxe;
}

uint32_t goc_sang_pwm(uint8_t goc) 
{
    float pulse_width_ms = 1.0 + (goc / 180.0); // 1.0ms to 2.0ms
    return (uint32_t)(pulse_width_ms * 1000);
}

void set_goc_servo(uint8_t kenh, uint8_t goc) 
{
    if (goc > 180) goc = 180;
    uint32_t ccr_gt = goc_sang_pwm(goc);
    
    if (kenh == 1) 
    {
        __HAL_TIM_SetCompare(&htim2, TIM_CHANNEL_1, ccr_gt);
    } 
    else if (kenh == 2) 
    {
        __HAL_TIM_SetCompare(&htim2, TIM_CHANNEL_2, ccr_gt);
    }
}

void HienThi_TrangThai() 
{
    if (vitri_trong != vitri_trong_cu) 
    {
        // DÒNG 0: S1:E S2:E S3:E 
        LCD_Cursor(0,0);  Lcd_Ghi_Chuoi(TrangThai_ViTri[0] ? "S1:F " : "S1:E ");
        LCD_Cursor(0,5);  Lcd_Ghi_Chuoi(TrangThai_ViTri[1] ? "S2:F " : "S2:E ");
        LCD_Cursor(0,10); Lcd_Ghi_Chuoi(TrangThai_ViTri[2] ? "S3:F " : "S3:E ");
        
        // DÒNG 1: S4:E và Thong kê
        LCD_Cursor(1,0);  Lcd_Ghi_Chuoi(TrangThai_ViTri[3] ? "S4:F " : "S4:E ");
        
        LCD_Cursor(1,6);
        if (vitri_trong > 0) {
            // "X:1 T:3    " -> Ð?m b?o ghi dè h?t ch? "FULL!" cu
            sprintf(M, "X:%d T:%d    ", vitri_coxe, vitri_trong); 
            Lcd_Ghi_Chuoi(M);
        } else {
            Lcd_Ghi_Chuoi(" FULL!    ");
        }
        
        vitri_trong_cu = vitri_trong; 
    }
}
void DieuKhienCong() 
{
    uint32_t now = HAL_GetTick(); // L?y th?i gian hi?n t?i (ms)

    // --- Xu LÝ ConG VÀO ---
    if (xevao && !cong_vao_dang_mo) 
    {
        set_goc_servo(1, 0);            // Mo cong
        thoi_gian_mo_vao = now;         // Ðánh dau thoi gian bat dau mo
        cong_vao_dang_mo = true;
        xevao = false;                  //xoa co ngat
    }

    // Neu cong dang mo, kiem tra xem dã quá 3500ms chua
    if (cong_vao_dang_mo && (now - thoi_gian_mo_vao >= 3500)) 
    {
        set_goc_servo(1, 180);          // Ðóng cong
        cong_vao_dang_mo = false;
    }

    // --- Xu LÝ CoNG RA ---
    if (xera && !cong_ra_dang_mo) 
    {
        set_goc_servo(2, 0);            // Mo cong
        thoi_gian_mo_ra = now;          // Ðánh dau thoi gian bat dau mo
        cong_ra_dang_mo = true;
        xera = false;                   //Xoa co ngat
    }

    if (cong_ra_dang_mo && (now - thoi_gian_mo_ra >= 3500)) 
    {
        set_goc_servo(2, 180);          // Ðóng cong
        cong_ra_dang_mo = false;
    }
}

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_TIM1_Init();
  MX_TIM2_Init();

  // 1. Khoi dong Timer 1 de do khoang cach sieu am
  HAL_TIM_Base_Start(&htim1); 

  // 2. Khoi dong PWM cho 2 Servo
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);

  // 3. Dua Servo ve vi tri dong (180 do)
  set_goc_servo(1, 180);
  set_goc_servo(2, 180);
    
  // 4. Khoi tao man hinh LCD
  lcd_init();
  HAL_Delay(20);
  Lcd_xoa_manhinh();
  HAL_Delay(20);
  Lcd_Ghi_Chuoi("Smart Parking");
  HAL_Delay(2000);

  while (1)
  {
    // 1. Kích xung Trig cho ca 2 cam bien
    HAL_GPIO_WritePin(GPIOB, TRIG_vao_Pin | TRiG_ra_Pin, GPIO_PIN_SET);
    delay_us(10);
    HAL_GPIO_WritePin(GPIOB, TRIG_vao_Pin | TRiG_ra_Pin, GPIO_PIN_RESET);
    
    
    HAL_Delay(30);

    // 3. Capp nhat trang thái các bãi do (S1-S4)
    TrangThai_CamBien();
    
    // 4. Kiem tra dieu kien mo cong tu du lieu NGAT
   //  cho phép kích hoat yêu cau Mo neu cong dang ÐÓNG
    if (kc_vao < 10 && vitri_trong > 0 && !cong_vao_dang_mo) 
			{
    xevao = true;
		}
      if (kc_ra < 10 && !cong_ra_dang_mo) 
				{
    xera = true;
     }

    // 5. Ðieu khien Servo và Hien thi
    DieuKhienCong();
    HienThi_TrangThai();
    
    HAL_Delay(50); // Delay 
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL16;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}
static void MX_I2C1_Init(void)
{
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_TIM1_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 63;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 65535;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}
static void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 63;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 19999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_TIM_MspPostInit(&htim2);

}
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13|GPIO_PIN_14, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, TRIG_vao_Pin|TRiG_ra_Pin|GPIO_PIN_12|GPIO_PIN_13
                          |GPIO_PIN_14|GPIO_PIN_15|GPIO_PIN_8|GPIO_PIN_9, GPIO_PIN_RESET);

  /*Configure GPIO pins : PC13 PC14 */
  GPIO_InitStruct.Pin = GPIO_PIN_13|GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PA2 PA6 */
  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : TRIG_vao_Pin TRiG_ra_Pin PB12 PB13
                           PB14 PB15 PB8 PB9 */
  GPIO_InitStruct.Pin = TRIG_vao_Pin|TRiG_ra_Pin|GPIO_PIN_12|GPIO_PIN_13
                          |GPIO_PIN_14|GPIO_PIN_15|GPIO_PIN_8|GPIO_PIN_9;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : CB1_Pin CB2_Pin CB3_Pin CB4_Pin */
  GPIO_InitStruct.Pin = CB1_Pin|CB2_Pin|CB3_Pin|CB4_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI2_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI2_IRQn);

  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if(GPIO_Pin == GPIO_PIN_2) // C?m bi?n vào
    {
        if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_2) == GPIO_PIN_SET) 
            t_vao1 = __HAL_TIM_GET_COUNTER(&htim1);
        else {
            t_vao2 = __HAL_TIM_GET_COUNTER(&htim1);
            // Công th?c chu?n cho HC-SR04 dùng Timer 1MHz: kc = microsecond / 58
            if (t_vao2 > t_vao1) kc_vao = (t_vao2 - t_vao1) / 58;
            else kc_vao = (65535 - t_vao1 + t_vao2) / 58;
        }
    }
    if(GPIO_Pin == GPIO_PIN_6) // C?m bi?n ra
    {
        if(HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_6) == GPIO_PIN_SET)
            t_ra1 = __HAL_TIM_GET_COUNTER(&htim1);
        else {
            t_ra2 = __HAL_TIM_GET_COUNTER(&htim1);
            if (t_ra2 > t_ra1) kc_ra = (t_ra2 - t_ra1) / 58;
            else kc_ra = (65535 - t_ra1 + t_ra2) / 58;
        }
    }
}
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}

#ifdef  USE_FULL_ASSERT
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
