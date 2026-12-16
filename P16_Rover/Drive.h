#include <esp_random.h>
#pragma once

// A 是左轮，B 是右轮。上电和故障时 nSLEEP 保持低。
namespace drive {
constexpr int SLEEP_PIN = 21, STOP_PIN = 32;
constexpr uint8_t PINS[] = {16, 17, 18, 19};
constexpr uint32_t TIMEOUT = 450, MAX_RUN = 8000;
constexpr bool REVERSE_L = false, REVERSE_R = false;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
struct Status {
  bool ok = false, locked = false;
  int dir = 0, speed = 0, key = 0;
  uint32_t started = 0, last = 0;
};
Status s;
int counter = 0;

inline void resetMotion() {
  s.dir = s.speed = s.key = 0;
}
inline void check(uint32_t now) {
  s.locked = digitalRead(STOP_PIN) == LOW;
  if (!s.ok || s.locked || (s.key && (now - s.last >= TIMEOUT || now - s.started >= MAX_RUN)))
    resetMotion();
}

inline Status snapshot() {
  portENTER_CRITICAL(&mux);
  check(millis());
  Status result = s;
  portEXIT_CRITICAL(&mux);
  return result;
}

inline void stop() {
  portENTER_CRITICAL(&mux);
  resetMotion();
  portEXIT_CRITICAL(&mux);
}

// 每次按下都先申请新许可，许可到期后旧指令不能重新启动车轮。
inline int arm() {
  portENTER_CRITICAL(&mux);
  uint32_t now = millis();
  check(now);
  resetMotion();
  if (s.ok && !s.locked) {
    counter = (counter % 9999999) + 1;
    s.key = counter;
    s.started = s.last = now;
  }
  int key = s.key;
  portEXIT_CRITICAL(&mux);
  return key;
}
inline bool go(int key, int dir, int speed) {
  portENTER_CRITICAL(&mux);
  uint32_t now = millis();
  check(now);
  bool valid = s.key && s.key == key && (!s.dir || s.dir == dir);
  if (valid) {
    s.last = now;
    s.dir = dir;
    s.speed = speed;
  }
  portEXIT_CRITICAL(&mux);
  return valid;
}

inline void wheel(int a, int b, int v) {
  ledcWrite(a, v > 0 ? v : 0);
  ledcWrite(b, v < 0 ? -v : 0);
}

inline void task(void *) {
  int oldDir = 0, oldSpeed = 0, oldKey = 0;
  for (;;) {
    Status cmd = snapshot();
    // 首次驱动前留出 80 ms 的零输出间隔，换向时先休眠。
    if (millis() - cmd.started < 80) cmd.dir = 0;
    if (cmd.dir != oldDir || cmd.speed != oldSpeed || cmd.key != oldKey) {
      digitalWrite(SLEEP_PIN, LOW);
      int duty = cmd.speed * 255 / 100;
      int l = cmd.dir == 1 || cmd.dir == 4 ? duty : -duty;
      int r = cmd.dir == 1 || cmd.dir == 3 ? duty : -duty;
      wheel(PINS[0], PINS[1], cmd.dir ? (REVERSE_L ? -l : l) : 0);
      wheel(PINS[2], PINS[3], cmd.dir ? (REVERSE_R ? -r : r) : 0);
      if (cmd.dir) digitalWrite(SLEEP_PIN, HIGH);
      oldDir = cmd.dir;
      oldSpeed = cmd.speed;
      oldKey = cmd.key;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
inline void begin() {
  pinMode(STOP_PIN, INPUT_PULLUP);
  pinMode(SLEEP_PIN, OUTPUT);
  digitalWrite(SLEEP_PIN, LOW);
  for (uint8_t pin : PINS) {
    if (!ledcAttach(pin, 18000, 8)) return;
    ledcWrite(pin, 0);
  }
  counter = esp_random() % 9999999;
  s.ok = true;
  if (xTaskCreate(task, "wheelWatch", 4096, nullptr, 3, nullptr) != pdPASS) s.ok = false;
}
}
