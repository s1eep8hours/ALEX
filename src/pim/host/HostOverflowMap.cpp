#include "HostOverflowMap.h"

namespace alex::pim {

HostOverflowMap::HostOverflowMap(std::size_t leaf_count) : maps_(leaf_count) {}

void HostOverflowMap::ensure_leaf_count(std::size_t leaf_count) {
  if (maps_.size() < leaf_count) {
    maps_.resize(leaf_count);
  }
}

const HostOverflowMap::LeafMap* HostOverflowMap::map_if_exists(LeafID leaf) const {
  if (leaf >= maps_.size()) {
    return nullptr;
  }
  return &maps_[leaf];
}

HostOverflowMap::LeafMap* HostOverflowMap::map_or_create(LeafID leaf) {
  ensure_leaf_count(leaf + 1);
  return &maps_[leaf];
}

bool HostOverflowMap::contains(LeafID leaf, uint64_t key) const {
  const auto* map = map_if_exists(leaf);
  return map && map->find(key) != map->end();
}

bool HostOverflowMap::get(LeafID leaf, uint64_t key, uint64_t& value_out) const {
  const auto* map = map_if_exists(leaf);
  if (!map) return false;
  auto it = map->find(key);
  if (it == map->end() || it->second.deleted) return false;
  value_out = it->second.value;
  return true;
}

bool HostOverflowMap::is_deleted(LeafID leaf, uint64_t key) const {
  const auto* map = map_if_exists(leaf);
  if (!map) return false;
  auto it = map->find(key);
  return it != map->end() && it->second.deleted;
}

bool HostOverflowMap::insert(LeafID leaf, uint64_t key, uint64_t value) {
  auto* map = map_or_create(leaf);
  auto it = map->find(key);
  if (it == map->end()) {
    (*map)[key] = OverflowEntry{value, false};
    return true;
  }
  if (!it->second.deleted) {
    return false;
  }
  it->second.value = value;
  it->second.deleted = false;
  return true;
}

bool HostOverflowMap::remove(LeafID leaf, uint64_t key) {
  auto* map = map_or_create(leaf);
  auto it = map->find(key);
  if (it == map->end()) {
    (*map)[key] = OverflowEntry{0, true};
    return false;
  }
  bool existed = !it->second.deleted;
  it->second.deleted = true;
  return existed;
}

void HostOverflowMap::clear_epoch() {
  for (auto& m : maps_) {
    m.clear();
  }
}

}  // namespace alex::pim
