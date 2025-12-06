// ====== THÔNG TIN BLYNK ======
#define BLYNK_TEMPLATE_ID "TMPL6aGlPKebX"
#define BLYNK_TEMPLATE_NAME "Cảnh báo Không khí"
#define BLYNK_AUTH_TOKEN "8k1Oq5cTDwakXptO-UHjBCSFheD_F3iw"

// ====== THÔNG TIN HIVEMQ (ĐÃ ĐỔI SANG BROKER CÔNG CỘNG) ======
#define HIVEMQ_SERVER "broker.hivemq.com"
#define HIVEMQ_PORT 1883
// (Không cần Tên người dùng / Mật khẩu)

// === Các Topic (Kênh) MQTT ===
// Dùng topic (chủ đề) độc đáo của riêng bạn
#define TOPIC_NHIETDO "long_canhbao_khongkhi/nhietdo"
#define TOPIC_DOAM "long_canhbao_khongkhi/doam"
#define TOPIC_KHONGKHI "long_canhbao_khongkhi/khongkhi"
#define TOPIC_TRANGTHAI "long_canhbao_khongkhi/trangthai"

// =====================================

#define BLYNK_PRINT Serial
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <DHT.h>
#include <PubSubClient.h> 

// ====== Cấu hình Cảm biến & Cảnh báo ======
#define DHTPIN 21       // Chân DATA của DHT22
#define DHTTYPE DHT22
#define MQ135_PIN 34    // Chân Analog của MQ-135
#define LED_PIN 22      // Chân LED cảnh báo
#define BUZZER_PIN 23   // Chân còi Buzzer

const int AIR_QUALITY_BAD_THRESHOLD = 1800;
const int AIR_QUALITY_GOOD_THRESHOLD = 1000;

// ====== Cấu hình WiFi (cho Wokwi) ======
const char* ssid = "Wokwi-GUEST";
const char* password = "";

DHT dht(DHTPIN, DHTTYPE);
BlynkTimer timer;

WiFiClient espClient;
PubSubClient mqttClient(espClient); 

bool isAlarmActive = false;

// === HIVEMQ === Hàm kết nối HiveMQ (ĐÃ SỬA)
void setup_hivemq() {
  mqttClient.setServer(HIVEMQ_SERVER, HIVEMQ_PORT);
  Serial.println("Dang ket noi den HiveMQ (Cong cong)...");
  
  // Kết nối không cần Tên người dùng / Mật khẩu
  if (mqttClient.connect("Wokwi_ESP32_Client_Public")) {
    Serial.println("Da ket noi HiveMQ!");
  } else {
    Serial.print("Loi ket noi HiveMQ, rc=");
    Serial.print(mqttClient.state());
    Serial.println(" Thu lai sau 5 giay");
  }
}

// ====== HÀM KIỂM TRA CẢNH BÁO ======
void checkAlarms(int airValue) {
  if (airValue > AIR_QUALITY_BAD_THRESHOLD) {
    // --- Trạng thái Tệ (Bad) ---
    Serial.printf("!!! CANH BAO: Gia tri %d vuot nguong %d\n", airValue, AIR_QUALITY_BAD_THRESHOLD);
    digitalWrite(LED_PIN, HIGH);
    digitalWrite(BUZZER_PIN, HIGH);
    
    Blynk.virtualWrite(V3, "Tệ");
    mqttClient.publish(TOPIC_TRANGTHAI, "Tệ"); 

    if (!isAlarmActive) {
      Blynk.logEvent("alert", "Canh bao! Chat luong khong khi kem!");
      isAlarmActive = true;
    }
  } else if (airValue > AIR_QUALITY_GOOD_THRESHOLD) {
    // --- Trạng thái Bình thường (Normal) ---
    digitalWrite(LED_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
    
    Blynk.virtualWrite(V3, "Bình thường");
    mqttClient.publish(TOPIC_TRANGTHAI, "Bình thường"); 
    
    isAlarmActive = false;
  } else {
    // --- Trạng thái Tốt (Good) ---
    digitalWrite(LED_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);
    
    Blynk.virtualWrite(V3, "Tốt");
    mqttClient.publish(TOPIC_TRANGTHAI, "Tốt"); 

    isAlarmActive = false;
  }
}

// ====== Hàm đọc cảm biến & Gửi dữ liệu (5 giây/lần) ======
void sendSensorData() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  int airValue = analogRead(MQ135_PIN);

  if (isnan(h) || isnan(t)) {
    Serial.println("Loi doc DHT22!");
    return;
  }

  Serial.printf("Nhiet do: %.1f *C | Do am: %.1f %% | Khong khi: %d\n", t, h, airValue);

  // --- Gửi dữ liệu lên BLYNK ---
  Blynk.virtualWrite(V0, t);
  Blynk.virtualWrite(V1, h);
  Blynk.virtualWrite(V2, airValue);

  // --- Gửi dữ liệu lên HIVEMQ ---
  char tempStr[8];
  char humStr[8];
  char airStr[8];
  dtostrf(t, 1, 2, tempStr);
  dtostrf(h, 1, 2, humStr);
  itoa(airValue, airStr, 10);
  
  mqttClient.publish(TOPIC_NHIETDO, tempStr);
  mqttClient.publish(TOPIC_DOAM, humStr);
  mqttClient.publish(TOPIC_KHONGKHI, airStr);

  // --- Kiểm tra cảnh báo (hàm này sẽ gửi trạng thái lên cả 2) ---
  checkAlarms(airValue);
}

// ====== Khởi tạo ======
void setup() {
  Serial.begin(115200);
  Serial.println("Khoi dong He thong Canh bao Khong khi...");

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  dht.begin();

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, password);
  setup_hivemq(); // Kết nối HiveMQ công cộng

  timer.setInterval(1000L, sendSensorData);
}

// ====== Vòng lặp chính ======
void loop() {
  Blynk.run(); 
  
  if (!mqttClient.connected()) {
    setup_hivemq();
  }
  mqttClient.loop();
  
  timer.run();
}