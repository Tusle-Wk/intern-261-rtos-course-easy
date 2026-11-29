/* Week 4 / Ex2 -- data logger mini project, main implementation.
 * Native FreeRTOS API only.
 */
#include "FreeRTOS.h"
#include "task.h"

#include "main.h"
#include "params.h"
#include "mpu6050.h"
#include "sampler_isr.h"
#include "logger_task.h"
#include "measure_task.h" //lấy MEASURE_NOISE, hàm measure_task, noise_task, measure_pins_init

TaskHandle_t logger_task_handle; //handle để measure_task đọc stack HWM
TaskHandle_t uart_task_handle;
TaskHandle_t noise_task_handle; //ISR cũng dùng handle này để đánh thức noise_task

void app_main(void)
{
    mpu6050_init(); //khởi động MPU6050
    logger_init(); //tạo stream buffer, phải có trước khi các task chạy
    measure_pins_init(); //cấu hình chân đo PB0/PB1 cho logic analyzer trước khi chạy task

    xTaskCreate(sampler_task, "sampler", 128, NULL, 3, &sampler_task_handle); //task lấy mẫu, priority 3, stack 128 words
    xTaskCreate(logger_task,  "proc",    128, NULL, 2, &logger_task_handle); //task xử lý, priority 2
    xTaskCreate(uart_task,    "uart",    128, NULL, 1, &uart_task_handle); //task ghi UART, priority 1
    xTaskCreate(measure_task, "measure", 256, NULL, 1, NULL); //task in CPU% và stack HWM, priority 1, stack 256 words vì dùng snprintf
#if MEASURE_NOISE
    xTaskCreate(noise_task,   "noise",   128, NULL, 4, &noise_task_handle); //task nhiễu, priority 4 cao hơn mọi task khác
#endif

    sampler_isr_init(); //tạo queue, bật DWT và bật timer

    vTaskStartScheduler(); //bắt đầu chạy task

    for (;;) {
    }
}