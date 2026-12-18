#include "storage/Storage.h"
#include "Config.h"
#include "BoardPins.h"
#include <Arduino.h>
#include <SD.h>
#include <SPI.h>
#include <LittleFS.h>

// Bus SPI dédié à la SD (SPI3/HSPI), le bus par défaut reste libre.
static SPIClass s_sdSpi(HSPI);

void Storage::begin() {
  if (cfg::SD_ENABLED) {
    s_sdSpi.begin(pins::SD_SCK, pins::SD_MISO, pins::SD_MOSI, pins::SD_CS);
    if (SD.begin(pins::SD_CS, s_sdSpi, cfg::SD_SPI_HZ, "/sd", 4)) {
      sd_ = true;
      list_[count_] = &SD;
      names_[count_++] = "SD";
      Serial.printf("[STO] SD montée : %llu Mo\n", (unsigned long long)(SD.cardSize() / (1024 * 1024)));
    } else {
      Serial.println("[STO] pas de carte SD (normal si le module n'est pas branché)");
    }
  }
  if (LittleFS.begin(false)) {
    lfs_ = true;
    list_[count_] = &LittleFS;
    names_[count_++] = "LittleFS";
    Serial.printf("[STO] LittleFS : %u/%u octets\n", (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes());
  } else {
    Serial.println("[STO] LittleFS non monté (lancer 'pio run -t uploadfs' pour y mettre les sprites)");
  }
}
