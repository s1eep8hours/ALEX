#include "PimAlexIndex.h"

#include <algorithm>

namespace alex::pim {

PimAlexIndex::PimAlexIndex(uint32_t num_ranks, std::size_t dpu_leaf_capacity)
    : num_ranks_(std::max<uint32_t>(1, num_ranks)) {
  (void)dpu_leaf_capacity;
}

void PimAlexIndex::bulk_load(const std::vector<std::pair<uint64_t, uint64_t>>& values) {
  if (!values.empty()) {
    std::vector<std::pair<uint64_t, uint64_t>> sorted = values;
    std::sort(sorted.begin(), sorted.end());
    index_.bulk_load(sorted.data(), sorted.size());
  }
  for (const auto& kv : values) {
    auto leaf = route(kv.first);
    DpuSegment req{};
    req.op = OP_INSERT;
    req.leaf_id = leaf.leaf_id;
    req.num_keys = 1;
    req.keys[0] = kv.first;
    req.values[0] = kv.second;
    dpu_queue_.submit_request(req);
    DpuResult ignored{};
    dpu_queue_.retrieve_response(ignored);
  }
}

LeafRef PimAlexIndex::route(uint64_t key) {
  auto* leaf = index_.get_leaf(key);
  auto it = leaf_to_id_.find(leaf);
  if (it == leaf_to_id_.end()) {
    uint32_t id = static_cast<uint32_t>(leaf_to_id_.size());
    it = leaf_to_id_.emplace(leaf, id).first;
    overflow_map_.ensure_leaf_count(id + 1);
  }
  return {it->second, it->second % num_ranks_};
}

bool PimAlexIndex::lookup(uint64_t key, uint64_t& value_out) {
  auto leaf = route(key);
  if (overflow_map_.is_deleted(leaf.leaf_id, key)) {
    last_code_ = RESP_DELETED;
    return false;
  }
  if (overflow_map_.get(leaf.leaf_id, key, value_out)) {
    last_code_ = RESP_OK;
    return true;
  }

  DpuSegment req{};
  req.op = OP_LOOKUP;
  req.leaf_id = leaf.leaf_id;
  req.num_keys = 1;
  req.keys[0] = key;
  dpu_queue_.submit_request(req);

  DpuResult res{};
  if (!dpu_queue_.retrieve_response(res)) {
    last_code_ = RESP_INTERNAL;
    return false;
  }
  last_code_ = static_cast<DpuCode>(res.code[0]);
  if (last_code_ == RESP_OK) {
    value_out = res.values[0];
    return true;
  }
  return false;
}

bool PimAlexIndex::insert(uint64_t key, uint64_t value) {
  auto leaf = route(key);
  DpuSegment req{};
  req.op = OP_INSERT;
  req.leaf_id = leaf.leaf_id;
  req.num_keys = 1;
  req.keys[0] = key;
  req.values[0] = value;
  dpu_queue_.submit_request(req);

  DpuResult res{};
  if (!dpu_queue_.retrieve_response(res)) {
    last_code_ = RESP_INTERNAL;
    return false;
  }

  last_code_ = static_cast<DpuCode>(res.code[0]);
  has_updates_ = true;
  if (last_code_ == RESP_OVERFLOW) {
    last_code_ = overflow_map_.insert(leaf.leaf_id, key, value) ? RESP_OK : RESP_DUPLICATE;
  }
  return last_code_ == RESP_OK;
}

bool PimAlexIndex::remove(uint64_t key) {
  auto leaf = route(key);
  bool existed_in_overflow = overflow_map_.remove(leaf.leaf_id, key);

  DpuSegment req{};
  req.op = OP_DELETE;
  req.leaf_id = leaf.leaf_id;
  req.num_keys = 1;
  req.keys[0] = key;
  dpu_queue_.submit_request(req);

  DpuResult res{};
  if (!dpu_queue_.retrieve_response(res)) {
    last_code_ = RESP_INTERNAL;
    return false;
  }

  has_updates_ = true;
  if (res.code[0] == RESP_OK || existed_in_overflow) {
    last_code_ = RESP_OK;
    return true;
  }
  last_code_ = RESP_NOT_FOUND;
  return false;
}

std::vector<std::pair<uint64_t, uint64_t>> PimAlexIndex::scan(uint64_t start, uint64_t end) {
  if (has_updates_) {
    last_code_ = RESP_SCAN_UNSUPPORTED_AFTER_UPDATES;
    return {};
  }

  std::vector<std::pair<uint64_t, uint64_t>> out;
  for (uint64_t k = start; k < end; ++k) {
    uint64_t v = 0;
    if (lookup(k, v)) {
      out.emplace_back(k, v);
    }
  }
  last_code_ = RESP_OK;
  return out;
}

void PimAlexIndex::set_search_mode(bool use_block_index) {
  dpu_queue_.set_search_mode(use_block_index);
}

}  // namespace alex::pim
