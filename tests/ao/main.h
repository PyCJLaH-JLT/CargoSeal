#ifndef CS_FAKE_MAIN_H
#define CS_FAKE_MAIN_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef enum { HAL_OK, HAL_ERROR, HAL_BUSY, HAL_TIMEOUT } HAL_StatusTypeDef;
typedef struct { unsigned unused; } I2C_HandleTypeDef;
typedef struct { unsigned unused; uint32_t ErrorCode; } UART_HandleTypeDef;
#define HAL_UART_ERROR_ORE 8U
#define HAL_UART_ERROR_FE 4U
typedef struct { uint32_t ClockPrescaler,Resolution,DataAlign,ScanConvMode,EOCSelection,NbrOfConversion,
ExternalTrigConv,ExternalTrigConvEdge,Overrun,SamplingTimeCommon1,SamplingTimeCommon2,TriggerFrequencyMode,ContinuousConvMode; } ADC_InitTypeDef;
typedef struct { uint32_t ISR,DR; } FakeADC;
extern FakeADC fake_adc;
typedef struct { FakeADC *Instance;ADC_InitTypeDef Init; } ADC_HandleTypeDef;
typedef struct { uint32_t Pin,Mode,Pull; } GPIO_InitTypeDef;
typedef struct { uint32_t Channel,Rank,SamplingTime; } ADC_ChannelConfTypeDef;
typedef enum { GPIO_PIN_RESET, GPIO_PIN_SET } GPIO_PinState;
#define GPIOA ((void *)1)
#define ADC1 (&fake_adc)
#define Led_GPIO_Port GPIOA
#define Led_Pin GPIO_PIN_5
#define GPIO_PIN_0 1
#define GPIO_PIN_1 2
#define GPIO_PIN_4 16
#define GPIO_PIN_5 32
#define GPIO_MODE_ANALOG 0
#define GPIO_MODE_INPUT 1
#define GPIO_MODE_OUTPUT_PP 2
#define GPIO_NOPULL 0
#define GPIO_PULLDOWN 1
#define USART2_IRQn 1
#define ADC_CLOCK_SYNC_PCLK_DIV4 4
#define ADC_RESOLUTION_12B 12
#define ADC_DATAALIGN_RIGHT 0
#define ADC_SCAN_DISABLE 0
#define ADC_EOC_SINGLE_CONV 0
#define ADC_SOFTWARE_START 0
#define ADC_EXTERNALTRIGCONVEDGE_NONE 0
#define ADC_OVR_DATA_PRESERVED 0
#define ADC_SAMPLETIME_160CYCLES_5 160
#define ADC_TRIGGER_FREQ_LOW 0
#define ADC_CHANNEL_0 0
#define ADC_REGULAR_RANK_1 1
#define ADC_SAMPLINGTIME_COMMON_1 1
#define I2C_MEMADD_SIZE_8BIT 1
#define HAL_I2C_ERROR_AF 1
#define __HAL_RCC_ADC_CLK_ENABLE() ((void)0)
#define __HAL_UART_CLEAR_OREFLAG(x) ((void)(x))
uint32_t HAL_GetTick(void);
uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *);
HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *,uint16_t,uint16_t,uint16_t,uint8_t *,uint16_t,uint32_t);
HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *,uint16_t,uint16_t,uint16_t,uint8_t *,uint16_t,uint32_t);
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *,uint8_t *,uint16_t);
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *,uint8_t *,uint16_t);
void HAL_GPIO_Init(void *,GPIO_InitTypeDef *);
void HAL_GPIO_WritePin(void *,uint16_t,GPIO_PinState);
GPIO_PinState HAL_GPIO_ReadPin(void *,uint16_t);
void HAL_NVIC_SetPriority(unsigned,unsigned,unsigned);
void HAL_NVIC_EnableIRQ(unsigned);
HAL_StatusTypeDef HAL_ADC_Init(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_ConfigChannel(ADC_HandleTypeDef *,ADC_ChannelConfTypeDef *);
HAL_StatusTypeDef HAL_ADCEx_Calibration_Start(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_Start(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_PollForConversion(ADC_HandleTypeDef *,uint32_t);
uint32_t HAL_ADC_GetValue(ADC_HandleTypeDef *);
HAL_StatusTypeDef HAL_ADC_Stop(ADC_HandleTypeDef *);

#define ENABLE 1
#define ADC_ISR_EOC 4
#define ADC_OVR_DATA_OVERWRITTEN 1
#define I2C1_IRQn 2
typedef struct {unsigned CR1,CR2,ISR,ICR,TXDR,RXDR;} FakeBus;
typedef struct {unsigned SR,CR;} FakeFlash;
extern FakeBus bus;
extern FakeFlash flash;
#define I2C1 (&bus)
#define FLASH (&flash)
#define I2C_CR1_TXIE 2
#define I2C_CR1_RXIE 4
#define I2C_CR1_STOPIE 8
#define I2C_CR1_NACKIE 16
#define I2C_CR1_ERRIE 32
#define I2C_CR1_PE 1
#define I2C_CR2_NBYTES_Pos 16
#define I2C_CR2_AUTOEND (1U<<25)
#define I2C_CR2_START (1U<<13)
#define I2C_CR2_RD_WRN (1U<<10)
#define I2C_ISR_STOPF 32
#define I2C_ISR_NACKF 16
#define I2C_ISR_TXIS 2
#define I2C_ISR_RXNE 4
#define I2C_ISR_BERR 256
#define I2C_ISR_ARLO 512
#define I2C_ISR_OVR 1024
#define I2C_ICR_STOPCF 32
#define I2C_ICR_NACKCF 16
#define I2C_ICR_BERRCF 256
#define I2C_ICR_ARLOCF 512
#define I2C_ICR_OVRCF 1024
#define FLASH_SR_BSY1 65536U
#define FLASH_SR_CFGBSY 262144U
#define FLASH_FLAG_ALL_ERRORS 0xfffe
#define FLASH_FLAG_EOP 1
#define FLASH_CR_PNB 120
#define FLASH_CR_PNB_Pos 3
#define FLASH_CR_STRT 65536
#define FLASH_CR_PG 1
#define FLASH_CR_PER 2
#define MODIFY_REG(reg,clear,set) ((reg)=((reg)&~(clear))|(set))
#define SET_BIT(reg,bit) ((reg)|=(bit))
#define CLEAR_BIT(reg,bit) ((reg)&=~(bit))
#define __ISB() ((void)0)
void NVIC_DisableIRQ(unsigned);
void NVIC_EnableIRQ(unsigned);
void NVIC_ClearPendingIRQ(unsigned);
HAL_StatusTypeDef HAL_FLASH_Unlock(void);
HAL_StatusTypeDef HAL_FLASH_Lock(void);
#endif

