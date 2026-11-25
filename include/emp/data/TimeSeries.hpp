/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/data/TimeSeries.hpp
 * 
 * Size-bounded, serializable samples with progressively coarser sampling.
 */

#pragma once

#ifndef INCLUDE_EMP_DATA_TIME_SERIES_HPP_GUARD
#define INCLUDE_EMP_DATA_TIME_SERIES_HPP_GUARD

#include <expected>
#include <limits>

#include "../base/assert.hpp"
#include "../base/vector.hpp"
#include "../serialize/SerialPod.hpp"

namespace emp {
  template <typename SAMPLE>
  class TimeSeries {
  public:
    struct Entry {
      uint64_t coordinate = 0;
      SAMPLE value;

      void Serialize(SerialPod & pod) { pod(coordinate, value); }
    };
  private:
    size_t capacity;
    uint64_t interval, stride = 1;
    vector<Entry> entries;
  public:
    explicit TimeSeries(size_t max_samples = 4096, uint64_t sample_interval = 1)
      : capacity(max_samples), interval(sample_interval) {
      emp_always_assert(capacity >= 2, "TimeSeries needs capacity for at least two samples.");
    }

    [[nodiscard]] const auto & GetSamples() const { return entries; }

    [[nodiscard]] uint64_t GetStride() const { return stride; }

    [[nodiscard]] uint64_t GetInterval() const { return interval; }

    [[nodiscard]] size_t GetCapacity() const { return capacity; }

    void Clear() {
      entries.clear();
      stride = 1;
    }

    /// false means recording was disabled or this coordinate did not meet the interval.
    [[nodiscard]] std::expected<bool, std::string> Record(uint64_t coordinate,
                                                          SAMPLE value,
                                                          bool force = false) {
      if (!entries.empty() && coordinate < entries.back().coordinate) {
        return std::unexpected("TimeSeries coordinates must be nondecreasing.");
      }
      if (!interval || (!force && (coordinate % interval || (coordinate / interval) % stride))) {
        return false;
      }
      if (!entries.empty() && entries.back().coordinate == coordinate) {
        entries.back().value = std::move(value);
        return true;
      }
      if (entries.size() >= capacity) {
        if (stride > std::numeric_limits<uint64_t>::max() / 2) {
          return std::unexpected("TimeSeries sampling stride overflow.");
        }
        size_t out = 0;
        for (size_t i = 0; i < entries.size(); i += 2) {
          if (out != i) { entries[out] = std::move(entries[i]); }
          ++out;
        }
        entries.resize(out);
        stride *= 2;
      }
      entries.push_back({coordinate, std::move(value)});
      return true;
    }

    void Serialize(SerialPod & pod) {
      pod(capacity, interval, stride, entries);
      if (pod.IsLoad()) {
        if (capacity < 2 || entries.size() > capacity || !stride || (stride & (stride - 1))) {
          pod.Fail();
          return;
        }
        for (size_t i = 1; i < entries.size(); ++i) {
          if (entries[i - 1].coordinate >= entries[i].coordinate) {
            pod.Fail();
            return;
          }
        }
      }
    }
  };
}  // namespace emp
#endif
