#include "emp/io/InputArchive.hpp"
#include "third-party/Catch/single_include/catch2/catch.hpp"

struct FileTestDirectory {
  std::filesystem::path path =
    std::filesystem::temp_directory_path() /
    ("emp-files-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

  FileTestDirectory() { std::filesystem::create_directories(path); }

  ~FileTestDirectory() {
    std::error_code ignored;
    std::filesystem::remove_all(path, ignored);
  }
};

TEST_CASE("Checked file writes preserve binary content and report failures", "[io]") {
  FileTestDirectory folder;
  const auto file = folder.path / "nested" / "data.bin";
  const std::string bytes("A\0\xffz", 4);
  REQUIRE(emp::AtomicWriteFile(file, bytes, true));
  CHECK(emp::ReadFile(file) == bytes);
  CHECK_FALSE(emp::ReadFile(file, 3));
  REQUIRE(emp::AtomicWriteFile(file, "replacement"));
  CHECK(emp::ReadFile(file) == "replacement");
  CHECK_FALSE(emp::WriteFile(folder.path, "cannot replace directory"));
  CHECK_FALSE(emp::AtomicWriteFile(folder.path, "cannot replace directory"));
  CHECK(emp::ReadFile(file) == "replacement");
  size_t directories = 0;
  for (const auto & entry : std::filesystem::directory_iterator(folder.path)) {
    (void) entry;
    ++directories;
  }
  CHECK(directories == 1);
  REQUIRE(emp::WriteFile(file, "!", {.append = true}));
  CHECK(emp::ReadFile(file) == "replacement!");
}

TEST_CASE("Input archives survive missing sources and enforce replacement limits",
          "[io][serialize]") {
  FileTestDirectory folder;
  const auto file = folder.path / "source.bin";
  REQUIRE(emp::WriteFile(file, std::string("a\0b", 3)));
  emp::InputArchive archive(4, 5);
  int resolutions = 0;
  auto resolve    = [&](std::string_view) {
    ++resolutions;
    return file;
  };
  REQUIRE(archive.Read("input", resolve));
  std::filesystem::remove(file);
  CHECK(archive.Read("input", resolve) == std::string("a\0b", 3));
  CHECK(resolutions == 1);
  CHECK_FALSE(archive.Insert("other", "abc"));
  CHECK(archive.GetTotalBytes() == 3);
  REQUIRE(archive.Insert("input", "x"));
  REQUIRE(archive.Insert("other", "abcd"));
  CHECK(archive.GetTotalBytes() == 5);
  const auto bytes = emp::ToBytes(archive);
  REQUIRE(bytes);
  emp::InputArchive restored(4, 5);
  REQUIRE(emp::FromBytes(*bytes, restored));
  CHECK(restored.GetEntries() == archive.GetEntries());
  emp::InputArchive bounded(1, 1);
  CHECK_FALSE(emp::FromBytes(*bytes, bounded));
  CHECK(bounded.GetEntries().empty());
  CHECK(archive.Erase("other"));
  CHECK(archive.GetTotalBytes() == 1);
}
