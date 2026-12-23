#pragma once
#include "RemoteProtocol.h"
#include "config/Config.h"
#include <Preferences.h>

namespace micro_radar {
class RemoteControlService {
 public:
  void begin(ConfigManager* config);
  bool due(uint32_t now);
  void refresh();
  bool pair(const char* origin,const char* id,const char* token);
  bool unpair();
  bool setPhoneLink(const char* url);
  void copyPhoneLink(char* output,size_t size) const;
  String statusJson() const;
 private:
  bool storeConnection(const remote::Connection& connection,uint64_t version);
  ConfigManager* config_ {nullptr};
  mutable SemaphoreHandle_t mutex_ {nullptr};
  Preferences store_;
  bool ready_ {},paired_ {};
  remote::Connection connection_ {};
  String phoneLink_;
  remote::Poll poll_;
  uint64_t appliedVersion_ {};
  uint32_t generation_ {},lastSync_ {};
  int lastHttp_ {};
  char error_[24] {},message_[96] {"Remote control not paired"};
};
}
