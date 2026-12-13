#include <doctest/doctest.h>

#include "adapters/storage/json-file-database.hpp"
#include "shared/runtime.hpp"

#include <filesystem>
#include <fstream>

using namespace conflux;

TEST_CASE("isoFromEpochMs matches Date#toISOString") {
  CHECK(isoFromEpochMs(0) == "1970-01-01T00:00:00.000Z");
  CHECK(isoFromEpochMs(1789689600000LL) == "2026-09-18T00:00:00.000Z");
  CHECK(epochMsFromIso("2026-09-18T00:00:00.000Z") == 1789689600000LL);
  CHECK(epochMsFromIso("2026-09-18T00:00:01Z") == 1789689601000LL);
  CHECK(epochMsFromIso("garbage") == -1);
}

TEST_CASE("UuidIds uses the prefix and a v4 uuid") {
  UuidIds ids;
  const auto id = ids.next("tide");
  CHECK(id.rfind("tide_", 0) == 0);
  CHECK(id.size() == 5 + 36);
  CHECK(id[5 + 14] == '4');
}

TEST_CASE("MemoryDatabase replaces by id and filters by project") {
  adapters::MemoryDatabase db;
  db.putRow("tides", Json{{"id", "a"}, {"projectCode", "P"}, {"n", 1}});
  db.putRow("tides", Json{{"id", "b"}, {"projectCode", "Q"}});
  db.putRow("tides", Json{{"id", "a"}, {"projectCode", "P"}, {"n", 2}});
  CHECK(db.rows("tides").size() == 2);
  CHECK(db.row("tides", "a")->at("n") == 2);
  CHECK_FALSE(db.row("tides", "zz").has_value());
}

TEST_CASE("JsonFileDatabase round-trips the version 1 document and rejects other versions") {
  const auto dir = std::filesystem::temp_directory_path() / ("conflux-kernel-" + UuidIds().next("t"));
  {
    auto db = adapters::JsonFileDatabase::open(dir);
    db->putRow("variants", Json{{"id", "v1"}, {"projectCode", "P"}});
  }
  auto again = adapters::JsonFileDatabase::open(dir);
  CHECK(again->row("variants", "v1").has_value());
  CHECK(again->rows("tides").empty());
  {
    std::ofstream(dir / adapters::STATE_FILE) << R"({"version":2,"collections":{}})";
  }
  CHECK_THROWS(adapters::JsonFileDatabase::open(dir));
  std::filesystem::remove_all(dir);
}
