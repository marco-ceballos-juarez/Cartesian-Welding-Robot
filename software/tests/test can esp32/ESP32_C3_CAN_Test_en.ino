/**
 * @file ESP32_C3_CAN_Test.ino
 *
 * @brief CAN communication test using an ESP32-C3 Mini
 *        and an SN65HVD230 (VP230) CAN transceiver.
 *
 * @details
 * This program implements bidirectional CAN communication
 * using the ESP32-C3 integrated TWAI controller.
 *
 * It supports:
 *  - Periodic CAN message transmission.
 *  - CAN message reception and serial monitoring.
 *  - Manual CAN message transmission via Serial Monitor.
 *  - Basic transmission error reporting.
 *
 * A CANable USB-CAN adapter is used as the second node
 * for communication testing and bus monitoring.
 *
 * @hardware
 *  - ESP32-C3 Mini
 *  - SN65HVD230 (VP230) CAN transceiver
 *  - CANable USB-CAN adapter
 *
 * @configuration
 *  - CAN bitrate: 500 kbps
 *  - CAN frame format: Standard (11-bit identifier)
 *  - Maximum payload: 8 bytes
 *  - Serial baud rate: 115200
 *  - CAN TX: GPIO 4
 *  - CAN RX: GPIO 5
 *
 * @note
 * Two CAN nodes and proper bus termination (120 ohms
 * at each end) are required for reliable communication.
 *
 * @author
 
 * @version 1.0
 * @date 2026-12-15
 */


#include <Arduino.h>
#include "driver/twai.h"

// ======================================
// HARDWARE CONFIGURATION
// ======================================

#define CAN_TX_PIN GPIO_NUM_4
#define CAN_RX_PIN GPIO_NUM_5

#define CAN_BITRATE TWAI_TIMING_CONFIG_500KBITS()

// ======================================
// TRANSMISSION CONFIGURATION
// ======================================

unsigned long lastSendTime = 0;
const unsigned long sendInterval = 1000;

// Test CAN identifier
uint32_t txID = 0x123;

// Message counter
uint8_t counter = 0;

// ======================================
// INITIALIZE CAN
// ======================================

bool initCAN() {

  twai_general_config_t generalConfig =
      TWAI_GENERAL_CONFIG_DEFAULT(
          CAN_TX_PIN,
          CAN_RX_PIN,
          TWAI_MODE_NORMAL
      );

  twai_timing_config_t timingConfig = CAN_BITRATE;

  twai_filter_config_t filterConfig =
      TWAI_FILTER_CONFIG_ACCEPT_ALL();

  esp_err_t result;

  result = twai_driver_install(
      &generalConfig,
      &timingConfig,
      &filterConfig
  );

  if (result != ESP_OK) {
    Serial.printf("Error installing TWAI: %d\n", result);
    return false;
  }

  result = twai_start();

  if (result != ESP_OK) {
    Serial.printf("Error starting TWAI: %d\n", result);
    return false;
  }

  Serial.println("CAN controller started successfully");
  Serial.println("Bit rate: 500 kbps");

  return true;
}

// ======================================
// TRANSMIT CAN MESSAGE
// ======================================

void sendCAN(uint32_t id, uint8_t *data, uint8_t length) {

  if (id > 0x7FF || length > 8) {
    Serial.println("ID or DLC out of range");
    return;
  }

  twai_message_t message = {};

  message.identifier = id;
  message.extd = 0;   // 11-bit standard ID
  message.rtr = 0;    // Data frame
  message.data_length_code = length;

  for (int i = 0; i < length; i++) {
    message.data[i] = data[i];
  }

  esp_err_t result = twai_transmit(
      &message,
      pdMS_TO_TICKS(100)
  );

  if (result == ESP_OK) {
    Serial.printf("TX ID: 0x%03X | DLC: %d | DATA: ",
                  id, length);

    for (int i = 0; i < length; i++) {
      Serial.printf("%02X ", data[i]);
    }

    Serial.println();
  }
  else {
    Serial.printf("CAN transmit error: %d\n", result);

    twai_status_info_t status;
    if (twai_get_status_info(&status) == ESP_OK) {
      Serial.printf("State: %d | TX error: %d | RX error: %d\n",
                    status.state,
                    status.tx_error_counter,
                    status.rx_error_counter);
    }
  }
}

// ======================================
// RECEIVE CAN MESSAGES
// ======================================

void receiveCAN() {

  twai_message_t message;

  esp_err_t result = twai_receive(
      &message,
      pdMS_TO_TICKS(10)
  );

  if (result == ESP_OK) {

    Serial.println("\n--- CAN MESSAGE RECEIVED ---");

    Serial.printf("ID: 0x%X\n", message.identifier);

    Serial.printf("Type: %s\n",
                  message.extd ? "Extended" : "Standard");

    Serial.printf("DLC: %d\n",
                  message.data_length_code);

    if (message.rtr) {
      Serial.println("Remote frame (RTR)");
    }
    else {
      Serial.print("DATA: ");

      for (int i = 0; i < message.data_length_code; i++) {
        Serial.printf("%02X ", message.data[i]);
      }

      Serial.println();
    }

    Serial.println("------------------------------\n");
  }
}

// ======================================
// SEND MANUAL MESSAGE FROM SERIAL
//
// Format:
// 123 11 22 33 44
//
// ID = 0x123
// DATA = 11 22 33 44
// ======================================

void readSerialCommand() {

  if (!Serial.available()) return;

  String command = Serial.readStringUntil('\n');
  command.trim();

  if (command.length() == 0) return;

  char buffer[100];

  command.toCharArray(buffer, sizeof(buffer));

  char *token = strtok(buffer, " ");

  if (token == NULL) return;

  uint32_t id = strtoul(token, NULL, 16);

  uint8_t data[8];
  uint8_t length = 0;

  while ((token = strtok(NULL, " ")) != NULL) {

    if (length >= 8) {
      Serial.println("Maximum 8 bytes allowed");
      return;
    }

    char *endptr;
    unsigned long value = strtoul(token, &endptr, 16);

    if (*endptr != '\0' || value > 0xFF) {
      Serial.println("Invalid hexadecimal byte");
      return;
    }

    data[length++] = (uint8_t)value;
  }

  sendCAN(id, data, length);
}

// ======================================
// SETUP
// ======================================

void setup() {

  Serial.begin(115200);

  delay(1500);

  Serial.println("\n==========================");
  Serial.println(" ESP32-C3 CAN TEST");
  Serial.println("==========================");

  if (!initCAN()) {
    Serial.println("Could not start CAN");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("\nManual commands:");
  Serial.println("123 11 22 33 44");
  Serial.println("ID followed by up to 8 hex bytes");
}

// ======================================
// LOOP
// ======================================

void loop() {

  // CAN reception
  receiveCAN();

  // Manual commands over Serial
  readSerialCommand();

  // Automatic transmission every second
  if (millis() - lastSendTime >= sendInterval) {

    lastSendTime = millis();

    uint8_t data[4] = {
      0xAA,
      0xBB,
      0xCC,
      counter++
    };

    sendCAN(txID, data, 4);
  }
}
