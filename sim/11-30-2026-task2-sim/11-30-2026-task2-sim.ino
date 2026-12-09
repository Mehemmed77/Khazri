// ----------------------------- UART link -------------------------------------
static const int      UART_RX_PIN = 18;
static const int      UART_TX_PIN = 17;
static const uint32_t UART_BAUD   = 9600;

static String line;
static bool   fixed = false;

void setup()
{
    Serial.begin(115200);

    Serial1.begin(UART_BAUD, SERIAL_8N1, UART_RX_PIN, UART_TX_PIN);
    Serial.println("as");
    delay(500);
    Serial.println("GPS raw passthrough started");
}

void loop() {
    while (Serial1.available()) {
        char c = Serial1.read();
        Serial.write(c);
        if (c == '\n') {
            if (!fixed && line.startsWith("$GPRMC") && line.indexOf(",A,") > 0) {
                fixed = true;
                Serial.printf("\n>>> FIRST FIX after %.1f s <<<\n\n", millis() / 1000.0);
            }
            line = "";
        } else {
            line += c;
            
        }
    }
}
