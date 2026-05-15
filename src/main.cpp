#include <Arduino.h>

/// UART Pin Definitions (ESP32)

static constexpr int LORA_RX_PIN = 21; 
static constexpr int LORA_TX_PIN = 22; 

/// USB Definitions

static constexpr uint32_t USB_BAUD = 115200;
static constexpr uint32_t LORA_BAUD = 9600;

HardwareSerial LoRaSerial(2);

/// Output MOSFET Pins

static constexpr int CAM1_PIN = 32;
static constexpr int CAM2_PIN = 33;
static constexpr int CAM3_PIN = 13;
static constexpr int TEENSY_PIN = 27;

/// Input From Teensy

static constexpr int RXN_WHEEL_STATUS_PIN = 25;
static constexpr bool RXN_WHEEL_ACTIVE_HIGH = true;
static constexpr uint32_t RXN_STATUS_DEBOUNCE_MS = 50;

static bool last_rxn_raw_state = false;
static bool last_rxn_sent_state = false;
static bool rxn_state_initialized = false;
static uint32_t last_rxn_change_ms = 0;

static constexpr bool MOSFET_ACTIVE_HIGH = true;

static String lora_line = "";
static String usb_line = "";

/// Controls /// 

void setMosfet(int pin, bool on) {
    if (MOSFET_ACTIVE_HIGH) {
        digitalWrite(pin, on ? HIGH : LOW);
    } else {
        digitalWrite(pin, on ? LOW : HIGH);
    }
}

void camerasOn() {
    setMosfet(CAM1_PIN, true);
    setMosfet(CAM2_PIN, true);
    setMosfet(CAM3_PIN, true);
    Serial.println("CAMERAS: ON");
}

void camerasOff() {
    setMosfet(CAM1_PIN, false);
    setMosfet(CAM2_PIN, false);
    setMosfet(CAM3_PIN, false);
    Serial.println("CAMERAS: OFF");
}

void teensyOn() {
    setMosfet(TEENSY_PIN, true);
    Serial.println("TEENSY: ON");
}

void teensyOff() {
    setMosfet(TEENSY_PIN, false);
    Serial.println("TEENSY: OFF");
}

void allOutputsOff() {
    camerasOff();
    teensyOff();
}

void sendRxnStatus(bool rxn_on) {
    if (rxn_on) {
        LoRaSerial.println("RXN1");
        Serial.println("Sent over LoRa: RXN1");
    } else {
        LoRaSerial.println("RXN0");
        Serial.println("Sent over LoRa: RXN0");
    }
}

bool readRxnWheelStatus() {
    bool pin_high = digitalRead(RXN_WHEEL_STATUS_PIN) == HIGH;

    if (RXN_WHEEL_ACTIVE_HIGH) {
        return pin_high;
    } else {
        return !pin_high;
    }
}

void updateRxnWheelStatus() {
    bool raw_state = readRxnWheelStatus();
    uint32_t now_ms = millis();

    if (!rxn_state_initialized) {
        last_rxn_raw_state = raw_state;
        last_rxn_sent_state = raw_state;
        last_rxn_change_ms = now_ms;
        rxn_state_initialized = true;

        sendRxnStatus(raw_state);
        return;
    }

    if (raw_state != last_rxn_raw_state) {
        last_rxn_raw_state = raw_state;
        last_rxn_change_ms = now_ms;
        return;
    }

    if ((now_ms - last_rxn_change_ms) < RXN_STATUS_DEBOUNCE_MS) {
        return;
    }

    if (raw_state != last_rxn_sent_state) {
        last_rxn_sent_state = raw_state;
        sendRxnStatus(raw_state);
    }
}

void handleCommand(String msg) {
    msg.trim();

    if (msg.length() == 0) {
        return;
    }

    Serial.print("Received/processing: ");
    Serial.println(msg);

    if (msg.indexOf("C1") >= 0) {
        camerasOn();
        return;
    }

    if (msg.indexOf("C0") >= 0) {
        camerasOff();
        return;
    }

    if (msg.indexOf("T1") >= 0) {
        teensyOn();
        return;
    }

    if (msg.indexOf("T2") >= 0) {
        teensyOff();
        return;
    }

    Serial.println("Unknown command.");
}

void readLoRa() {
    while (LoRaSerial.available()) {
        char c = (char)LoRaSerial.read();

        Serial.write(c);

        if (c == '\n' || c == '\r') {
            if (lora_line.length() > 0) {
                handleCommand(lora_line);
                lora_line = "";
            }
        } else {
            lora_line += c;

            if (lora_line.length() > 200) {
                lora_line = "";
            }
        }
    }
}

void readUsb() {
    while (Serial.available()) {
        char c = (char)Serial.read();

        LoRaSerial.write(c);

        if (c == '\n' || c == '\r') {
            if (usb_line.length() > 0) {
                handleCommand(usb_line);
                usb_line = "";
            }
        } else {
            usb_line += c;

            if (usb_line.length() > 200) {
                usb_line = "";
            }
        }
    }
}

/// Main ///

void setup() {
    Serial.begin(USB_BAUD);
    delay(1000);

    LoRaSerial.begin(LORA_BAUD, SERIAL_8N1, LORA_RX_PIN, LORA_TX_PIN);

    pinMode(CAM1_PIN, OUTPUT);
    pinMode(CAM2_PIN, OUTPUT);
    pinMode(CAM3_PIN, OUTPUT);
    pinMode(TEENSY_PIN, OUTPUT);

    pinMode(RXN_WHEEL_STATUS_PIN, INPUT_PULLDOWN);

    allOutputsOff();

    Serial.println();
    Serial.println("ESP32 LoRa MOSFET Controller Ready");
    Serial.println("LoRa TX -> ESP32 D21");
    Serial.println("LoRa RX -> ESP32 D22");
    Serial.println("Reaction wheel status input -> ESP32 D25");
    Serial.println();

    Serial.println("Commands:");
    Serial.println("  C1 = cameras ON");
    Serial.println("  C0 = cameras OFF");
    Serial.println("  T1 = Teensy ON");
    Serial.println("  T2 = Teensy OFF");
    Serial.println();

    updateRxnWheelStatus();
}

void loop() {
    readLoRa();
    readUsb();
    updateRxnWheelStatus();
}