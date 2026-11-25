/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/geometry/svg_utils.hpp
 *
 * SVG geometry helpers for cell grids and wrapped circles.
 */

#pragma once

#ifndef INCLUDE_EMP_GEOMETRY_SVG_UTILS_HPP_GUARD
#define INCLUDE_EMP_GEOMETRY_SVG_UTILS_HPP_GUARD

#include <optional>

#include "../io/SVG.hpp"

namespace emp {
  enum class SVGCellShape { Square, Hex };

  inline std::pair<double, double> SVGGridExtent(size_t columns,
                                                 size_t rows,
                                                 SVGCellShape shape = SVGCellShape::Square) {
    if (!columns || !rows) { return {0, 0}; }
    return shape == SVGCellShape::Hex
           ? std::pair{std::sqrt(3.) * (columns + (rows > 1 ? .5 : 0)), 1.5 * rows + .5}
           : std::pair{double(columns), double(rows)};
  }

  /// style(cell_id) returns optional<SVGStyle>; absent cells are not drawn.
  template <typename STYLE>
  [[nodiscard]] std::expected<void, std::string> DrawGridSVG(
    SVG & svg,
    size_t columns,
    size_t rows,
    STYLE style,
    SVGCellShape shape = SVGCellShape::Square) {
    if (!columns || !rows || rows > std::numeric_limits<size_t>::max() / columns) {
      return std::unexpected("Invalid SVG grid dimensions.");
    }
    const double dx = std::sqrt(3.);
    for (size_t cell = 0; cell < columns * rows; ++cell) {
      const auto color = style(cell);
      if (!color) { continue; }
      const double x = cell % columns, y = cell / columns;
      if (shape == SVGCellShape::Square) {
        svg.Rect(x, y, 1, 1, *color);
      } else {
        const double cx = dx * (x + .5 + (size_t(y) % 2) / 2.), cy = 1 + 1.5 * y;
        svg.Polygon({{cx, cy - 1},
                     {cx + dx / 2, cy - .5},
                     {cx + dx / 2, cy + .5},
                     {cx, cy + 1},
                     {cx - dx / 2, cy + .5},
                     {cx - dx / 2, cy - .5}},
                    *color);
      }
    }
    if (!svg.IsValid()) { return std::unexpected("Invalid SVG grid style."); }
    return {};
  }

  /// Draw copies crossing a toroidal boundary. Radius must fit within a half-world.
  [[nodiscard]] inline std::expected<void, std::string> DrawWrappedCircleSVG(
    SVG & svg,
    double x,
    double y,
    double radius,
    double width,
    double height,
    const SVGStyle & style = {})
  {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(radius) || !std::isfinite(width) ||
        !std::isfinite(height) || width <= 0 || height <= 0 || radius < 0 ||
        radius > std::min(width, height) / 2) {
      return std::unexpected("Invalid wrapped circle or world dimensions.");
    }
    x = std::fmod(x, width);
    if (x < 0) { x += width; }
    y = std::fmod(y, height);
    if (y < 0) { y += height; }
    for (double dx : {-width, 0., width}) {
      for (double dy : {-height, 0., height}) {
        const double cx = x + dx, cy = y + dy;
        if (cx + radius >= 0 && cy + radius >= 0 && cx - radius <= width && cy - radius <= height) {
          svg.Circle(cx, cy, radius, style);
        }
      }
    }
    if (!svg.IsValid()) { return std::unexpected("Invalid wrapped circle style."); }
    return {};
  }
}  // namespace emp
#endif
