// =============================================================================
//  Storage — monte la micro-SD (module SPI, MATÉRIEL SUPPLÉMENTAIRE) et la
//  partition LittleFS de la flash. Les sprites sont cherchés d'abord sur la SD,
//  puis dans LittleFS (fichiers envoyés avec "pio run -t uploadfs").
// =============================================================================
#pragma once
#include <FS.h>

class Storage {
 public:
  void begin();
  bool sdMounted() const { return sd_; }
  bool flashMounted() const { return lfs_; }
  // Liste des systèmes de fichiers à parcourir, par priorité (SD puis flash).
  int fsCount() const { return count_; }
  fs::FS* fsAt(int i) const { return list_[i]; }
  const char* fsName(int i) const { return names_[i]; }

 private:
  bool sd_ = false, lfs_ = false;
  fs::FS* list_[2] = {nullptr, nullptr};
  const char* names_[2] = {"", ""};
  int count_ = 0;
};
