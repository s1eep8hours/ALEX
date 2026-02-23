#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum OpCode {
  OP_LOOKUP = 1,
  OP_INSERT = 2,
  OP_DELETE = 3,
  OP_SCAN = 4,
};

enum DpuCode {
  RESP_OK = 0,
  RESP_NOT_FOUND = 1,
  RESP_DUPLICATE = 2,
  RESP_OVERFLOW = 3,
  RESP_DELETED = 4,
  RESP_SCAN_UNSUPPORTED_AFTER_UPDATES = 5,
  RESP_INTERNAL = 6,
};

static const uint64_t TOMBSTONE_VALUE = UINT64_MAX;
static const size_t MAX_SEGMENT_KEYS = 128;

struct DpuSegment {
  uint64_t op;
  uint64_t leaf_id;
  uint64_t num_keys;
  uint64_t keys[128];
  uint64_t values[128];
} __attribute__((aligned(8)));

struct DpuResult {
  uint64_t op;
  uint64_t leaf_id;
  uint64_t num_keys;
  uint64_t values[128];
  uint64_t code[128];
} __attribute__((aligned(8)));

#ifdef __cplusplus
}

namespace alex::pim {
using ::DpuCode;
using ::DpuResult;
using ::DpuSegment;
using ::OpCode;
constexpr uint64_t kTombstoneValue = TOMBSTONE_VALUE;
constexpr size_t kMaxSegmentKeys = 128;
}

static_assert(sizeof(DpuSegment) == 2072, "DpuSegment size must stay ABI stable");
static_assert(sizeof(DpuResult) == 2072, "DpuResult size must stay ABI stable");
static_assert(offsetof(DpuSegment, keys) % 8 == 0, "keys must be 8-byte aligned");
#endif
