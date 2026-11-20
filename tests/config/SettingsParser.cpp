#include "emp/config/SettingsManager.hpp"
#include "third-party/Catch/single_include/catch2/catch.hpp"

TEST_CASE("Settings syntax inspection never invokes setters or directives", "[config]") {
  emp::SettingsManager settings;
  int width = 3, calls = 0;
  settings.AddSetting("grid.width", width, "Width");
  settings.AddKeyword("on", [&](auto) { ++calls; }, "Event");
  const auto result =
    settings.ParseConfiguration("# grid width\ngrid { width = 4; }\non start inject \"a b.org\"\n");
  REQUIRE(result);
  REQUIRE(width == 3);
  REQUIRE(calls == 0);
  REQUIRE(result->size() == 4);
  CHECK((*result)[1].name == "grid.width");
  CHECK((*result)[0].location.line == 2);
  CHECK((*result)[0].location.column == 1);
  CHECK((*result)[3].arguments.back() == "\"a b.org\"");
  std::istringstream input("grid { width = 4; }\non start inject \"a b.org\"\n");
  CHECK(settings.Load(input));
  CHECK(width == 4);
  CHECK(calls == 1);
  CHECK(settings.SnapshotSettings().at("grid.width") == "4");
  CHECK(settings.SnapshotSettings([](const auto &) { return false; }).empty());
}

TEST_CASE("Settings parser diagnoses invalid syntax and preserves raw nested commands",
          "[config]") {
  emp::SettingsParser parser;
  for (const auto & text : {"grid { width = ; }", "}", "grid {", "width = \"unterminated"}) {
    CHECK_FALSE(parser.Parse(text));
  }
  auto error = parser.Parse("# } should be ignored\n  }");
  REQUIRE_FALSE(error);
  CHECK(error.error()[0].location.line == 2);
  CHECK(error.error()[0].location.column == 3);
  CHECK_FALSE(parser.Parse(emp::String(std::string("x=1\0x=2", 7))));
  auto nested =
    parser.Parse("on start command > \"file name\"", [](const auto & n) { return n == "on"; });
  REQUIRE(nested);
  CHECK(nested->front().arguments[2] == ">");
  CHECK(emp::SettingsManager::DecodeCommandArgument("'a b'") == "a b");
  CHECK(emp::SettingsManager::DecodeCommandArgument("a b") == "a b");
  CHECK_FALSE(emp::SettingsManager::TryDecodeCommandArgument("\"bad"));
}

TEST_CASE("Malformed directive literals report their actual source location", "[config]") {
  auto bad = emp::SettingsParser{}.Parse("# comment\n  custom \"unterminated");
  REQUIRE_FALSE(bad);
  CHECK(bad.error().front().location.line == 2);
  CHECK(bad.error().front().location.column == 10);
  auto unclosed = emp::SettingsParser{}.Parse("\n  nested {\n value = 3;\n");
  REQUIRE_FALSE(unclosed);
  CHECK(unclosed.error().front().location.line == 2);
}
