#pragma once

#include <cstdint>
#include <string>

#include "../shared/protocol.h"

namespace alex::pim {

class DpuRequestQueue {
 public:
  DpuRequestQueue();
  ~DpuRequestQueue();

  void set_search_mode(bool use_block_index) { use_block_index_ = use_block_index; }
  bool use_block_index() const { return use_block_index_; }

  void set_dpu_binary_path(std::string binary_path) { dpu_binary_path_ = std::move(binary_path); }

  void submit_request(const DpuSegment& seg);
  bool retrieve_response(DpuResult& res_out);

 private:
  bool use_block_index_ = false;
  std::string dpu_binary_path_;
  bool has_pending_ = false;
  DpuResult pending_{};
};

}  // namespace alex::pim
