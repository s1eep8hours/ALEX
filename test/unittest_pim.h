#pragma once

#include "doctest.h"

#include "../src/pim/host/HostOverflowMap.h"
#include "../src/pim/host/PimAlexIndex.h"
#include "../src/pim/shared/protocol.h"

TEST_CASE("protocol layout stays stable") {
  CHECK(sizeof(DpuSegment) == 2072);
  CHECK(sizeof(DpuResult) == 2072);
  CHECK((offsetof(DpuSegment, keys) % 8) == 0);
}

TEST_CASE("overflow map supports tombstone overwrite") {
  alex::pim::HostOverflowMap map(2);
  uint64_t out = 0;
  CHECK(map.insert(0, 100, 200));
  CHECK(map.get(0, 100, out));
  CHECK(out == 200);
  CHECK(map.remove(0, 100));
  CHECK(map.is_deleted(0, 100));
  CHECK(map.insert(0, 100, 300));
  CHECK(map.get(0, 100, out));
  CHECK(out == 300);
}

TEST_CASE("pim alex index basic lookup insert remove") {
  alex::pim::PimAlexIndex idx(2, 2);
  idx.bulk_load({{1, 11}, {2, 22}});

  uint64_t v = 0;
  CHECK(idx.lookup(1, v));
  CHECK(v == 11);

  CHECK(idx.insert(3, 33));
  CHECK(idx.lookup(3, v));
  CHECK(v == 33);

  CHECK(idx.remove(3));
  CHECK_FALSE(idx.lookup(3, v));
  CHECK(idx.last_code() == RESP_DELETED);
}

TEST_CASE("scan unsupported after updates") {
  alex::pim::PimAlexIndex idx;
  idx.bulk_load({{10, 100}, {11, 110}});
  auto initial = idx.scan(10, 12);
  CHECK(initial.size() == 2);
  CHECK(idx.insert(12, 120));
  auto after = idx.scan(10, 13);
  CHECK(after.empty());
  CHECK(idx.last_code() == RESP_SCAN_UNSUPPORTED_AFTER_UPDATES);
}
