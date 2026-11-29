#ifndef MEASURE_TASK_H
#define MEASURE_TASK_H

#include <stdint.h>

#include "FreeRTOS.h"
#include "task.h"
#include "main.h"

/* Công tắc đo, đặt 0 để tắt. MEASURE_PINS: bật chân PB0/PB1 cho logic
  analyzer. MEASURE_NOISE: tạo và chạy noise_task (tải cao nhất). Đo latency
  lúc rảnh: MEASURE_PINS 1, MEASURE_NOISE 0. */
#ifndef MEASURE_PINS
#define MEASURE_PINS    1
#endif
#ifndef MEASURE_NOISE
#define MEASURE_NOISE   0       //bật/tắt task nhiễu
#endif
#ifndef NOISE_BURST_US
#define NOISE_BURST_US  300     // thời gian busy-loop mỗi lần ISR đánh thức noise_task
#endif
#ifndef STATS_WINDOW_MS
#define STATS_WINDOW_MS 1000    // chu kỳ in thống kê
#endif

// Chân đo cho logic analyzer: PB0 lên lúc ISR nổ, PB1 lên lúc logger_task
// bắt đầu xử lý mẫu, cả hai xuống khi xử lý xong.
#if MEASURE_PINS
#define MEASURE_PIN_ISR()    (GPIOB->BSRR = GPIO_PIN_0)
#define MEASURE_PIN_PROC()   (GPIOB->BSRR = GPIO_PIN_1)
#define MEASURE_PIN_CLEAR()  (GPIOB->BSRR = (GPIO_PIN_0 | GPIO_PIN_1) << 16) //hai chân PB0 và PB1 reset về 0 cùng lúc
#else
#define MEASURE_PIN_ISR()
#define MEASURE_PIN_PROC()
#define MEASURE_PIN_CLEAR()
#endif

// Handle các task tạo trong app_main.c (sampler_task_handle nằm ở sampler_isr.h), dùng để đọc stack HWM và để ISR đánh thức noise_task.
extern TaskHandle_t logger_task_handle;
extern TaskHandle_t uart_task_handle;
extern TaskHandle_t noise_task_handle;

// Số mẫu bị bỏ (queue đầy hoặc stream buffer đầy), định nghĩa trong logger_task.c
extern volatile uint32_t dropped_samples;

// Cấu hình PB0/PB1 làm ngõ ra cho logic analyzer, gọi trước khi chạy scheduler
void measure_pins_init(void);

/* Same DWT CYCCNT time base pattern as week3/ex4 runtime_stats.c -- reuse
 * it, do not invent a second mechanism. */
void measure_timer_init(void);
uint32_t measure_timer_value(void);

/* in vTaskGetRunTimeStats() (CPU%) and uxTaskGetStackHighWaterMark()
 * for every task to UART every STATS_WINDOW_MS. */
void measure_task(void *argument);

/* Busy-loop "noise" task at a priority ABOVE logger_task, used only to
 * force the worst-case load described in README step 2. Not part of the
 * deliverable logger -- gate it so it is easy to disable for the normal
 * (non-worst-case) run. */
void noise_task(void *argument);

#endif /* MEASURE_TASK_H */