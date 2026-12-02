<div align="center">

# 🌿 EnviroSense32

### Thiết kế trạm quan trắc môi trường thời gian thực trên ESP32<br>theo phương pháp lập trình **Bare-Metal** cấp thanh ghi

*Đọc nhiệt độ · Đo ánh sáng · Hiển thị thời gian thực · Cảnh báo quá nhiệt — không dùng HAL, không dùng Arduino*

![Platform](https://img.shields.io/badge/platform-ESP32-E7352C?logo=espressif&logoColor=white)
![Framework](https://img.shields.io/badge/framework-ESP--IDF-blue)
![Language](https://img.shields.io/badge/language-C-00599C?logo=c&logoColor=white)
![Build](https://img.shields.io/badge/build-PlatformIO-orange?logo=platformio&logoColor=white)
![Style](https://img.shields.io/badge/style-bare--metal-black)

</div>

---

## 📖 Giới thiệu

**EnviroSense32** là hệ thống thu thập dữ liệu môi trường chạy trên vi điều khiển ESP32, được xây dựng theo hướng **bare-metal**: mọi giao tiếp phần cứng đều được thực hiện bằng cách **ghi/đọc trực tiếp vào thanh ghi**.

Thay vì dùng thư viện Arduino hay driver có sẵn của ESP-IDF, dự án:

- 🔧 **Tự cài đặt giao thức I2C bằng phần mềm** (bit-banging) trên 2 chân GPIO.
- 📡 **Điều khiển UART0 và GPIO thông qua địa chỉ thanh ghi** (`UART0_BASE`, `DR_REG_GPIO_BASE`).
- 🔤 **Tự nhúng bảng font 5×7** để vẽ chữ lên màn hình OLED.

👉 Mục tiêu: hiểu rõ phần cứng ở mức thấp nhất, kiểm soát hoàn toàn từng xung nhịp và từng bit.

---

## ✨ Tính năng nổi bật

| | Tính năng | Mô tả |
|:-:|:--|:--|
| ⚙️ | **Bare-metal control** | Cấu hình trực tiếp thanh ghi GPIO & UART, không qua HAL. |
| 🔌 | **I2C bit-banging** | Tự tạo tín hiệu START/STOP, ghi/đọc byte, ACK/NACK bằng các hàm `sda_low`, `scl_high`… |
| 🌡️ | **Đo nhiệt độ** | Cảm biến **BMP180**, tính toán bù nhiệt theo hằng số hiệu chuẩn (AC5, AC6, MC, MD). Độ phân giải 0.1 °C, hỗ trợ cả nhiệt độ âm. |
| 💡 | **Đo cường độ sáng** | Cảm biến **BH1750**, chế độ High-Resolution liên tục, đơn vị **lux**. |
| 🕒 | **Đồng hồ thời gian thực** | Module **RTC DS1307/DS3231**, tự động đồng bộ theo giờ biên dịch (`__TIME__`). |
| 🖥️ | **Hiển thị OLED** | Màn hình **SSD1306 128×64**, font 5×7 tự nhúng. |
| 🚨 | **Cảnh báo quá nhiệt** | Khi nhiệt độ **≥ 34.0 °C**: bật LED GPIO2, hiện `!HOT!` trên OLED, gửi `-> WARNING!` qua Serial. |
| 🐶 | **An toàn Watchdog** | Gọi `vTaskDelay(1)` mỗi vòng lặp để nuôi Task Watchdog của FreeRTOS. |

---

## 🧰 Phần cứng cần chuẩn bị

| Linh kiện | Số lượng | Địa chỉ I2C |
|:--|:-:|:-:|
| ESP32 DOIT DevKit V1 | 1 | — |
| Cảm biến áp suất/nhiệt độ **BMP180** | 1 | `0x77` |
| Cảm biến ánh sáng **BH1750** | 1 | `0x23` |
| Module thời gian thực **DS1307 / DS3231** | 1 | `0x68` |
| Màn hình **OLED SSD1306** 0.96" (I2C) | 1 | `0x3C` |
| LED + điện trở (tuỳ chọn, bo DevKit đã có LED onboard ở GPIO2) | 1 | — |
| Dây cắm, breadboard | — | — |

> 💡 Các module breakout thường đã có sẵn **điện trở kéo lên (pull-up)** cho SDA/SCL. Nếu không, hãy thêm 2 điện trở **4.7 kΩ** lên 3.3 V.

---

## 🔌 Sơ đồ kết nối

| Tín hiệu | Chân ESP32 | Ghi chú |
|:--|:-:|:--|
| **I2C SDA** | `GPIO 21` | Dùng chung cho OLED và tất cả cảm biến |
| **I2C SCL** | `GPIO 22` | Xung nhịp I2C |
| **LED cảnh báo** | `GPIO 2` | Sáng khi nhiệt độ ≥ 34.0 °C |
| **UART0 TX/RX** | USB (mặc định) | Serial **9600 baud** |
| **VCC** | `3V3` | Cấp nguồn cho các module |
| **GND** | `GND` | Mass chung |

```text
                 ┌──────────────┐
                 │    ESP32     │
                 │              │
   3V3 ──────────┤ 3V3          │
   GND ──────────┤ GND          │
                 │      GPIO 21 ├───── SDA ──┬── BMP180
                 │      GPIO 22 ├───── SCL ──┼── BH1750
                 │              │            ├── RTC DS1307/DS3231
                 │       GPIO 2 ├── LED      └── OLED SSD1306
                 │          USB ├── PC (Serial 9600)
                 └──────────────┘
```

---

## 🧠 Kiến trúc phần mềm

```text
app_main()
 ├─ uart0_init()        → UART_CLKDIV = 8333  (80 MHz / 9600 baud)
 ├─ Cấu hình GPIO       → SDA, SCL, LED làm output
 ├─ oled_init()         → Bật charge pump, xoá màn hình
 ├─ bmp_init()          → Đọc hằng số hiệu chuẩn AC5, AC6, MC, MD
 ├─ bh1750_init()       → Power ON + Continuous H-Resolution mode
 ├─ rtc_set_time()      → Đồng bộ giờ từ __TIME__
 │
 └─ while (1)                              ◄── Super Loop
     ├─ rtc_read_time()
     ├─ Nếu giây thay đổi (1 Hz):
     │   ├─ bmp_get_temp()   → nhiệt độ (đơn vị 0.1 °C)
     │   ├─ bh1750_read()    → độ sáng (lux)
     │   ├─ Kiểm tra ngưỡng 34.0 °C → LED / "!HOT!" / "WARNING!"
     │   ├─ Cập nhật OLED
     │   └─ Gửi log qua UART0
     └─ vTaskDelay(1)        → nuôi Watchdog
```

### Bố cục màn hình OLED

```text
┌──────────────────────┐
│ TIME: 14:25:07       │  ← trang 0
│                      │
│ TEMP: 28.6C          │  ← trang 2
│                      │
│ LUX : 315            │  ← trang 4
│                      │
│ OK                   │  ← trang 6  (hoặc !HOT!)
└──────────────────────┘
```

### Ví dụ log trên Serial Monitor

```text
[14:25:07] TEMP: 28.6 C | LUX: 315
[14:25:08] TEMP: 28.7 C | LUX: 312
[14:25:09] TEMP: 34.2 C | LUX: 310 -> WARNING!
```

---

## 🚀 Hướng dẫn build & nạp

### Yêu cầu

- [VS Code](https://code.visualstudio.com/) + extension [PlatformIO IDE](https://platformio.org/install/ide?install=vscode)
- Driver USB-UART của board (CP210x hoặc CH340)

### Các bước

```bash
# 1. Clone dự án
git clone <url-repo>
cd ESP32-EnvData-Acquisition-main

# 2. Build
pio run

# 3. Nạp chương trình vào ESP32
pio run -t upload

# 4. Mở Serial Monitor (9600 baud – đã cấu hình trong platformio.ini)
pio device monitor
```

> ⚠️ Dự án dùng `app_main()` và `vTaskDelay()` nên chạy trên framework **ESP-IDF** (đã khai báo `framework = espidf` trong `platformio.ini`), **không** dùng Arduino.

> ℹ️ Bootloader của ESP32 in log khởi động ở **115200 baud**, nên vài dòng đầu tiên trên Serial Monitor (9600) có thể hiện ký tự lạ — điều này là bình thường.

---

## 📁 Cấu trúc thư mục

```text
ESP32-EnvData-Acquisition-main/
├── src/
│   ├── main.c                     # Toàn bộ mã nguồn: UART, GPIO, I2C, cảm biến, OLED
│   └── CMakeLists.txt             # Đăng ký component cho ESP-IDF
├── include/                       # Header dùng chung (hiện trống)
├── lib/                           # Thư viện riêng (hiện trống)
├── test/                          # Unit test (hiện trống)
├── CMakeLists.txt                 # CMake gốc của project ESP-IDF
├── platformio.ini                 # Cấu hình board, framework, monitor
└── sdkconfig.esp32doit-devkit-v1  # Cấu hình ESP-IDF (menuconfig)
```

---

## 🛠️ Xử lý sự cố

| Hiện tượng | Nguyên nhân có thể | Cách khắc phục |
|:--|:--|:--|
| OLED không hiển thị | Sai địa chỉ (một số module dùng `0x3D`) hoặc thiếu pull-up | Đổi `OLED_ADDR`, kiểm tra dây SDA/SCL |
| Nhiệt độ luôn `0.0` hoặc vô lý | BMP180 chưa kết nối / đọc sai hằng số hiệu chuẩn | Kiểm tra dây, nguồn 3.3 V, địa chỉ `0x77` |
| Lux luôn `0` hoặc `54612` | BH1750 chưa phản hồi | Kiểm tra chân ADDR của BH1750 (thả nổi/GND → `0x23`) |
| Giờ chạy sai sau khi reset | RTC tự đặt lại theo `__TIME__` mỗi lần khởi động | Build & nạp lại để lấy giờ mới, hoặc bỏ `rtc_set_time()` khi RTC đã có pin |
| Serial in ký tự lạ | Sai baudrate | Đặt Serial Monitor về **9600** |

---

## 🔮 Hướng phát triển

- [ ] Đọc thêm **áp suất khí quyển** từ BMP180
- [ ] Lưu cấu hình ngưỡng cảnh báo vào NVS
- [ ] Gửi dữ liệu lên server/MQTT qua Wi-Fi
- [ ] Ghi log ra thẻ nhớ microSD

---

<div align="center">

📚 *Đồ án môn **Hệ thống nhúng** — EnviroSense32: Trạm quan trắc môi trường Bare-Metal trên ESP32*

</div>
