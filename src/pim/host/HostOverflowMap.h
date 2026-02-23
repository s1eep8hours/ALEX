#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace alex::pim {

using LeafID = uint32_t;

struct OverflowEntry {
  uint64_t value = 0;
  bool deleted = false;
};

class HostOverflowMap {
 public:
  explicit HostOverflowMap(std::size_t leaf_count = 0);

  void ensure_leaf_count(std::size_t leaf_count);
  bool contains(LeafID leaf, uint64_t key) const;
  bool get(LeafID leaf, uint64_t key, uint64_t& value_out) const;
  bool is_deleted(LeafID leaf, uint64_t key) const;
  bool insert(LeafID leaf, uint64_t key, uint64_t value);
  bool remove(LeafID leaf, uint64_t key);
  void clear_epoch();

  std::size_t leaf_count() const { return maps_.size(); }

 private:
  using LeafMap = std::unordered_map<uint64_t, OverflowEntry>;
  std::vector<LeafMap> maps_;

  const LeafMap* map_if_exists(LeafID leaf) const;
  LeafMap* map_or_create(LeafID leaf);
};

}  // namespace alex::pim
