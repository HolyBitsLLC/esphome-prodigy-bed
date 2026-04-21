// ============================================================================
// prodigy_classic_bt.h
//
// ESPHome custom component: Leggett & Platt Prodigy 2.0 bed controller
// via Bluetooth Classic SPP (RFCOMM).
//
// Protocol: FurniBus 8-byte packets over SPP serial stream.
// See docs/FURNIBUS_PROTOCOL.md for full reverse-engineered protocol.
//
// Hardware: Original ESP32 only (ATOM Lite, DevKitV1, etc.)
//           ESP32-C3/C6/S2/S3 do NOT have Classic BT radio.
// ============================================================================
#pragma once

#include "esphome/core/component.h"
#include "esphome/core/log.h"
#include "esp_bt.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_bt_api.h"
#include "esp_spp_api.h"
#include <cstring>

namespace esphome {
namespace prodigy_classic_bt {

static const char *const TAG = "prodigy_bt";

// Standard SPP UUID
static const esp_spp_mode_t SPP_MODE = ESP_SPP_MODE_CB;

// FurniBus protocol constants
static constexpr uint8_t FB_ADDR = 0xE0;
static constexpr uint8_t FB_CMD = 0xFE;
static constexpr uint8_t FB_SUBCMD = 0x16;
static constexpr uint8_t FB_SIZE = 4;
static constexpr uint8_t FB_HEADER = FB_ADDR + FB_SIZE + 1;  // 0xE5

// ---- Keycodes (from decompiled FurniBusProtocol.java) ----
// Motor control
static constexpr uint32_t KEY_HEAD_UP        = 0x00000001;
static constexpr uint32_t KEY_HEAD_DOWN      = 0x00000002;
static constexpr uint32_t KEY_FOOT_UP        = 0x00000004;
static constexpr uint32_t KEY_FOOT_DOWN      = 0x00000008;
static constexpr uint32_t KEY_PILLOW_UP      = 0x00000010;
static constexpr uint32_t KEY_PILLOW_DOWN    = 0x00000020;
static constexpr uint32_t KEY_LUMBAR_UP      = 0x00000040;
static constexpr uint32_t KEY_LUMBAR_DOWN    = 0x00000080;

// Massage
static constexpr uint32_t KEY_MASSAGE_POWER  = 0x00000100;
static constexpr uint32_t KEY_MASSAGE_PROG_DOWN = 0x00000400;
static constexpr uint32_t KEY_MASSAGE_PROG_UP   = 0x00000800;
static constexpr uint32_t KEY_MASSAGE_INT_DOWN  = 0x00080000;
static constexpr uint32_t KEY_MASSAGE_INT_UP    = 0x00100000;

// Presets
static constexpr uint32_t KEY_MEMORY1        = 0x00001000;
static constexpr uint32_t KEY_MEMORY2        = 0x00002000;
static constexpr uint32_t KEY_SNORE          = 0x00004000;
static constexpr uint32_t KEY_MEMORY4        = 0x00008000;
static constexpr uint32_t KEY_MEMORY_STORE   = 0x00010000;

// Light
static constexpr uint32_t KEY_LIGHT_TOGGLE   = 0x00020000;
static constexpr uint32_t KEY_LIGHT_DOWN     = 0x00800000;
static constexpr uint32_t KEY_LIGHT_UP       = 0x01000000;

// Flat
static constexpr uint32_t KEY_FLAT           = 0x08000000;

// MLH (Massage/Light/Heater)
static constexpr uint32_t KEY_MLH_STORE      = 0x10000000;
static constexpr uint32_t KEY_MLH_MEM1       = 0x20000000;
static constexpr uint32_t KEY_MLH_MEM2       = 0x40000000;
static constexpr uint32_t KEY_MLH_MEM3       = 0x80000000;

// Done / idle
static constexpr uint32_t KEY_DONE           = 0x00000000;

class ProdigyClassicBT : public Component {
 public:
  void set_mac_address(const std::string &mac) { this->mac_address_ = mac; }
  void set_pin_code(const std::string &pin) { this->pin_code_ = pin; }
  void set_auto_reconnect(bool auto_reconnect) { this->auto_reconnect_ = auto_reconnect; }

  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }

  void setup() override;
  void loop() override;

  bool is_connected() const { return this->connected_; }
  void connect();
  void disconnect();

  // Send a single FurniBus keycode packet.
  void send_keycode(uint32_t keycode);

  // Send a keycode for a sustained duration (motor commands).
  // Sends the keycode every 100ms for the given number of repetitions,
  // then sends KEY_DONE to stop.
  void send_keycode_sustained(uint32_t keycode, int repetitions = 10);

  // Send a preset keycode (single press, held for ~500ms).
  void send_preset(uint32_t keycode);

 protected:
  // Build the 8-byte FurniBus packet for the given keycode.
  static void build_packet(uint32_t keycode, uint8_t *buf);
  static uint8_t calc_checksum(const uint8_t *buf, size_t len);

  // Parse MAC string "AA:BB:CC:DD:EE:FF" into esp_bd_addr_t.
  bool parse_mac(esp_bd_addr_t out);

  // ESP-IDF SPP callback (static, dispatches to instance).
  static void spp_callback(esp_spp_cb_event_t event, esp_spp_cb_param_t *param);
  // ESP-IDF GAP callback.
  static void gap_callback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param);

  void handle_spp_event(esp_spp_cb_event_t event, esp_spp_cb_param_t *param);
  void handle_gap_event(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param);

  // Write raw bytes to SPP handle.
  bool spp_write(const uint8_t *data, size_t len);

  std::string mac_address_;
  std::string pin_code_{"4321"};
  esp_bd_addr_t peer_addr_{};
  uint32_t spp_handle_{0};
  bool connected_{false};
  bool spp_initialized_{false};
  bool connecting_{false};

  // Sustained send state
  uint32_t sustained_keycode_{0};
  int sustained_remaining_{0};
  uint32_t sustained_last_send_ms_{0};

  // Keepalive: send idle packet every ~2s to maintain connection.
  uint32_t last_keepalive_ms_{0};

  // Reconnect backoff
  uint32_t last_connect_attempt_ms_{0};
  uint32_t reconnect_interval_ms_{5000};
  bool auto_reconnect_{false};

  // Singleton for static callbacks
  static ProdigyClassicBT *instance_;
};

}  // namespace prodigy_classic_bt
}  // namespace esphome
