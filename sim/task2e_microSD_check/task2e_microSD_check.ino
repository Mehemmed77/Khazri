// Task 2e: check an SD log for incomplete windows, duplicates,
// out-of-order timestamps and missing windows.
// Columns: node_id,sent_ts_ms,speed,direction

#include <SPI.h>
#include <SD.h>

static const int      SD_SCK    = 12;
static const int      SD_MISO   = 13;
static const int      SD_MOSI   = 11;
static const int      SD_CS     = 9;
static const uint32_t SD_SPI_HZ = 1000000;

static const int      NODE_COUNT    = 16;
static const uint32_t ALL_NODES     = ((1UL << NODE_COUNT) - 1) << 1;  // bits 1..16
static const uint64_t WINDOW_MS     = 1000;
static const uint64_t GAP_LIMIT_MS  = 1500;  // a gap above this counts as missing windows

SPIClass sdSPI(FSPI);

static void halt(const char* msg) {
  Serial.println(msg);
  while (1) delay(1000);
}

void listCsvFiles() {
  File root = SD.open("/");
  Serial.println("\nCSV files on card:");
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    String name = f.name();
    if (!f.isDirectory() && name.endsWith(".csv"))
      Serial.printf("  %-16s %8u bytes\n", name.c_str(), (unsigned)f.size());
    f.close();
  }
  root.close();
}

String askFileName() {
  Serial.print("\nEnter file name (e.g. log_005.csv): ");
  while (!Serial.available()) delay(10);
  String name = Serial.readStringUntil('\n');
  name.trim();
  if (!name.startsWith("/")) name = "/" + name;
  Serial.println(name);
  return name;
}

void checkFile(const String& path) {
  File f = SD.open(path, FILE_READ);
  if (!f) { Serial.printf("FAIL: cannot open %s\n", path.c_str()); return; }

  f.readStringUntil('\n');                       // skip header

  uint32_t lines = 0, windows = 0, parseErrors = 0, rangeErrors = 0;
  uint32_t duplicates = 0, incomplete = 0, backwards = 0, missingWindows = 0;
  uint64_t firstTs = 0, prevTs = 0, curTs = 0;
  uint64_t minGap = UINT64_MAX, maxGap = 0;
  uint32_t mask = 0;

  auto closeWindow = [&]() {
    if (mask != ALL_NODES) {
      incomplete++;
      Serial.printf("  incomplete window ts=%llu mask=0x%05lX\n",
                    (unsigned long long)curTs, (unsigned long)mask);
    }
  };

  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;
    lines++;

    unsigned node; unsigned long long ts; float speed, dir;
    if (sscanf(line.c_str(), "%u,%llu,%f,%f", &node, &ts, &speed, &dir) != 4) {
      parseErrors++;
      Serial.printf("  parse error line %lu: %s\n", (unsigned long)lines, line.c_str());
      continue;
    }
    if (node < 1 || node > NODE_COUNT || speed < 0 || speed > 70 || dir < 0 || dir >= 360.01f) {
      rangeErrors++;
      Serial.printf("  out of range line %lu: %s\n", (unsigned long)lines, line.c_str());
    }

    if (windows == 0 || ts != curTs) {           // a new window starts
      if (windows > 0) {
        closeWindow();
        if (ts <= curTs) {
          backwards++;
          Serial.printf("  time went backwards: %llu -> %llu (%lld ms)\n",
                        (unsigned long long)curTs, ts, (long long)ts - (long long)curTs);
        } else {
          uint64_t gap = ts - curTs;
          if (gap < minGap) minGap = gap;
          if (gap > maxGap) maxGap = gap;
          if (gap > GAP_LIMIT_MS) missingWindows += (gap + WINDOW_MS / 2) / WINDOW_MS - 1;
        }
      } else {
        firstTs = ts;
      }
      prevTs = curTs;
      curTs = ts;
      mask = 0;
      windows++;
    }

    uint32_t bit = 1UL << node;
    if (mask & bit) {
      duplicates++;
      Serial.printf("  duplicate node %u in window ts=%llu\n", node, ts);
    }
    mask |= bit;
  }
  if (windows > 0) closeWindow();
  f.close();

  double durationS = (curTs - firstTs) / 1000.0;
  Serial.println("\n================ RESULT ================");
  Serial.printf("File            : %s\n", path.c_str());
  Serial.printf("Lines           : %lu\n", (unsigned long)lines);
  Serial.printf("Windows         : %lu (expected ~%.0f at 1 Hz)\n", (unsigned long)windows, durationS + 1);
  Serial.printf("Duration        : %.1f s\n", durationS);
  Serial.printf("Incomplete win. : %lu\n", (unsigned long)incomplete);
  Serial.printf("Duplicate nodes : %lu\n", (unsigned long)duplicates);
  Serial.printf("Time backwards  : %lu\n", (unsigned long)backwards);
  Serial.printf("Missing windows : %lu (gaps > %llu ms)\n", (unsigned long)missingWindows,
                (unsigned long long)GAP_LIMIT_MS);
  if (maxGap) Serial.printf("Window gap      : min %llu ms, max %llu ms\n",
                            (unsigned long long)minGap, (unsigned long long)maxGap);
  Serial.printf("Parse / range   : %lu / %lu\n", (unsigned long)parseErrors, (unsigned long)rangeErrors);
  bool pass = incomplete == 0 && duplicates == 0 && backwards == 0 &&
              missingWindows == 0 && parseErrors == 0 && rangeErrors == 0;
  Serial.println(pass ? ">>> PASS <<<" : ">>> FAIL <<<");
  Serial.println("========================================");
}

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("Task 2e SD log checker");

  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, sdSPI, SD_SPI_HZ))
    halt("FAIL: SD.begin() failed. Check card, wiring, CS = GPIO9.");
  Serial.setTimeout(60000);
}

void loop() {
  listCsvFiles();
  checkFile(askFileName());
}