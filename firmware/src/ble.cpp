#include "ble.h"

#include <NimBLEDevice.h>

#include <string>

#include "logger.h"

namespace {

NimBLEServer*         g_server      = nullptr;
NimBLECharacteristic* g_status_char = nullptr;
NimBLECharacteristic* g_event_char  = nullptr;
bool                  g_connected   = false;

// Build a printable, single-line, double-quote-safe view of the message bytes.
std::string sanitize_msg(const std::string& value) {
  std::string out;
  out.reserve(value.size());
  for (size_t i = 1; i < value.size(); ++i) {
    const char c = value[i];
    if (c == '"' || c == '\\') {
      out.push_back('\\');
      out.push_back(c);
    } else if (c >= 0x20 && c < 0x7F) {
      out.push_back(c);
    } else {
      char esc[5];
      snprintf(esc, sizeof(esc), "\\x%02X", static_cast<uint8_t>(c));
      out.append(esc);
    }
  }
  return out;
}

class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* server, ble_gap_conn_desc* desc) override {
    g_connected = true;
    LOG_BLE("evt=connected handle=%u", desc->conn_handle);
  }

  void onDisconnect(NimBLEServer* server) override {
    g_connected = false;
    LOG_BLE("evt=disconnected reason=restart_adv");
    NimBLEDevice::startAdvertising();
  }

  void onMTUChange(uint16_t mtu, ble_gap_conn_desc* desc) override {
    LOG_BLE("evt=mtu mtu=%u", mtu);
  }
};

class StatusCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* characteristic) override {
    const std::string& value = characteristic->getValue();
    if (value.empty()) {
      LOG_BLE("evt=status_write_empty");
      return;
    }
    const uint8_t state = static_cast<uint8_t>(value[0]);
    const std::string msg = sanitize_msg(value);
    LOG_EVT(state, msg.c_str());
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

  LOG_BLE("evt=ready name=%s", BLE_DEVICE_NAME);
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
