/** Exercise the non-web additions under Emscripten as well as native compilers. */
#include <cassert>
#include <iostream>
#include "emp/base/notify.hpp"
#include "emp/config/SettingsManager.hpp"
#include "emp/math/sequence_utils.hpp"
#include "emp/tools/string_utils.hpp"

int main() {
  assert(emp::FormatFixedPoint(1.23e-12) == "0.00000000000123");
  assert(emp::FormatFixedPoint(1e21) == "1000000000000000000000");
  assert(emp::FormatFixedPoint(-0.0) == "-0");
  assert(emp::calc_edit_distance(std::string("prefixAsuffix"), std::string("prefixBsuffix")) == 1);
  assert(emp::calc_edit_distance(emp::vector<int>{1, 2}, emp::vector<int>{}) == 2);
  emp::SettingsManager settings;
  int8_t small = 5;
  double value = 0;
  settings.AddSetting("small", small, "").AddSetting("value", value, "");
  settings.Metadata("value").SetRange(0, 1);
  assert(!settings.TrySet("small", "128"));
  assert(!settings.TrySet("value", "inf"));
  assert(!settings.TrySet("value", "3", true));
  assert(settings.TrySet("value", "0.125", true));
  const std::map<emp::String, emp::String> batch{{"value", "0.5"}, {"small", "999"}};
  assert(!settings.TryApplySettingValues(batch));
  assert(value == 0.125 && small == 5);
  emp::notify::ScopedCapture outer;
  emp::notify::Warning("outer");
  {
    emp::notify::ScopedCapture inner;
    emp::notify::Warning("inner");
    assert(inner.Message() == "inner");
  }
  assert(outer.Message() == "outer");
  std::cout << "Native helper Emscripten regressions passed.\n";
}
