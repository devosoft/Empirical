/** Exact-output native/wasm32 comparison; build with -ffp-contract=off. */
#include <bit>
#include <iomanip>
#include <iostream>
#include <memory>

#include "emp/bits/BitArray.hpp"
#include "emp/bits/BitVector.hpp"
#include "emp/config/SettingsManager.hpp"
#include "emp/data/StatsTracker.hpp"
#include "emp/data/TimeSeries.hpp"
#include "emp/geometry/Physics2D.hpp"
#include "emp/io/InputArchive.hpp"

uint64_t digest = 14'695'981'039'346'656'037ull;

void Feed(std::string_view bytes) {
  for (unsigned char c : bytes) {
    digest ^= c;
    digest *= 1'099'511'628'211ull;
  }
}

void FeedReal(double value) {
  auto bits = std::bit_cast<uint64_t>(value);
  for (size_t i = 0; i < 8; ++i) {
    char byte = char(bits & 255);
    Feed(std::string_view(&byte, 1));
    bits >>= 8;
  }
}

template <typename B>
void FeedBits(B & bits) {
  std::ostringstream out;
  emp::SerialPod pod(out, emp::SerialPod::Format::BINARY);
  bits.SerializePortable(pod);
  emp_always_assert(pod.Good());
  Feed(out.str());
}

int main() {
  for (size_t tick = 0; tick < 65536; ++tick) {
    emp::Angle a;
    a.SetPortion(double(tick) / 65536);
    auto p = a.GetPointDeterministic();
    FeedReal(p.X());
    FeedReal(p.Y());
  }
  std::cout << "angles " << std::hex << digest << '\n';
  digest = 14'695'981'039'346'656'037ull;
  emp::BitVector bits(131);
  emp::BitArray<131> fixed;
  for (size_t i : {0, 7, 8, 63, 64, 127, 130}) {
    bits.Set(i);
    fixed.Set(i);
  }
  FeedBits(bits);
  FeedBits(fixed);
  auto physics = std::make_unique<emp::Physics>(emp::Size2D{100, 100});
  auto id      = physics->AddBody(emp::Circle{emp::Point{2.125, 99.5}, 3});
  physics->GetBody(id).SetVelocity({.1, -.25});
  std::ostringstream out;
  emp::SerialPod body(out, emp::SerialPod::Format::BINARY);
  physics->GetBody(id).SerializePortable(body);
  Feed(out.str());
  emp::PhysicsBody inactive;
  std::ostringstream empty;
  emp::SerialPod no_body(empty, emp::SerialPod::Format::BINARY);
  inactive.SerializePortable(no_body);
  Feed(empty.str());
  emp::InputArchive archive;
  emp_always_assert(archive.Insert("binary", std::string("A\0\xff", 3)).has_value());
  auto bytes = emp::ToBytes(archive);
  emp_always_assert(bytes.has_value());
  Feed(*bytes);
  emp::TimeSeries<double> history(8, 2);
  for (uint64_t i = 0; i < 10000; ++i) {
    emp_always_assert(history.Record(i, double(i) / 7).has_value());
  }
  bytes = emp::ToBytes(history);
  emp_always_assert(bytes.has_value());
  Feed(*bytes);
  emp::StatsTracker<double> stats;
  for (double v : {1., 2., 3.5, 1000.25}) { stats.Add(v); }
  bytes = emp::ToBytes(stats);
  emp_always_assert(bytes.has_value());
  Feed(*bytes);
  auto settings = std::make_unique<emp::SettingsManager>();
  int number    = 1;
  settings->AddSetting("group.number", number, "Number");
  auto parsed = settings->ParseConfiguration("group { number = 2; }\ncustom \"a b\"\n");
  emp_always_assert(parsed.has_value());
  Feed(parsed->at(1).name.str());
  Feed(parsed->back().arguments.front().str());
  FeedReal(*emp::String("0.125").TryAs<double>());
  std::cout << "state " << std::hex << digest << '\n';
}
