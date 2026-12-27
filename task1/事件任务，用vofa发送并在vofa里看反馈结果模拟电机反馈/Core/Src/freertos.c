/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

#include "usart.h"
#include "queue.h"
#include "string.h"
#include "CRC8_CRC16.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

typedef struct Buffer
{
	uint8_t queue_buffer[20];
	uint16_t len;
}BufferInfo_TypeDef;

typedef struct Motor
{
    float speed;
    float position;
    float current;
}MotorInfo_TypeDef;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */

static QueueHandle_t xQueue1;
BufferInfo_TypeDef send_buffer;
BufferInfo_TypeDef receive_buffer;
MotorInfo_TypeDef motor_buffer;
uint16_t err_num;
uint8_t effective_buffer[20];
uint8_t CRC_buffer[18];
uint8_t ring_buffer[128];
uint16_t ring_buffer_wr = 0;
uint16_t ring_buffer_rd = 0;
uint16_t last_wr = 0;
uint16_t last_rd = 0;
uint8_t buffer[20];

uint8_t motor_tx[16];

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
  .name = "defaultTask",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

uint16_t Buffer_Full()
{
	return (((ring_buffer_wr + 1) %128) == ring_buffer_rd);
}

uint16_t Buffer_Empty()
{
	return ring_buffer_rd == ring_buffer_wr;
}

uint8_t Frame_Header()
{

    if(ring_buffer[ring_buffer_rd] == 0xAA && ring_buffer[(ring_buffer_rd + 1) % 128] == 0x55)
        return 1;
    ring_buffer_rd = (ring_buffer_rd + 1) % 128;
    return 0;  
}

uint8_t Frame_Tail()
{
    if(ring_buffer[(ring_buffer_rd + 18) % 128] == 0x0D && ring_buffer[(ring_buffer_rd + 19) % 128] == 0x0A)
       return 1;
    ring_buffer_rd = (ring_buffer_rd + 1) % 128;
    return 0;     
}

uint8_t Frame_Judge()
{
    uint8_t len;
    while(1)
    {
        if(!Buffer_Empty())
        {
            if(Frame_Header())
            {
                if(ring_buffer_wr >= ring_buffer_rd)
                    len = ring_buffer_wr - ring_buffer_rd;
                else
                    len = ring_buffer_wr + 128 - ring_buffer_rd;
                
                if(len < 20)
                    return 2;
                else if(Frame_Tail())
                    return 1;      
            }
        }
        else
            return 0;
    }
}

void Transmit()
{
     HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);  
  motor_tx[12] = 0x00;
  motor_tx[13] = 0x00;
	motor_tx[14] = 0x80;
	motor_tx[15] = 0x7F;
	HAL_UART_Transmit_DMA(&huart3, motor_tx, 16);
	//HAL_UART_Transmit_DMA(&huart3, (uint8_t*)&motor_buffer, sizeof(motor_buffer));
}

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of defaultTask */
  defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
  * @brief  Function implementing the defaultTask thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
  /* USER CODE BEGIN StartDefaultTask */
  /* Infinite loop */
	xQueue1 = xQueueCreate(10, sizeof(BufferInfo_TypeDef));
  uint16_t buffer_wr_index = 0;
  uint16_t buffer_rd_index = 0;
  uint16_t CRC_buffer_index = 0;
  uint8_t get_frame = 0;
  uint8_t transmit_index = 0;
	
  for(;;)
  {
    if(xQueueReceive(xQueue1,&receive_buffer,portMAX_DELAY) != pdPASS)
        continue;
    if(!Buffer_Full())
    {
		last_wr = ring_buffer_wr; 
        while(buffer_wr_index  < receive_buffer.len)
        {
            if(ring_buffer_wr < last_wr)
            {
                buffer_wr_index = ring_buffer_wr + 128 - last_wr;
                ring_buffer[ring_buffer_wr] = receive_buffer.queue_buffer[buffer_wr_index];
            }
            else
            {
                buffer_wr_index = ring_buffer_wr - last_wr;
                ring_buffer[ring_buffer_wr] = receive_buffer.queue_buffer[buffer_wr_index];
            }
            ring_buffer_wr = (ring_buffer_wr + 1) % 128;
            if(Buffer_Full())
                break;
        }
        buffer_wr_index = 0;
    }
    
    if(!Buffer_Empty())
    {
       
			  switch(Frame_Judge())
        {
            case 0:err_num++;break;
            case 1:
            {
                for(buffer_rd_index = 0;buffer_rd_index < 20;buffer_rd_index++)
                {
                    effective_buffer[buffer_rd_index] = ring_buffer[ring_buffer_rd];
                    ring_buffer_rd = (ring_buffer_rd + 1) % 128;
                }
                get_frame = 1;
								break;
            }
            case 2:continue;
        }
    }
   
    if(get_frame)
    {
        get_frame = 0;
		for(CRC_buffer_index = 0;CRC_buffer_index < 18;CRC_buffer_index++)
            CRC_buffer[CRC_buffer_index] = effective_buffer[CRC_buffer_index];
        if(verify_CRC16_check_sum(CRC_buffer, CRC_buffer_index))
        {
						/*
            memcpy(&motor_buffer.speed, &effective_buffer[4], 4);
            memcpy(&motor_buffer.position, &effective_buffer[8], 4);
            memcpy(&motor_buffer.current, &effective_buffer[12], 4);
						*/
						memcpy(&motor_tx[0], &effective_buffer[4], 4);
            memcpy(&motor_tx[4], &effective_buffer[8], 4);
            memcpy(&motor_tx[8], &effective_buffer[12], 4);
            transmit_index = 1;
        }
        else
            err_num++;
    }

    if(transmit_index)
		{
			
			Transmit();
			transmit_index = 0;
		}
  }
  /* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
	if(huart == &huart3)
	{
		int index;
		for(index = 0;index < Size;index++)
			send_buffer.queue_buffer[index] = buffer[index];
		send_buffer.len = Size;
		xQueueSendFromISR(xQueue1,&send_buffer,NULL);
		//HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
		__HAL_DMA_DISABLE_IT(&hdma_usart3_rx, DMA_IT_HT);
		HAL_UARTEx_ReceiveToIdle_DMA(&huart3, buffer, sizeof(buffer));
	}
}

/* USER CODE END Application */

