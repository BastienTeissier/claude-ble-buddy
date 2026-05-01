#include "ble.h"

#include <NimBLEDevice.h>

namespace {

NimBLEServer*         g_server      = nullptr;
NimBLECharacteristic* g_status_char = nullptr;
NimBLECharacteristic* g_event_char  = nullptr;
bool                  g_connected   = false;

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* server, ble_gap_conn_desc* desc) override {
    g_connected = true;
    Serial.printf("[ble] connected handle=%u\n", desc->conn_handle);
  }

  void onDisconnect(NimBLEServer* server) override {
    g_connected = false;
    Serial.println("[ble] disconnected; restarting advertising");
    NimBLEDevice::startAdvertising();
  }

  void onMTUChange(uint16_t mtu, ble_gap_conn_desc* desc) override {
    Serial.printf("[ble] mtu=%u\n", mtu);
  }
};

class StatusCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* characteristic) override {
    const std::string& value = characteristic->getValue();
    if (value.empty()) {
      Serial.println("[status] empty write");
      return;
    }

    const uint8_t state = static_cast<uint8_t>(value[0]);
    Serial.printf("[status] state=0x%02X len=%u msg=\"", state, value.size() - 1);
    for (size_t i = 1; i < value.size(); ++i) {
      const char c = value[i];
      // print printable ASCII as-is, otherwise escape
      if (c >= 0x20 && c < 0x7F) {
        Serial.write(c);
      } else {
        Serial.printf("\\x%02X", static_cast<uint8_t>(c));
      }
    }
    Serial.println("\"");
  }
};

ServerCallbacks  g_server_cbs;
StatusCallbacks  g_status_cbs;

}  // namespace

void ble_init() {
  NimBLEDevice::init(BLE_DEVICE_NAME);
  NimBLEDevice::setMTU(247);  // central must request; we accept up to this.

  g_server = NimBLEDevice::createServer();
  g_server->setCallbacks(&g_server_cbs);

  NimBLEService* service = g_server->createService(BLE_SERVICE_UUID);

  g_status_char = service->createCharacteristic(
      BLE_STATUS_CHAR_UUID,
      NIMBLE_PROPERTY::WRITE_NR | NIMBLE_PROPERTY::WRITE);
  g_status_char->setCallbacks(&g_status_cbs);

  g_event_char = service->createCharacteristic(
      BLE_EVENT_CHAR_UUID,
      NIMBLE_PROPERTY::NOTIFY);

  service->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(BLE_SERVICE_UUID);
  adv->setName(BLE_DEVICE_NAME);
  adv->setScanResponse(true);
  NimBLEDevice::startAdvertising();

  Serial.printf("[ble] ready, advertising as %s\n", BLE_DEVICE_NAME);
}

void ble_loop() {
  // No-op for Step 2. In Step 6 this will drain a tap-event queue.
}

void ble_send_event(uint8_t event_code) {
  if (!g_connected || g_event_char == nullptr) {
    return;
  }
  g_event_char->setValue(&event_code, 1);
  g_event_char->notify();
}
