/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/data/DataOutput.hpp
 */
/** Callable CSV columns with checked output and schema-verified append support. */
#pragma once
#ifndef INCLUDE_EMP_DATA_DATA_OUTPUT_HPP_GUARD
#define INCLUDE_EMP_DATA_DATA_OUTPUT_HPP_GUARD
#include <concepts>
#include <expected>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>

#include "../base/assert.hpp"
#include "../base/notify.hpp"
#include "../base/vector.hpp"
#include "../tools/String.hpp"

namespace emp {
  class DataOutput {
    String filename;
    std::filesystem::path filepath;
    std::unique_ptr<std::ofstream> fp;
    using fun_t = std::function<String()>;
    vector<String> output_names;
    vector<fun_t> output_funs;
    bool append = false, verify_header = true, create_directories = false, enabled = true;
    String last_error;

    std::expected<void, String> Fail(const String & error) {
      last_error = error;
      return std::unexpected(error);
    }

    std::expected<bool, String> OpenFile() {
      if (filename.empty()) { return std::unexpected(String("DataOutput filename is empty.")); }
      const auto path = filepath / filename.str();
      std::error_code error;
      if (create_directories && !path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) {
          return std::unexpected(String("Cannot create output directory: ") + error.message());
        }
      }
      bool has_data = false;
      if (append) {
        const bool exists = std::filesystem::exists(path, error);
        if (error) {
          return std::unexpected(String("Cannot inspect output file: ") + error.message());
        }
        if (exists) {
          const auto size = std::filesystem::file_size(path, error);
          if (error) {
            return std::unexpected(String("Cannot size output file: ") + error.message());
          }
          has_data = size != 0;
        }
        if (has_data && verify_header) {
          std::ifstream existing(path, std::ios::binary);
          const auto expected = GetHeader() + "\n";
          std::string header(expected.size(), '\0');
          if (!existing.read(header.data(), header.size()) || header != expected) {
            return std::unexpected(String("Cannot append CSV with different column names: ") +
                                   path.string());
          }
        }
      }
      auto opened = std::make_unique<std::ofstream>(path,
                                                    std::ios::binary | std::ios::out |
                                                      (append ? std::ios::app : std::ios::trunc));
      if (!*opened) { return std::unexpected(String("Cannot open output file: ") + path.string()); }
      fp = std::move(opened);
      return !has_data;
    }

    void Require(std::expected<void, String> result) {
      if (!result) { emp::notify::Error(result.error()); }
    }
  public:
    DataOutput() = default;

    explicit DataOutput(const String & name) { SetFilename(name); }

    DataOutput(DataOutput &&)                  = default;
    DataOutput & operator=(DataOutput &&)      = default;
    DataOutput(const DataOutput &)             = delete;
    DataOutput & operator=(const DataOutput &) = delete;

    [[nodiscard]] bool IsActive() const { return !filename.empty(); }

    [[nodiscard]] size_t NumColumns() const { return output_names.size(); }

    [[nodiscard]] String GetFilename() const { return filename; }

    [[nodiscard]] std::filesystem::path GetFilepath() const { return filepath; }

    [[nodiscard]] const auto & GetColumnNames() const { return output_names; }

    [[nodiscard]] const String & GetLastError() const { return last_error; }

    [[nodiscard]] String GetHeader() const {
      String header;
      for (size_t i = 0; i < output_names.size(); ++i) {
        if (i) { header += ','; }
        header += output_names[i].AsCSVSafe();
      }
      return header;
    }

    void SetFilename(const String & name) {
      emp_assert(!fp);
      filename = name;
    }

    void SetFilepath(const std::filesystem::path & path) {
      emp_assert(!fp);
      filepath = path;
    }

    void SetAppend(bool value = true, bool check_schema = true) {
      emp_assert(!fp);
      append        = value;
      verify_header = check_schema;
    }

    void SetCreateDirectories(bool value = true) {
      emp_assert(!fp);
      create_directories = value;
    }

    void SetEnabled(bool value) { enabled = value; }

    void AddColumn(const String & name, fun_t fun) {
      emp_assert(!fp, "Columns cannot change after output starts.");
      output_names.push_back(name);
      output_funs.push_back(std::move(fun));
    }

    template <typename FUN>
      requires std::invocable<FUN>
    void AddColumn(const String & name, FUN fun) {
      AddColumn(name, fun_t([fun = std::move(fun)] { return emp::MakeString(fun()); }));
    }

    template <typename T>
      requires(!std::invocable<T>)
    void AddColumn(const String & name, const T & value) {
      AddColumn(name, [&value] { return emp::MakeString(value); });
    }

    [[nodiscard]] std::expected<void, String> TryOutputLine(std::ostream & output,
                                                            bool include_labels = false,
                                                            String separator    = ",") {
      if (!enabled) { return {}; }
      for (size_t i = 0; i < output_funs.size(); ++i) {
        if (i) { output << separator; }
        if (include_labels) { output << output_names[i] << ':'; }
        String value = output_funs[i]();
        if (!include_labels) { value.SetCSVSafe(); }
        output << value;
      }
      output << '\n';
      output.flush();
      if (!output) { return Fail("Failed writing data output."); }
      last_error.clear();
      return {};
    }

    [[nodiscard]] std::expected<void, String> TryPrintHeaders() {
      if (!enabled) { return {}; }
      bool print = true;
      if (!fp) {
        auto opened = OpenFile();
        if (!opened) { return Fail(opened.error()); }
        print = *opened;
      }
      if (print) { *fp << GetHeader() << '\n'; }
      fp->flush();
      if (!*fp) { return Fail("Failed writing CSV header."); }
      last_error.clear();
      return {};
    }

    [[nodiscard]] std::expected<void, String> TryOutput() {
      if (!enabled) { return {}; }
      if (!fp) {
        auto result = TryPrintHeaders();
        if (!result) { return result; }
      }
      return TryOutputLine(*fp);
    }

    void PrintHeaders() { Require(TryPrintHeaders()); }

    void DoOutput() { Require(TryOutput()); }

    void DoTerminalOutput() { Require(TryOutputLine(std::cout, true, "; ")); }

    void OutputLine(std::ostream & output, bool labels = false, String separator = ",") {
      Require(TryOutputLine(output, labels, separator));
    }
  };
}  // namespace emp
#endif
