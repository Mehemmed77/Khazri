#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <SPI.h>
#include <SD.h>
#include <time.h>
#include <secrets.h>
#include <WiFi.h>
#include <HTTPClient.h>

#define INIT_WIND_SPEED 5
#define INIT_WIND_DIRECTION 180
#define SPEED_STEP 0.2f   // m/s per tick
#define DIR_STEP   3.0f   // degrees per tick
#define NODE_COUNT 16

typedef struct {
  float wind_speed; //m/s
  float wind_direction; // degree
  uint64_t timestamp; // milliseconds
  uint8_t node_id; // count
} WindRecord;

static const int TIME_START_INDEX = 8;
static const int TIME_LENGTH = 9;

static const int DATE_START_INDEX = 54;
static const int DATE_LENGTH = 6;

static const int      SD_SCK    = 12;
static const int      SD_MISO   = 13;
static const int      SD_MOSI   = 11;
static const int      SD_CS     = 9;
static const uint32_t SD_SPI_HZ = 1000000;

static const int UART_TX = 17;
static const int UART_RX = 18;
static const int UART_BAUD = 9600;

hw_timer_t *timer = NULL;
volatile uint8_t sample_count = 0;
volatile bool tick = false;

float speed[NODE_COUNT];
float dir[NODE_COUNT];

float sum_speed[NODE_COUNT];
float sum_sin[NODE_COUNT];
float sum_cos[NODE_COUNT];

WindRecord records[NODE_COUNT];
HTTPClient http;

static String line;
static uint64_t gps_ms = 0;        // Unix ms from the last valid RMC
static uint32_t gps_local = 0;     // millis() when it arrived

SPIClass sdSPI(FSPI);
File logFile;
char logPath[32];

// -------------- TIMER --------------
void ARDUINO_ISR_ATTR onTimer() {
  // Simulating Sampling
  tick = true;
}
// -------------- TIMER --------------

// ------------------- HELPERS ----------------------
float rand_unit() {// returns a value in [-1.0, +1.0]
  return (esp_random() / (float)UINT32_MAX) * 2.0f - 1.0f;
}

static void halt(const char *msg)
{
    Serial.println(msg);
    while (true) delay(1000);
}

uint64_t nmeaToUnixMs(String date, String t) {
  struct tm tm = {};
  tm.tm_mday = (date[0]-'0')*10 + (date[1]-'0');
  tm.tm_mon  = (date[2]-'0')*10 + (date[3]-'0') - 1;    // 0-11
  tm.tm_year = (date[4]-'0')*10 + (date[5]-'0') + 100;  // years since 1900 → 2026
  tm.tm_hour = (t[0]-'0')*10 + (t[1]-'0');
  tm.tm_min  = (t[2]-'0')*10 + (t[3]-'0');
  tm.tm_sec  = (t[4]-'0')*10 + (t[5]-'0');
  int cs     = (t[7]-'0')*10 + (t[8]-'0');              // centiseconds after '.'

  return (int64_t)mktime(&tm) * 1000 + cs * 10;
}

static String field(const String& s, int k) {
  int start = 0;
  for (int i = 0; i < k; i++) {
    start = s.indexOf(',', start) + 1;
    if (start == 0) return "";
  }
  int end = s.indexOf(',', start);
  return s.substring(start, end < 0 ? s.length() : end);
}

void poll_GPS() {
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '\r') continue;
    if (c != '\n') { if (line.length() < 120) line += c; continue; }

    if (line.startsWith("$GPRMC") && field(line, 2) == "A") {
      String t = field(line, 1), d = field(line, 9);
      if (t.length() >= 9 && d.length() == 6) {
        gps_ms = nmeaToUnixMs(d, t);
        gps_local = millis();
      }
    }
    line = "";                     // always reset, whatever the sentence was
  }
}

void save_to_microSD() {
  for(int i = 0; i < NODE_COUNT; i++) {
    logFile.printf("%u,%llu,%.2f,%.1f\n",
                  records[i].node_id,
                  (unsigned long long)records[i].timestamp,
                  records[i].wind_speed,
                  records[i].wind_direction);
  }
  logFile.flush();
}
// ------------------- HELPERS ----------------------

// ------------------- SETUP ------------------------
void setup_microSD(void) {
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, sdSPI, SD_SPI_HZ)) {
      halt("FAIL: SD.begin() failed.\n"
            "  - Is the card inserted and FAT32-formatted?\n"
            "  - Check MISO/MOSI are not swapped, CS = GPIO9, 3.3 V and GND.\n"
            "  - Try a lower SD_SPI_HZ (e.g. 1000000).");
  }

  for(int i = 0; i < 1000; i++) {
    snprintf(logPath, sizeof(logPath), "/log_%03d.csv", i);
    if(!SD.exists(logPath)) break;
  }

  logFile = SD.open(logPath, FILE_WRITE);
  if (!logFile) halt("FAIL: could not create log file");
  logFile.println("node_id,sent_ts_ms,speed,direction");
  logFile.flush();
}

void setup_GPS() {
  setenv("TZ", "UTC0", 1); tzset();                     // once at startup is enough
  Serial1.begin(UART_BAUD, SERIAL_8N1, UART_RX, UART_TX);
  delay(500);
}

void setup_WiFi() {
  WiFi.begin(SSID, PASS);
  while (WiFi.status() != WL_CONNECTED) { delay(200); Serial.print("."); }
}

void setup_Timer() {
  timer = timerBegin(1000);

  timerAttachInterrupt(timer, &onTimer);

  timerAlarm(timer, 250, true, 0);
}

uint64_t get_GPS_time() {
  if (gps_ms == 0 || millis() - gps_local > 2000) return 0;
  return gps_ms + (millis() - gps_local);
}

void init() {
  for (int i = 0; i < NODE_COUNT; i++) {
    speed[i] = INIT_WIND_SPEED;
    dir[i]   = INIT_WIND_DIRECTION;
  }
}
// ------------------- SETUP ------------------------

void sample_wind_values() {
  for(int i = 0; i < NODE_COUNT; i++) {
    speed[i] += SPEED_STEP * rand_unit();
    if (speed[i] < 0) speed[i] = 0;

    dir[i] += DIR_STEP * rand_unit();
    if (dir[i] >= 360) dir[i] -= 360;
    if (dir[i] < 0)    dir[i] += 360;

    sum_speed[i] += speed[i];

    float rad = dir[i] * PI / 180.0f;   // degrees → radians
    sum_sin[i] += sinf(rad);
    sum_cos[i] += cosf(rad);
  }
}

static void reset_window() {
  sample_count = 0;
  memset(sum_speed, 0, sizeof(sum_speed));
  memset(sum_sin,   0, sizeof(sum_sin));
  memset(sum_cos,   0, sizeof(sum_cos));
}

void send_and_reset() {
  uint64_t ts = get_GPS_time();
  if (ts == 0 || sample_count == 0) {   // no valid time or no samples: skip this window
    Serial.println("no samples or Invalid GPS time");
    reset_window();
    return;
  }

  char body[1536];
  size_t n = snprintf(body, sizeof(body), "[");

  for (int i = 0; i < NODE_COUNT && n < sizeof(body); i++) {
    records[i].wind_speed = sum_speed[i] / sample_count;
    float d = atan2f(sum_sin[i], sum_cos[i]) * 180.0f / PI;
    records[i].wind_direction = (d < 0) ? d + 360 : d;
    records[i].timestamp = ts;
    records[i].node_id   = i + 1;

    n += snprintf(body + n, sizeof(body) - n,
        "%s{\"node_id\":%u,\"ts_ms\":%llu,\"speed\":%.2f,\"direction\":%.1f}",
        i ? "," : "", records[i].node_id,
        (unsigned long long)records[i].timestamp,
        records[i].wind_speed, records[i].wind_direction);
  }

  if (n + 2 > sizeof(body)) {
    Serial.println("body truncated");
    reset_window();
    return;
  }
  snprintf(body + n, sizeof(body) - n, "]");

  http.begin(String("http://") + TARGET_IP + ":" + TARGET_PORT + "/records");
  http.addHeader("Content-Type", "application/json");
  int code = http.POST(body);
  if (code != 201) Serial.printf("POST failed: %d\n", code);
  http.end();

  save_to_microSD();

  reset_window();
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("Task 2e simulation");

  setup_microSD();
  Serial.println("MicroSD is set");
  
  setup_GPS();
  Serial.println("GPS is set");

  setup_WiFi();
  Serial.println("WiFi is set");

  setup_Timer();
  Serial.println("Timer is set");

  init();
  Serial.println("init");
}

void loop() {
  poll_GPS();
  if(!tick) return;
  tick = false;
  sample_count++;
  sample_wind_values();

  if(sample_count >= 4) send_and_reset();
}
