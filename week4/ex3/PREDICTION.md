# Dự đoán — Week 4 / Ex3

> **Commit TRƯỚC khi đo tải cao nhất.**

`student_id`: 2413858

1. Dự đoán CPU% của `logger_task` khi hệ thống ở tải cao nhất — ước lượng
   dựa trên `SAMPLE_RATE_HZ` và thời gian xử lý 1 mẫu bạn đã ước lượng ở
   `week4/ex1`.

   **Trả lời:** Dự đoán **khoảng 1,0%** (không quá 1,7%). `logger_task` chạy đúng 1 lần cho mỗi mẫu, nên CPU% = `SAMPLE_RATE_HZ` × thời gian xử lý 1 mẫu.
   Số liệu từ `week4/ex1/REPORT.md` mục 2: lọc 6 trục + ghi stream buffer ≈ 20 us (khoảng 1440 chu kỳ ở 72 MHz, build `-O0`); từ `sampler_task` thức dậy `logger_task` qua queue ≈ 14,5 us (cận trên).
   - Chỉ tính xử lý: 500 × 20 us = 10 000 us mỗi giây = **1,0%**.
   - Tính thêm chi phí thức dậy: 500 × (20 + 14,5) us = 17 250 us mỗi giây = **1,7%** (cận trên).
   Giả định tải cao nhất: `noise_task` priority 4 (cao hơn `sampler_task` 3 và `logger_task` 2), được ISR TIM3 đánh thức cùng lúc với `sampler_task`, mỗi lần busy-loop B = 300 us rồi block chờ lần ISR sau (chiếm 300 / 2000 = 15% CPU). Vì tốc độ mẫu cố định 500 Hz, nhiễu chỉ làm `logger_task` chạy trễ chứ không làm nó chạy thêm, nên CPU% của `logger_task` dự đoán **không tăng** so với lúc rảnh.
   `vTaskGetRunTimeStats` in số nguyên làm tròn xuống (dưới 1% hiện `<1%`), nên giá trị in ra có thể là `1%` hoặc `<1%`.

2. Dự đoán stack HWM (bytes còn trống) của từng task — task nào bạn nghĩ
   sẽ có margin thấp nhất? Vì sao?

   **Trả lời:** Stack cấp ở ex1 là 128 words = 512 B cho mỗi task; riêng `measure_task` dự định cấp 256 words = 1024 B vì dùng `sprintf`.

   | Task | Stack cấp (B) | HWM dự đoán (B còn trống) |
   |---|---|---|
   | `sampler_task` | 512 | khoảng 180 |
   | `logger_task` | 512 | khoảng 340 |
   | `uart_task` | 512 | khoảng 300 |
   | `measure_task` | 1024 | khoảng 220 |
   | `noise_task` | 512 | khoảng 430 |

   Dự đoán **`sampler_task` có margin thấp nhất**: nó gọi chuỗi HAL I2C (`HAL_I2C_Mem_Read` và các hàm chờ cờ bên trong, build `-O0` nên frame lớn) cộng `buf[14]` và `sensor_sample_t` (16 B) trên stack. `measure_task` đứng ngay sau: `printf`/`sprintf` dùng khoảng 178 words (khoảng 712 B) theo `week1/ex4`, cộng khung của `vTaskGetRunTimeStats`, nên dù có 1024 B vẫn chỉ còn khoảng 220 B.
   `logger_task` chỉ gọi `xQueueReceive` và `xStreamBufferSend` nên nông hơn; `noise_task` chỉ có vòng lặp đọc DWT nên gần như không dùng stack.
   ISR chạy trên ngăn xếp chính (MSP), không dùng stack của task nào, nên tải nhiễu không làm giảm HWM của các task.

3. Dự đoán latency ISR→xử lý ở worst-case có còn nằm trong
   `ISR_TO_PROC_DEADLINE_US` không khi có task nhiễu priority cao hơn
   chạy cùng? Nếu không đạt, bạn dự đoán lệch bao nhiêu %?

   **Trả lời:** Dự đoán **không đạt**: latency worst-case khoảng **719 us** so với `ISR_TO_PROC_DEADLINE_US` = 500 us, **lệch khoảng +44%** (+219 us; dự kiến trong khoảng +40% đến +55%).
   Latency lúc rảnh, tính từ cạnh ISR đến cạnh `logger_task` bắt đầu xử lý, theo `week4/ex1/REPORT.md` mục 2: 14,5 us (ISR → `sampler_task`) + 390 us (đọc I2C 14 byte ở 400 kHz) + 14,5 us (`sampler_task` → `logger_task`) = **419 us**, dư 81 us so với deadline.
   Với tải cao nhất: `noise_task` priority 4 được đánh thức cùng lúc ISR nổ, cao hơn `sampler_task` nên chạy trước và giữ CPU B = 300 us; chỉ sau đó `sampler_task` mới bắt đầu đọc I2C. Mọi mẫu đều chịu trọn B, nên latency worst-case = 419 + 300 = **719 us**. Đây là worst-case thật vì nhiễu luôn trùng đúng lúc mẫu đến, không phụ thuộc may rủi về pha.
   Biên lúc rảnh chỉ 81 us: nhiễu chen dài hơn khoảng 81 us là vượt deadline. Số 390 us chỉ tính thời gian bit I2C, nếu `HAL` thêm overhead thì latency thực lớn hơn, nhưng kết luận "không đạt" không đổi.