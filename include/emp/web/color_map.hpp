/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2015-2025 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 *
 * @file include/emp/web/color_map.hpp
 * @brief Tools to dynamically build (and cache) color maps.
 */

#pragma once

#ifndef INCLUDE_EMP_WEB_COLOR_MAP_HPP_GUARD
#define INCLUDE_EMP_WEB_COLOR_MAP_HPP_GUARD

#include <algorithm>
#include <expected>
#include "Color.hpp"
#include <cmath>
#include <iomanip>
#include <map>
#include <string>
#include <tuple>

#include "../base/vector.hpp"
#include "../tools/string_utils.hpp"

namespace emp {

  namespace color_map_detail {
    using dHueMapKey = std::tuple<int, double, double, int, int>;
    using dHueMap    = std::map<dHueMapKey, emp::vector<std::string> >;

    inline dHueMap hue_maps;
  }  // namespace color_map_detail

  /// Generate a string to describe a JS color out of HSL values.
  inline std::string ColorHSL(double h, double s, double l) {
    emp_assert(h >= 0 && h <= 360, h);
    emp_assert(s >= 0 && s <= 100, s);
    emp_assert(l >= 0 && l <= 100, l);
    std::stringstream ss;
    ss << "hsl(" << h << ',' << s << "%," << l << "%)";
    return ss.str();
  }

  /// Generate a string to describe a JS color out of RGB values.
  inline std::string ColorRGB(int r, int g, int b) {
    emp_assert(r >= 0 && r <= 255);
    emp_assert(g >= 0 && g <= 255);
    emp_assert(b >= 0 && b <= 255);
    std::stringstream ss;
    ss << '#' << std::setw(2) << std::setfill('0') << std::hex << r << std::setw(2)
       << std::setfill('0') << std::hex << g << std::setw(2) << std::setfill('0') << std::hex << b;
    return ss.str();
  }

  /// Generate a string to describe a JS color with an alpha channel.
  inline std::string ColorRGB(int r, int g, int b, double a) {
    emp_assert(r >= 0 && r <= 255);
    emp_assert(g >= 0 && g <= 255);
    emp_assert(b >= 0 && b <= 255);
    emp_assert(a >= 0 && a <= 1.0);
    std::stringstream ss;
    ss << "rgba(" << r << ',' << g << ',' << b << ',' << a << ')';
    return ss.str();
  }

  /// Generate a string to describe a JS color out of HSV values.
  inline std::string ColorHSV(double h, double s, double v) {
    // adapted from https://gist.github.com/kuathadianto/200148f53616cbd226d993b400214a7f

    emp_assert(h >= 0.0 && h <= 360.0);
    emp_assert(s >= 0.0 && s <= 1.0);
    emp_assert(v >= 0.0 && v <= 1.0);

    double c = s * v;
    double x = c * (1 - std::abs(std::fmod(h / 60.0, 2) - 1));
    double m = v - c;
    double rs, gs, bs;

    if (h >= 0 && h < 60) {
      rs = c;
      gs = x;
      bs = 0;
    } else if (h >= 60 && h < 120) {
      rs = x;
      gs = c;
      bs = 0;
    } else if (h >= 120 && h < 180) {
      rs = 0;
      gs = c;
      bs = x;
    } else if (h >= 180 && h < 240) {
      rs = 0;
      gs = x;
      bs = c;
    } else if (h >= 240 && h < 300) {
      rs = x;
      gs = 0;
      bs = c;
    } else {
      rs = c;
      gs = 0;
      bs = x;
    }

    int r = (int) ((rs + m) * 255);
    int g = (int) ((gs + m) * 255);
    int b = (int) ((bs + m) * 255);

    return ColorRGB(r, g, b);
  }

  /// Generate a vector of color strings with a specified range of hues, and fixed saturation and
  /// luminosity,
  inline const emp::vector<std::string> & GetHueMap(size_t map_size,
                                             double min_h = 0.0,
                                             double max_h = 360.0,
                                             int s        = 100,
                                             int l        = 50) {
    color_map_detail::dHueMapKey map_key = std::make_tuple(map_size, min_h, max_h, s, l);

    // Grab the current map out of the cache.
    emp::vector<std::string> & cur_map = color_map_detail::hue_maps[map_key];

    // If we've already asked for an identical map before, skip map generation!
    if (cur_map.size() != (std::size_t) map_size) {
      // Otherwise generate this map...
      cur_map.resize(map_size);
      double step_size = (max_h - min_h) / (double) map_size;
      for (size_t i = 0; i < map_size; ++i) {
        double h   = min_h + step_size * i;
        cur_map[i] = ColorHSL(h, s, l);
      }
    }

    return cur_map;
  }

  /// Generate a vector of color strings providing ranges of all of hue, saturation and luminosity.
  inline emp::vector<std::string> GetHSLMap(size_t map_size,
                                     double min_h = 0.0,
                                     double max_h = 360.0,
                                     int min_s    = 100,
                                     int max_s    = 100,
                                     int min_l    = 50,
                                     int max_l    = 50) {
    // @CAO: Should cache maps!
    emp::vector<std::string> cur_map(map_size);
    double h_step = (max_h - min_h) / (double) map_size;
    double s_step = (max_s - min_s) / (double) map_size;
    double l_step = (max_l - min_l) / (double) map_size;
    for (size_t i = 0; i < map_size; ++i) {
      double h = min_h + h_step * i;
      double s = min_s + s_step * i;
      double l = min_l + l_step * i;
      if (h > 360) { h -= 360; }
      if (s > 100) { s -= 100; }
      if (l > 100) { l -= 100; }
      cur_map[i] = ColorHSL(h, s, l);
    }

    return cur_map;
  }


  /// A caller-supplied categorical palette. Empty palettes use missing_color.
  class CategoricalColorMap {
    emp::vector<Color> colors;
    Color missing_color;
  public:
    explicit CategoricalColorMap(emp::vector<Color> palette, Color missing = Color("#808080"))
      : colors(std::move(palette)), missing_color(std::move(missing)) {}
    [[nodiscard]] Color operator()(size_t category) const {
      return colors.empty() ? missing_color : colors[category % colors.size()];
    }
    [[nodiscard]] Color Missing() const { return missing_color; }
  };

  /// Piecewise linear RGB interpolation; explicit hex stops avoid browser color parsing.
  class ContinuousColorMap {
  public:
    struct Stop { double position; Color color; };
  private:
    emp::vector<Stop> stops;
    Color missing_color;
    bool valid = true;
  public:
    explicit ContinuousColorMap(emp::vector<Stop> colors, Color missing = Color("#808080"))
      : stops(std::move(colors)), missing_color(std::move(missing))
    {
      valid = !stops.empty();
      for (const auto & stop : stops) if (!std::isfinite(stop.position)) valid = false;
      if (!valid) return;
      std::sort(stops.begin(), stops.end(), [](const auto & a, const auto & b) { return a.position < b.position; });
      for (size_t i = 0; i < stops.size(); ++i)
        if (!std::isfinite(stops[i].position) || stops[i].position < 0 || stops[i].position > 1
            || !stops[i].color.GetRGBChannels() || (i && stops[i-1].position == stops[i].position)) valid = false;
    }
    [[nodiscard]] bool IsValid() const { return valid; }
    [[nodiscard]] Color operator()(double value, double low = 0, double high = 1) const {
      if (!valid || !std::isfinite(value) || !std::isfinite(low) || !std::isfinite(high) || high < low) return missing_color;
      double t = .5;
      if (high > low) {
        const double width = high - low;
        t = std::isfinite(width) ? (value - low) / width : (value/2 - low/2) / (high/2 - low/2);
        t = std::clamp(t, 0., 1.);
      }
      if (t <= stops.front().position) return stops.front().color;
      if (t >= stops.back().position) return stops.back().color;
      const auto upper = std::upper_bound(stops.begin(), stops.end(), t,
        [](double v, const Stop & stop) { return v < stop.position; });
      const auto & lower = *(upper - 1);
      const double ratio = (t - lower.position) / (upper->position - lower.position);
      const auto a = *lower.color.GetRGBChannels(), b = *upper->color.GetRGBChannels();
      return RGB(int(std::round(a[0] + ratio*(b[0]-a[0]))),
                 int(std::round(a[1] + ratio*(b[1]-a[1]))),
                 int(std::round(a[2] + ratio*(b[2]-a[2]))));
    }
  };

}  // namespace emp


#endif  // #ifndef INCLUDE_EMP_WEB_COLOR_MAP_HPP_GUARD

// Local settings for Empecable file checker.
// empecable_words: kuathadianto cbd hsl
