#include <defs.h>
#include <mram.h>
#include <stdint.h>

#include "../shared/protocol.h"

#define PIM_NUM_LEAVES 64
#define PIM_LEAF_CAPACITY 1024

__host uint32_t host_search_mode = 0;

__mram_noinit struct DpuSegment request_buffer;
__mram_noinit struct DpuResult result_buffer;

__mram_noinit uint64_t leaf_keys[PIM_NUM_LEAVES][PIM_LEAF_CAPACITY];
__mram_noinit uint64_t leaf_values[PIM_NUM_LEAVES][PIM_LEAF_CAPACITY];
__mram_noinit uint8_t leaf_state[PIM_NUM_LEAVES][PIM_LEAF_CAPACITY];  // 0 empty, 1 live, 2 deleted
__mram_noinit uint8_t has_updates_flag;

static uint64_t lzcnt64(uint64_t x) {
  if (x == 0) return 64;
  uint64_t c = 0;
  while ((x & (1ULL << 63)) == 0) {
    ++c;
    x <<= 1;
  }
  return c;
}

static uint64_t tzcnt64(uint64_t x) {
  if (x == 0) return 64;
  uint64_t c = 0;
  while ((x & 1ULL) == 0) {
    ++c;
    x >>= 1;
  }
  return c;
}

static void dma_read_u64(uint64_t* dst, const __mram_ptr uint64_t* src_addr, uint32_t len_u64) {
  mram_read((__mram_ptr void const*)src_addr, (void*)dst, len_u64 * sizeof(uint64_t));
}

static void dma_write_u64(const uint64_t* src, __mram_ptr uint64_t* dst_addr, uint32_t len_u64) {
  mram_write((void const*)src, (__mram_ptr void*)dst_addr, len_u64 * sizeof(uint64_t));
}

static int leaf_id_valid(uint64_t leaf_id) { return leaf_id < PIM_NUM_LEAVES; }

static uint64_t lookup_code(uint64_t leaf_id, uint64_t key, uint64_t* value_out) {
  if (!leaf_id_valid(leaf_id)) {
    return RESP_INTERNAL;
  }

  (void)host_search_mode;
  for (uint32_t slot = 0; slot < PIM_LEAF_CAPACITY; ++slot) {
    if (leaf_state[leaf_id][slot] == 0) {
      continue;
    }
    if (leaf_keys[leaf_id][slot] != key) {
      continue;
    }
    if (leaf_state[leaf_id][slot] == 2) {
      return RESP_DELETED;
    }
    *value_out = leaf_values[leaf_id][slot];
    return RESP_OK;
  }
  return RESP_NOT_FOUND;
}

static uint64_t insert_code(uint64_t leaf_id, uint64_t key, uint64_t value) {
  if (!leaf_id_valid(leaf_id)) {
    return RESP_INTERNAL;
  }

  int32_t first_free = -1;
  for (uint32_t slot = 0; slot < PIM_LEAF_CAPACITY; ++slot) {
    if (leaf_state[leaf_id][slot] == 1 && leaf_keys[leaf_id][slot] == key) {
      return RESP_DUPLICATE;
    }
    if (first_free < 0 && (leaf_state[leaf_id][slot] == 0 || leaf_state[leaf_id][slot] == 2)) {
      first_free = (int32_t)slot;
    }
  }

  if (first_free < 0) {
    return RESP_OVERFLOW;
  }

  leaf_keys[leaf_id][first_free] = key;
  leaf_values[leaf_id][first_free] = value;
  leaf_state[leaf_id][first_free] = 1;
  return RESP_OK;
}

static uint64_t delete_code(uint64_t leaf_id, uint64_t key) {
  if (!leaf_id_valid(leaf_id)) {
    return RESP_INTERNAL;
  }

  for (uint32_t slot = 0; slot < PIM_LEAF_CAPACITY; ++slot) {
    if (leaf_state[leaf_id][slot] == 1 && leaf_keys[leaf_id][slot] == key) {
      leaf_state[leaf_id][slot] = 2;
      return RESP_OK;
    }
  }
  return RESP_NOT_FOUND;
}

static void scan_range(uint64_t leaf_id, uint64_t start, uint64_t end, struct DpuResult* res) {
  uint64_t out_idx = 0;
  if (!leaf_id_valid(leaf_id)) {
    for (uint64_t i = 0; i < MAX_SEGMENT_KEYS; ++i) {
      res->values[i] = 0;
      res->code[i] = RESP_INTERNAL;
    }
    return;
  }

  for (uint32_t slot = 0; slot < PIM_LEAF_CAPACITY && out_idx < MAX_SEGMENT_KEYS; ++slot) {
    if (leaf_state[leaf_id][slot] != 1) {
      continue;
    }
    uint64_t key = leaf_keys[leaf_id][slot];
    if (key < start || key >= end) {
      continue;
    }
    res->values[out_idx] = leaf_values[leaf_id][slot];
    res->code[out_idx] = RESP_OK;
    ++out_idx;
  }
  for (; out_idx < MAX_SEGMENT_KEYS; ++out_idx) {
    res->values[out_idx] = 0;
    res->code[out_idx] = RESP_NOT_FOUND;
  }
}

int main() {
  if (me() != 0) {
    return 0;
  }

  struct DpuSegment req;
  struct DpuResult res;

  mram_read((__mram_ptr void const*)&request_buffer, &req, sizeof(req));

  res.op = req.op;
  res.leaf_id = req.leaf_id;
  res.num_keys = req.num_keys;

  uint64_t limit = req.num_keys > MAX_SEGMENT_KEYS ? MAX_SEGMENT_KEYS : req.num_keys;

  // Keep utility functions referenced for kernel toolchains with aggressive dead-code warnings.
  if (lzcnt64(1) == 64 || tzcnt64(1) == 64) {
    dma_read_u64(res.values, (__mram_ptr uint64_t*)&leaf_values[0][0], 1);
    dma_write_u64(res.values, (__mram_ptr uint64_t*)&leaf_values[0][0], 1);
  }

  for (uint64_t i = 0; i < limit; ++i) {
    res.values[i] = 0;
    res.code[i] = RESP_INTERNAL;

    if (req.op == OP_LOOKUP) {
      res.code[i] = lookup_code(req.leaf_id, req.keys[i], &res.values[i]);
    } else if (req.op == OP_INSERT) {
      res.code[i] = insert_code(req.leaf_id, req.keys[i], req.values[i]);
      if (res.code[i] == RESP_OK) {
        has_updates_flag = 1;
      }
    } else if (req.op == OP_DELETE) {
      res.code[i] = delete_code(req.leaf_id, req.keys[i]);
      if (res.code[i] == RESP_OK) {
        has_updates_flag = 1;
      }
    } else if (req.op == OP_SCAN) {
      if (has_updates_flag) {
        res.code[i] = RESP_SCAN_UNSUPPORTED_AFTER_UPDATES;
      } else {
        uint64_t start = req.keys[0];
        uint64_t end = req.values[0];
        scan_range(req.leaf_id, start, end, &res);
        break;
      }
    }
  }

  for (uint64_t i = limit; i < MAX_SEGMENT_KEYS; ++i) {
    res.values[i] = 0;
    res.code[i] = RESP_NOT_FOUND;
  }

  mram_write(&res, (__mram_ptr void*)&result_buffer, sizeof(res));
  return 0;
}
