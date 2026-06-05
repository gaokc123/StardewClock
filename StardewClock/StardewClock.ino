/*
 * 星露谷风格像素时钟
 * 硬件：ESP32-S3N16R8 + ST7735 128x160 TFT
 * 功能：WiFi NTP 自动同步北京时间，像素风农场场景
 */

#include <SPI.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include "time.h"

// ============================================================
//  WiFi 配置
// ============================================================
const char* WIFI_SSID     = "Bone";
const char* WIFI_PASSWORD = "12345678";

// ============================================================
//  NTP 配置（北京时间 UTC+8）
// ============================================================
const char* NTP_SERVER    = "pool.ntp.org";
const long  GMT_OFFSET    = 8 * 3600;   // UTC+8
const int   DAYLIGHT_OFFSET = 0;

// ============================================================
//  颜色定义（RGB565）
// ============================================================
#define COLOR_SKY_TOP      0x4C9F   // 浅蓝天空上部
#define COLOR_SKY_BOT      0x8E1F   // 天空下部略深
#define COLOR_SUN          0xFFE0   // 太阳黄色
#define COLOR_CLOUD        0xFFFF   // 云白色
#define COLOR_GRASS_DARK   0x2D05   // 深草绿
#define COLOR_GRASS_LIGHT  0x4DE0   // 亮草绿
#define COLOR_DIRT         0xAB60   // 泥土色
#define COLOR_WOOD_DARK    0x8200   // 木头深色
#define COLOR_WOOD_LIGHT   0xCC20   // 木头浅色
#define COLOR_WOOD_MID     0xA980   // 木头中色
#define COLOR_SIGN_BG      0xF6E0   // 木牌背景
#define COLOR_SIGN_BORDER  0x8200   // 木牌边框
#define COLOR_SIGN_TEXT    0x2800   // 木牌文字深棕
#define COLOR_FENCE        0xCC20   // 栅栏色
#define COLOR_TREE_TRUNK   0x8200   // 树干
#define COLOR_TREE_TOP     0x2540   // 树冠深绿
#define COLOR_TREE_LIGHT   0x35C0  // 树冠亮绿
#define COLOR_FLOWER_R     0xF800   // 红花
#define COLOR_FLOWER_Y     0xFFE0   // 黄花
#define COLOR_FLOWER_W     0xFFFF   // 白花
#define COLOR_BIRD         0x0000   // 小鸟黑色
#define COLOR_OVERLAY_BG   0x0000   // 时间区域背景（半透明用黑色）

TFT_eSPI tft = TFT_eSPI();

// 上次显示的时间，用于局部刷新
int lastHour   = -1;
int lastMinute = -1;
int lastSecond = -1;
int lastDay    = -1;

// ============================================================
//  绘制静态背景（只画一次）
// ============================================================
void drawBackground() {
  // --- 天空渐变（上浅下略深）---
  for (int y = 0; y < 55; y++) {
    uint16_t c = (y < 30) ? COLOR_SKY_TOP : COLOR_SKY_BOT;
    tft.drawFastHLine(0, y, 160, c);
  }

  // --- 太阳 ---
  tft.fillCircle(130, 18, 10, COLOR_SUN);
  // 太阳光芒
  tft.drawLine(130, 4,  130, 1,  COLOR_SUN);
  tft.drawLine(130, 32, 130, 35, COLOR_SUN);
  tft.drawLine(116, 18, 113, 18, COLOR_SUN);
  tft.drawLine(144, 18, 147, 18, COLOR_SUN);
  tft.drawLine(120, 8,  118, 6,  COLOR_SUN);
  tft.drawLine(140, 8,  142, 6,  COLOR_SUN);
  tft.drawLine(120, 28, 118, 30, COLOR_SUN);
  tft.drawLine(140, 28, 142, 30, COLOR_SUN);

  // --- 云朵 1 ---
  tft.fillRoundRect(10, 8, 28, 10, 5, COLOR_CLOUD);
  tft.fillCircle(18, 8, 6, COLOR_CLOUD);
  tft.fillCircle(26, 6, 7, COLOR_CLOUD);

  // --- 云朵 2（小）---
  tft.fillRoundRect(55, 12, 20, 8, 4, COLOR_CLOUD);
  tft.fillCircle(61, 12, 5, COLOR_CLOUD);
  tft.fillCircle(68, 10, 5, COLOR_CLOUD);

  // --- 小鸟 ---
  tft.drawPixel(85, 14, COLOR_BIRD);
  tft.drawPixel(87, 13, COLOR_BIRD);
  tft.drawPixel(89, 14, COLOR_BIRD);
  tft.drawPixel(95, 10, COLOR_BIRD);
  tft.drawPixel(97,  9, COLOR_BIRD);
  tft.drawPixel(99, 10, COLOR_BIRD);

  // --- 草地（分层）---
  // 深草地底层
  tft.fillRect(0, 55, 160, 73, COLOR_GRASS_DARK);
  // 亮草地高光带
  for (int x = 0; x < 160; x += 4) {
    tft.drawFastVLine(x, 55, 3, COLOR_GRASS_LIGHT);
    tft.drawFastVLine(x+1, 55, 2, COLOR_GRASS_LIGHT);
  }
  // 草地纹理点
  for (int x = 2; x < 160; x += 8) {
    for (int y = 58; y < 75; y += 6) {
      tft.drawPixel(x, y, COLOR_GRASS_LIGHT);
    }
  }

  // --- 小路（泥土）---
  tft.fillRect(60, 75, 40, 53, COLOR_DIRT);
  // 小路纹理
  for (int y = 78; y < 128; y += 5) {
    tft.drawFastHLine(62, y, 36, COLOR_WOOD_DARK);
  }

  // --- 左侧大树 ---
  // 树干
  tft.fillRect(8, 50, 7, 25, COLOR_TREE_TRUNK);
  tft.fillRect(9, 55, 5, 20, COLOR_WOOD_LIGHT);
  // 树冠（三层叠加像素风）
  tft.fillTriangle(11, 20, 0, 50, 22, 50, COLOR_TREE_TOP);
  tft.fillTriangle(11, 15, 2, 42, 20, 42, COLOR_TREE_TOP);
  tft.fillTriangle(11, 10, 4, 36, 18, 36, COLOR_TREE_LIGHT);
  // 树冠高光
  tft.drawPixel(10, 14, COLOR_TREE_LIGHT);
  tft.drawPixel(12, 13, COLOR_TREE_LIGHT);
  tft.fillRect(7, 30, 3, 3, COLOR_TREE_LIGHT);

  // --- 右侧小树 ---
  tft.fillRect(143, 55, 5, 18, COLOR_TREE_TRUNK);
  tft.fillTriangle(145, 28, 136, 55, 154, 55, COLOR_TREE_TOP);
  tft.fillTriangle(145, 24, 138, 48, 152, 48, COLOR_TREE_LIGHT);

  // --- 栅栏（左侧）---
  // 横梁
  tft.fillRect(22, 63, 38, 3, COLOR_FENCE);
  tft.fillRect(22, 72, 38, 3, COLOR_FENCE);
  // 竖柱
  for (int x = 22; x <= 58; x += 9) {
    tft.fillRect(x, 59, 4, 20, COLOR_FENCE);
  }

  // --- 栅栏（右侧）---
  tft.fillRect(100, 63, 38, 3, COLOR_FENCE);
  tft.fillRect(100, 72, 38, 3, COLOR_FENCE);
  for (int x = 100; x <= 136; x += 9) {
    tft.fillRect(x, 59, 4, 20, COLOR_FENCE);
  }

  // --- 地面小花（左）---
  tft.drawPixel(30, 77, COLOR_FLOWER_R);
  tft.drawPixel(31, 76, COLOR_FLOWER_Y);
  tft.drawPixel(32, 77, COLOR_FLOWER_R);
  tft.drawPixel(40, 80, COLOR_FLOWER_W);
  tft.drawPixel(41, 79, COLOR_FLOWER_Y);
  tft.drawPixel(42, 80, COLOR_FLOWER_W);
  tft.drawPixel(50, 76, COLOR_FLOWER_R);
  tft.drawPixel(51, 75, COLOR_FLOWER_Y);

  // --- 地面小花（右）---
  tft.drawPixel(110, 77, COLOR_FLOWER_Y);
  tft.drawPixel(111, 76, COLOR_FLOWER_W);
  tft.drawPixel(120, 80, COLOR_FLOWER_R);
  tft.drawPixel(121, 79, COLOR_FLOWER_Y);
  tft.drawPixel(130, 76, COLOR_FLOWER_W);

  // --- 木牌（时间显示区域）---
  // 木牌立柱
  tft.fillRect(68,  88, 6, 40, COLOR_WOOD_DARK);
  tft.fillRect(86,  88, 6, 40, COLOR_WOOD_DARK);
  tft.fillRect(69,  90, 4, 36, COLOR_WOOD_MID);
  tft.fillRect(87,  90, 4, 36, COLOR_WOOD_MID);

  // 木牌主体
  tft.fillRoundRect(28, 58, 104, 52, 3, COLOR_SIGN_BG);
  // 木牌边框（像素风双线）
  tft.drawRoundRect(28, 58, 104, 52, 3, COLOR_SIGN_BORDER);
  tft.drawRoundRect(30, 60, 100, 48, 2, COLOR_WOOD_MID);
  // 木牌木纹线
  tft.drawFastHLine(30, 75, 100, COLOR_WOOD_MID);
  tft.drawFastHLine(30, 90, 100, COLOR_WOOD_MID);
  // 木牌钉子
  tft.fillCircle(35,  65, 2, COLOR_WOOD_DARK);
  tft.fillCircle(125, 65, 2, COLOR_WOOD_DARK);
  tft.fillCircle(35,  103, 2, COLOR_WOOD_DARK);
  tft.fillCircle(125, 103, 2, COLOR_WOOD_DARK);
}

// ============================================================
//  在木牌上绘制时间和日期（局部刷新）
// ============================================================
void drawDateTime(struct tm* t) {
  // 清除木牌内容区
  tft.fillRect(31, 61, 98, 46, COLOR_SIGN_BG);
  // 重画木纹
  tft.drawFastHLine(31, 75, 98, COLOR_WOOD_MID);
  tft.drawFastHLine(31, 90, 98, COLOR_WOOD_MID);

  // --- 日期（上方，小字）---
  // 格式：2024年 / Mon 06月08日
  char dateLine1[20];
  char dateLine2[20];
  const char* weekDays[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  snprintf(dateLine1, sizeof(dateLine1), "%04d Year", t->tm_year + 1900);
  snprintf(dateLine2, sizeof(dateLine2), "%s %02d/%02d",
           weekDays[t->tm_wday], t->tm_mon + 1, t->tm_mday);

  tft.setTextColor(COLOR_SIGN_TEXT, COLOR_SIGN_BG);
  tft.setTextSize(1);
  tft.setTextFont(2); // 16px

  // 第一行：年份
  tft.setTextDatum(MC_DATUM);
  tft.drawString(dateLine1, 80, 69);

  // 第二行：星期+月日
  tft.drawString(dateLine2, 80, 83);

  // --- 时间（下方，大字）---
  char timeLine[12];
  snprintf(timeLine, sizeof(timeLine), "%02d:%02d:%02d",
           t->tm_hour, t->tm_min, t->tm_sec);

  tft.setTextColor(COLOR_SIGN_TEXT, COLOR_SIGN_BG);
  tft.setTextFont(4); // 26px
  tft.setTextDatum(MC_DATUM);
  tft.drawString(timeLine, 80, 101);
}

// ============================================================
//  WiFi 连接
// ============================================================
void connectWiFi() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Connecting WiFi...", 80, 50);
  tft.drawString(WIFI_SSID, 80, 70);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    attempts++;
    // 进度点动画
    tft.drawString(String(attempts) + " ...", 80, 90);
  }

  if (WiFi.status() == WL_CONNECTED) {
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.drawString("WiFi OK!", 80, 110);
    delay(800);
  } else {
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.drawString("WiFi Failed!", 80, 110);
    tft.drawString("Using local time", 80, 125);
    delay(1500);
  }
}

// ============================================================
//  Setup
// ============================================================
void setup() {
  Serial.begin(115200);

  // 初始化屏幕
  tft.init();
  tft.setRotation(1); // 横屏 160x128

  // 连接 WiFi
  connectWiFi();

  // NTP 时间同步
  configTime(GMT_OFFSET, DAYLIGHT_OFFSET, NTP_SERVER);

  // 等待时间同步
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextDatum(MC_DATUM);
  tft.drawString("Syncing time...", 80, 60);

  struct tm timeinfo;
  int retry = 0;
  while (!getLocalTime(&timeinfo) && retry < 20) {
    delay(500);
    retry++;
  }

  // 绘制静态背景
  drawBackground();

  Serial.println("Setup complete!");
}

// ============================================================
//  Loop
// ============================================================
void loop() {
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Failed to get time");
    delay(1000);
    return;
  }

  // 每秒刷新时间显示
  if (timeinfo.tm_sec  != lastSecond ||
      timeinfo.tm_min  != lastMinute ||
      timeinfo.tm_hour != lastHour   ||
      timeinfo.tm_mday != lastDay) {

    drawDateTime(&timeinfo);

    lastSecond = timeinfo.tm_sec;
    lastMinute = timeinfo.tm_min;
    lastHour   = timeinfo.tm_hour;
    lastDay    = timeinfo.tm_mday;

    Serial.printf("%04d-%02d-%02d %s %02d:%02d:%02d\n",
      timeinfo.tm_year+1900, timeinfo.tm_mon+1, timeinfo.tm_mday,
      (const char*[]){"Sun","Mon","Tue","Wed","Thu","Fri","Sat"}[timeinfo.tm_wday],
      timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
  }

  delay(200);
}
