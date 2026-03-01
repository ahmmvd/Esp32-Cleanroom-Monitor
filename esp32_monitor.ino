#include <WiFi.h>
#include <ThingSpeak.h>
#include <DHTesp.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ========== WiFi ==========
const char* ssid     = "";   //  WiFi
const char* password = "";

WiFiClient client;

// ========== ThingSpeak ==========
unsigned long myChannelNumber = ;          // your channel ID
const char*   myWriteAPIKey   = "";  // your write API key

// ========== DHT22 ==========
const int DHT_PIN = 15;   // DHT22 data pin
DHTesp dht;

// ========== OLED ==========
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// ========== Alarm outputs ==========
const int LED_PIN    = 2;
const int BUZZER_PIN = 4;

// ========== Shared data ==========
float g_temperature = 0.0f;
float g_humidity    = 0.0f;

// 0=OK, 1=TEMP LOW, 2=TEMP HIGH, 3=HUM LOW, 4=HUM HIGH, 5=MULTIPLE
int   g_alarmState  = 0;

// Typical pharma clean-room band
const float TEMP_MIN = 20.0f;
const float TEMP_MAX = 25.0f;
const float HUM_MIN  = 45.0f;
const float HUM_MAX  = 60.0f;

// ========== FreeRTOS task handles ==========
TaskHandle_t taskSensorHandle;
TaskHandle_t taskDisplayHandle;
TaskHandle_t taskUploadHandle;

// Simple label for each alarm state
const char* alarmLabel(int state) {
  switch (state) {
    case 0: return "OK";
    case 1: return "TEMP LOW";
    case 2: return "TEMP HIGH";
    case 3: return "HUM LOW";
    case 4: return "HUM HIGH";
    case 5: return "MULTIPLE";
    default: return "UNKNOWN";
  }
}

// -------- Sensor task: read DHT22 and evaluate alarm --------
void taskSensor(void *pvParameters) {
  for (;;) {
    TempAndHumidity data = dht.getTempAndHumidity();

    // Debug so you can see raw readings in Serial Monitor
    Serial.print("DHT -> T: ");
    Serial.print(data.temperature);
    Serial.print("  H: ");
    Serial.println(data.humidity);

    if (!isnan(data.temperature) && !isnan(data.humidity)) {
      g_temperature = data.temperature;
      g_humidity    = data.humidity;

      bool tLow  = (g_temperature <  TEMP_MIN);
      bool tHigh = (g_temperature >  TEMP_MAX);
      bool hLow  = (g_humidity    <  HUM_MIN);
      bool hHigh = (g_humidity    >  HUM_MAX);

      int outCount = (int)tLow + (int)tHigh + (int)hLow + (int)hHigh;

      if (outCount == 0) {
        g_alarmState = 0;
      } else if (outCount > 1) {
        g_alarmState = 5;
      } else if (tLow) {
        g_alarmState = 1;
      } else if (tHigh) {
        g_alarmState = 2;
      } else if (hLow) {
        g_alarmState = 3;
      } else if (hHigh) {
        g_alarmState = 4;
      }
    }

    vTaskDelay(pdMS_TO_TICKS(2000)); // read every 2 s
  }
}

// -------- Display task: OLED + LED/buzzer --------
void taskDisplay(void *pvParameters) {
  for (;;) {
    display.clearDisplay();
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);

    display.setCursor(0, 0);
    display.print("CLEAN ROOM MONITOR");

    display.setCursor(0, 16);
    display.print("Temp: ");
    display.print(g_temperature, 1);
    display.print(" C");

    display.setCursor(0, 28);
    display.print("Humi: ");
    display.print(g_humidity, 1);
    display.print(" %");

    display.setCursor(0, 42);
    display.print("State: ");
    display.print(alarmLabel(g_alarmState));

    display.display();

    // Simple alarm behaviour: LED + short beep when not OK
    if (g_alarmState == 0) {
      digitalWrite(LED_PIN, LOW);
      digitalWrite(BUZZER_PIN, LOW);
    } else {
      digitalWrite(LED_PIN, HIGH);
      digitalWrite(BUZZER_PIN, HIGH);
      vTaskDelay(pdMS_TO_TICKS(200));
      digitalWrite(BUZZER_PIN, LOW);
    }

    vTaskDelay(pdMS_TO_TICKS(800)); // roughly 1 s total loop
  }
}

// -------- Upload task: send data to ThingSpeak --------
void taskUpload(void *pvParameters) {
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      WiFi.begin(ssid, password);
      uint8_t retries = 0;
      while (WiFi.status() != WL_CONNECTED && retries < 20) {
        delay(500);
        retries++;
      }
    }

    ThingSpeak.setField(1, g_temperature);
    ThingSpeak.setField(2, g_humidity);
    ThingSpeak.setField(3, g_alarmState);

    int httpCode = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
    Serial.print("ThingSpeak HTTP code: ");
    Serial.println(httpCode);   // 200 = OK

    // Respect 15 s minimum update interval for free tier
    vTaskDelay(pdMS_TO_TICKS(20000));
  }
}

// -------- Setup --------
void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  // DHT22 configuration
  dht.setup(DHT_PIN, DHTesp::DHT22);

  // OLED init
  Wire.begin();
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED init failed");
    while (true) { delay(100); }
  }
  display.clearDisplay();
  display.display();

  // WiFi connect
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
  Serial.println(WiFi.localIP());

  // ThingSpeak client
  ThingSpeak.begin(client);

  // Create tasks
  xTaskCreatePinnedToCore(taskSensor,  "SensorTask",   4096, NULL, 1, &taskSensorHandle,  1);
  xTaskCreatePinnedToCore(taskDisplay, "DisplayTask",  4096, NULL, 1, &taskDisplayHandle, 1);
  xTaskCreatePinnedToCore(taskUpload,  "UploadTask",   4096, NULL, 1, &taskUploadHandle,  1);
}

void loop() {
  // Work is done in the tasks
}
