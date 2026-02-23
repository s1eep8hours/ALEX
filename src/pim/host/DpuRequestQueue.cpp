#include "DpuRequestQueue.h"

#include <algorithm>
#include <stdexcept>

#include <dpu.h>

namespace alex::pim {

namespace {
struct UpmemState {
  dpu_set_t dpu_set{};
  bool allocated = false;
  bool loaded = false;
};

UpmemState& global_upmem_state() {
  static UpmemState state;
  return state;
}

void throw_if_not_ok(dpu_error_t status, const char* message) {
  if (status != DPU_OK) {
    throw std::runtime_error(message);
  }
}
}  // namespace

DpuRequestQueue::DpuRequestQueue() {
  auto& s = global_upmem_state();
  if (!s.allocated) {
    throw_if_not_ok(dpu_alloc(1, nullptr, &s.dpu_set), "dpu_alloc failed");
    s.allocated = true;
  }

  if (dpu_binary_path_.empty()) {
    dpu_binary_path_ = "build/pim_dpu_kernel";
  }

  if (!s.loaded) {
    throw_if_not_ok(dpu_load(s.dpu_set, dpu_binary_path_.c_str(), nullptr), "dpu_load failed");
    s.loaded = true;
  }
}

DpuRequestQueue::~DpuRequestQueue() {
  auto& s = global_upmem_state();
  if (s.allocated) {
    dpu_free(s.dpu_set);
    s.allocated = false;
    s.loaded = false;
  }
}

void DpuRequestQueue::submit_request(const DpuSegment& seg) {
  auto& s = global_upmem_state();
  pending_ = {};
  uint32_t mode = use_block_index_ ? 1u : 0u;

  const uint64_t req_keys = std::min<uint64_t>(seg.num_keys, MAX_SEGMENT_KEYS);

  dpu_error_t status = dpu_broadcast_to(s.dpu_set, "request_buffer", 0, &seg, sizeof(seg), DPU_XFER_DEFAULT);
  if (status != DPU_OK) {
    goto internal_error;
  }

  status = dpu_broadcast_to(s.dpu_set, "host_search_mode", 0, &mode, sizeof(mode), DPU_XFER_DEFAULT);
  if (status != DPU_OK) {
    goto internal_error;
  }

  status = dpu_launch(s.dpu_set, DPU_SYNCHRONOUS);
  if (status != DPU_OK) {
    goto internal_error;
  }

  status = dpu_copy_from(s.dpu_set, "result_buffer", 0, &pending_, sizeof(pending_));
  if (status != DPU_OK) {
    goto internal_error;
  }

  has_pending_ = true;
  return;

internal_error:
  pending_ = {};
  pending_.op = seg.op;
  pending_.leaf_id = seg.leaf_id;
  pending_.num_keys = req_keys;
  for (uint64_t i = 0; i < req_keys; ++i) {
    pending_.code[i] = RESP_INTERNAL;
  }
  has_pending_ = true;
}

bool DpuRequestQueue::retrieve_response(DpuResult& res_out) {
  if (!has_pending_) {
    return false;
  }
  res_out = pending_;
  has_pending_ = false;
  return true;
}

}  // namespace alex::pim
