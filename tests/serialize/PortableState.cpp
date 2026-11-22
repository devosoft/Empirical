#include "emp/bits/BitArray.hpp"
#include "emp/bits/BitSet.hpp"
#include "emp/bits/BitVector.hpp"
#include "emp/geometry/Physics2D.hpp"
#include "third-party/Catch/single_include/catch2/catch.hpp"

template <typename B>
std::string PortableBits(B & bits) {
  std::ostringstream output;
  emp::SerialPod pod(output, emp::SerialPod::Format::BINARY);
  bits.SerializePortable(pod);
  REQUIRE(pod.Good());
  return output.str();
}

template <typename B>
bool LoadPortableBits(B & bits, const std::string & data) {
  std::istringstream input(data);
  emp::SerialPod pod(input, emp::SerialPod::Format::BINARY);
  bits.SerializePortable(pod);
  return pod.Good();
}

TEST_CASE("Portable bits encode logical values across storage representations", "[serialize]") {
  emp::BitVector source(10);
  source.Set(0);
  source.Set(7);
  source.Set(9);
  const std::string expected{char(1), char(10), char(0x81), char(2)};
  CHECK(PortableBits(source) == expected);
  emp::BitArray<10> fixed;
  emp::BitSet<10> reversed;
  REQUIRE(LoadPortableBits(fixed, expected));
  REQUIRE(LoadPortableBits(reversed, expected));
  CHECK(fixed[0]);
  CHECK(fixed[7]);
  CHECK(fixed[9]);
  CHECK(fixed.CountOnes() == 3);
  CHECK(PortableBits(reversed) == expected);
  emp::BitArray<9> wrong_size;
  CHECK_FALSE(LoadPortableBits(wrong_size, expected));
  emp::StaticBitVector<9> capped;
  CHECK_FALSE(LoadPortableBits(capped, expected));
  CHECK_FALSE(LoadPortableBits(source, expected.substr(0, 3)));
  auto padding   = expected;
  padding.back() = char(0x82);
  CHECK_FALSE(LoadPortableBits(source, padding));
  auto version = expected;
  version[0]   = 2;
  CHECK_FALSE(LoadPortableBits(source, version));
}

TEST_CASE("Byte helpers reject truncated and trailing input with offsets", "[serialize]") {
  std::vector<uint64_t> values{0, 127, 128, UINT64_MAX};
  const auto bytes = emp::ToBytes(values);
  REQUIRE(bytes);
  const auto roundtrip = emp::FromBytes<decltype(values)>(*bytes);
  REQUIRE(roundtrip);
  CHECK(*roundtrip == values);
  auto trailing = emp::FromBytes<decltype(values)>(*bytes + "x");
  REQUIRE_FALSE(trailing);
  CHECK(trailing.error().offset == bytes->size());
  CHECK_FALSE(emp::FromBytes<decltype(values)>(bytes->substr(0, bytes->size() - 1)));
  CHECK_FALSE(emp::FromBytes<decltype(values)>(*bytes, 1));
}

TEST_CASE("Portable body serialization normalizes inactivity and restores active physics",
          "[serialize][geometry]") {
  emp::PhysicsBody inactive;
  std::ostringstream empty;
  emp::SerialPod save_empty(empty, emp::SerialPod::Format::BINARY);
  inactive.SerializePortable(save_empty);
  CHECK(empty.str() == std::string({char(1), char(0)}));
  emp::Physics original({100, 100}), restored({100, 100});
  const auto id = original.AddBody(emp::Circle{emp::Point{10.25, 20.5}, 3});
  original.GetBody(id).SetVelocity({.125, -.25});
  const auto copy_id = restored.AddBody(emp::Circle{emp::Point{1, 1}, 1});
  std::ostringstream output;
  emp::SerialPod save(output, emp::SerialPod::Format::BINARY);
  original.GetBody(id).SerializePortable(save);
  std::istringstream input(output.str());
  emp::SerialPod load(input, emp::SerialPod::Format::BINARY);
  restored.GetBody(copy_id).SerializePortable(load);
  REQUIRE(load.Good());
  CHECK(restored.GetBody(copy_id).X() == 10.25);
  CHECK(restored.GetBody(copy_id).GetVelocity().Y() == -.25);
  std::istringstream removed(empty.str());
  emp::SerialPod load_removed(removed, emp::SerialPod::Format::BINARY);
  restored.GetBody(copy_id).SerializePortable(load_removed);
  CHECK_FALSE(restored.GetBody(copy_id).IsActive());
}

TEST_CASE("Const associative snapshots can be serialized without copying", "[serialize]") {
  const std::map<std::string, uint64_t> original{{"a", 1}, {"b", UINT64_MAX}};
  auto bytes = emp::ToBytes(original);
  REQUIRE(bytes);
  auto result = emp::FromBytes<std::map<std::string, uint64_t>>(*bytes);
  REQUIRE(result);
  CHECK(*result == original);
}

TEST_CASE("Invalid portable physics orientations fail before angle conversion",
          "[serialize][geometry]") {
  emp::Physics world({100, 100});
  auto id = world.AddBody(emp::Circle{emp::Point{5, 5}, 2});
  std::ostringstream output;
  emp::SerialPod save(output, emp::SerialPod::Format::BINARY);
  world.GetBody(id).emp::SurfaceBody::SerializePortable(save);
  double time = 0, vx = 0, vy = 0, mass = 1, radius = 2, shift = 0, portion = NAN;
  emp::vector<size_t> links;
  save(time, vx, vy, mass, radius, shift, shift, shift, shift, portion, links);
  std::istringstream input(output.str());
  emp::SerialPod load(input, emp::SerialPod::Format::BINARY);
  world.GetBody(id).SerializePortable(load);
  CHECK_FALSE(load.Good());
}
