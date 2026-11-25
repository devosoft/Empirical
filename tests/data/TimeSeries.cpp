#include "emp/data/TimeSeries.hpp"

#include "third-party/Catch/single_include/catch2/catch.hpp"

TEST_CASE("Bounded history thins and resumes with the same sampling schedule",
          "[data][serialize]") {
  emp::TimeSeries<double> history(8, 2);
  for (uint64_t i = 0; i < 100; ++i) { REQUIRE(history.Record(i, double(i))); }
  CHECK(history.GetSamples().size() <= 8);
  CHECK(history.GetStride() > 1);
  CHECK(history.GetSamples().front().coordinate == 0);
  const auto bytes = emp::ToBytes(history);
  REQUIRE(bytes);
  auto copy = emp::FromBytes<emp::TimeSeries<double>>(*bytes);
  REQUIRE(copy);
  for (uint64_t i = 100; i < 1000; ++i) {
    REQUIRE(history.Record(i, double(i)));
    REQUIRE(copy->Record(i, double(i)));
  }
  REQUIRE(history.Record(1000, 7, true));
  REQUIRE(history.Record(1000, 8, true));
  REQUIRE(copy->Record(1000, 8, true));
  CHECK(history.GetSamples().back().value == 8);
  CHECK(history.GetSamples().size() <= 8);
  const auto actual = emp::ToBytes(history), expected = emp::ToBytes(*copy);
  REQUIRE(actual);
  REQUIRE(expected);
  CHECK(*actual == *expected);
  CHECK_FALSE(history.Record(1, 0));
  emp::TimeSeries<int> disabled(2, 0);
  auto skipped = disabled.Record(0, 1, true);
  REQUIRE(skipped);
  CHECK_FALSE(*skipped);
}
