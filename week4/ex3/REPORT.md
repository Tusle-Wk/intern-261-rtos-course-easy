# Report — Week 4 / Ex3

`student_id`: 2413858    Commit của PREDICTION.md: 2ea1f94

## 1. CPU% / stack HWM từng task
| Task | CPU% | Stack HWM (bytes còn trống) |
|---|---|---|
| sampler ISR / task xử lý | 21% | 284 |
| logger_task | 2% | 296 |
| measure_task | 2% | 424 |
| uart_task | 57% | 264 |
| noise_task | 15% | 388 |
| IDLE | <1% | — |

Ảnh log UART đính kèm.
Số lấy từ lần in `t=31476 ms` (`dropped=1382`) khi chạy tải cao nhất (`noise_task` bật), trước khi bộ đếm DWT 32-bit tràn (~59,6 s). `logger_task` là dòng `proc` trong log. CPU% là số in ra (làm tròn xuống), HWM tính bằng byte.

## 2. Cách tạo tải cao nhất
Mô tả task nhiễu / cơ chế ép worst-case đã dùng.
- `noise_task` priority 4 (cao hơn `sampler_task` 3 và `logger_task` 2), được ISR TIM3 đánh thức bằng `vTaskNotifyGiveFromISR` cùng lúc với `sampler_task` ở mỗi mẫu (500 Hz).
- Mỗi lần chạy busy-loop B = `NOISE_BURST_US` = 300 us (vòng `while` so `DWT->CYCCNT`, 21 600 chu kỳ ở 72 MHz) rồi block ở `ulTaskNotifyTake`: 300 / 2000 = 15% CPU (đo được 15%).
- Đây là worst-case vì nhiễu trùng đúng lúc mỗi mẫu đến và priority cao hơn nên chạy trước: mọi mẫu đều chịu trọn burst, không phụ thuộc pha. Tổng tải đưa CPU lên 100% (IDLE <1%).
- `STATS_WINDOW_MS` = 1000 ms.

## 3. Latency worst-case vs deadline
| | Dự đoán | Đo được | Đạt `ISR_TO_PROC_DEADLINE_US`? |
|---|---|---|---|
| Latency ISR→xử lý (worst-case) | 719 us (+44% so với deadline) | 770,75 us (+54% so với deadline) | Không đạt: 770,75 us > 500 us |

Ảnh logic analyzer đính kèm.
Cạnh đo: cạnh lên PB0 (ISR TIM3 bắt đầu) → cạnh lên PB1 (`logger_task` bắt đầu xử lý, ngay sau `xQueueReceive`); cả hai xuống khi xử lý xong nên độ rộng xung PB0 = ISR→xử lý xong.
Điều kiện đo: `noise_task` bật, IDLE <1%. Max lấy trên 31 xung liên tiếp (file `.sr`, 8 MHz): 770,625 đến 770,75 us; ISR→xử lý xong 787,25 us (cũng vượt 500 us).

## 4. Phân tích (nếu không đạt)
Nguyên nhân cụ thể + đề xuất sửa (không bắt buộc phải sửa, chỉ cần phân
tích đúng).
- Kết luận: không đạt. Ngay đến lúc `logger_task` bắt đầu xử lý đã mất 770,75 us, vượt deadline 270,75 us (+54%).
- Nguyên nhân: `noise_task` priority 4 cao hơn `sampler_task` priority 3 và được đánh thức cùng lúc ISR, nên chiếm CPU 318,4 us/mẫu (theo run-time stats) trước khi `sampler_task` bắt đầu đọc I2C. Latency = 447,0 us (lúc rảnh, cùng cách đo, 62 xung) + 323,75 us do nhiễu = 770,75 us. Lúc rảnh chỉ dư khoảng 53 us so với deadline nên nhiễu dài hơn khoảng 53 us là vượt.
- Liên quan: CPU bão hòa, IDLE <1% từ giây thứ 2, `uart_task` chiếm 57% (spin trong `HAL_UART_Transmit`); `dropped` tăng đều khoảng 46,6 mẫu/s (khoảng 9,3% của 500 mẫu/s), còn lúc rảnh `dropped` = 0 và IDLE 10%. Nhiều khả năng `uart_task` priority 1 không xả kịp stream buffer (suy luận; một biến `dropped_samples` không tách được queue và stream buffer).
- Đề xuất (chưa thử, không sửa code): nâng `sampler_task` lên priority cao hơn `noise_task`, hoặc giới hạn mọi task priority cao hơn `sampler_task` chạy dưới khoảng 53 us mỗi mẫu; đổi `HAL_UART_Transmit` polling sang DMA/ngắt để `uart_task` không chiếm 57% CPU.

## 5. Lệch so với dự đoán
Mỗi mục lệch + nguyên nhân.
- Latency lúc rảnh: dự đoán 419 us, đo 447,0 us (+28,0 us, +6,7%). Ex1 chỉ tính 390 us thời gian bit I2C; `HAL_I2C_Mem_Read` ở `-O0` thêm overhead (`sampler_task` tốn 428,9 us CPU/mẫu theo run-time stats).
- Latency worst-case: dự đoán 719 us, đo 770,75 us (+51,75 us, +7,2%). Gồm +28,0 us ở mục trên và +23,75 us vì nhiễu thực tế chiếm 318,4 us CPU/mẫu thay vì 300 us (ngắt TIM3, SysTick và chuyển task chen vào lúc busy-loop; suy luận). Kết luận không đạt đúng như dự đoán, và +54% so với deadline nằm trong khoảng dự đoán +40% đến +55%.
- CPU `logger_task`: dự đoán 1,0% (tối đa 1,7%), đo 2% (2,59% theo số chu kỳ, khoảng 51,8 us/mẫu). Dự đoán chỉ tính 20 us xử lý + 14,5 us đánh thức; xung PB1 đo được khoảng 16,6 us nên phần xử lý đúng dự đoán, phần còn lại nằm ngoài xung (`xQueueReceive`, chuyển task, `xStreamBufferSend` ở `-O0`; suy luận).
- Stack HWM (B còn trống), dự đoán → đo: `sampler_task` 180 → 284, `logger_task` 340 → 296, `uart_task` 300 → 264, `measure_task` 220 → 424, `noise_task` 430 → 388. Task margin thấp nhất dự đoán là `sampler_task`, thực tế là `uart_task` (264 B), `sampler_task` ngay sau (284 B). Nguyên nhân (suy luận): `HAL_UART_Transmit` và vòng gom 1024 B ở `uart_task` dùng nhiều stack hơn ước lượng; I2C của `sampler_task` và `sprintf` của `measure_task` dùng ít hơn (ước lượng dựa trên số `printf` 178 words ở week1/ex4).
- Ngoài dự đoán: `dropped` = 1382 tại `t=31476 ms`, do CPU bão hòa (xem mục 4), PREDICTION không dự đoán mục này.