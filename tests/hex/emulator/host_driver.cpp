// Host driver for the parity test: runs one HexDevice and writes everything it
// sends to stdout. Input lines on stdin:
//   <now_ms>                      run loop() only
//   <now_ms> :<frame>             feed a HEX frame (a '\n' is appended), then loop()
//   <now_ms> =<id> <raw>          device side update_int(), then loop()
// Usage: host_driver <device-name as in profiles/all.h, e.g. "SmartShunt 500A/50mV">
#include <cstdio>
#include <iostream>
#include <string>
#include "profiles/all.h"

using namespace vedirect_emu;

int main(int argc, char **argv) {
  if (argc != 2) {
    std::fprintf(stderr, "usage: %s <profile name>\n", argv[0]);
    return 2;
  }
  const ProfileDef *profile = nullptr;
  for (const ProfileDef *p : ALL_PROFILES) {
    if (std::string(p->name) == argv[1])
      profile = p;
  }
  if (profile == nullptr) {
    std::fprintf(stderr, "unknown profile '%s'\n", argv[1]);
    return 2;
  }
  HexDevice device(*profile, [](const uint8_t *data, size_t len) { std::fwrite(data, 1, len, stdout); });
  std::string line;
  while (std::getline(std::cin, line)) {
    const size_t space = line.find(' ');
    const uint32_t now = static_cast<uint32_t>(std::stoul(line.substr(0, space)));
    if (space != std::string::npos) {
      const std::string arg = line.substr(space + 1);
      if (!arg.empty() && arg[0] == '=') {
        const size_t sep = arg.find(' ');
        device.update_int(static_cast<uint16_t>(std::stoul(arg.substr(1, sep - 1), nullptr, 0)),
                          std::stoll(arg.substr(sep + 1), nullptr, 0), now);
      } else {
        for (char c : arg)
          device.receive(static_cast<uint8_t>(c), now);
        device.receive('\n', now);
      }
    }
    device.loop(now);
  }
  std::fflush(stdout);
  return 0;
}
