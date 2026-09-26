# ESP32-EnvData-Acquisition: Trạm Quan Trắc Môi Trường Bare-Metal

Dự án này là một hệ thống thu thập dữ liệu môi trường dựa trên vi điều khiển ESP32, được phát triển theo hướng tiếp cận "bare-metal" (giao tiếp trực tiếp với các thanh ghi phần cứng).

Thay vì phụ thuộc vào các thư viện Arduino tiêu chuẩn, hệ thống này tự xây dựng giao thức I2C bằng phần mềm (bit-banging) và can thiệp trực tiếp vào bộ nhớ phần cứng để điều khiển UART và GPIO, mang lại hiệu suất tối ưu và khả năng kiểm soát toàn diện.

## 🚀 Tính Năng Nổi Bật

* **Kiểm Soát Bare-Metal:** Cấu hình trực tiếp các thanh ghi `DR_REG_GPIO_BASE` và `UART0_BASE` để điều khiển I/O và truyền thông nối tiếp mà không cần HAL cồng kềnh.
* **Giao Thức I2C Tự Xây Dựng (Bit-Banging):** Giao tiếp với toàn bộ cảm biến thông qua các hàm tạo xung nhịp thủ công (`sda_low`, `scl_high`, v.v.) trên hai chân GPIO tiêu chuẩn.
* **Theo Dõi Thời Gian Thực:**
  * **Nhiệt độ:** Đọc từ cảm biến áp suất/nhiệt độ BMP180.
  * **Độ sáng (Lux):** Đọc từ cảm biến ánh sáng quang phổ BH1750.
  * **Thời gian:** Đồng bộ với mô-đun RTC (tự động lấy thời gian hệ thống lúc biên dịch thông qua macro `__TIME__`).
* **Hiển Thị Tối Ưu:** Xuất dữ liệu trực tiếp lên màn hình OLED SSD1306 (sử dụng ma trận font 5x7 custom được nhúng sẵn trong RAM để tiết kiệm bộ nhớ).
* **Hệ Thống Cảnh Báo Thông Minh:** Tự động phát hiện nhiệt độ môi trường bất thường. Nếu nhiệt độ >= 34.0°C, hệ thống sẽ kích hoạt LED cảnh báo trên bo mạch, hiển thị "!HOT!" trên OLED và gửi tín hiệu cảnh báo qua cổng Serial.
* **Watchdog Timer:** Tích hợp `vTaskDelay(1)` để nuôi Watchdog của FreeRTOS, đảm bảo hệ thống không bị treo trong quá trình loop dài hạn.

## 🛠 Sơ Đồ Chân (Pinout)

| Linh Kiện / Ngoại Vi | Chân ESP32 | Ghi Chú |
| :--- | :--- | :--- |
| **I2C SDA** | GPIO 21 | Sử dụng cho màn hình OLED và toàn bộ cảm biến. |
| **I2C SCL** | GPIO 22 | Xung nhịp cho giao tiếp I2C. |
| **Báo động LED** | GPIO 2 | Kích hoạt khi nhiệt độ >= 34.0°C. |
| **UART0 TX/RX** | Mặc định (USB) | Giao tiếp Serial ở baudrate 9600 để debug. |

*Lưu ý: Các thiết bị I2C dùng chung một bus I2C (SDA 21, SCL 22) nhưng được phân biệt bằng các địa chỉ riêng biệt: BMP180 (`0x77`), OLED (`0x3C`), BH1750 (`0x23`), RTC (`0x68`).*

## 🧠 Kiến Trúc Phần Mềm

1. **Khởi tạo hệ thống (`app_main`):**
   * Định tuyến bộ chia xung nhịp cho UART0 (`UART_CLKDIV_REG = 8333` để đạt 9600 baud).
   * Cấp phát các bit thanh ghi để biến các chân SDA, SCL và LED thành Output/Input.
   * Cập nhật thời gian RTC từ lúc code được biên dịch (`__TIME__`).
2. **Vòng lặp chính (Super Loop):**
   * Liên tục truy vấn thời gian từ RTC.
   * Mỗi khi kim giây thay đổi (1 Hz), hệ thống sẽ đọc giá trị thô từ BMP180 và BH1750.
   * Xử lý thuật toán nội suy nhiệt độ của BMP180 (dựa trên các hằng số hiệu chuẩn AC5, AC6, MC, MD).
   * Cập nhật dữ liệu lên màn hình OLED và đẩy chuỗi log qua UART0 lên Terminal của máy tính.

## 💻 Hướng Dẫn Sử Dụng

1. Kết nối các mô-đun (RTC, BMP180, BH1750, OLED) vào chung bus I2C của ESP32 theo bảng Pinout.
2. Biên dịch và nạp mã nguồn vào ESP32 (do dự án sử dụng `app_main()` và `vTaskDelay`, hệ thống được thiết kế để chạy trên framework ESP-IDF).
3. Mở Serial Monitor với baudrate **9600** để xem log dữ liệu, hoặc quan sát trực tiếp trên màn hình OLED.
