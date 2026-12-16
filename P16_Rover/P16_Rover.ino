#include "Board.h"
#include "Panel.h"
#include "Page.h"
#include "Drive.h"

void state() {
  drive::Status s = drive::snapshot();
  char json[90];
  snprintf(json, sizeof(json), "{\"ok\":%d,\"lock\":%d,\"dir\":%d,\"speed\":%d}",
           s.ok, s.locked, s.dir, s.speed);
  respond(json);
}

void control() {
  String op = http.arg("op");
  if (op == "stop") drive::stop();
  else if (op == "arm") {
    int key = drive::arm();
    if (!key) return reject("检查停车键和驱动器配置");
    char reply[32];
    snprintf(reply, sizeof(reply), "{\"key\":%d}", key);
    return respond(reply);
  } else if (op == "go") {
    int key, dir, speed;
    if (!numberArg("key", 1, 9999999, key) || !numberArg("dir", 1, 4, dir) ||
        !numberArg("speed", 30, 75, speed)) return reject("参数错误");
    if (!drive::go(key, dir, speed)) return reject("已停车，松手后重试");
  } else return reject("未知指令");
  state();
}

void setup() {
  Serial.begin(115200);
  drive::begin();
  beginPanel(PAGE, state, control);
}

void loop() {
  http.handleClient();
  delay(2);
}
