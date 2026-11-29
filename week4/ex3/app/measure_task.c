/* Week 4 / Ex3 -- CPU%/stack HWM measurement + worst-case load generator.
 * Native FreeRTOS API only.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "main.h"
#include "params.h"
#include "sampler_isr.h"
#include "measure_task.h"

static UART_HandleTypeDef stats_uart; //handle của USART2, chỉ để in thống kê, USART1 vẫn dành cho binary data của logger

//cấu hình USART2, chân PA2 là TX, cùng tốc độ UART_BAUD
static void stats_uart_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE(); //cấp clock cho portA
    __HAL_RCC_USART2_CLK_ENABLE(); //cấp clock USART2

    gpio.Pin = GPIO_PIN_2;
    gpio.Mode = GPIO_MODE_AF_PP; //chân TX của ngoại vi
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &gpio); //áp cấu hình vô

    stats_uart.Instance = USART2;
    stats_uart.Init.BaudRate = UART_BAUD;
    stats_uart.Init.WordLength = UART_WORDLENGTH_8B;
    stats_uart.Init.StopBits = UART_STOPBITS_1;
    stats_uart.Init.Parity = UART_PARITY_NONE;
    stats_uart.Init.Mode = UART_MODE_TX; //chỉ truyền, PA3 (RX) không dùng.
    stats_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    HAL_UART_Init(&stats_uart);
}

//gửi một chuỗi kết thúc bằng '\0' ra USART2
static void stats_puts(const char *s)
{
    HAL_UART_Transmit(&stats_uart, (uint8_t *)s, strlen(s), HAL_MAX_DELAY);
}

void measure_pins_init(void)
{
#if MEASURE_PINS  //tắt công tắc thì hàm rỗng
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOB_CLK_ENABLE();
    gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOB, &gpio);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0 | GPIO_PIN_1, GPIO_PIN_RESET); //mức thấp lúc khởi động
#endif
}

void measure_timer_init(void)
{
    //bật DWT như sampler_isr_init, không reset CYCCNT để không làm lệch timestamp của mẫu
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

//hàm trả giá trị DWT->CYCCNT (số chu kỳ CPU)
uint32_t measure_timer_value(void)
{
    return DWT->CYCCNT; //đếm chu kỳ CPU, 32-bit ở 72 MHz tràn sau khoảng 59,6 s kể từ lúc reset
}

void measure_task(void *argument)
{
    (void)argument;
    static char buf[512]; //chứa bảng %CPU
    static char line[64]; //chứa từng dòng ngắn

    //các task cần đọc stack HWM, NULL nghĩa là chính measure_task
    TaskHandle_t handles[] = {
        sampler_task_handle,
        logger_task_handle,
        uart_task_handle,
        NULL,
#if MEASURE_NOISE
        noise_task_handle,
#endif
    };

    stats_uart_init();

    for (;;) {
        //in thời gian từ lúc chạy (phải dưới khoảng 59000 ms thì CPU% còn đúng) và số mẫu đã bỏ
        snprintf(line, sizeof(line), "\r\nt=%lu ms dropped=%lu\r\n",
                 (unsigned long)xTaskGetTickCount(), (unsigned long)dropped_samples);
        stats_puts(line);//gửi dòng đó

        vTaskGetRunTimeStats(buf); //mỗi task một dòng: tên, thời gian chạy, CPU%
        stats_puts(buf);//gửi bảng đó

        for (size_t i = 0; i < sizeof(handles) / sizeof(handles[0]); i++) {
            //HWM tính bằng word, nhân với word size để ra byte còn trống nhỏ nhất từng đạt
            snprintf(line, sizeof(line), "%-8s HWM %4lu B\r\n", pcTaskGetName(handles[i]),
                     (unsigned long)(uxTaskGetStackHighWaterMark(handles[i]) * sizeof(StackType_t)));
            stats_puts(line);//gửi dòng đó ra
        }

        vTaskDelay(pdMS_TO_TICKS(STATS_WINDOW_MS)); //ngủ 1 giây rồi lại bắt đầu measure_task lại
    }
}

void noise_task(void *argument)
{
    (void)argument;
    //số chu kỳ CPU của một đợt nhiễu
    const uint32_t burst_cycles = NOISE_BURST_US * (configCPU_CLOCK_HZ / 1000000UL); //300 × 72 = 21.600 chu kỳ, tính lúc biên dịch

    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY); //ngủ đến khi ISR TIM3 đánh thức, cùng lúc với sampler_task
        uint32_t t0 = DWT->CYCCNT;
        while ((DWT->CYCCNT - t0) < burst_cycles) { //busy-loop, chiếm CPU đúng NOISE_BURST_US
        }
    }
}