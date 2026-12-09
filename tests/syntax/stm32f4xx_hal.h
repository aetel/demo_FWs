/* Cabecera falsa con los tipos y funciones del HAL de ST que usa hal_stm32.c: solo sirve para cazar erratas de
 * sintaxis y nombres con gcc -fsyntax-only. NO valida el uso real de la API (para eso hay que compilar con el HAL de ST). */
#include <stdint.h>
typedef struct { volatile uint32_t MODER, BSRR, IDR; } GPIO_TypeDef;
typedef struct { volatile uint32_t AHB1ENR, AHB2ENR, CCIPR; } RCC_TypeDef;
extern RCC_TypeDef *RCC_P;
#define RCC RCC_P
#define GPIOA_BASE 0x40020000UL
typedef struct { uint32_t Pin, Mode, Pull, Speed, Alternate; } GPIO_InitTypeDef;
typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;
#define GPIO_MODE_INPUT 0
#define GPIO_MODE_OUTPUT_PP 1
#define GPIO_MODE_OUTPUT_OD 2
#define GPIO_MODE_AF_PP 3
#define GPIO_MODE_AF_OD 4
#define GPIO_MODE_ANALOG 5
#define GPIO_NOPULL 0
#define GPIO_PULLUP 1
#define GPIO_PULLDOWN 2
#define GPIO_SPEED_FREQ_LOW 0
#define GPIO_SPEED_FREQ_HIGH 2
#define GPIO_SPEED_FREQ_VERY_HIGH 3
#define GPIO_AF4_I2C1 4
void HAL_GPIO_Init(GPIO_TypeDef *, GPIO_InitTypeDef *);
void HAL_Init(void);
void HAL_IncTick(void);
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t);
extern uint32_t SystemCoreClock;
void SystemCoreClockUpdate(void);
#define __NOP() ((void)0)
uint32_t HAL_RCC_GetPCLK1Freq(void);
uint32_t HAL_RCC_GetPCLK2Freq(void);
#define I2C_ADDRESSINGMODE_7BIT 0
#define I2C_DUALADDRESS_DISABLE 0
#define I2C_GENERALCALL_DISABLE 0
#define I2C_NOSTRETCH_DISABLE 0
#define I2C_MEMADD_SIZE_8BIT 1
#define I2C_DUTYCYCLE_2 0
#define I2C_OA2_NOMASK 0
#define I2C_ANALOGFILTER_ENABLE 0
#define HAL_I2C_STATE_READY 0x20
typedef struct { uint32_t ClockSpeed, DutyCycle, Timing, OwnAddress1, AddressingMode, DualAddressMode, OwnAddress2, OwnAddress2Masks, GeneralCallMode, NoStretchMode; } I2C_InitTypeDef;
typedef struct { int dummy; } I2C_TypeDef;
typedef struct { I2C_TypeDef *Instance; I2C_InitTypeDef Init; } I2C_HandleTypeDef;
extern I2C_TypeDef I2C1_o, I2C2_o, I2C3_o;
#define I2C1 (&I2C1_o)
#define I2C2 (&I2C2_o)
#define I2C3 (&I2C3_o)
#define __HAL_RCC_I2C1_CLK_ENABLE() ((void)0)
#define __HAL_RCC_I2C2_CLK_ENABLE() ((void)0)
#define __HAL_RCC_I2C3_CLK_ENABLE() ((void)0)
HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *);
HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *);
HAL_StatusTypeDef HAL_I2CEx_ConfigAnalogFilter(I2C_HandleTypeDef *, uint32_t);
HAL_StatusTypeDef HAL_I2CEx_ConfigDigitalFilter(I2C_HandleTypeDef *, uint32_t);
uint32_t HAL_I2C_GetState(I2C_HandleTypeDef *);
HAL_StatusTypeDef HAL_I2C_Master_Transmit(I2C_HandleTypeDef *, uint16_t, uint8_t *, uint16_t, uint32_t);
HAL_StatusTypeDef HAL_I2C_Master_Receive(I2C_HandleTypeDef *, uint16_t, uint8_t *, uint16_t, uint32_t);
HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *, uint16_t, uint16_t, uint16_t, uint8_t *, uint16_t, uint32_t);
HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *, uint16_t, uint16_t, uint16_t, uint8_t *, uint16_t, uint32_t);
#define SPI_MODE_MASTER 0
#define SPI_DIRECTION_2LINES 0
#define SPI_DATASIZE_8BIT 0
#define SPI_POLARITY_LOW 0
#define SPI_POLARITY_HIGH 2
#define SPI_PHASE_1EDGE 0
#define SPI_PHASE_2EDGE 1
#define SPI_NSS_SOFT 0x200
#define SPI_FIRSTBIT_MSB 0
#define SPI_TIMODE_DISABLE 0
#define SPI_CRCCALCULATION_DISABLE 0
typedef struct { uint32_t Mode, Direction, DataSize, CLKPolarity, CLKPhase, NSS, BaudRatePrescaler, FirstBit, TIMode, CRCCalculation, CRCPolynomial, NSSPMode; } SPI_InitTypeDef;
typedef struct { int dummy; } SPI_TypeDef;
typedef struct { SPI_TypeDef *Instance; SPI_InitTypeDef Init; } SPI_HandleTypeDef;
extern SPI_TypeDef S1, S2, S3, S4, S5, S6;
#define SPI1 (&S1)
#define SPI2 (&S2)
#define SPI3 (&S3)
#define SPI4 (&S4)
#define SPI5 (&S5)
#define SPI6 (&S6)
#define __HAL_RCC_SPI1_CLK_ENABLE() ((void)0)
#define __HAL_RCC_SPI2_CLK_ENABLE() ((void)0)
#define __HAL_RCC_SPI3_CLK_ENABLE() ((void)0)
#define __HAL_RCC_SPI4_CLK_ENABLE() ((void)0)
#define __HAL_RCC_SPI5_CLK_ENABLE() ((void)0)
#define __HAL_RCC_SPI6_CLK_ENABLE() ((void)0)
HAL_StatusTypeDef HAL_SPI_Init(SPI_HandleTypeDef *);
HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *, uint8_t *, uint16_t, uint32_t);
HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *, uint8_t *, uint8_t *, uint16_t, uint32_t);
typedef struct { int dummy; } ADC_TypeDef;
extern ADC_TypeDef A1o;
#define ADC1 (&A1o)
typedef struct { uint32_t ClockPrescaler, Resolution, DataAlign, ScanConvMode, EOCSelection, ContinuousConvMode, NbrOfConversion, DiscontinuousConvMode, ExternalTrigConv, ExternalTrigConvEdge, DMAContinuousRequests, LowPowerAutoWait, Overrun, OversamplingMode; } ADC_InitTypeDef;
typedef struct { ADC_TypeDef *Instance; ADC_InitTypeDef Init; } ADC_HandleTypeDef;
typedef struct { uint32_t Channel, Rank, SamplingTime, Offset, SingleDiff, OffsetNumber; } ADC_ChannelConfTypeDef;
#define DISABLE 0
#define ADC_RESOLUTION_12B 0
#define ADC_DATAALIGN_RIGHT 0
#define ADC_SOFTWARE_START 0
#define ADC_EOC_SINGLE_CONV 1
#define ADC_EXTERNALTRIGCONVEDGE_NONE 0
#define ADC_CLOCK_SYNC_PCLK_DIV4 1
#define ADC_CLOCK_ASYNC_DIV1 0
#define ADC_SCAN_DISABLE 0
#define ADC_OVR_DATA_OVERWRITTEN 0
#define ADC_SAMPLETIME_144CYCLES 6
#define ADC_SAMPLETIME_47CYCLES_5 4
#define ADC_REGULAR_RANK_1 1
#define ADC_SINGLE_ENDED 0
#define ADC_OFFSET_NONE 0
#define ADC_CHANNEL_0 0
#define ADC_CHANNEL_1 1
#define ADC_CHANNEL_2 2
#define ADC_CHANNEL_3 3
#define ADC_CHANNEL_4 4
#define ADC_CHANNEL_5 5
#define ADC_CHANNEL_6 6
#define ADC_CHANNEL_7 7
#define ADC_CHANNEL_8 8
#define ADC_CHANNEL_9 9
#define ADC_CHANNEL_10 10
#define ADC_CHANNEL_11 11
#define ADC_CHANNEL_12 12
#define ADC_CHANNEL_13 13
#define ADC_CHANNEL_14 14
#define ADC_CHANNEL_15 15
#define ADC_CHANNEL_16 16
#define __HAL_RCC_ADC1_CLK_ENABLE() ((void)0)
#define __HAL_RCC_ADC_CLK_ENABLE() ((void)0)
#define __HAL_RCC_ADC_CONFIG(x) ((void)0)
#define RCC_ADCCLKSOURCE_SYSCLK 0
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADCEx_Calibration_Start(ADC_HandleTypeDef *, uint32_t);
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *, ADC_ChannelConfTypeDef *);
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *, uint32_t);
uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *);
typedef struct { volatile uint32_t DR, RDR; } USART_TypeDef;
extern USART_TypeDef U1, U2, U3, U4, U5, U6;
#define USART1 (&U1)
#define USART2 (&U2)
#define USART3 (&U3)
#define UART4 (&U4)
#define UART5 (&U5)
#define USART6 (&U6)
typedef struct { uint32_t BaudRate, WordLength, StopBits, Parity, Mode, HwFlowCtl, OverSampling; } UART_InitTypeDef;
typedef struct { USART_TypeDef *Instance; UART_InitTypeDef Init; } UART_HandleTypeDef;
#define UART_WORDLENGTH_8B 0
#define UART_STOPBITS_1 0
#define UART_PARITY_NONE 0
#define UART_MODE_TX_RX 12
#define UART_MODE_TX 8
#define UART_HWCONTROL_NONE 0
#define UART_OVERSAMPLING_16 0
#define UART_FLAG_ORE 8
#define UART_FLAG_RXNE 32
#define __HAL_UART_GET_FLAG(h, f) (((h)->Instance->DR & (f)) == (f))
#define __HAL_UART_CLEAR_OREFLAG(h) ((void)0)
#define __HAL_RCC_USART1_CLK_ENABLE() ((void)0)
#define __HAL_RCC_USART2_CLK_ENABLE() ((void)0)
#define __HAL_RCC_USART3_CLK_ENABLE() ((void)0)
#define __HAL_RCC_UART4_CLK_ENABLE() ((void)0)
#define __HAL_RCC_UART5_CLK_ENABLE() ((void)0)
#define __HAL_RCC_USART6_CLK_ENABLE() ((void)0)
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *);
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *, uint8_t *, uint16_t, uint32_t);
