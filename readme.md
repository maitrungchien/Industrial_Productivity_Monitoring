# STM32 Production Monitoring System (LED Matrix/7-Segment)

Hệ thống bảng LED giám sát năng suất sản xuất thời gian thực (Production Monitoring System) sử dụng vi điều khiển STM32. Hệ thống hiển thị Mục tiêu ngày (Target Day), Mục tiêu giờ (Target Hour), và Sản lượng thực tế (Actual Production). Hỗ trợ giao tiếp Modbus RTU RS485, điều khiển qua Remote RF và tự động tính toán theo ca làm việc.

## Tính năng nổi bật

### 1. Hiển thị & Giao diện
* **LED Driver:** Điều khiển LED 7 thanh (hoặc LED ma trận) sử dụng IC ghi dịch (CD4094/74HC595).
* **Công nghệ hiển thị:**
    * Sử dụng **DMA (Direct Memory Access)** để quét LED, giải phóng CPU.
    * Cơ chế **"Data-Driven UI"**: Cấu hình hiển thị qua bảng tra cứu (Lookup Table), dễ dàng mở rộng.
    * Chống nháy (Anti-flicker) bằng kỹ thuật ghi đè bộ đệm (No-clear update).
* **Chế độ hiển thị:**
    * Chế độ Sản xuất (Target Day - Target Hour - Actual).
    * Chế độ Đồng hồ (Ngày - Tháng - Năm - Giờ).
    * Chế độ xem Ca làm việc (Giờ bắt đầu - Giờ kết thúc).

### 2. Logic Sản xuất thông minh
* **Quản lý 3 Ca:** Cấu hình giờ Bắt đầu/Kết thúc cho 3 ca làm việc độc lập.
* **Target Lũy kế:** Tự động tính toán mục tiêu theo thời gian thực dựa trên tổng thời gian ca và mục tiêu ngày.
* **Auto Reset:** Tự động reset sản lượng về 0 khi sang ngày mới (bắt đầu ca 1).
* **Cảnh báo:** Còi báo động (Buzzer) nếu Sản lượng thực tế thấp hơn Mục tiêu giờ.

### 3. Giao tiếp & Điều khiển
* **Modbus RTU (RS485):**
    * Hoạt động ở chế độ Slave.
    * Sử dụng **DMA + IDLE Interrupt** để nhận dữ liệu tốc độ cao và ổn định.
    * Cơ chế chống nhiễu và xử lý ngắt đuôi (Tail-cut) để tránh lỗi Timeout.
* **Remote RF 433MHz:** Điều khiển cài đặt từ xa (Lưu, Chỉnh số, Chuyển chế độ).
* **Lưu trữ:** Dữ liệu cài đặt và sản lượng được lưu vào NVRAM của RTC DS1307 (không mất khi mất điện).

## Phần cứng (Hardware)

* **MCU:** STM32F103C8T6 (Blue Pill) hoặc tương đương.
* **RTC:** DS1307 (Giao tiếp I2C mềm/cứng).
* **LED Driver:** 74HC595 hoặc CD4094 (Kết nối nối tiếp).
* **RS485 Transceiver:** MAX485 hoặc SP3485.
* **Input:** Nút bấm vật lý (Tăng sản lượng) & Module thu RF 433MHz.
* **Output:** Còi Buzzer (Active Buzzer).

## Sơ đồ kết nối (Pinout)

*Lưu ý: Kiểm tra file `BoardConfig.h` để biết chính xác chân GPIO.*

| Chức năng | Chân STM32 (Ví dụ) | Ghi chú |
| :--- | :--- | :--- |
| **LED Clock** | PBx | Xung nhịp dịch bit |
| **LED Data** | PBy | Dữ liệu dịch |
| **LED Strobe** | PBz | Chốt dữ liệu (LATCH) |
| **RS485 TX** | PB10 | UART3 TX (DMA1_CH2) |
| **RS485 RX** | PB11 | UART3 RX (DMA1_CH3) |
| **RS485 DE** | PAx | Chân điều khiển chiều |
| **I2C SCL** | PB6 | RTC Clock |
| **I2C SDA** | PB7 | RTC Data |
| **RF Input** | PAy | Nhận tín hiệu Remote |
| **Button** | PAz | Nút bấm tăng sản lượng |

##  Bản đồ thanh ghi Modbus (Modbus Map)

* **Baudrate:** 9600 / 115200 (Tùy chỉnh trong code)
* **Slave ID:** 1 (Mặc định)

| Address | Tên thanh ghi | R/W | Mô tả |
| :--- | :--- | :--- | :--- |
| **1 - 6** | RTC Time | R/W | Năm, Tháng, Ngày, Giờ, Phút, Giây |
| **7** | Target Day | R/W | Mục tiêu sản lượng cả ngày |
| **8** | Target Hour | R | Mục tiêu tính đến giờ hiện tại (Lũy kế) |
| **9** | Actual Prod | R/W | Sản lượng thực tế |
| **10 - 11** | Shift 1 | R/W | Giờ Bắt đầu - Kết thúc Ca 1 |
| **12 - 13** | Shift 2 | R/W | Giờ Bắt đầu - Kết thúc Ca 2 |
| **14 - 15** | Shift 3 | R/W | Giờ Bắt đầu - Kết thúc Ca 3 |
| **16** | Command | W | Gửi lệnh điều khiển (Giả lập nút bấm) |
| **17** | State View | R/W | Trạng thái hiển thị hiện tại |

##  Hướng dẫn sử dụng Remote

* **Phím TIME:** Chuyển sang xem Đồng hồ.
* **Phím TARGET:** Vào cài đặt Mục tiêu ngày.
* **Phím SHIFT 1/2/3:** Xem hoặc Cài đặt thời gian các Ca.
* **Phím TEST:** Chạy chế độ Test LED (tự động thoát sau khi chạy xong).
* **Phím LEFT/RIGHT:** Di chuyển con trỏ khi cài đặt.
* **Phím SAVE/CONFIRM:** Lưu cài đặt và thoát.
* **Phím EXIT:** Thoát không lưu.

##  Môi trường phát triển & Build

* **IDE:** IAR Embedded Workbench for ARM (EWARM).
* **Language:** C++ (Embedded C++).
* **Thư viện:** CMSIS (Register Direct Access & Standard Peripheral Library mix).

### Cách biên dịch:
1.  Mở Project bằng IAR.
2.  Đảm bảo chọn đúng dòng chip (STM32F103xx).
3.  Nhấn **F7** (Make) để biên dịch.
4.  Nạp code qua ST-Link V2.

## Khắc phục sự cố thường gặp

1.  **LED bị bóng ma/nháy:**
    * Kiểm tra cấu hình `INVERT_STROBE` trong `LedBoard.cpp`.
    * Đảm bảo nguồn cấp cho LED đủ công suất.
2.  **Modbus Timeout:**
    * Code đã tích hợp cơ chế chờ cờ TC (Transmission Complete).
    * Kiểm tra dây A/B có bị đảo ngược không.
    * Kiểm tra Termination Resistor (Trở đầu cuối 120 Ohm) nếu dây dài.
