// ============================================================================
// prodigy_classic_bt.cpp
//
// ESP-IDF Bluetooth Classic SPP implementation for the FurniBus protocol.
// Connects to a Leggett & Platt Prodigy 2.0 bed controller via RFCOMM.
// ============================================================================
#include "prodigy_classic_bt.h"
#include "esphome/core/application.h"
#include "esphome/components/wifi/wifi_component.h"

namespace esphome {
namespace prodigy_classic_bt {

ProdigyClassicBT *ProdigyClassicBT::instance_ = nullptr;

void ProdigyClassicBT::setup() {
  instance_ = this;

  if (!this->parse_mac(this->peer_addr_)) {
    ESP_LOGE(TAG, "Invalid MAC address: %s", this->mac_address_.c_str());
    this->mark_failed();
    return;
  }

  ESP_LOGI(TAG, "Initializing Bluetooth Classic SPP...");
  ESP_LOGI(TAG, "  Target MAC: %s", this->mac_address_.c_str());
  ESP_LOGI(TAG, "  PIN: %s", this->pin_code_.c_str());

  // Release BLE memory if not needed (saves ~60KB).
  // Note: If other ESPHome components use BLE, remove this line.
  // esp_bt_controller_mem_release(ESP_BT_MODE_BLE);

  // Initialize Bluetooth controller for Classic mode.
  esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
  esp_err_t ret;

  ret = esp_bt_controller_init(&bt_cfg);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "BT controller init failed: %s", esp_err_to_name(ret));
    this->mark_failed();
    return;
  }

  // ESP-IDF requires enable() to use the same mode selected in bt_cfg.
  ret = esp_bt_controller_enable(static_cast<esp_bt_mode_t>(bt_cfg.mode));
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "BT controller enable failed: %s", esp_err_to_name(ret));
    this->mark_failed();
    return;
  }

  ret = esp_bluedroid_init();
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "Bluedroid init failed: %s", esp_err_to_name(ret));
    this->mark_failed();
    return;
  }

  ret = esp_bluedroid_enable();
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "Bluedroid enable failed: %s", esp_err_to_name(ret));
    this->mark_failed();
    return;
  }

  // Register GAP callback for pairing/pin handling.
  ret = esp_bt_gap_register_callback(ProdigyClassicBT::gap_callback);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "GAP callback register failed: %s", esp_err_to_name(ret));
    this->mark_failed();
    return;
  }

  // Set PIN type for legacy pairing (the Bluegiga module uses legacy pairing).
  esp_bt_pin_code_t pin;
  size_t pin_len = this->pin_code_.length();
  if (pin_len > ESP_BT_PIN_CODE_LEN) pin_len = ESP_BT_PIN_CODE_LEN;
  memcpy(pin, this->pin_code_.c_str(), pin_len);
  esp_bt_gap_set_pin(ESP_BT_PIN_TYPE_FIXED, pin_len, pin);

  // Make device discoverable briefly for pairing if needed.
  esp_bt_gap_set_scan_mode(ESP_BT_CONNECTABLE, ESP_BT_NON_DISCOVERABLE);

  // Register SPP callback and init.
  ret = esp_spp_register_callback(ProdigyClassicBT::spp_callback);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPP callback register failed: %s", esp_err_to_name(ret));
    this->mark_failed();
    return;
  }

  esp_spp_cfg_t spp_cfg = {
      .mode = SPP_MODE,
      .enable_l2cap_ertm = false,
      .tx_buffer_size = 0,
  };
  ret = esp_spp_enhanced_init(&spp_cfg);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPP init failed: %s", esp_err_to_name(ret));
    this->mark_failed();
    return;
  }

  ESP_LOGI(TAG, "Bluetooth Classic SPP initialized successfully");
}

void ProdigyClassicBT::loop() {
  uint32_t now = millis();

  // Handle sustained keycode sending (motor commands).
  if (this->sustained_remaining_ > 0 && this->connected_) {
    if (now - this->sustained_last_send_ms_ >= 100) {
      this->send_keycode(this->sustained_keycode_);
      this->sustained_remaining_--;
      this->sustained_last_send_ms_ = now;

      if (this->sustained_remaining_ == 0) {
        // Send stop packet.
        this->send_keycode(KEY_DONE);
        ESP_LOGD(TAG, "Sustained send complete, sent DONE");
      }
    }
  }

  // Keepalive: send idle packet every 2 seconds when connected and idle.
  if (this->connected_ && this->sustained_remaining_ == 0) {
    if (now - this->last_keepalive_ms_ >= 2000) {
      this->send_keycode(KEY_DONE);
      this->last_keepalive_ms_ = now;
    }
  }

  // Auto-reconnect with backoff once WiFi is associated.
  if (this->auto_reconnect_ && !this->connected_ && !this->connecting_ && this->spp_initialized_) {
    if (wifi::global_wifi_component != nullptr && !wifi::global_wifi_component->is_connected()) {
      return;
    }
    if (now - this->last_connect_attempt_ms_ >= this->reconnect_interval_ms_) {
      this->connect();
    }
  }
}

void ProdigyClassicBT::connect() {
  if (this->connected_ || this->connecting_) {
    ESP_LOGW(TAG, "Already connected or connecting");
    return;
  }
  if (!this->spp_initialized_) {
    ESP_LOGW(TAG, "SPP not yet initialized, waiting...");
    return;
  }

  ESP_LOGI(TAG, "Initiating SPP connection to %s", this->mac_address_.c_str());
  this->connecting_ = true;
  this->last_connect_attempt_ms_ = millis();

  esp_err_t ret = esp_spp_connect(ESP_SPP_SEC_AUTHENTICATE, ESP_SPP_ROLE_MASTER,
                                   1,  // Remote server channel number
                                   this->peer_addr_);
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPP connect failed: %s", esp_err_to_name(ret));
    this->connecting_ = false;
    // Increase backoff, cap at 60s.
    this->reconnect_interval_ms_ = std::min(this->reconnect_interval_ms_ * 2, (uint32_t)60000);
  }
}

void ProdigyClassicBT::disconnect() {
  if (!this->connected_) {
    ESP_LOGW(TAG, "Not connected");
    return;
  }

  ESP_LOGI(TAG, "Disconnecting SPP...");
  esp_spp_disconnect(this->spp_handle_);
}

void ProdigyClassicBT::send_keycode(uint32_t keycode) {
  if (!this->connected_) {
    ESP_LOGW(TAG, "Cannot send keycode 0x%08X — not connected", keycode);
    return;
  }

  uint8_t packet[8];
  build_packet(keycode, packet);

  ESP_LOGD(TAG, "TX keycode=0x%08X pkt=[%02X %02X %02X %02X %02X %02X %02X %02X]",
           keycode, packet[0], packet[1], packet[2], packet[3],
           packet[4], packet[5], packet[6], packet[7]);

  this->spp_write(packet, sizeof(packet));
  this->last_keepalive_ms_ = millis();
}

void ProdigyClassicBT::send_keycode_sustained(uint32_t keycode, int repetitions) {
  if (!this->connected_) {
    ESP_LOGW(TAG, "Cannot send sustained keycode — not connected");
    return;
  }

  ESP_LOGI(TAG, "Sustained send: keycode=0x%08X reps=%d", keycode, repetitions);
  this->sustained_keycode_ = keycode;
  this->sustained_remaining_ = repetitions;
  this->sustained_last_send_ms_ = millis() - 100;  // Send immediately.
}

void ProdigyClassicBT::send_preset(uint32_t keycode) {
  // Presets: send keycode 5 times at 100ms intervals (500ms hold).
  this->send_keycode_sustained(keycode, 5);
}

void ProdigyClassicBT::build_packet(uint32_t keycode, uint8_t *buf) {
  buf[0] = FB_HEADER;   // 0xE5
  buf[1] = FB_CMD;      // 0xFE
  buf[2] = FB_SUBCMD;   // 0x16
  buf[3] = (keycode >> 24) & 0xFF;
  buf[4] = (keycode >> 16) & 0xFF;
  buf[5] = (keycode >> 8) & 0xFF;
  buf[6] = keycode & 0xFF;
  buf[7] = calc_checksum(buf, 7);
}

uint8_t ProdigyClassicBT::calc_checksum(const uint8_t *buf, size_t len) {
  uint8_t sum = 0;
  for (size_t i = 0; i < len; i++) {
    sum += buf[i];
  }
  return ~sum;
}

bool ProdigyClassicBT::parse_mac(esp_bd_addr_t out) {
  // Parse "AA:BB:CC:DD:EE:FF" into 6-byte array.
  if (this->mac_address_.length() != 17) return false;
  unsigned int bytes[6];
  if (sscanf(this->mac_address_.c_str(), "%02X:%02X:%02X:%02X:%02X:%02X",
             &bytes[0], &bytes[1], &bytes[2], &bytes[3], &bytes[4], &bytes[5]) != 6) {
    return false;
  }
  for (int i = 0; i < 6; i++) {
    out[i] = static_cast<uint8_t>(bytes[i]);
  }
  return true;
}

bool ProdigyClassicBT::spp_write(const uint8_t *data, size_t len) {
  if (this->spp_handle_ == 0) return false;
  esp_err_t ret = esp_spp_write(this->spp_handle_, len, const_cast<uint8_t*>(data));
  if (ret != ESP_OK) {
    ESP_LOGE(TAG, "SPP write failed: %s", esp_err_to_name(ret));
    return false;
  }
  return true;
}

// ---- Static callbacks (dispatch to singleton instance) ----
void ProdigyClassicBT::spp_callback(esp_spp_cb_event_t event, esp_spp_cb_param_t *param) {
  if (instance_) instance_->handle_spp_event(event, param);
}

void ProdigyClassicBT::gap_callback(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param) {
  if (instance_) instance_->handle_gap_event(event, param);
}

void ProdigyClassicBT::handle_spp_event(esp_spp_cb_event_t event, esp_spp_cb_param_t *param) {
  switch (event) {
    case ESP_SPP_INIT_EVT:
      if (param->init.status == ESP_SPP_SUCCESS) {
        if (this->auto_reconnect_) {
          ESP_LOGI(TAG, "SPP initialized, waiting for WiFi before connecting");
        } else {
          ESP_LOGI(TAG, "SPP initialized, manual connect mode enabled");
        }
        this->spp_initialized_ = true;
      } else {
        ESP_LOGE(TAG, "SPP init event failed: %d", param->init.status);
      }
      break;

    case ESP_SPP_OPEN_EVT:
      if (param->open.status == ESP_SPP_SUCCESS) {
        this->spp_handle_ = param->open.handle;
        this->connected_ = true;
        this->connecting_ = false;
        this->reconnect_interval_ms_ = 5000;  // Reset backoff.
        this->last_keepalive_ms_ = millis();
        ESP_LOGI(TAG, "SPP connected! handle=%lu", (unsigned long)this->spp_handle_);
        // Send initial idle packet to establish protocol.
        this->send_keycode(KEY_DONE);
      } else {
        ESP_LOGE(TAG, "SPP open failed: status=%d", param->open.status);
        this->connecting_ = false;
        this->reconnect_interval_ms_ = std::min(this->reconnect_interval_ms_ * 2, (uint32_t)60000);
      }
      break;

    case ESP_SPP_CLOSE_EVT:
      ESP_LOGW(TAG, "SPP disconnected");
      this->spp_handle_ = 0;
      this->connected_ = false;
      this->connecting_ = false;
      this->sustained_remaining_ = 0;
      break;

    case ESP_SPP_DATA_IND_EVT:
      // Data received from bed (feedback/LED status).
      if (param->data_ind.len > 0) {
        ESP_LOGD(TAG, "RX %d bytes from bed", param->data_ind.len);
        // Parse feedback (LED code + status) per FurniBus protocol.
        // For now, just log it. Full parsing can be added later.
        if (param->data_ind.len >= 4) {
          ESP_LOGD(TAG, "RX: [%02X %02X %02X %02X ...]",
                   param->data_ind.data[0], param->data_ind.data[1],
                   param->data_ind.data[2], param->data_ind.data[3]);
        }
      }
      break;

    case ESP_SPP_WRITE_EVT:
      if (param->write.status != ESP_SPP_SUCCESS) {
        ESP_LOGW(TAG, "SPP write completed with error: %d", param->write.status);
      }
      break;

    default:
      ESP_LOGD(TAG, "SPP event: %d", event);
      break;
  }
}

void ProdigyClassicBT::handle_gap_event(esp_bt_gap_cb_event_t event, esp_bt_gap_cb_param_t *param) {
  switch (event) {
    case ESP_BT_GAP_AUTH_CMPL_EVT:
      if (param->auth_cmpl.stat == ESP_BT_STATUS_SUCCESS) {
        ESP_LOGI(TAG, "GAP authentication complete — paired with %s",
                 param->auth_cmpl.device_name);
      } else {
        ESP_LOGE(TAG, "GAP authentication failed: status=%d", param->auth_cmpl.stat);
      }
      break;

    case ESP_BT_GAP_PIN_REQ_EVT:
      ESP_LOGI(TAG, "GAP PIN request — responding with configured PIN");
      {
        esp_bt_pin_code_t pin;
        size_t pin_len = this->pin_code_.length();
        if (pin_len > ESP_BT_PIN_CODE_LEN) pin_len = ESP_BT_PIN_CODE_LEN;
        memcpy(pin, this->pin_code_.c_str(), pin_len);
        esp_bt_gap_pin_reply(param->pin_req.bda, true, pin_len, pin);
      }
      break;

    case ESP_BT_GAP_CFM_REQ_EVT:
      // Numeric comparison confirmation — auto-accept.
      ESP_LOGI(TAG, "GAP numeric comparison: %lu — auto-accepting",
               (unsigned long)param->cfm_req.num_val);
      esp_bt_gap_ssp_confirm_reply(param->cfm_req.bda, true);
      break;

    case ESP_BT_GAP_KEY_NOTIF_EVT:
      ESP_LOGI(TAG, "GAP passkey notification: %lu",
               (unsigned long)param->key_notif.passkey);
      break;

    default:
      ESP_LOGD(TAG, "GAP event: %d", event);
      break;
  }
}

}  // namespace prodigy_classic_bt
}  // namespace esphome
