#pragma once

#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include "../../core/alex.h"
#include "DpuRequestQueue.h"
#include "HostOverflowMap.h"

namespace alex::pim {

struct LeafRef {
  uint32_t leaf_id;
  uint32_t rank_id;
};

class PimAlexIndex {
 public:
  explicit PimAlexIndex(uint32_t num_ranks = 1, std::size_t dpu_leaf_capacity = MAX_SEGMENT_KEYS);

  void bulk_load(const std::vector<std::pair<uint64_t, uint64_t>>& values);
  bool lookup(uint64_t key, uint64_t& value_out);
  bool insert(uint64_t key, uint64_t value);
  bool remove(uint64_t key);
  std::vector<std::pair<uint64_t, uint64_t>> scan(uint64_t start, uint64_t end);

  void set_search_mode(bool use_block_index);
  DpuCode last_code() const { return last_code_; }

 private:
  LeafRef route(uint64_t key);

  alex::Alex<uint64_t, uint64_t> index_;
  HostOverflowMap overflow_map_;
  DpuRequestQueue dpu_queue_;
  std::unordered_map<const void*, uint32_t> leaf_to_id_;
  uint32_t num_ranks_;
  bool has_updates_ = false;
  DpuCode last_code_ = RESP_OK;
};

}  // namespace alex::pim
