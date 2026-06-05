/*
 * 星露谷风格像素时钟
 * ESP32-S3N16R8 + ST7735 128x160
 * WiFi NTP 北京时间，Press Start 2P 像素字体
 */

#include <SPI.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include "time.h"
#include "bg_image.h"
#include "font_ps2p_16.h"
#include "font_ps2p_10.h"

// ============================================================
//  配置
// ============================================================
const char* WIFI_SSID     = "Bone";
const char* WIFI_PASSWORD = "12345678";
const char* NTP_SERVER    = "pool.ntp.org";
const long  GMT_OFFSET    = 8 * 3600;
const int   DAYLIGHT_OFFSET = 0;

TFT_eSPI tft = TFT_eSPI();

// 时间显示区域（竖屏，覆盖顶部STARDEW VALLEY文字）
#define TIME_X1  3
#define TIME_Y1  3
#define TIME_X2  125
#define TIME_Y2  70
#define TIME_CX  ((TIME_X1 + TIME_X2) / 2)

// 颜色
#define COLOR_TEXT_FILL    0xFFE8  // 金黄色
#define COLOR_TEXT_STROKE  0x4100  // 深棕色
#define COLOR_BOX_BG       0x0841  // 深棕黑半透明
#define COLOR_BOX_BORDER   0xD560  // 金色边框
#define COLOR_BOX_INNER    0x8400  // 内边框深色

int lastSecond = -1;

// ============================================================
//  自定义字体渲染函数
// ============================================================
// 从PROGMEM读取字符在字体中的索引
int findCharIndex(const char* chars, int count, char c) {
    for (int i = 0; i < count; i++) {
        if (pgm_read_byte(&chars[i]) == c) return i;
    }
    return -1;
}

// 绘制单个字符（带描边）
int drawChar(int x, int y, char c,
             const char* chars, int count,
             const uint8_t* widths, const uint16_t* offsets,
             const uint8_t* bitmaps, int height,
             uint16_t fillColor, uint16_t strokeColor) {
    int idx = findCharIndex(chars, count, c);
    if (idx < 0) return 8;

    int w = pgm_read_byte(&widths[idx]);
    uint16_t off = pgm_read_word(&offsets[idx]);
    int bytesPerRow = (w + 7) / 8;

    // 先画描边（偏移1像素各方向）
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            for (int row = 0; row < height; row++) {
                for (int col = 0; col < w; col++) {
                    uint8_t byte = pgm_read_byte(&bitmaps[off + row * bytesPerRow + col / 8]);
                    if (byte & (0x80 >> (col % 8))) {
                        int px = x + col + dx;
                        int py = y + row + dy;
                        if (px >= 0 && px < 128 && py >= 0 && py < 160)
                            tft.drawPixel(px, py, strokeColor);
                    }
                }
            }
        }
    }

    // 再画填充色
    for (int row = 0; row < height; row++) {
        for (int col = 0; col < w; col++) {
            uint8_t byte = pgm_read_byte(&bitmaps[off + row * bytesPerRow + col / 8]);
            if (byte & (0x80 >> (col % 8))) {
                int px = x + col;
                int py = y + row;
                if (px >= 0 && px < 128 && py >= 0 && py < 160)
                    tft.drawPixel(px, py, fillColor);
            }
        }
    }
    return w;
}

// 绘制字符串，返回总宽度
int drawString(int x, int y, const char* str,
               const char* chars, int count,
               const uint8_t* widths, const uint16_t* offsets,
               const uint8_t* bitmaps, int height,
               uint16_t fillColor, uint16_t strokeColor) {
    int cx = x;
    for (int i = 0; str[i]; i++) {
        int w = drawChar(cx, y, str[i], chars, count, widths, offsets, bitmaps, height, fillColor, strokeColor);
        cx += w + 1;
    }
    return cx - x;
}

// 计算字符串宽度
int stringWidth(const char* str, const uint8_t* widths,
                const char* chars, int count) {
    int total = 0;
    for (int i = 0; str[i]; i++) {
        int idx = findCharIndex(chars, count, str[i]);
        if (idx >= 0) total += pgm_read_byte(&widths[idx]) + 1;
    }
    return total;
}

// 居中绘制字符串
void drawStringCentered(int cx, int y, const char* str,
                        const char* chars, int count,
                        const uint8_t* widths, const uint16_t* offsets,
                        const uint8_t* bitmaps, int height,
                        uint16_t fillColor, uint16_t strokeColor) {
    int w = stringWidth(str, widths, chars, count);
    int x = cx - w / 2;
    drawString(x, y, str, chars, count, widths, offsets, bitmaps, height, fillColor, strokeColor);
}

// ============================================================
//  绘制时间框背景（只画一次）
// ============================================================
void drawTimeBox() {
    // 从背景图取出对应区域重绘（用背景图覆盖）
    for (int y = TIME_Y1; y <= TIME_Y2; y++) {
        for (int x = TIME_X1; x <= TIME_X2; x++) {
            uint16_t px = pgm_read_word(&bg_image[y * BG_WIDTH + x]);
            tft.drawPixel(x, y, px);
        }
    }
    // 半透明黑色叠加（用深棕色模拟）
    for (int y = TIME_Y1; y <= TIME_Y2; y++) {
        for (int x = TIME_X1; x <= TIME_X2; x++) {
            uint16_t px = pgm_read_word(&bg_image[y * BG_WIDTH + x]);
            // 混合：50%背景 + 50%深棕
            uint8_t r = ((px >> 11) & 0x1F);
            uint8_t g = ((px >> 5)  & 0x3F);
            uint8_t b = ( px        & 0x1F);
            r = r / 2;
            g = g / 2;
            b = b / 2 + 1;
            tft.drawPixel(x, y, (r << 11) | (g << 5) | b);
        }
    }
    // 金色边框
    tft.drawRect(TIME_X1, TIME_Y1, TIME_X2-TIME_X1+1, TIME_Y2-TIME_Y1+1, COLOR_BOX_BORDER);
    tft.drawRect(TIME_X1+2, TIME_Y1+2, TIME_X2-TIME_X1-3, TIME_Y2-TIME_Y1-3, COLOR_BOX_INNER);
}

// ============================================================
//  更新时间显示
// ============================================================
void updateTime(struct tm* t) {
    // 重绘时间框背景
    drawTimeBox();

    const char* weekDays[] = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
    char dateStr[12];
    char timeStr[6];
    snprintf(dateStr, sizeof(dateStr), "%04d/%02d/%02d", t->tm_year+1900, t->tm_mon+1, t->tm_mday);
    snprintf(timeStr, sizeof(timeStr), "%02d:%02d", t->tm_hour, t->tm_min);

    const char* weekStr = weekDays[t->tm_wday];

    // 第一行：星期（小字体）
    drawStringCentered(TIME_CX, TIME_Y1 + 6, weekStr,
        font_ps2p_10_chars, FONT_PS2P_10_COUNT,
        font_ps2p_10_widths, font_ps2p_10_offsets, font_ps2p_10_bitmaps,
        FONT_PS2P_10_HEIGHT, COLOR_TEXT_FILL, COLOR_TEXT_STROKE);

    // 第二行：日期（小字体）
    drawStringCentered(TIME_CX, TIME_Y1 + 24, dateStr,
        font_ps2p_10_chars, FONT_PS2P_10_COUNT,
        font_ps2p_10_widths, font_ps2p_10_offsets, font_ps2p_10_bitmaps,
        FONT_PS2P_10_HEIGHT, COLOR_TEXT_FILL, COLOR_TEXT_STROKE);

    // 第三行：时间（大字体）
    drawStringCentered(TIME_CX, TIME_Y1 + 42, timeStr,
        font_ps2p_16_chars, FONT_PS2P_16_COUNT,
        font_ps2p_16_widths, font_ps2p_16_offsets, font_ps2p_16_bitmaps,
        FONT_PS2P_16_HEIGHT, COLOR_TEXT_FILL, COLOR_TEXT_STROKE);
}

// ============================================================
//  WiFi 连接界面
// ============================================================
void connectWiFi() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextFont(2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("Connecting...", 64, 60);
    tft.drawString(WIFI_SSID, 64, 80);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 40) {
        delay(500);
        attempts++;
        tft.fillRect(20, 95, 88, 16, TFT_BLACK);
        String dots = "";
        for (int i = 0; i < (attempts % 4); i++) dots += ".";
        tft.drawString(dots, 64, 100);
    }

    if (WiFi.status() == WL_CONNECTED) {
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.drawString("WiFi OK!", 64, 120);
    } else {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.drawString("No WiFi", 64, 120);
    }
    delay(800);
}

// ============================================================
//  Setup
// ============================================================
void setup() {
    Serial.begin(115200);

    tft.init();
    tft.setRotation(0);  // 竖屏
    tft.fillScreen(TFT_BLACK);

    // 连接 WiFi
    connectWiFi();

    // NTP 同步
    configTime(GMT_OFFSET, DAYLIGHT_OFFSET, NTP_SERVER);
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextFont(2);
    tft.setTextDatum(MC_DATUM);
    tft.drawString("Syncing time...", 64, 70);

    struct tm t;
    int retry = 0;
    while (!getLocalTime(&t) && retry < 20) {
        delay(500);
        retry++;
    }

    // 绘制背景图
    tft.pushImage(0, 0, BG_WIDTH, BG_HEIGHT, bg_image);

    Serial.println("Setup done!");
}

// ============================================================
//  Loop
// ============================================================
void loop() {
    struct tm t;
    if (!getLocalTime(&t)) {
        delay(1000);
        return;
    }

    if (t.tm_sec != lastSecond) {
        updateTime(&t);
        lastSecond = t.tm_sec;

        Serial.printf("%04d/%02d/%02d %s %02d:%02d:%02d\n",
            t.tm_year+1900, t.tm_mon+1, t.tm_mday,
            (const char*[]){"Sun","Mon","Tue","Wed","Thu","Fri","Sat"}[t.tm_wday],
            t.tm_hour, t.tm_min, t.tm_sec);
    }

    delay(200);
}
