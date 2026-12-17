// ==================== 1. CẤU HÌNH BLYNK ====================
#define BLYNK_TEMPLATE_ID   "TMPL6Dmeyja7e"
#define BLYNK_TEMPLATE_NAME "chuong trai thong minh"
#define BLYNK_AUTH_TOKEN    "nq3Og9SCfRES7LYLiK5CIbcbNZ2dPFeL"

#define BLYNK_PRINT Serial

// ==================== 2. KHAI BÁO THƯ VIỆN ====================
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include "DHT.h"
#include <ESP32Servo.h>

// ==================== 3. CẤU HÌNH WIFI ====================
char ssid[] = "kong";
char pass[] = "01234567";

// ==================== 4. PHÂN BỔ CHÂN PHẦN CỨNG ====================
#define PIN_DHT         15
#define DHTTYPE         DHT11
#define PIN_MQ2         34
#define PIN_BUZZER      25
#define PIN_SERVO       19

// 4 nút nhấn vật lý
#define PIN_BTN_FAN     18
#define PIN_BTN_SERVO   16
#define PIN_BTN_PUMP    4
#define PIN_BTN_LIGHT   5

// Điều khiển tải: HIGH = bật, LOW = tắt
#define PIN_RELAY_FAN   26
#define PIN_RELAY_PUMP  27
#define PIN_RELAY_LIGHT 32

// LED cảnh báo khí gas
#define PIN_LED_RED     21
#define PIN_LED_YELLOW  22
#define PIN_LED_GREEN   23

// ==================== 5. THIẾT LẬP NGƯỠNG ====================
const int GAS_THRESHOLD_WARN = 250;
const int GAS_THRESHOLD_DANGER = 450;
const float TEMP_THRESHOLD_HIGH = 32.0;

// ==================== 6. ĐỐI TƯỢNG VÀ BIẾN TOÀN CỤC ====================
DHT dht(PIN_DHT, DHTTYPE);
Servo myServo;
BlynkTimer timer;

bool manualBuzzer = false;
bool manualFan = false;
bool autoFanActive = false;
bool manualPump = false;
bool manualLight = false;

bool lastFanRelayState = false;

// Biến cảnh báo khí gas
bool gasAlertSent = false;
bool gasDangerActive = false;

// Trạng thái cho ăn V10
const char* feedStatus = "SAN SANG";

// Biến chống dội phím
int lastBtnFanState = HIGH;
int lastBtnServoState = HIGH;
int lastBtnPumpState = HIGH;
int lastBtnLightState = HIGH;

unsigned long lastDebounceTime = 0;

// Biến điều khiển Servo
bool isServoOpen = false;
unsigned long servoOpenTime = 0;

// ==================== 7. ĐIỀU KHIỂN QUẠT, CÒI VÀ LED ====================

// Điều khiển quạt tự động và thủ công
void applyFanState(bool forceSync) {

  bool targetFanState = autoFanActive || manualFan;

  // HIGH bật quạt, LOW tắt quạt
  digitalWrite(PIN_RELAY_FAN,
               targetFanState ? HIGH : LOW);

  bool changed = (targetFanState != lastFanRelayState);

  lastFanRelayState = targetFanState;

  // Đồng bộ trạng thái lên Blynk
  if (Blynk.connected() && (changed || forceSync)) {
    Blynk.virtualWrite(V5, targetFanState ? 1 : 0);
  }
}

// Điều khiển còi cảnh báo
void applyBuzzerState() {

  // Ưu tiên cảnh báo khí gas
  if (gasDangerActive) {
    tone(PIN_BUZZER, 3500);
  }
  else if (manualBuzzer) {
    tone(PIN_BUZZER, 2500);
  }
  else {
    noTone(PIN_BUZZER);
  }
}

// Điều khiển 3 LED cảnh báo khí gas
void updateGasTrafficLight(int gasVal) {

  // Mức an toàn: Gas < 250
  if (gasVal < GAS_THRESHOLD_WARN) {

    digitalWrite(PIN_LED_GREEN, HIGH);
    digitalWrite(PIN_LED_YELLOW, LOW);
    digitalWrite(PIN_LED_RED, LOW);
  }

  // Mức cảnh báo: Gas từ 250 đến 450
  else if (gasVal <= GAS_THRESHOLD_DANGER) {

    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW, HIGH);
    digitalWrite(PIN_LED_RED, LOW);
  }

  // Mức nguy hiểm: Gas > 450
  else {

    digitalWrite(PIN_LED_GREEN, LOW);
    digitalWrite(PIN_LED_YELLOW, LOW);
    digitalWrite(PIN_LED_RED, HIGH);
  }
}

// ==================== 8. ĐIỀU KHIỂN MÁNG ĂN SERVO ====================

void triggerServoFeed() {

  Serial.println("-> Thuc hien: Gat mo mang an!");

  // Mở máng ăn
  myServo.write(90);

  isServoOpen = true;
  servoOpenTime = millis();

  // Cập nhật trạng thái đang cho ăn
  feedStatus = "DANG CHO AN";

  if (Blynk.connected()) {

    Blynk.virtualWrite(V10, feedStatus);
    Blynk.virtualWrite(V0, 1);
  }
}

// Tự động đóng Servo sau 600ms
void handleServoClose() {

  if (isServoOpen &&
      (millis() - servoOpenTime >= 600)) {

    // Đóng máng ăn
    myServo.write(0);

    isServoOpen = false;

    // Cập nhật trạng thái cho ăn
    feedStatus = "DA CHO AN";

    if (Blynk.connected()) {

      Blynk.virtualWrite(V10, feedStatus);

      // Đưa nút cho ăn về OFF
      Blynk.virtualWrite(V0, 0);
    }

    Serial.println("-> Da cho an!");
  }
}

// ==================== 9. ĐỒNG BỘ KHI KẾT NỐI BLYNK ====================

BLYNK_CONNECTED() {

  Serial.println("-> Da ket noi may chu Blynk Cloud!");

  applyFanState(true);

  Blynk.virtualWrite(V6, manualPump ? 1 : 0);
  Blynk.virtualWrite(V9, manualLight ? 1 : 0);
  Blynk.virtualWrite(V3, manualBuzzer ? 1 : 0);

  Blynk.virtualWrite(V0, isServoOpen ? 1 : 0);
  Blynk.virtualWrite(V10, feedStatus);
}

// ==================== 10. NHẬN LỆNH TỪ BLYNK ====================

// Nút cho ăn V0
BLYNK_WRITE(V0) {

  if (param.asInt() == 1) {

    triggerServoFeed();
  }
}

// Nút điều khiển quạt V5
BLYNK_WRITE(V5) {

  manualFan = (param.asInt() == 1);

  applyFanState(true);

  Serial.printf("-> Blynk V5 (Quat): %s\n",
                lastFanRelayState ? "BAT" : "TAT");
}

// Nút điều khiển bơm V6
BLYNK_WRITE(V6) {

  manualPump = (param.asInt() == 1);

  // HIGH bật bơm, LOW tắt bơm
  digitalWrite(PIN_RELAY_PUMP,
               manualPump ? HIGH : LOW);

  Serial.printf("-> Blynk V6 (Bom): %s\n",
                manualPump ? "BAT" : "TAT");
}

// Nút điều khiển còi V3
BLYNK_WRITE(V3) {

  manualBuzzer = (param.asInt() == 1);

  applyBuzzerState();
}

// Nút điều khiển đèn V9
BLYNK_WRITE(V9) {

  manualLight = (param.asInt() == 1);

  // HIGH bật đèn, LOW tắt đèn
  digitalWrite(PIN_RELAY_LIGHT,
               manualLight ? HIGH : LOW);

  Serial.printf("-> Blynk V9 (Den): %s\n",
                manualLight ? "BAT" : "TAT");
}

// ==================== 11. ĐỌC 4 NÚT NHẤN VẬT LÝ ====================

void checkPhysicalButtons() {

  // Chống dội phím 150ms
  if (millis() - lastDebounceTime < 150) {

    return;
  }

  int readFan = digitalRead(PIN_BTN_FAN);
  int readServo = digitalRead(PIN_BTN_SERVO);
  int readPump = digitalRead(PIN_BTN_PUMP);
  int readLight = digitalRead(PIN_BTN_LIGHT);

  // ---------- Nút quạt GPIO18 ----------

  if (lastBtnFanState == HIGH && readFan == LOW) {

    lastDebounceTime = millis();

    manualFan = !lastFanRelayState;

    applyFanState(true);

    Serial.printf("-> Nut co Quat: %s\n",
                  lastFanRelayState ? "BAT" : "TAT");
  }

  lastBtnFanState = readFan;

  // ---------- Nút Servo GPIO16 ----------

  if (lastBtnServoState == HIGH && readServo == LOW) {

    lastDebounceTime = millis();

    triggerServoFeed();
  }

  lastBtnServoState = readServo;

  // ---------- Nút bơm GPIO4 ----------

  if (lastBtnPumpState == HIGH && readPump == LOW) {

    lastDebounceTime = millis();

    manualPump = !manualPump;

    digitalWrite(PIN_RELAY_PUMP,
                 manualPump ? HIGH : LOW);

    if (Blynk.connected()) {

      Blynk.virtualWrite(V6, manualPump ? 1 : 0);
    }

    Serial.printf("-> Nut co Bom: %s\n",
                  manualPump ? "BAT" : "TAT");
  }

  lastBtnPumpState = readPump;

  // ---------- Nút đèn GPIO5 ----------

  if (lastBtnLightState == HIGH && readLight == LOW) {

    lastDebounceTime = millis();

    manualLight = !manualLight;

    digitalWrite(PIN_RELAY_LIGHT,
                 manualLight ? HIGH : LOW);

    if (Blynk.connected()) {

      Blynk.virtualWrite(V9, manualLight ? 1 : 0);
    }

    Serial.printf("-> Nut co Den: %s\n",
                  manualLight ? "BAT" : "TAT");
  }

  lastBtnLightState = readLight;
}

// ==================== 12. ĐỌC CẢM BIẾN VÀ ĐIỀU KHIỂN TỰ ĐỘNG ====================

void sendSensorData() {

  // Đọc nhiệt độ và độ ẩm
  float h = dht.readHumidity();
  float t = dht.readTemperature();

  // Đọc tín hiệu ADC cảm biến MQ-2
  int rawGas = analogRead(PIN_MQ2);

  // Quy đổi ADC sang thang 0-1023
  int gasVal = map(rawGas, 0, 4095, 0, 1023);

  // ---------- Gửi dữ liệu lên Blynk ----------

  if (Blynk.connected()) {

    if (!isnan(h) && !isnan(t)) {

      Blynk.virtualWrite(V7, t);
      Blynk.virtualWrite(V16, h);
    }

    Blynk.virtualWrite(V8, gasVal);
  }

  // ---------- Cập nhật LED cảnh báo ----------

  updateGasTrafficLight(gasVal);

  // ---------- Kiểm tra ngưỡng ----------

  bool isGasDanger =
    (gasVal > GAS_THRESHOLD_DANGER);

  bool isTempHigh =
    (!isnan(t) && t >= TEMP_THRESHOLD_HIGH);

  bool shouldAutoFanOn =
    (isGasDanger || isTempHigh);

  // ---------- Điều khiển còi tự động ----------

  gasDangerActive = isGasDanger;

  applyBuzzerState();

  // ---------- Gửi cảnh báo về điện thoại ----------

  if (isGasDanger) {

    if (!gasAlertSent && Blynk.connected()) {

      Blynk.logEvent(
        "gas_alert",
        String("Canh bao! Khi gas vuot nguong! Gia tri: ")
        + gasVal
      );

      // Chống gửi thông báo liên tục
      gasAlertSent = true;
    }
  }
  else {

    // Cho phép gửi cảnh báo ở đợt vượt ngưỡng tiếp theo
    gasAlertSent = false;
  }

  // ---------- Điều khiển quạt tự động ----------

  // Quạt bật khi gas > 450 hoặc nhiệt độ >= 32°C
  autoFanActive = shouldAutoFanOn;

  applyFanState(false);

  // ---------- Hiển thị Serial Monitor ----------

  Serial.printf(
    "Nhiet do: %.1f *C | Do am: %.1f %% | Gas: %d | Quat: %s (AutoGas:%d, AutoTemp:%d) | WiFi: %s\n",
    t,
    h,
    gasVal,
    lastFanRelayState ? "BAT" : "TAT",
    isGasDanger ? 1 : 0,
    isTempHigh ? 1 : 0,
    WiFi.status() == WL_CONNECTED ? "OK" : "MAT"
  );
}

// ==================== 13. TỰ ĐỘNG KẾT NỐI LẠI ====================

void checkConnection() {

  // Kết nối lại Wi-Fi
  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("Dang ket noi lai Wi-Fi...");

    WiFi.begin(ssid, pass);
  }

  // Kết nối lại Blynk
  else if (!Blynk.connected()) {

    Serial.println("Dang ket noi lai Blynk Server...");

    Blynk.connect(1000);
  }
}

// ==================== 14. KHỞI TẠO HỆ THỐNG ====================

void setup() {

  Serial.begin(115200);

  // ---------- Cấu hình Relay ----------

  pinMode(PIN_RELAY_FAN, OUTPUT);
  pinMode(PIN_RELAY_PUMP, OUTPUT);
  pinMode(PIN_RELAY_LIGHT, OUTPUT);

  // Mặc định quạt, bơm và đèn đều tắt
  digitalWrite(PIN_RELAY_FAN, LOW);
  digitalWrite(PIN_RELAY_PUMP, LOW);
  digitalWrite(PIN_RELAY_LIGHT, LOW);

  // ---------- Cấu hình LED ----------

  pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_LED_YELLOW, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT);

  // ---------- Cấu hình còi ----------

  pinMode(PIN_BUZZER, OUTPUT);

  // ---------- Cấu hình 4 nút nhấn ----------

  pinMode(PIN_BTN_FAN, INPUT_PULLUP);
  pinMode(PIN_BTN_SERVO, INPUT_PULLUP);
  pinMode(PIN_BTN_PUMP, INPUT_PULLUP);
  pinMode(PIN_BTN_LIGHT, INPUT_PULLUP);

  // ---------- Khởi tạo DHT11 ----------

  dht.begin();

  // ---------- Khởi tạo Servo ----------

  myServo.setPeriodHertz(50);

  myServo.attach(PIN_SERVO, 500, 2400);

  myServo.write(0);

  // ---------- Còi báo khởi động ----------

  tone(PIN_BUZZER, 2000, 150);

  // ---------- Kết nối Wi-Fi ----------

  WiFi.mode(WIFI_STA);

  WiFi.begin(ssid, pass);

  // ---------- Cấu hình Blynk ----------

  Blynk.config(BLYNK_AUTH_TOKEN);

  // ---------- Khởi tạo Timer ----------

  // Đọc cảm biến mỗi 2 giây
  timer.setInterval(2000L, sendSensorData);

  // Quét nút nhấn mỗi 30ms
  timer.setInterval(30L, checkPhysicalButtons);

  // Kiểm tra kết nối mỗi 10 giây
  timer.setInterval(10000L, checkConnection);
}

// ==================== 15. VÒNG LẶP CHÍNH ====================

void loop() {

  // Duy trì kết nối Blynk
  if (WiFi.status() == WL_CONNECTED) {

    Blynk.run();
  }

  // Thực thi bộ định thời
  timer.run();

  // Kiểm tra thời gian đóng Servo
  handleServoClose();
}