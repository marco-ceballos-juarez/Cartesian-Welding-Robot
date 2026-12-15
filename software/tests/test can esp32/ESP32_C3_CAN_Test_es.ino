/**
 * @file ESP32_C3_CAN_Test.ino
 *
 * @brief Prueba de comunicación CAN utilizando un ESP32-C3 Mini
 *        y un transceptor CAN SN65HVD230 (VP230).
 *
 * @details
 * Este programa implementa comunicación CAN bidireccional
 * utilizando el controlador TWAI integrado en el ESP32-C3.
 *
 * Funcionalidades:
 *  - Transmisión periódica de mensajes CAN.
 *  - Recepción de mensajes CAN y monitoreo mediante el puerto serie.
 *  - Transmisión manual de mensajes CAN a través del monitor serie.
 *  - Reporte básico de errores durante la transmisión.
 *
 * Se utiliza un adaptador CANable USB-CAN como segundo nodo
 * para realizar pruebas de comunicación y monitorear el bus CAN.
 *
 * @hardware
 *  - ESP32-C3 Mini
 *  - Transceptor CAN SN65HVD230 (VP230)
 *  - Adaptador CANable USB-CAN
 *
 * @configuration
 *  - Velocidad de comunicación CAN: 500 kbps
 *  - Formato de trama CAN: Estándar (identificador de 11 bits)
 *  - Carga útil máxima: 8 bytes
 *  - Velocidad del puerto serie: 115200 baudios
 *  - CAN TX: GPIO 4
 *  - CAN RX: GPIO 5
 *
 * @note
 * Para garantizar una comunicación confiable, se requieren
 * dos nodos CAN y una terminación adecuada del bus mediante
 * resistencias de 120 ohms en cada uno de sus extremos.
 *
 * @author
 *
 * @version 1.0
 * @date 2026-12-15
 */

#include <Arduino.h>
#include "driver/twai.h"

// ======================================
// CONFIGURACION DE HARDWARE
// ======================================

#define CAN_TX_PIN GPIO_NUM_4
#define CAN_RX_PIN GPIO_NUM_5

#define CAN_BITRATE TWAI_TIMING_CONFIG_500KBITS()

// ======================================
// CONFIGURACION DE TRANSMISION
// ======================================

unsigned long lastSendTime = 0;
const unsigned long sendInterval = 1000;

// Identificador CAN de prueba
uint32_t txID = 0x123;

// Contador de mensajes
uint8_t counter = 0;

// ======================================
// INICIALIZAR CAN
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
    Serial.printf("Error instalando TWAI: %d\n", result);
    return false;
  }

  result = twai_start();

  if (result != ESP_OK) {
    Serial.printf("Error iniciando TWAI: %d\n", result);
    return false;
  }

  Serial.println("Controlador CAN iniciado correctamente");
  Serial.println("Velocidad: 500 kbps");

  return true;
}

// ======================================
// TRANSMITIR MENSAJE CAN
// ======================================

void sendCAN(uint32_t id, uint8_t *data, uint8_t length) {

  if (id > 0x7FF || length > 8) {
    Serial.println("ID o DLC fuera de rango");
    return;
  }

  twai_message_t message = {};

  message.identifier = id;
  message.extd = 0;   // ID estandar de 11 bits
  message.rtr = 0;    // Trama de datos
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
    Serial.printf("Error transmitiendo CAN: %d\n", result);

    twai_status_info_t status;
    if (twai_get_status_info(&status) == ESP_OK) {
      Serial.printf("Estado: %d | TX error: %d | RX error: %d\n",
                    status.state,
                    status.tx_error_counter,
                    status.rx_error_counter);
    }
  }
}

// ======================================
// RECIBIR MENSAJES CAN
// ======================================

void receiveCAN() {

  twai_message_t message;

  esp_err_t result = twai_receive(
      &message,
      pdMS_TO_TICKS(10)
  );

  if (result == ESP_OK) {

    Serial.println("\n--- MENSAJE CAN RECIBIDO ---");

    Serial.printf("ID: 0x%X\n", message.identifier);

    Serial.printf("Tipo: %s\n",
                  message.extd ? "Extendido" : "Estandar");

    Serial.printf("DLC: %d\n",
                  message.data_length_code);

    if (message.rtr) {
      Serial.println("Trama remota (RTR)");
    }
    else {
      Serial.print("DATA: ");

      for (int i = 0; i < message.data_length_code; i++) {
        Serial.printf("%02X ", message.data[i]);
      }

      Serial.println();
    }

    Serial.println("----------------------------\n");
  }
}

// ======================================
// ENVIAR MENSAJE MANUAL DESDE SERIAL
//
// Formato:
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
      Serial.println("Maximo 8 bytes permitidos");
      return;
    }

    char *endptr;
    unsigned long value = strtoul(token, &endptr, 16);

    if (*endptr != '\0' || value > 0xFF) {
      Serial.println("Byte hexadecimal invalido");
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
    Serial.println("No se pudo iniciar CAN");
    while (true) {
      delay(1000);
    }
  }

  Serial.println("\nComandos manuales:");
  Serial.println("123 11 22 33 44");
  Serial.println("ID seguido de hasta 8 bytes hex");
}

// ======================================
// LOOP
// ======================================

void loop() {

  // Recepcion CAN
  receiveCAN();

  // Comandos manuales por Serial
  readSerialCommand();

  // Transmision automatica cada segundo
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
