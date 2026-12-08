/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private variables ---------------------------------------------------------*/
DAC_HandleTypeDef hdac;
DMA_HandleTypeDef hdma_dac1;
DMA_HandleTypeDef hdma_dac2;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim6;
DMA_HandleTypeDef hdma_tim2_up_ch3;
UART_HandleTypeDef huart2;

#define DAC_BUFFER_SIZE 256
#define PWM_BUFFER_SIZE 2048			// 8 effective z samples (PWM) per x, y position
uint16_t buffer_x[DAC_BUFFER_SIZE];
uint16_t buffer_y[DAC_BUFFER_SIZE];
uint32_t buffer_z[PWM_BUFFER_SIZE];		// this has to be a 32 bit number. CRR1 is 32 bit. There's no way around this?
uint32_t buffer_idx = 0;
uint32_t z_samp_idx = 0;

#define Z_VAL_STORE_SIZE 18750 // byte count of stored z values
uint32_t z_value_3bit_count = Z_VAL_STORE_SIZE * 8 / 3; // 3bit count
uint32_t z_used_bytes = 0; //... actual number of bytes being sent over UART
uint8_t z_value_store[Z_VAL_STORE_SIZE]; // 50k x 3 bit samples.
uint8_t data_loaded = 0;

#define WIDTH 240
#define HEIGHT 180
#define RETRACE 24
const uint32_t MAX_SAMPLES = 18750 * 8 / 3;
const uint32_t WIDTH_RETRACE = WIDTH + RETRACE;
const uint32_t MOST_LENGTH = HEIGHT*WIDTH_RETRACE;
const uint32_t TOTAL_LENGTH = MOST_LENGTH + RETRACE;

uint32_t sample_index_x = 0;
uint32_t sample_index_y = 0;
uint32_t sample_index_z = 0;

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_DAC_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM6_Init(void);
static void MX_USART2_UART_Init(void);

void Start_DMAs();
void Error_Handler();
void ReceiveUART();
uint8_t Convert3BitBufferTo8Bit(uint8_t *data, uint32_t index);
void FillDACBuffer_x(uint32_t start, uint32_t count);
void FillDACBuffer_y(uint32_t start, uint32_t count);
void FillPWMBuffer_z(uint32_t start, uint32_t count);

/* Main ----------------------------------------------------------------------*/
int main(void)
{
  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* Configure the system clock */
  SystemClock_Config();

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_DAC_Init();
  MX_TIM2_Init();
  MX_TIM6_Init();
  MX_USART2_UART_Init();

  uint8_t msg_start[] = "Code starting\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t*)msg_start, sizeof(msg_start) - 1, 1000);

  ReceiveUART();
  Start_DMAs();
  while (data_loaded == 1)
  {
	  // pro tip, inspect the hdma_tim2_up_ch3.Instance->NDTR (number of data to transfer) to inspect number of data to transfer (DMA BRRRTage)
	  // or DMA1_Stream6->NDTR
//	  uint8_t msg_brrt[] = "Brrting like the best of 'em!\r\n";
//	  HAL_UART_Transmit(&huart2, (uint8_t*)msg_brrt, sizeof(msg_brrt) - 1, 1000);
	  HAL_Delay(10);
  }

  uint8_t msg_exit[] = "Code exiting\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t*)msg_exit, sizeof(msg_exit) - 1, 1000);
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 80;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /* Initializes the CPU, AHB and APB buses clocks*/
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_DAC_Init(void)
{
  DAC_ChannelConfTypeDef sConfig = {0};

  /* DAC Initialization */
  hdac.Instance = DAC;
  if (HAL_DAC_Init(&hdac) != HAL_OK)
  {
    Error_Handler();
  }

  /* DAC channel OUT1 config */
  sConfig.DAC_Trigger = DAC_TRIGGER_T6_TRGO;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  if (HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

//  /* Configure Triangle wave generation on DAC OUT1*/
//  if (HAL_DACEx_TriangleWaveGenerate(&hdac, DAC_CHANNEL_1, DAC_TRIANGLEAMPLITUDE_4095) != HAL_OK)
//  {
//    Error_Handler();
//  }

  /* DAC channel OUT2 config */
  if (HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }

//  /* Configure Triangle wave generation on DAC OUT2 */
//  if (HAL_DACEx_TriangleWaveGenerate(&hdac, DAC_CHANNEL_2, DAC_TRIANGLEAMPLITUDE_4095) != HAL_OK)
//  {
//    Error_Handler();
//  }
}

static void MX_TIM2_Init(void)
{
  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 0;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 9;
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
  sConfigOC.Pulse = 5;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_TIM_MspPostInit(&htim2);

}

static void MX_TIM6_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  htim6.Instance = TIM6;
  htim6.Init.Prescaler = 0;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim6.Init.Period = 79;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_USART2_UART_Init(void)
{
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
  /* DMA1_Stream5_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
  /* DMA1_Stream6_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);

}

static void MX_GPIO_Init(void)
{
  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
}

void Error_Handler(void)
{
  __disable_irq();
  const uint8_t msg[] = "Error\r\n";
  HAL_UART_Transmit(&huart2, (uint8_t*)msg, sizeof(msg) - 1, 1000);
  while (1)
  {
  }
}

/* Project Functions ---------------------------------------------------------*/
void Start_DMAs(){

	// We need to pre-fill the DAC buffer. Ring buffer DMA doesn't take care of this for us.
	FillDACBuffer_x(0,DAC_BUFFER_SIZE);
	FillDACBuffer_y(0,DAC_BUFFER_SIZE);
	FillPWMBuffer_z(0,DAC_BUFFER_SIZE);
	sample_index_x += DAC_BUFFER_SIZE;
	sample_index_y += DAC_BUFFER_SIZE;
	sample_index_z += DAC_BUFFER_SIZE;

	// configure DMAs
	if(HAL_DAC_Start_DMA(
			&hdac,
			DAC_CHANNEL_1,
			(uint32_t*)buffer_x,
			DAC_BUFFER_SIZE,
			DAC_ALIGN_12B_R
	) != HAL_OK){
		Error_Handler();
	}

	if(HAL_DAC_Start_DMA(
			&hdac,
			DAC_CHANNEL_2,
			(uint32_t*)buffer_y,
			DAC_BUFFER_SIZE,
			DAC_ALIGN_12B_R
	) != HAL_OK){
		Error_Handler();
	}

	//if(HAL_DMA_Start(
	if(HAL_DMA_Start_IT(
		&hdma_tim2_up_ch3,
		(uint32_t)buffer_z,
		(uint32_t)&TIM2->CCR1,
		PWM_BUFFER_SIZE
	) != HAL_OK){
		Error_Handler();
	}

	// start ticking
	__HAL_TIM_ENABLE_DMA(&htim2, TIM_DMA_UPDATE); // we need to manually tell tim2 to generate DMA requests for TIM, apparently...
	if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1) != HAL_OK){Error_Handler();}
	if (HAL_TIM_Base_Start(&htim6) != HAL_OK){Error_Handler();}
}

//void HAL_DMA_XferHalfCpltCallback(DMA_HandleTypeDef *hdma){
//	if (hdma == &hdma_tim2_up_ch3){
//		FillPWMBuffer_z(sample_index_z,DAC_BUFFER_SIZE/2);
//		sample_index_z += DAC_BUFFER_SIZE/2;
//	}
//	else if (hdma == &hdma_dac1){
//		FillDACBuffer_x(sample_index_x,DAC_BUFFER_SIZE/2);
//		sample_index_x += DAC_BUFFER_SIZE/2;
//	}
//	else if (hdma == &hdma_dac2){
//		FillDACBuffer_y(sample_index_y,DAC_BUFFER_SIZE/2);
//		sample_index_y += DAC_BUFFER_SIZE/2;
//	}
//}
//
//void HAL_DMA_XferCpltCallback(DMA_HandleTypeDef *hdma){
//	if (hdma == &hdma_tim2_up_ch3){
//		FillPWMBuffer_z(sample_index_z,DAC_BUFFER_SIZE/2);
//		sample_index_z += DAC_BUFFER_SIZE/2;
//	}
//	else if (hdma == &hdma_dac1){
//		FillDACBuffer_x(sample_index_x,DAC_BUFFER_SIZE/2);
//		sample_index_x += DAC_BUFFER_SIZE/2;
//	}
//	else if (hdma == &hdma_dac2){
//		FillDACBuffer_y(sample_index_y,DAC_BUFFER_SIZE/2);
//		sample_index_y += DAC_BUFFER_SIZE/2;
//	}
//}

void HAL_DMA_XferHalfCpltCallback(DMA_HandleTypeDef *hdma){
	if (hdma == &hdma_tim2_up_ch3){
		FillPWMBuffer_z(sample_index_z, DAC_BUFFER_SIZE/2);
		sample_index_z += DAC_BUFFER_SIZE/2;
	}
}

void HAL_DMA_XferCpltCallback(DMA_HandleTypeDef *hdma){
	if (hdma == &hdma_tim2_up_ch3){
		FillPWMBuffer_z(sample_index_z, DAC_BUFFER_SIZE/2);
		sample_index_z += DAC_BUFFER_SIZE/2;
	}
}

void HAL_DAC_ConvHalfCpltCallbackCh1(DAC_HandleTypeDef *hdac){
	FillDACBuffer_x(sample_index_x, DAC_BUFFER_SIZE/2);
	sample_index_x += DAC_BUFFER_SIZE/2;
}

void HAL_DAC_ConvCpltCallbackCh1(DAC_HandleTypeDef *hdac){
	FillDACBuffer_x(sample_index_x, DAC_BUFFER_SIZE/2);
	sample_index_x += DAC_BUFFER_SIZE/2;
}

void HAL_DACEx_ConvHalfCpltCallbackCh2(DAC_HandleTypeDef *hdac){
	FillDACBuffer_y(sample_index_y, DAC_BUFFER_SIZE/2);
	sample_index_y += DAC_BUFFER_SIZE/2;
}

void HAL_DACEx_ConvCpltCallbackCh2(DAC_HandleTypeDef *hdac){
	FillDACBuffer_y(sample_index_y, DAC_BUFFER_SIZE/2);
	sample_index_y += DAC_BUFFER_SIZE/2;
}

void ReceiveUART(){
	uint8_t msg_req_len[] = "Give length\r\n";
	HAL_UART_Transmit(&huart2, (uint8_t*)msg_req_len, sizeof(msg_req_len) - 1, 1000);
	// even though z_used_bytes is a 32 bit, we need to digest it as 4x 8 bit chunks.
	if (HAL_UART_Receive(&huart2, (uint8_t*)&z_used_bytes, 4, HAL_MAX_DELAY) != HAL_OK){Error_Handler();};
	if (z_used_bytes > Z_VAL_STORE_SIZE){
		Error_Handler();
		return;
	};

	uint8_t msg_load_start[] = "Load data\r\n";
	HAL_UART_Transmit(&huart2, (uint8_t*)msg_load_start, sizeof(msg_load_start) - 1, 1000);
	if (HAL_UART_Receive(&huart2, z_value_store, z_used_bytes, HAL_MAX_DELAY) != HAL_OK){Error_Handler();};

	uint8_t msg_load_end[] = "Data loaded\r\n";
	HAL_UART_Transmit(&huart2, (uint8_t*)msg_load_end, sizeof(msg_load_end) - 1, 1000);
	data_loaded = 1;
}

void FillDACBuffer_x(uint32_t start, uint32_t count){
	for (uint32_t i=0; i < count; i++){
		uint16_t val;
		if ((start + i)%MAX_SAMPLES < MOST_LENGTH ){
			val = 4095U * (((start + i) % MAX_SAMPLES) % WIDTH_RETRACE) / (WIDTH-1);
			//val = 4095U * ((start + i) % WIDTH_RETRACE) / (WIDTH-1);
			if (val > 4095){
				val = 0; // this is the retrace period per row
			}
		}
		else{
			val = 0; // this is the retrace period per scan
		}
		buffer_x[(start + i) % DAC_BUFFER_SIZE] = val;
	}
}

void FillDACBuffer_y(uint32_t start, uint32_t count){
	for (uint32_t i=0; i < count; i++){
		uint16_t val;
		if ((start + i)%MAX_SAMPLES < MOST_LENGTH ){
			val = 4095U * ((start + i)%MAX_SAMPLES / WIDTH_RETRACE) / (HEIGHT-1);
			//val = 4095U * i / (count -1);
			if (val > 4095){
				val = 0; // this is the retrace period per row
			}
		}
		else{
			val = 0; // this is the retrace period per scan
		}
		buffer_y[(start + i) % DAC_BUFFER_SIZE] = val;
	}
}

void FillPWMBuffer_z(uint32_t start, uint32_t count){
	for (uint32_t i=0; i < count; i++){
		uint8_t val = Convert3BitBufferTo8Bit(z_value_store, z_samp_idx ++ % z_value_3bit_count);
		uint32_t start_idx = start + i*8;
		for (uint32_t j=0; j < 8; j++){
			buffer_z[(start_idx + j) % PWM_BUFFER_SIZE] = (uint32_t)val;
		}
	}
}

uint8_t Convert3BitBufferTo8Bit(uint8_t *data, uint32_t index){
	uint32_t bit_index = index * 3;			// find the bit position of the value
	uint32_t byte_index = bit_index / 8;	// find the index of the byte with the starting bit
	uint32_t offset = bit_index % 8;		// find the extra gubbins beyond the integer byte

	uint32_t word = data[byte_index];		// somewhere in this word is our 3 bit number
	if (offset > 5){						// checks if the 3 bits cross into the next byte
		word |= (uint32_t)data[byte_index + 1] << 8; //append the next byte to the word (left shift by a byte)
	}

	return (word >> offset & 0x07);			// shift right by the number of bits, then AND with 00000111
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line){}
#endif /* USE_FULL_ASSERT */
