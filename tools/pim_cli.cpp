#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "../src/pim/host/PimAlexIndex.h"

int main(int argc, char** argv) {
  alex::pim::PimAlexIndex index;
  index.bulk_load({{1, 10}, {2, 20}, {3, 30}});

  if (argc < 3) {
    std::cerr << "usage: pim_cli (--lookup k | --insert k v | --delete k)\n";
    return 1;
  }

  std::string cmd(argv[1]);
  uint64_t key = std::strtoull(argv[2], nullptr, 10);
  if (cmd == "--lookup") {
    uint64_t value = 0;
    if (index.lookup(key, value)) {
      std::cout << value << "\n";
      return 0;
    }
    std::cout << "NOT_FOUND\n";
    return 2;
  }

  if (cmd == "--insert" && argc >= 4) {
    uint64_t value = std::strtoull(argv[3], nullptr, 10);
    std::cout << (index.insert(key, value) ? "OK" : "FAIL") << "\n";
    return 0;
  }

  if (cmd == "--delete") {
    std::cout << (index.remove(key) ? "OK" : "NOT_FOUND") << "\n";
    return 0;
  }

  std::cerr << "unsupported command\n";
  return 1;
}
