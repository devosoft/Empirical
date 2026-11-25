/**
 * This file is part of Empirical, https://github.com/devosoft/Empirical
 * Copyright (C) 2026 Michigan State University
 * MIT Software license; see doc/LICENSE.md
 * @file include/emp/io/SVG.hpp
 * 
 * Native SVG construction. Text and attribute values are escaped automatically.
 */

#pragma once

#ifndef INCLUDE_EMP_IO_SVG_HPP_GUARD
#define INCLUDE_EMP_IO_SVG_HPP_GUARD

#include <cmath>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <sstream>
#include <utility>

#include "../base/vector.hpp"
#include "../tools/String.hpp"

#include "file_utils.hpp"

namespace emp {
  struct SVGStyle {
    std::string fill = "none", stroke = "none";
    double stroke_width = 1, opacity = 1;
  };

  class SVG {
    double width, height;
    std::string title;
    std::ostringstream content;
    size_t groups = 0;
    mutable bool valid;

    std::string Escape(const std::string & value) const {
      for (size_t i = 0; i < value.size();) {
        const auto first    = static_cast<unsigned char>(value[i++]);
        uint32_t code       = first;
        size_t continuation = 0;
        uint32_t minimum    = 0;
        if (first >= 0xc2 && first <= 0xdf) {
          code         = first & 31;
          continuation = 1;
          minimum      = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
          code         = first & 15;
          continuation = 2;
          minimum      = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
          code         = first & 7;
          continuation = 3;
          minimum      = 0x10000;
        } else if (first >= 0x80) {
          valid = false;
          return {};
        }
        for (size_t j = 0; j < continuation; ++j) {
          if (i == value.size()) {
            valid = false;
            return {};
          }
          const auto next = static_cast<unsigned char>(value[i++]);
          if ((next & 0xc0) != 0x80) {
            valid = false;
            return {};
          }
          code = (code << 6) | (next & 63);
        }
        if (code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff) ||
            code == 0xfffe || code == 0xffff ||
            (code < 32 && code != 9 && code != 10 && code != 13)) {
          valid = false;
          return {};
        }
      }
      return emp::MakeWebSafe(value, false).str();
    }

    bool Check(std::initializer_list<double> values) {
      for (double value : values) {
        if (!std::isfinite(value)) { valid = false; }
      }
      return valid;
    }

    void Style(const SVGStyle & style) {
      if (!Check({style.stroke_width, style.opacity}) || style.stroke_width < 0 ||
          style.opacity < 0 || style.opacity > 1) {
        valid = false;
        return;
      }
      content << " fill=\"" << Escape(style.fill) << "\" stroke=\"" << Escape(style.stroke)
              << "\" stroke-width=\"" << style.stroke_width << "\" opacity=\"" << style.opacity
              << "\"";
    }
  public:
    explicit SVG(double w = 1000, double h = 560, std::string label = "")
      : width(w)
      , height(h)
      , title(std::move(label))
      , valid(std::isfinite(w) && std::isfinite(h) && w > 0 && h > 0) {
      content.imbue(std::locale::classic());
      content << std::setprecision(17);
    }

    [[nodiscard]] bool IsValid() const { return valid; }

    SVG & Rect(double x, double y, double w, double h, const SVGStyle & style = {}) {
      if (!Check({x, y, w, h}) || w < 0 || h < 0) {
        valid = false;
        return *this;
      }
      content << "<rect x=\"" << x << "\" y=\"" << y << "\" width=\"" << w << "\" height=\"" << h
              << '"';
      Style(style);
      content << "/>";
      return *this;
    }

    SVG & Circle(double x, double y, double radius, const SVGStyle & style = {}) {
      if (!Check({x, y, radius}) || radius < 0) {
        valid = false;
        return *this;
      }
      content << "<circle cx=\"" << x << "\" cy=\"" << y << "\" r=\"" << radius << '"';
      Style(style);
      content << "/>";
      return *this;
    }

    SVG & Path(const std::string & data, const SVGStyle & style = {}) {
      content << "<path d=\"" << Escape(data) << '"';
      Style(style);
      content << "/>";
      return *this;
    }

    SVG & Polygon(const emp::vector < std::pair < double,
                  double >> &vertices,
                  const SVGStyle & style = {}) {
      content << "<polygon points=\"";
      for (auto [x, y] : vertices) {
        if (!Check({x, y})) { return *this; }
        content << x << ',' << y << ' ';
      }
      content << '"';
      Style(style);
      content << "/>";
      return *this;
    }

    SVG & Text(double x,
               double y,
               const std::string & text,
               double size               = 14,
               const std::string & color = "black") {
      if (!Check({x, y, size}) || size <= 0) {
        valid = false;
        return *this;
      }
      content << "<text x=\"" << x << "\" y=\"" << y << "\" font-family=\"sans-serif\" font-size=\""
              << size << "\" fill=\"" << Escape(color) << "\">" << Escape(text) << "</text>";
      return *this;
    }

    SVG & ClipRect(const std::string & id, double x, double y, double w, double h) {
      content << "<defs><clipPath id=\"" << Escape(id) << "\">";
      Rect(x, y, w, h);
      content << "</clipPath></defs>";
      return *this;
    }

    SVG & BeginGroup(const std::string & transform = "", const std::string & clip_id = "") {
      content << "<g";
      if (!transform.empty()) { content << " transform=\"" << Escape(transform) << '"'; }
      if (!clip_id.empty()) { content << " clip-path=\"url(#" << Escape(clip_id) << ")\""; }
      content << '>';
      ++groups;
      return *this;
    }

    SVG & EndGroup() {
      if (!groups) {
        valid = false;
        return *this;
      }
      --groups;
      content << "</g>";
      return *this;
    }

    [[nodiscard]] std::expected<std::string, std::string> ToString() const {
      if (!valid) { return std::unexpected("SVG dimensions, coordinates, or styles are invalid."); }
      std::ostringstream output;
      output.imbue(std::locale::classic());
      output << std::setprecision(17);
      output << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << width << "\" height=\""
             << height << "\" viewBox=\"0 0 " << width << ' ' << height << "\" role=\"img\"><title>"
             << Escape(title) << "</title>" << content.str();
      for (size_t i = 0; i < groups; ++i) { output << "</g>"; }
      output << "</svg>";
      if (!valid) { return std::unexpected("SVG text is not valid XML UTF-8."); }
      return output.str();
    }

    [[nodiscard]] std::expected<void, FileError> Save(const std::filesystem::path & path) const {
      auto text = ToString();
      if (!text) { return std::unexpected(FileError{path, text.error()}); }
      return AtomicWriteFile(path, *text);
    }
  };
}  // namespace emp
#endif
