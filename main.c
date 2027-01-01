
#include "main.h"
#include <string.h>

/* UART Handle */
UART_HandleTypeDef huart1;

/* Private Variables */
uint8_t rxData;
char rxBuffer[20];
volatile uint8_t rxIndex = 0;
volatile uint8_t commandReady = 0;

uint8_t lockState = 0;
GPIO_PinState previousDoorState;

/* Function Prototypes */
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART1_UART_Init(void);

void SendDoorStatus(const char *status);
void ProcessCommand(void);

/* Main Program */
int main(void)
{
    HAL_Init();

    SystemClock_Config();

    MX_GPIO_Init();
    MX_USART1_UART_Init();

    /* Initial state: UNLOCK */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);

    lockState = 0;

    /* Start UART Receive Interrupt */
    HAL_UART_Receive_IT(&huart1, &rxData, 1);

    /* Read initial door state */
    previousDoorState = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0);

    if (previousDoorState == GPIO_PIN_RESET)
    {
        SendDoorStatus("DOOR CLOSED");
    }
    else
    {
        SendDoorStatus("DOOR OPEN");
    }

    while (1)
    {
        /* Process LOCK / UNLOCK command */
        if (commandReady == 1)
        {
            ProcessCommand();
        }

        /* Read Reed Switch */
        GPIO_PinState currentDoorState;

        currentDoorState = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0);

        if (currentDoorState != previousDoorState)
        {
            HAL_Delay(50);

            currentDoorState = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0);

            if (currentDoorState != previousDoorState)
            {
                previousDoorState = currentDoorState;

                if (currentDoorState == GPIO_PIN_RESET)
                {
                    SendDoorStatus("DOOR CLOSED");
                }
                else
                {
                    SendDoorStatus("DOOR OPEN");
                }
            }
        }
    }
}

/* Process Received Command */
void ProcessCommand(void)
{
    char command[20];

    __disable_irq();

    strcpy(command, rxBuffer);
    rxBuffer[0] = '\0';
    rxIndex = 0;
    commandReady = 0;

    __enable_irq();

    if (strcmp(command, "LOCK") == 0)
    {
        lockState = 1;

        /* LOW = Relay ON */
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET);

        /* LED ON */
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);
    }
    else if (strcmp(command, "UNLOCK") == 0)
    {
        lockState = 0;

        /* HIGH = Relay OFF */
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);

        /* LED OFF */
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    }
}

/* UART Receive Callback */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        char incomingChar = (char)rxData;

        if (incomingChar == '\n')
        {
            rxBuffer[rxIndex] = '\0';
            commandReady = 1;
        }
        else if (incomingChar != '\r')
        {
            if (rxIndex < sizeof(rxBuffer) - 1)
            {
                rxBuffer[rxIndex++] = incomingChar;
            }
            else
            {
                rxIndex = 0;
            }
        }

        HAL_UART_Receive_IT(&huart1, &rxData, 1);
    }
}

/* Send Door Status to ESP8266 */
void SendDoorStatus(const char *status)
{
    HAL_UART_Transmit(
        &huart1,
        (uint8_t *)status,
        strlen(status),
        100
    );

    HAL_UART_Transmit(
        &huart1,
        (uint8_t *)"\n",
        1,
        100
    );
}

/* System Clock Configuration */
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
    RCC_OscInitStruct.PLL.PLLM = 16;
    RCC_OscInitStruct.PLL.PLLN = 336;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
    RCC_OscInitStruct.PLL.PLLQ = 2;
    RCC_OscInitStruct.PLL.PLLR = 2;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK |
                                  RCC_CLOCKTYPE_SYSCLK |
                                  RCC_CLOCKTYPE_PCLK1 |
                                  RCC_CLOCKTYPE_PCLK2;

    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
    {
        Error_Handler();
    }
}

/* USART1 Initialization */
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

    if (HAL_UART_Init(&huart1) != HAL_OK)
    {
        Error_Handler();
    }
}

/* GPIO Initialization */
static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* Initial Output States */
    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET);

    /* PA5 - LED */
    GPIO_InitStruct.Pin = GPIO_PIN_5;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    /* PB1 - Relay */
    GPIO_InitStruct.Pin = GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* PB0 - Reed Switch */
    GPIO_InitStruct.Pin = GPIO_PIN_0;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

/* Error Handler */
void Error_Handler(void)
{
    __disable_irq();

    while (1)
    {
    }
}
