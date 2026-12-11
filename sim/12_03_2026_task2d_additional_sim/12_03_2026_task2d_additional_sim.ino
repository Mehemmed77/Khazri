// The purpose of this script/simulation is to test task2d to 
// check whether it had any duplicates or missing readings

#include <SPI.h>
#include <SD.h>

static const int      SD_SCK    = 12;
static const int      SD_MISO   = 13;
static const int      SD_MOSI   = 11;
static const int      SD_CS     = 9;
static const uint32_t SD_SPI_HZ = 1000000;      // 4 MHz: safe for jumper wires

SPIClass sdSPI(FSPI);
File logFile;
const char* logPath = "/log_005.csv";

static void halt(const char* msg) {
  Serial.println(msg);
  while(1) delay(1000); 
}

void testOrdering() {
  File f = SD.open(logPath, FILE_READ);
  if(!f) halt("FAIL: could not reopen log file for reading");

  f.readStringUntil('\n');
  long expected = 0, value = 0, gaps = 0;
  bool inSeq = true;
  int c;

  while((c = f.read()) >= 0) {
    if (c == ',') inSeq = false;
    else if(c == '\n') {
      if (value != expected) {
        gaps++;
        Serial.printf("seq %ld, expected %ld\n", value, expected);
      }
      expected = value + 1; value = 0; inSeq = true;
    }

    else if(inSeq && c >= '0' && c <= '9') {
      value = value * 10 + (c - '0');
    }
  }
  f.close();
  Serial.printf("lines checked: %ld, gaps/out-of-order: %ld\n", expected, gaps);
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("Task 2d additional test");

  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, sdSPI, SD_SPI_HZ)) {
      halt("FAIL: SD.begin() failed.\n"
            "  - Is the card inserted and FAT32-formatted?\n"
            "  - Check MISO/MOSI are not swapped, CS = GPIO9, 3.3 V and GND.\n"
            "  - Try a lower SD_SPI_HZ (e.g. 1000000).");
  }
}

void loop() {
  testOrdering();
  while(1) {
    delay(1000);
  }
}
