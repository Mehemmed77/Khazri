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