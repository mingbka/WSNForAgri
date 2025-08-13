
/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2024 STMicroelectronics.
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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "lora.h"
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>

#define MAX_BACKOFF 10  // Max number of retries
#define MAX_WAIT_TIME 5
const unsigned long responseTimeout = 100; // Th?i gian ch? ph?n h?i (ms)

#define MAX_ENTRIES 10 // SO LUONG TOI DA GIA TRI TRONG BANG
uint8_t dataTable[MAX_ENTRIES][2]; // BANG GIA TRI
uint8_t dataCount = 0; // SO LUONG HIEN CO TRONG BANG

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
I2C_HandleTypeDef hi2c1;
SPI_HandleTypeDef hspi1;
TIM_HandleTypeDef htim2;

/* USER CODE BEGIN PV */

//--LORA
LoRa myLoRa;
uint16_t LoRa_stat;
uint8_t send_data[128];
uint8_t received_data[128];
uint8_t gw_to_relay[128];
uint8_t relay_to_gw[128];
uint8_t relay_to_node[128];
uint8_t node_to_relay[128];
uint16_t send_time;
uint16_t receive_time;
uint16_t delay_period; 
uint8_t packet_size;
const uint8_t MAC_GW[2] = {0x00,0x00};
const uint8_t MAC[2] = {0x01,0x00};
//int			RSSI;
int check_lora = 0;

//---- SHTC3
#define SHTC3_ADDRESS (0x70<<1)
uint8_t rev_buffer[6];				// buffer giao tiep voi cam bien
uint8_t wakeup_cmd[2] = {0x35,0x17};
uint8_t measure_cmd[2] = {0x7C,0xA2};
uint8_t sleep_cmd[2] = {0xB0,0x98};
uint16_t node_ther;
uint16_t node_moisture;
uint16_t relay_ther;
uint16_t relay_moisture;
uint16_t hex_ther;
uint16_t hex_moisture;
volatile uint8_t interrupt_flag = 0;
uint16_t ther;
uint16_t moisture;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
/* USER CODE BEGIN PFP */
void measure();
void aloha_backoff();
void sendAndReceive();
unsigned char calculate_checksum(unsigned char *data, int length); 
bool isDuplicate(uint8_t val1, uint8_t val2);
void addToTable(uint8_t val1, uint8_t val2);
void sendBroadcast();
void receiveResponses();
void sendAndReceive();
void forwardData();
void sendAndReceive_data();
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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
  MX_SPI1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
	myLoRa = newLoRa();

	myLoRa.CS_port         = NSS_GPIO_Port;
	myLoRa.CS_pin          = NSS_Pin;
	myLoRa.reset_port      = RST_GPIO_Port;
	myLoRa.reset_pin       = RST_Pin;
	myLoRa.DIO0_port       = DIO0_GPIO_Port;
	myLoRa.DIO0_pin        = DIO0_Pin;
	myLoRa.hSPIx           = &hspi1;	
	
	if(LoRa_init(&myLoRa)==LORA_OK)
	{
		HAL_GPIO_WritePin(LED3_GPIO_Port,LED3_Pin,GPIO_PIN_SET);// bat led khoi dong lora
		check_lora = 1;
	} 
	LoRa_startReceiving(&myLoRa);
  /* USER CODE END 2 */
	//HAL_Delay(5000);
  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
		if(interrupt_flag == 1){
		LoRa_receive(&myLoRa, received_data, 128);
			if((received_data[0] ==0x01) && (received_data[1] ==MAC_GW[0]) &&(received_data[2] ==MAC_GW[1])){//NHAN BOARD CAST
				uint8_t boardcast_response[8] = {
					0x02, 0x10, 0x00, 0x00, 0x00, 0x00, 0xC8, 0x00 
				};
					LoRa_transmit(&myLoRa, boardcast_response, 8, 500);
			}
			else if((received_data[0] ==0x03) && (received_data[1] == MAC_GW[0]) &&(received_data[2] == MAC_GW[1])&& (received_data[3] == MAC[0]) &&(received_data[4] == MAC[1])){//DUOC CHIA SESSION
				for (uint8_t attempt = 0; attempt < 2; attempt++) {
					measure();
					HAL_Delay(100);
				}
				sendAndReceive();
				uint8_t data_demand[6] = {0x03,0x00,0x00,0x00,0x00,0x01};
				data_demand[1] = MAC[0];
				data_demand[2] = MAC[1];
				for(int i = 0;i<dataCount;i++){
					data_demand[3] = dataTable[i][0];
					data_demand[4] = dataTable[i][1];
					for (uint8_t attempt = 0; attempt < 2; attempt++) {
						LoRa_transmit(&myLoRa, data_demand, 6, 500);  
						forwardData();  
					}
				}
				//GUI BAN TIN END SESSION
				uint8_t end_session[6] = {0x05,0x00,0x00,0x00,0x00,0x00};
				end_session[1] = MAC[0];
				end_session[2] = MAC[1];
				end_session[3] = MAC_GW[0];
				end_session[4] = MAC_GW[1];
				LoRa_transmit(&myLoRa, end_session, 6, 500); 
							

				HAL_SuspendTick();
				HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON,PWR_SLEEPENTRY_WFI);
			}
			interrupt_flag = 0;
		}
	}
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */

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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV8;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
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
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 9000;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 5000;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, LED1_Pin|LED2_Pin|LED3_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, NSS_Pin|RST_Pin, GPIO_PIN_SET);

  /*Configure GPIO pins : LED1_Pin LED2_Pin LED3_Pin */
  GPIO_InitStruct.Pin = LED1_Pin|LED2_Pin|LED3_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : NSS_Pin RST_Pin */
  GPIO_InitStruct.Pin = NSS_Pin|RST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : DIO0_Pin */
  GPIO_InitStruct.Pin = DIO0_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(DIO0_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
// HAM XU LY NGAT
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin){
  /* Prevent unused argument(s) compilation warning */
  UNUSED(GPIO_Pin);
  /* NOTE: This function Should not be modified, when the callback is needed,
           the HAL_GPIO_EXTI_Callback could be implemented in the user file
   */
	if(GPIO_Pin == DIO0_Pin)
	{
		HAL_ResumeTick();
		interrupt_flag =1;
	}
}

// HAM DO NHIET DO DO AM
void measure(){
		HAL_I2C_Master_Transmit(&hi2c1,SHTC3_ADDRESS, wakeup_cmd ,2, 500);
		HAL_Delay(1);
		HAL_I2C_Master_Transmit(&hi2c1,SHTC3_ADDRESS, measure_cmd ,2, 500);
		HAL_Delay(30);
	  HAL_I2C_Master_Receive(&hi2c1,SHTC3_ADDRESS, rev_buffer ,6,500);
		hex_ther = (rev_buffer[0]<<8)|rev_buffer[1];
		hex_moisture = (rev_buffer[3]<<8)|rev_buffer[4];
		HAL_I2C_Master_Transmit(&hi2c1,SHTC3_ADDRESS, sleep_cmd ,2, 500);
		if(hex_ther <= 0x2710 && hex_ther >= 0xC350)
		{
			HAL_GPIO_WritePin(LED1_GPIO_Port,LED1_Pin,GPIO_PIN_SET);  // bat led nhiet do vuot
		}else
	{
			HAL_GPIO_WritePin(LED1_GPIO_Port,LED1_Pin,GPIO_PIN_RESET);  // bat led nhiet do vuot
		}
		if((hex_moisture <= 0x2710) && (hex_moisture >= 0xC350))
		{
			HAL_GPIO_WritePin(LED2_GPIO_Port,LED2_Pin,GPIO_PIN_SET);  // bat led do am vuot
		}else
		{
			HAL_GPIO_WritePin(LED2_GPIO_Port,LED2_Pin,GPIO_PIN_RESET);  // bat led nhiet do vuot
		}
		send_data[0] = 0x04;
		send_data[1] = MAC[0];
		send_data[2] = MAC[1];
		send_data[3] = MAC_GW[0];
		send_data[4] = MAC_GW[1];
		send_data[5] = 0x07;
		send_data[6] = 0x00;
		send_data[7] = 0xC8;
		send_data[8] = (uint8_t)(hex_ther >> 8);
		send_data[9] = (uint8_t)(hex_ther & 0xFF);
		send_data[10] = (uint8_t)(hex_moisture >> 8);
		send_data[11] = (uint8_t)(hex_moisture & 0xFF);
		send_data[12] = calculate_checksum(send_data,12);	
		LoRa_transmit(&myLoRa, send_data, 13, 500);		
}

// HAM ALOHA_BACKOFF
void aloha_backoff(){
	  HAL_Delay(165);
    uint16_t backoff_time = rand() % MAX_WAIT_TIME;  // Random backoff time between 0 and MAX_WAIT_TIME
    HAL_Delay(backoff_time);
}


// HAM KIEM TRA CAP GIA TRI DA CO TRONG BANG CHUA
bool isDuplicate(uint8_t val1, uint8_t val2) {
  for (uint8_t i = 0; i < dataCount; i++) {
    if (dataTable[i][0] == val1 && dataTable[i][1] == val2) {
      return true; // Tìm th?y c?p giá tr? trùng l?p
    }
  }
  return false;
}

// HAM THEM CAC CAP GIA TRI VAO BANG
void addToTable(uint8_t val1, uint8_t val2) {
  if (dataCount < MAX_ENTRIES) { // Ki?m tra n?u b?ng chua d?y
    dataTable[dataCount][0] = val1;
    dataTable[dataCount][1] = val2;
    dataCount++;
  }
}
// HAM GUI BAN TIN BOARD CAST
void sendBroadcast() {
	uint8_t boardcast[18] = {
		0x01, 0x10, 0x00, 0x11, 0x00, 0x12, 0x00, 0x0C, 0x01, 0x2C, 
		0x18, 0x09, 0x08, 0x47, 0x61, 0x74, 0x75, 0x77
	};
	LoRa_transmit(&myLoRa, boardcast, 18, 500);
}

//HAM PHAN BIET THIET BI HOP LE
void receiveResponses() {
	uint8_t received_data[128];
  unsigned long startTime = HAL_GetTick();
  while (HAL_GetTick() - startTime < responseTimeout) { // L?p trong th?i gian ch?
		LoRa_receive(&myLoRa, received_data, 128);

    // kiem tra va luu neu gia tri hop le
    if (received_data[0] == 0x02 &&received_data[3] == MAC[0] && received_data[4] == MAC[1]) {
      uint8_t val1 = received_data[1];
      uint8_t val2 = received_data[2];
      if (!isDuplicate(val1, val2)) {
        addToTable(val1, val2);
      } 
			else {
        //Serial.println("C?p giá tr? dã t?n t?i, b? qua.");
      }
    } 
		else {
      //Serial.println("Gói tin không h?p l?, b? qua.");
    }
  }
}

//HAM GUI VA NHAN BOARDCAST 3 LAN
void sendAndReceive() {
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    //Serial.print("L?n g?i th? ");
    //Serial.println(attempt + 1);
    sendBroadcast();     // G?i b?n tin
    receiveResponses();  // Nh?n ph?n h?i trong 100ms
    // N?u mu?n d?ng s?m khi nh?n d? d? li?u, có th? thêm di?u ki?n t?i dây
    // Ví d?: if (dataCount >= MAX_ENTRIES) break;
  }
}

//HAM NHAN VA FOWARD DATA
void forwardData() {
  unsigned long startTime = HAL_GetTick();
  while (HAL_GetTick() - startTime < responseTimeout) { // CHO DU LIEU
		LoRa_receive(&myLoRa, received_data, 128);

    // CHUYEN TIEP DU LIEU
    if (received_data[0] == 0x04 && received_data[3] == MAC[0] && received_data[4] == MAC[1] &&		(received_data[12] == calculate_checksum(received_data,12)) ) {
		received_data[3] = MAC_GW[0];
		received_data[4] = MAC_GW[1];
		received_data[12] = calculate_checksum(received_data,12);
		LoRa_transmit(&myLoRa,received_data, 13,500);
    } 
  }
}
//HAM CHECKSUM
unsigned char calculate_checksum(unsigned char *data, int length) {
    unsigned int sum = 0;

    // C?ng t?t c? các byte d? li?u
    for (int i = 0; i < length; i++) {
        sum += data[i];
    }

    // L?y ph?n du modulo 256 (gi?i h?n trong 8-bit)
    unsigned char checksum = sum % 256;

    // Ð?o ngu?c checksum
    checksum = 0xFF - checksum;

    return checksum;
}
/* USER CODE END 4 */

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
