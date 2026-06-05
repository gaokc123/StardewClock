#include <SPI.h>
#include <TFT_eSPI.h>

TFT_eSPI tft = TFT_eSPI();

void setup() {
  Serial.begin(115200);
  Serial.println("--- 正在初始化底层屏幕驱动 ---");
  Serial.println(">>> tft.init() 开始");  // ← 加这行
  tft.init();
  tft.init();
tft.setRotation(0);  // ← 改成0
tft.fillScreen(TFT_BLACK);
tft.drawFastHLine(0, 0, 128, TFT_RED);   // 第0行横线
tft.drawFastVLine(0, 0, 160, TFT_GREEN); // 第0列竖线
tft.fillRect(0, 0, 5, 5, TFT_WHITE);     // 左上角白块
  Serial.println("--- 初始化完成，准备测试控制 ---");
}

void loop() {
 
}