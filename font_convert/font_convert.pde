void setup() {
  // 直接用 createFont + 内置保存方法
  // Processing 4.x 正确写法
  
  PFont font16 = createFont("PressStart2P-Regular.ttf", 16, true);
  String path16 = sketchPath("") + "PressStart2P16.vlw";
  font16.save(createOutput(path16));
  println("16px 完成: " + path16);
  
  PFont font10 = createFont("PressStart2P-Regular.ttf", 10, true);
  String path10 = sketchPath("") + "PressStart2P10.vlw";
  font10.save(createOutput(path10));
  println("10px 完成: " + path10);
  
  println("全部完成！");
  exit();
}

void draw() {}
