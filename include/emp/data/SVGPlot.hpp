/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/data/SVGPlot.hpp
 */
/** Browser-independent line/range plots and parent-linked tree drawings. */
#pragma once
#ifndef INCLUDE_EMP_DATA_SVG_PLOT_HPP_GUARD
#define INCLUDE_EMP_DATA_SVG_PLOT_HPP_GUARD
#include <algorithm>
#include <limits>
#include <optional>
#include <unordered_map>

#include "../io/SVG.hpp"

namespace emp {
  struct SVGPlotPoint {
    double x = 0, y = 0;
    std::optional<std::pair<double, double>> range;
  };

  struct SVGPlotSeries {
    std::string label;
    std::vector<SVGPlotPoint> points;
    std::string color = "#218caa";
  };

  struct SVGPlotOptions {
    double width = 1000, height = 560;
    bool log_x = false, log_y = false, ranges = true, legend = true;
    std::string title, x_label, y_label;
    std::string background = "white", foreground = "black";
  };

  namespace svg_detail {
    inline std::string Number(double value) {
      std::ostringstream output;
      output.imbue(std::locale::classic());
      output << std::setprecision(17) << value;
      return output.str();
    }

    inline void Expand(double & low, double & high) {
      if (low != high) { return; }
      const double padding = low == 0 ? 1 : std::abs(low) * .05;
      double a = low - padding, b = high + padding;
      if (std::isfinite(a) && a != low) { low = a; }
      if (std::isfinite(b) && b != high) { high = b; }
      if (low == high) {
        low  = std::nextafter(low, -INFINITY);
        high = std::nextafter(high, INFINITY);
      }
    }

    inline double Unit(double value, double low, double high) {
      const double width = high - low;
      return std::isfinite(width) ? (value - low) / width
                                  : (value / 2 - low / 2) / (high / 2 - low / 2);
    }
  }  // namespace svg_detail

  [[nodiscard]] inline std::expected<std::string, std::string>
  PlotSVG(const std::vector<SVGPlotSeries> & series, const SVGPlotOptions & options = {}) {
    if (!std::isfinite(options.width) || !std::isfinite(options.height) || options.width < 200 ||
        options.height < 160) {
      return std::unexpected("Plot dimensions must be finite and at least 200 by 160.");
    }
    double xmin = INFINITY, xmax = -INFINITY, ymin = INFINITY, ymax = -INFINITY;
    auto eligible = [&](const SVGPlotPoint & p) {
      return std::isfinite(p.x) && std::isfinite(p.y) && (!options.log_x || p.x > 0) &&
             (!options.log_y || p.y > 0);
    };
    auto tx     = [&](double v) { return options.log_x ? std::log10(v) : v; };
    auto ty     = [&](double v) { return options.log_y ? std::log10(v) : v; };
    auto bounds = [&](const SVGPlotPoint & p) {
      if (options.ranges && p.range && std::isfinite(p.range->first) &&
          std::isfinite(p.range->second) && p.range->first <= p.y && p.range->second >= p.y &&
          (!options.log_y || p.range->first > 0)) {
        return std::pair{ty(p.range->first), ty(p.range->second)};
      }
      return std::pair{ty(p.y), ty(p.y)};
    };
    for (const auto & s : series) {
      for (const auto & p : s.points) {
        if (eligible(p)) {
          xmin              = std::min(xmin, tx(p.x));
          xmax              = std::max(xmax, tx(p.x));
          const auto [a, b] = bounds(p);
          ymin              = std::min(ymin, a);
          ymax              = std::max(ymax, b);
        }
      }
    }
    SVG svg(options.width, options.height, options.title);
    svg.Rect(0, 0, options.width, options.height, {options.background});
    svg.Text(70, 25, options.title, 16, options.foreground);
    if (!std::isfinite(xmin)) {
      svg.Text(70, 65, "No eligible samples.", 14, options.foreground);
      return svg.ToString();
    }
    svg_detail::Expand(xmin, xmax);
    svg_detail::Expand(ymin, ymax);
    auto x = [&](double v) { return 70 + (options.width - 110) * svg_detail::Unit(v, xmin, xmax); };
    auto y = [&](double v) {
      return options.height - 75 - (options.height - 125) * svg_detail::Unit(v, ymin, ymax);
    };
    svg.Path("M70 50V" + svg_detail::Number(options.height - 75) + "H" +
               svg_detail::Number(options.width - 40),
             {"none", options.foreground});
    for (int i = 0; i <= 5; ++i) {
      const double t = i / 5.;
      const double a = xmin * (1 - t) + xmax * t, b = ymin * (1 - t) + ymax * t;
      svg.Text(x(a),
               options.height - 50,
               svg_detail::Number(options.log_x ? std::pow(10., a) : a),
               10,
               options.foreground);
      svg.Text(3,
               y(b),
               svg_detail::Number(options.log_y ? std::pow(10., b) : b),
               10,
               options.foreground);
    }
    size_t legend_row = 0;
    for (const auto & s : series) {
      if (options.legend && !s.label.empty()) {
        svg.Text(options.width - 180, 25 + 16 * legend_row++, s.label, 12, s.color);
      }
      std::string path;
      bool previous = false;
      for (const auto & p : s.points) {
        if (!eligible(p)) {
          previous = false;
          continue;
        }
        const double px = x(tx(p.x)), py = y(ty(p.y));
        const auto [lo, hi] = bounds(p);
        if (options.ranges) {
          svg.Path("M" + svg_detail::Number(px) + " " + svg_detail::Number(y(lo)) + "V" +
                     svg_detail::Number(y(hi)),
                   {"none", s.color, 1, .35});
        }
        svg.Circle(px, py, 2, {s.color});
        path += (previous ? "L" : "M") + svg_detail::Number(px) + " " + svg_detail::Number(py);
        previous = true;
      }
      svg.Path(path, {"none", s.color});
    }
    svg.Text(options.width / 2,
             options.height - 15,
             options.x_label + (options.log_x ? " (log10)" : ""),
             14,
             options.foreground);
    svg.Text(70, 43, options.y_label + (options.log_y ? " (log10)" : ""), 12, options.foreground);
    return svg.ToString();
  }

  struct SVGTreeNode {
    std::string id, label;
    std::optional<std::string> parent;
    std::string color = "#218caa";
  };

  /// Rows follow the supplied order. Reject duplicate IDs, missing parents and cycles.
  [[nodiscard]] inline std::expected<std::string, std::string> TreeSVG(
    const std::vector<SVGTreeNode> & nodes,
    const std::string & title = "",
    double width              = 1000) {
    if (!std::isfinite(width) || width < 100) {
      return std::unexpected("Tree width must be at least 100.");
    }
    std::unordered_map<std::string, size_t> index;
    for (size_t i = 0; i < nodes.size(); ++i) {
      if (nodes[i].id.empty() || !index.emplace(nodes[i].id, i).second) {
        return std::unexpected("Tree IDs must be unique and nonempty.");
      }
    }
    std::vector < std::vector < size_t >> children(nodes.size());
    std::vector<size_t> queue, depth(nodes.size());
    for (size_t i = 0; i < nodes.size(); ++i) {
      if (!nodes[i].parent) {
        queue.push_back(i);
      } else {
        auto parent = index.find(*nodes[i].parent);
        if (parent == index.end()) { return std::unexpected("Tree parent is missing."); }
        children[parent->second].push_back(i);
      }
    }
    size_t max_depth = 1;
    for (size_t q = 0; q < queue.size(); ++q) {
      for (size_t child : children[queue[q]]) {
        depth[child] = depth[queue[q]] + 1;
        max_depth    = std::max(max_depth, depth[child]);
        queue.push_back(child);
      }
    }
    if (queue.size() != nodes.size()) { return std::unexpected("Tree contains a parent cycle."); }
    SVG svg(width, std::max(100., 70. + nodes.size() * 22.), title);
    svg.Text(20, 24, title);
    auto x = [&](size_t i) { return 25 + (width - 100) * double(depth[i]) / max_depth; };
    auto y = [](size_t i) { return 50. + 22 * i; };
    for (size_t i = 0; i < nodes.size(); ++i) {
      if (nodes[i].parent) {
        const size_t p = index.at(*nodes[i].parent);
        svg.Path("M" + svg_detail::Number(x(p)) + " " + svg_detail::Number(y(p)) + "L" +
                   svg_detail::Number(x(i)) + " " + svg_detail::Number(y(i)),
                 {"none", "#808080"});
      }
      svg.Circle(x(i), y(i), 4, {nodes[i].color});
      svg.Text(x(i) + 8, y(i) + 4, nodes[i].label);
    }
    return svg.ToString();
  }
}  // namespace emp
#endif
