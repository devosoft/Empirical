#include "emp/data/DataOutput.hpp"

#include "emp/io/file_utils.hpp"
#include "third-party/Catch/single_include/catch2/catch.hpp"

TEST_CASE("CSV append verifies schemas without destroying existing data", "[data][io]") {
  const auto path =
    std::filesystem::temp_directory_path() /
    ("emp-csv-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  const std::string column = "line\nbreak";
  {
    emp::DataOutput csv(path.string());
    csv.AddColumn("", [] { return 1; });
    csv.AddColumn(column, [] { return "a,\"b"; });
    REQUIRE(csv.TryOutput());
  }
  const auto original = emp::ReadFile(path);
  REQUIRE(original);
  CHECK(original->starts_with(",\"line\nbreak\"\n"));
  {
    emp::DataOutput csv(path.string());
    csv.SetAppend();
    csv.AddColumn("", [] { return 2; });
    csv.AddColumn(column, [] { return "next"; });
    REQUIRE(csv.TryOutput());
  }
  const auto appended = emp::ReadFile(path);
  REQUIRE(appended);
  CHECK(appended->starts_with(*original));
  CHECK(appended->ends_with("2,next\n"));
  {
    emp::DataOutput csv(path.string());
    csv.SetAppend();
    csv.AddColumn("wrong", [] { return 1; });
    CHECK_FALSE(csv.TryOutput());
    CHECK_FALSE(csv.GetLastError().empty());
  }
  const auto unchanged = emp::ReadFile(path);
  REQUIRE(unchanged);
  CHECK(*unchanged == *appended);
  std::filesystem::remove(path);
}

TEST_CASE("CSV stream errors and disabled output are recoverable", "[data]") {
  int calls = 0;
  emp::DataOutput csv;
  csv.AddColumn("value", [&] {
    ++calls;
    return 4;
  });
  std::ostringstream output;
  output.setstate(std::ios::badbit);
  CHECK_FALSE(csv.TryOutputLine(output));
  calls = 0;
  csv.SetEnabled(false);
  CHECK(csv.TryOutputLine(output));
  CHECK(calls == 0);
  CHECK(csv.GetColumnNames().front() == "value");
}
