/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/io/file_utils.hpp
 */
/** Checked whole-file I/O and same-filesystem temporary-file replacement. */
#pragma once
#ifndef INCLUDE_EMP_IO_FILE_UTILS_HPP_GUARD
#define INCLUDE_EMP_IO_FILE_UTILS_HPP_GUARD
#include <atomic>
#include <chrono>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>

namespace emp {
  struct FileError {
    std::filesystem::path path;
    std::string message;
    std::error_code code{};
    bool operator==(const FileError &) const = default;
  };

  struct FileWriteOptions {
    bool create_directories = false;
    bool append             = false;
  };

  [[nodiscard]] inline std::expected<std::string, FileError>
  ReadFile(const std::filesystem::path & path, size_t max_bytes = 64 * 1024 * 1024) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) { return std::unexpected(FileError{path, "Cannot open input file."}); }
    const auto end = input.tellg();
    if (end < 0 || uintmax_t(end) > max_bytes ||
        uintmax_t(end) > uintmax_t(std::numeric_limits<std::streamsize>::max())) {
      return std::unexpected(
        FileError{path, "Input file exceeds the byte limit or cannot be sized."});
    }
    std::string contents(static_cast<size_t>(end), '\0');
    input.seekg(0);
    if (!input.read(contents.data(), static_cast<std::streamsize>(contents.size()))) {
      return std::unexpected(FileError{path, "Unable to read complete input file."});
    }
    return contents;
  }

  [[nodiscard]] inline std::expected<void, FileError> WriteFile(const std::filesystem::path & path,
                                                                std::string_view contents,
                                                                FileWriteOptions options = {}) {
    if (contents.size() > size_t(std::numeric_limits<std::streamsize>::max())) {
      return std::unexpected(FileError{path, "Output exceeds the stream size limit."});
    }
    if (options.create_directories && !path.parent_path().empty()) {
      std::error_code error;
      std::filesystem::create_directories(path.parent_path(), error);
      if (error) {
        return std::unexpected(FileError{path, "Cannot create output directory.", error});
      }
    }
    std::ofstream output(path,
                         std::ios::binary | std::ios::out |
                           (options.append ? std::ios::app : std::ios::trunc));
    if (!output) { return std::unexpected(FileError{path, "Cannot open output file."}); }
    if (!output.write(contents.data(), static_cast<std::streamsize>(contents.size())) ||
        !output.flush()) {
      return std::unexpected(FileError{path, "Unable to write complete output file."});
    }
    output.close();
    if (!output) { return std::unexpected(FileError{path, "Unable to close output file."}); }
    return {};
  }

  /// Atomically replace a path where the platform/filesystem supports rename replacement.
  /// This does not promise power-loss durability. Existing files are never removed first.
  [[nodiscard]] inline std::expected<void, FileError> AtomicWriteFile(
    const std::filesystem::path & path,
    std::string_view contents,
    bool create_directories = false) {
    const auto parent =
      path.parent_path().empty() ? std::filesystem::path(".") : path.parent_path();
    std::error_code error;
    if (create_directories) {
      std::filesystem::create_directories(parent, error);
      if (error) {
        return std::unexpected(FileError{path, "Cannot create output directory.", error});
      }
    }
    static std::atomic<uint64_t> sequence{0};
    std::filesystem::path temporary;
    for (int attempt = 0; attempt < 100; ++attempt) {
      const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
      temporary =
        parent / (".emp-write-" + std::to_string(stamp) + "-" + std::to_string(sequence++));
      if (std::filesystem::create_directory(temporary, error)) { break; }
      if (error) {
        return std::unexpected(FileError{path, "Cannot reserve temporary directory.", error});
      }
      temporary.clear();
    }
    if (temporary.empty()) {
      return std::unexpected(FileError{path, "Cannot reserve a unique temporary path."});
    }

    struct Cleanup {
      std::filesystem::path path;

      ~Cleanup() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
      }
    } cleanup{temporary};

    const auto payload = temporary / "contents";
    if (auto written = WriteFile(payload, contents); !written) {
      auto failure = written.error();
      failure.path = path;
      return std::unexpected(std::move(failure));
    }
    std::filesystem::rename(payload, path, error);
    if (error) { return std::unexpected(FileError{path, "Cannot replace output file.", error}); }
    return {};
  }
}  // namespace emp
#endif
