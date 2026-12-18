#include "net/NetworkManager.h"
#include "Config.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>

bool NetworkManager::begin() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(cfg::WIFI_SSID, cfg::WIFI_PASS, cfg::WIFI_CHANNEL, 0, cfg::WIFI_MAX_CLIENTS)) {
    Serial.println("[NET] échec softAP");
    return false;
  }
  esp_wifi_set_ps(WIFI_PS_NONE);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  Serial.printf("[NET] Wi-Fi '%s' canal %d → http://%s\n", cfg::WIFI_SSID, cfg::WIFI_CHANNEL,
                WiFi.softAPIP().toString().c_str());
  return true;
}

int NetworkManager::clients() const { return WiFi.softAPgetStationNum(); }
