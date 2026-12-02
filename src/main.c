/* ==========================================================
 * ESP32 BARE-METAL: MONITORING STATION (RTC, BMP180, BH1750)
 * FIXED: UART0 MẪU, GPIO REGISTERS, WATCHDOG TIMEOUT
 * ==========================================================
 */

#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"   // vTaskDelay() để nuôi Watchdog

/* ===== REGISTER UART0 (GIỮ NGUYÊN THEO MẪU CỦA BẠN) ===== */
#define UART0_BASE        0x3FF40000
#define UART_CLKDIV_REG   (*(volatile uint32_t *)(UART0_BASE + 0x14))
#define UART_CONF0_REG    (*(volatile uint32_t *)(UART0_BASE + 0x20))
#define UART_CONF1_REG    (*(volatile uint32_t *)(UART0_BASE + 0x24))
#define UART_FIFO_REG     (*(volatile uint32_t *)(UART0_BASE + 0x00))
#define UART_STATUS_REG   (*(volatile uint32_t *)(UART0_BASE + 0x1C))

#define UART_TXFIFO_CNT   ((UART_STATUS_REG >> 16) & 0xFF)
#define UART_TX_ENABLE    (1 << 13)
#define UART_RX_ENABLE    (1 << 12)

/* ===== REGISTERS GPIO ===== */
#define DR_REG_GPIO_BASE       0x3FF44000
#define GPIO_OUT_W1TS_REG      (*(volatile uint32_t*)(DR_REG_GPIO_BASE + 0x08))
#define GPIO_OUT_W1TC_REG      (*(volatile uint32_t*)(DR_REG_GPIO_BASE + 0x0C))
#define GPIO_ENABLE_W1TS_REG   (*(volatile uint32_t*)(DR_REG_GPIO_BASE + 0x24))
#define GPIO_ENABLE_W1TC_REG   (*(volatile uint32_t*)(DR_REG_GPIO_BASE + 0x28))
#define GPIO_IN_REG            (*(volatile uint32_t*)(DR_REG_GPIO_BASE + 0x3C))

/* ===== CẤU HÌNH NGOẠI VI ===== */
#define SDA 21
#define SCL 22
#define BMP_ADDR    0x77
#define OLED_ADDR   0x3C
#define BH1750_ADDR 0x23
#define RTC_ADDR    0x68
#define LED_D2 2

const uint8_t font5x7[][5] = {
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x3E, 0x51, 0x49, 0x45, 0x3E}, // Space, 0
    {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, // 1, 2
    {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, // 3, 4
    {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, // 5, 6
    {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36}, // 7, 8
    {0x06, 0x49, 0x49, 0x29, 0x1E}, {0x7C, 0x12, 0x11, 0x12, 0x7C}, // 9, A
    {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22}, // B, C
    {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, // D, E
    {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, // F, G
    {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00}, // H, I
    {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, // J, K
    {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x0C, 0x02, 0x7F}, // L, M
    {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E}, // N, O
    {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, // P, Q
    {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, // R, S
    {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F}, // T, U
    {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, // V, W
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, // X, Y
    {0x61, 0x51, 0x49, 0x45, 0x43}, {0x00, 0x60, 0x60, 0x00, 0x00}, // Z, .
    {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x08, 0x08, 0x3E, 0x08, 0x08}, // !, +
    {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x36, 0x36, 0x00, 0x00}  // -, :
};

// ================== CÔNG CỤ CƠ BẢN =================
void delay_us(uint32_t t) { for (volatile uint32_t i = 0; i < t * 10; i++) __asm__ volatile ("nop"); }

// ================== UART0 (MẪU CỦA BẠN) =================
void uart0_init(void) {
    UART_CLKDIV_REG = 8333; // 9600 baud
    UART_CONF0_REG |= UART_TX_ENABLE | UART_RX_ENABLE;
}

void uart0_send_char(char c) {
    while (UART_TXFIFO_CNT >= 127);
    UART_FIFO_REG = c;
}

void uart0_send_string(const char *s) {
    while (*s) {
        uart0_send_char(*s++);
    }
}

// ================== I2C BIT-BANGING =================
void sda_low(void)  { GPIO_ENABLE_W1TS_REG = (1 << SDA); GPIO_OUT_W1TC_REG = (1 << SDA); }
void sda_high(void) { GPIO_ENABLE_W1TC_REG = (1 << SDA); }
void scl_low(void)  { GPIO_ENABLE_W1TS_REG = (1 << SCL); GPIO_OUT_W1TC_REG = (1 << SCL); }
void scl_high(void) { GPIO_ENABLE_W1TC_REG = (1 << SCL); }

void i2c_start(void) { sda_high(); scl_high(); delay_us(5); sda_low(); delay_us(5); scl_low(); }
void i2c_stop(void)  { sda_low(); scl_high(); delay_us(5); sda_high(); delay_us(5); }
void i2c_write(uint8_t b) {
    for (int i = 0; i < 8; i++) {
        (b & 0x80) ? sda_high() : sda_low();
        delay_us(2); scl_high(); delay_us(4); scl_low();
        b <<= 1;
    }
    sda_high(); delay_us(2); scl_high(); delay_us(4); scl_low();
}
uint8_t i2c_read(int ack) {
    uint8_t d = 0; sda_high();
    for (int i = 0; i < 8; i++) {
        d <<= 1; delay_us(2); scl_high();
        if ((GPIO_IN_REG >> SDA) & 1) d |= 1;
        delay_us(2); scl_low();
    }
    ack ? sda_low() : sda_high(); delay_us(2); scl_high(); delay_us(4); scl_low();
    return d;
}

// ================== OLED SSD1306 =================
void oled_cmd(uint8_t c) { i2c_start(); i2c_write(OLED_ADDR << 1); i2c_write(0x00); i2c_write(c); i2c_stop(); }
void oled_data(uint8_t d) { i2c_start(); i2c_write(OLED_ADDR << 1); i2c_write(0x40); i2c_write(d); i2c_stop(); }

void oled_putc(char c) {
    int idx = 0;
    if (c >= '0' && c <= '9') idx = (c - '0') + 1;
    else if (c >= 'A' && c <= 'Z') idx = (c - 'A') + 11;
    else if (c >= 'a' && c <= 'z') idx = (c - 'a') + 11;
    else if (c == '.') idx = 37;
    else if (c == '!') idx = 38;
    else if (c == '+') idx = 39;
    else if (c == '-') idx = 40;
    else if (c == ':') idx = 41;
    else if (c == ' ') idx = 0;

    for (int i = 0; i < 5; i++) {
        oled_data(font5x7[idx][i]);
    }
    oled_data(0x00);
}

void oled_send_string(const char *s) {
    while (*s) { oled_putc(*s++); }
}

void oled_init(void) {
    oled_cmd(0xAE); oled_cmd(0x8D); oled_cmd(0x14); oled_cmd(0xAF); 
    for(int i=0; i<8; i++) { 
        oled_cmd(0xB0 + i); oled_cmd(0x00); oled_cmd(0x10); 
        for(int j=0; j<128; j++) oled_data(0); 
    }
}

void oled_set_pos(uint8_t x, uint8_t p) { oled_cmd(0xB0 + p); oled_cmd(x & 0x0F); oled_cmd(0x10 | (x >> 4)); }

// ================== CẢM BIẾN (BMP180, BH1750, RTC) =================
uint16_t AC5, AC6;   // Theo datasheet BMP180: AC5, AC6 là số KHÔNG dấu
int16_t  MC, MD;
short bmp_read_int(uint8_t reg) {
    i2c_start(); i2c_write(BMP_ADDR << 1); i2c_write(reg); i2c_start(); i2c_write((BMP_ADDR << 1) | 1);
    uint8_t h = i2c_read(1), l = i2c_read(0); i2c_stop(); return (short)((h << 8) | l);
}
void bmp_init(void) { AC5 = (uint16_t)bmp_read_int(0xB2); AC6 = (uint16_t)bmp_read_int(0xB4); MC = bmp_read_int(0xBC); MD = bmp_read_int(0xBE); }
short bmp_get_temp(void) {
    i2c_start(); i2c_write(BMP_ADDR << 1); i2c_write(0xF4); i2c_write(0x2E); i2c_stop();
    delay_us(5000); long ut = (uint16_t)bmp_read_int(0xF6);
    long x1 = ((ut - (long)AC6) * (long)AC5) >> 15;
    if (x1 + MD == 0) return 0;                      // Tránh chia cho 0 khi cảm biến lỗi/chưa nối
    long x2 = ((long)MC * 2048) / (x1 + MD);         // MC * 2^11 (tránh dịch trái số âm)
    return (short)((x1 + x2 + 8) >> 4);              // Đơn vị: 0.1 °C
}
void bh1750_init(void) { i2c_start(); i2c_write(BH1750_ADDR << 1); i2c_write(0x01); i2c_stop(); i2c_start(); i2c_write(BH1750_ADDR << 1); i2c_write(0x10); i2c_stop(); delay_us(180000); }
uint16_t bh1750_read(void) { i2c_start(); i2c_write((BH1750_ADDR << 1) | 1); uint8_t h = i2c_read(1), l = i2c_read(0); i2c_stop(); return (uint16_t)(((h << 8) | l) / 1.2); }

uint8_t bcd_to_dec(uint8_t val) { return ((val/16*10) + (val%16)); }
uint8_t dec_to_bcd(uint8_t val) { return ((val/10*16) + (val%10)); }
void rtc_set_time(uint8_t h, uint8_t m, uint8_t s) { i2c_start(); i2c_write(RTC_ADDR << 1); i2c_write(0x00); i2c_write(dec_to_bcd(s) & 0x7F); i2c_write(dec_to_bcd(m)); i2c_write(dec_to_bcd(h)); i2c_stop(); }
void rtc_read_time(uint8_t *h, uint8_t *m, uint8_t *s) { i2c_start(); i2c_write(RTC_ADDR << 1); i2c_write(0x00); i2c_start(); i2c_write((RTC_ADDR << 1) | 1); *s = bcd_to_dec(i2c_read(1) & 0x7F); *m = bcd_to_dec(i2c_read(1)); *h = bcd_to_dec(i2c_read(0)); i2c_stop(); }

void int_to_str(int v, char *b) {
    int i = 0, d[10], n = 0; if (v == 0) { b[i++] = '0'; b[i] = 0; return; }
    if (v < 0) { b[i++] = '-'; v = -v; } while (v) { d[n++] = v % 10; v /= 10; }
    while (n--) { b[i++] = d[n] + '0'; } b[i] = 0;
}
void format_time_str(uint8_t val, char *b) { b[0] = (val / 10) + '0'; b[1] = (val % 10) + '0'; b[2] = 0; }

// ================== CHƯƠNG TRÌNH CHÍNH ========================
void app_main(void) {
    uart0_init(); // Khởi tạo UART0 (USB Serial)

    // Cấu hình GPIO hướng đầu ra cho SDA, SCL, LED
    GPIO_ENABLE_W1TS_REG = (1 << SDA) | (1 << SCL) | (1 << LED_D2);
    
    oled_init(); 
    bmp_init(); 
    bh1750_init();

    // Lấy thời gian từ lúc biên dịch máy tính
    char pc_time[] = __TIME__;
    rtc_set_time((pc_time[0]-'0')*10 + (pc_time[1]-'0'), 
                 (pc_time[3]-'0')*10 + (pc_time[4]-'0'), 
                 (pc_time[6]-'0')*10 + (pc_time[7]-'0'));

    char b_temp[10], b_lux[10], b_h[3], b_m[3], b_s[3];
    uint8_t h, m, s, last_s = 99;

    while (1) {
        rtc_read_time(&h, &m, &s);
        
        if (s != last_s) {
            int t_raw = bmp_get_temp(); 
            uint16_t lux = bh1750_read();

            // Tách phần nguyên / phần thập phân, xử lý đúng nhiệt độ âm
            int t_abs = (t_raw < 0) ? -t_raw : t_raw;
            char t_frac = (char)((t_abs % 10) + '0');
            if (t_raw < 0) { b_temp[0] = '-'; int_to_str(t_abs / 10, b_temp + 1); }
            else           { int_to_str(t_abs / 10, b_temp); }
            int_to_str(lux, b_lux);
            format_time_str(h, b_h); format_time_str(m, b_m); format_time_str(s, b_s);

            // Xử lý Cảnh báo Nhiệt độ
            oled_set_pos(0, 6);
            if (t_raw >= 340) { 
                GPIO_OUT_W1TS_REG = (1 << LED_D2); 
                oled_send_string("!HOT!");
            } else {
                GPIO_OUT_W1TC_REG = (1 << LED_D2);
                oled_send_string("OK   ");
            }

            // Hiển thị lên màn hình OLED
            oled_set_pos(0, 0); oled_send_string("TIME: "); oled_send_string(b_h); oled_putc(':'); oled_send_string(b_m); oled_putc(':'); oled_send_string(b_s);
            oled_set_pos(0, 2); oled_send_string("TEMP: "); oled_send_string(b_temp); oled_putc('.'); oled_putc(t_frac); oled_send_string("C ");
            oled_set_pos(0, 4); oled_send_string("LUX : "); oled_send_string(b_lux);

            // Gửi dữ liệu qua UART0 (USB)
            uart0_send_string("\r\n["); uart0_send_string(b_h); uart0_send_char(':'); uart0_send_string(b_m); uart0_send_char(':'); uart0_send_string(b_s);
            uart0_send_string("] TEMP: "); uart0_send_string(b_temp); uart0_send_char('.'); uart0_send_char(t_frac); uart0_send_string(" C");
            uart0_send_string(" | LUX: "); uart0_send_string(b_lux);
            if (t_raw >= 340) uart0_send_string(" -> WARNING!");

            last_s = s;
        }

        vTaskDelay(1); 
    }
}