/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/io/InputArchive.hpp
 */
/** Serializable, size-bounded named input snapshots with caller-defined path resolution. */
#pragma once
#ifndef INCLUDE_EMP_IO_INPUT_ARCHIVE_HPP_GUARD
#define INCLUDE_EMP_IO_INPUT_ARCHIVE_HPP_GUARD
#include <functional>
#include <map>

#include "../serialize/SerialPod.hpp"

#include "file_utils.hpp"

namespace emp {
  class InputArchive {
    std::map<std::string, std::string> entries;
    size_t total_bytes = 0;
    size_t max_file_bytes, max_total_bytes;
  public:
    using Resolver = std::function<std::filesystem::path(std::string_view)>;

    explicit InputArchive(size_t per_file = 64 * 1024 * 1024, size_t total = 64 * 1024 * 1024)
      : max_file_bytes(per_file), max_total_bytes(total) {}

    [[nodiscard]] const auto & GetEntries() const { return entries; }

    [[nodiscard]] size_t GetTotalBytes() const { return total_bytes; }

    [[nodiscard]] bool Contains(const std::string & name) const { return entries.contains(name); }

    [[nodiscard]] std::expected<void, FileError> Insert(const std::string & name,
                                                        std::string contents) {
      if (name.empty() || name.size() > 4096 || name.find('\0') != std::string::npos) {
        return std::unexpected(
          FileError{name, "Input names must contain 1–4096 bytes and no NUL."});
      }
      const size_t previous = Contains(name) ? entries.at(name).size() : 0;
      if (contents.size() > max_file_bytes || contents.size() > max_total_bytes ||
          total_bytes - previous > max_total_bytes - contents.size()) {
        return std::unexpected(FileError{name, "Input archive byte limit exceeded."});
      }
      total_bytes = total_bytes - previous + contents.size();
      entries.insert_or_assign(name, std::move(contents));
      return {};
    }

    [[nodiscard]] std::expected<std::string, FileError> Read(const std::string & name,
                                                             const Resolver & resolve = {}) {
      if (Contains(name)) { return entries.at(name); }
      const auto path = resolve ? resolve(name) : std::filesystem::path(name);
      auto contents   = ReadFile(path, max_file_bytes);
      if (!contents) { return std::unexpected(contents.error()); }
      if (auto inserted = Insert(name, *contents); !inserted) {
        return std::unexpected(inserted.error());
      }
      return contents;
    }

    bool Erase(const std::string & name) {
      auto found = entries.find(name);
      if (found == entries.end()) { return false; }
      total_bytes -= found->second.size();
      entries.erase(found);
      return true;
    }

    void Clear() {
      entries.clear();
      total_bytes = 0;
    }

    void SerialSave(SerialPod & pod) const {
      pod.Save(entries.size());
      for (const auto & [name, contents] : entries) {
        pod.Save(name);
        pod.Save(contents);
      }
    }

    void SerialLoad(SerialPod & pod) {
      const size_t count = pod.LoadValue<size_t>();
      if (!pod.CheckContainerSize(count, sizeof(std::pair<std::string, std::string>))) { return; }
      InputArchive candidate(max_file_bytes, max_total_bytes);
      for (size_t i = 0; i < count && pod.Good(); ++i) {
        std::string name, contents;
        pod.LoadWithLimit(name, 4096);
        if (!pod.Good()) { return; }
        pod.LoadWithLimit(contents,
                          std::min(max_file_bytes, max_total_bytes - candidate.total_bytes));
        if (!pod.Good()) { return; }
        if (candidate.Contains(name) || !candidate.Insert(name, std::move(contents))) {
          pod.Fail();
          return;
        }
      }
      if (pod.Good()) {
        entries     = std::move(candidate.entries);
        total_bytes = candidate.total_bytes;
      }
    }
  };
}  // namespace emp
#endif
