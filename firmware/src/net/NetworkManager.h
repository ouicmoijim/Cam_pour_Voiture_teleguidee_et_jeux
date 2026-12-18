// =============================================================================
//  NetworkManager — point d'accès Wi-Fi de la voiture (SoftAP, 192.168.4.1),
//  canal fixe, économie d'énergie coupée (latence minimale et stable).
// =============================================================================
#pragma once

class NetworkManager {
 public:
  bool begin();
  int clients() const;
};
