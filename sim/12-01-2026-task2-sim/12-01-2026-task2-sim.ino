// // =============================================================================
// // Khazri - Task 2c (#10): microSD logging test
// // Logs one line per second for 10 minutes, then reads the file back and
// // checks that it holds ~600 lines.
// // Board: ESP32-S3-DevKitC-1, microSD on SPI2 (FSPI)
// // =============================================================================
// #include <SPI.h>
// #include <SD.h>

// // ----------------------------- SPI2 (FSPI) wiring ----------------------------
// static const int      SD_SCK    = 12;
// static const int      SD_MISO   = 13;
// static const int      SD_MOSI   = 11;
// static const int      SD_CS     = 9;
// static const uint32_t SD_SPI_HZ = 1000000;      // 4 MHz: safe for jumper wires

// // ----------------------------- Test parameters -------------------------------
// static const uint32_t LOG_PERIOD_MS    = 1000;               // 1 line per second
// static const uint32_t TEST_DURATION_MS = 10UL * 60UL * 1000UL; // 10 minutes
// static const uint32_t FLUSH_EVERY      = 10;                 // flush every N lines
// static const uint32_t EXPECTED_LINES   = TEST_DURATION_MS / LOG_PERIOD_MS;

// SPIClass sdSPI(FSPI);
// File     logFile;
// char     logPath[32];

// uint32_t startMs      = 0;
// uint32_t nextMs       = 0;
// uint32_t linesWritten = 0;
// uint32_t writeErrors  = 0;
// uint32_t maxWriteUs   = 0;
// bool     running      = false;

// // -----------------------------------------------------------------------------
// static void halt(const char *msg)
// {
//     Serial.println(msg);
//     while (true) delay(1000);
// }

// static void finishTest()
// {
//     logFile.close();
//     running = false;
//     uint32_t elapsed = millis() - startMs;

//     // Read the file back and count data lines (header excluded).
//     File f = SD.open(logPath, FILE_READ);
//     if (!f) halt("FAIL: could not reopen log file for reading");

//     uint32_t newlines = 0;
//     uint8_t  buf[256];
//     while (f.available()) {
//         int n = f.read(buf, sizeof(buf));
//         if (n <= 0) break;
//         for (int i = 0; i < n; i++) if (buf[i] == '\n') newlines++;
//     }
//     size_t fileBytes = f.size();
//     f.close();
//     uint32_t dataLines = newlines > 0 ? newlines - 1 : 0;   // minus header

//     Serial.println();
//     Serial.println("================ RESULT ================");
//     Serial.printf("File           : %s (%u bytes)\n", logPath, (unsigned)fileBytes);
//     Serial.printf("Elapsed        : %.1f s\n", elapsed / 1000.0);
//     Serial.printf("Lines written  : %u\n", (unsigned)linesWritten);
//     Serial.printf("Lines read back: %u (expected %u)\n", (unsigned)dataLines, (unsigned)EXPECTED_LINES);
//     Serial.printf("Write errors   : %u\n", (unsigned)writeErrors);
//     Serial.printf("Slowest write  : %.1f ms\n", maxWriteUs / 1000.0);

//     bool pass = (writeErrors == 0) &&
//                 (dataLines == linesWritten) &&
//                 (dataLines + 1 >= EXPECTED_LINES) && (dataLines <= EXPECTED_LINES + 1);
//     Serial.println(pass ? ">>> PASS <<<" : ">>> FAIL <<<");
//     Serial.println("========================================");
// }

// // -----------------------------------------------------------------------------
// void setup()
// {
//     Serial.begin(115200);
//     delay(1500);
//     Serial.println("\nKhazri SD logging test (Task 2c)");

//     sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
//     if (!SD.begin(SD_CS, sdSPI, SD_SPI_HZ)) {
//         halt("FAIL: SD.begin() failed.\n"
//              "  - Is the card inserted and FAT32-formatted?\n"
//              "  - Check MISO/MOSI are not swapped, CS = GPIO9, 3.3 V and GND.\n"
//              "  - Try a lower SD_SPI_HZ (e.g. 1000000).");
//     }

//     const char *type = "UNKNOWN";
//     switch (SD.cardType()) {
//         case CARD_NONE: halt("FAIL: no SD card detected"); break;
//         case CARD_MMC:  type = "MMC";  break;
//         case CARD_SD:   type = "SDSC"; break;
//         case CARD_SDHC: type = "SDHC/SDXC"; break;
//         default: break;
//     }
//     Serial.printf("Card type: %s, size: %llu MB\n", type, SD.cardSize() / (1024ULL * 1024ULL));

//     // Pick a fresh file name so earlier runs are never overwritten.
//     for (int i = 0; i < 1000; i++) {
//         snprintf(logPath, sizeof(logPath), "/log_%03d.csv", i);
//         if (!SD.exists(logPath)) break;
//     }

//     logFile = SD.open(logPath, FILE_WRITE);
//     if (!logFile) halt("FAIL: could not create log file");
//     logFile.println("seq,elapsed_ms");
//     logFile.flush();

//     Serial.printf("Logging to %s: 1 line/s for %u s...\n", logPath, (unsigned)(TEST_DURATION_MS / 1000));
//     startMs = millis();
//     nextMs  = startMs;
//     running = true;
// }

// void loop()
// {
//     if (!running) { delay(1000); return; }

//     uint32_t now = millis();
//     if ((int32_t)(now - nextMs) < 0) return;          // not time yet

//     if (now - startMs >= TEST_DURATION_MS) {          // 10 minutes done
//         finishTest();
//         return;
//     }

//     uint32_t t0 = micros();
//     size_t n = logFile.printf("%u,%u\n", (unsigned)linesWritten, (unsigned)(now - startMs));
//     if (++linesWritten % FLUSH_EVERY == 0) logFile.flush();
//     uint32_t dt = micros() - t0;

//     if (n == 0) writeErrors++;
//     if (dt > maxWriteUs) maxWriteUs = dt;

//     if (linesWritten % 60 == 0) {
//         Serial.printf("  %2u min: %u lines, errors %u, slowest write %.1f ms\n",
//                       (unsigned)(linesWritten / 60), (unsigned)linesWritten,
//                       (unsigned)writeErrors, maxWriteUs / 1000.0);
//     }

//     nextMs += LOG_PERIOD_MS;   // fixed schedule: no drift from write time
// }
// =============================================================================
// Khazri - SD card diagnostic (Task 2c)
// Tests the card step by step to find out WHY SD.begin() fails:
//   1) MISO idle level         -> is the MISO line connected / not shorted?
//   2) Raw CMD0 at 400 kHz     -> does the card answer at all? (wiring/power)
//   3) SD.begin() at 3 speeds  -> filesystem / speed problem?
//   4) Write + read-back test  -> card fully usable?
// =============================================================================
#include <SPI.h>
#include <SD.h>

static const int SD_SCK  = 12;
static const int SD_MISO = 13;
static const int SD_MOSI = 11;
static const int SD_CS   = 9;

SPIClass sdSPI(FSPI);

// Send CMD0 (GO_IDLE_STATE) by hand. A healthy card answers 0x01.
static uint8_t sendCmd0()
{
    sdSPI.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
    digitalWrite(SD_CS, HIGH);
    for (int i = 0; i < 10; i++) sdSPI.transfer(0xFF);   // 80 wake-up clocks, CS high

    digitalWrite(SD_CS, LOW);
    const uint8_t cmd0[6] = {0x40, 0x00, 0x00, 0x00, 0x00, 0x95};
    for (int i = 0; i < 6; i++) sdSPI.transfer(cmd0[i]);

    uint8_t r = 0xFF;
    for (int i = 0; i < 10 && r == 0xFF; i++) r = sdSPI.transfer(0xFF);

    digitalWrite(SD_CS, HIGH);
    sdSPI.transfer(0xFF);
    sdSPI.endTransaction();
    return r;
}

void setup()
{
    Serial.begin(115200);
    delay(1500);
    Serial.println("\n========== SD DIAGNOSTIC ==========");

    // ---------- 1) MISO idle level ----------
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);                 // card deselected -> it releases MISO
    pinMode(SD_MISO, INPUT);
    int high = 0;
    for (int i = 0; i < 100; i++) { high += digitalRead(SD_MISO); delay(1); }
    Serial.printf("1) MISO idle: HIGH %d/100 samples -> ", high);
    if (high == 100)    Serial.println("OK (pulled up)");
    else if (high == 0) Serial.println("STUCK LOW: MISO shorted to GND or on the wrong pin?");
    else                Serial.println("FLOATING: MISO wire loose / not connected?");

    // ---------- 2) Raw CMD0 ----------
    sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, -1);
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    uint8_t r = 0xFF;
    for (int attempt = 0; attempt < 3 && r != 0x01; attempt++) r = sendCmd0();
    Serial.printf("2) CMD0 response: 0x%02X -> ", r);
    if (r == 0x01)      Serial.println("OK, card answers -> wiring and power are good");
    else if (r == 0xFF) Serial.println("NO ANSWER: card not seated, no 3.3 V, or CS/CLK/MOSI/MISO wrong");
    else if (r == 0x00) Serial.println("MISO STUCK LOW: check MISO wire / short");
    else                Serial.println("GARBLED: loose wire or long jumpers; check every connection");

    // ---------- 3) SD.begin at three speeds ----------
    const uint32_t speeds[3] = {400000, 1000000, 4000000};
    bool mounted = false;
    for (int i = 0; i < 3; i++) {
        bool ok = SD.begin(SD_CS, sdSPI, speeds[i]);
        Serial.printf("3) SD.begin @ %4u kHz: %s\n", (unsigned)(speeds[i] / 1000), ok ? "OK" : "failed");
        if (ok) { mounted = true; break; }
        SD.end();
    }

    if (!mounted) {
        Serial.println("\nVERDICT:");
        if (r == 0x01)
            Serial.println("  Card answers but will not mount -> almost certainly the FORMAT.\n"
                           "  Reformat as FAT32 (MBR), or try a card of 32 GB or less.");
        else
            Serial.println("  Card does not answer -> hardware: seating, power or wiring (see step 2).");
        Serial.println("===================================");
        return;
    }

    // ---------- 4) Card info + write/read test ----------
    const char *type = "UNKNOWN";
    switch (SD.cardType()) {
        case CARD_MMC:  type = "MMC";  break;
        case CARD_SD:   type = "SDSC"; break;
        case CARD_SDHC: type = "SDHC/SDXC"; break;
        default: break;
    }
    Serial.printf("4) Card: %s, %llu MB\n", type, SD.cardSize() / (1024ULL * 1024ULL));

    File f = SD.open("/diag.txt", FILE_WRITE);
    bool wrote = f && f.println("Khazri SD diagnostic OK") > 0;
    if (f) f.close();
    f = SD.open("/diag.txt", FILE_READ);
    String back = f ? f.readStringUntil('\n') : "";
    if (f) f.close();
    Serial.printf("   Write: %s, read back: \"%s\"\n", wrote ? "OK" : "FAILED", back.c_str());

    Serial.println("\nVERDICT:");
    Serial.println(wrote && back.startsWith("Khazri")
                   ? "  Card works. Run sd_logger.ino again (use the speed that worked above)."
                   : "  Mounted but write/read failed -> try another card.");
    Serial.println("===================================");
}

void loop() {}