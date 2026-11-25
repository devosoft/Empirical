#include "emp/geometry/svg_utils.hpp"

#include "third-party/Catch/single_include/catch2/catch.hpp"

TEST_CASE("SVG grids and toroidal circles draw generic geometry", "[geometry][io]") {
  emp::SVG svg(100, 100, "grid");
  REQUIRE(emp::DrawGridSVG(
    svg,
    2,
    2,
    [](size_t id) -> std::optional<emp::SVGStyle> {
      if (id == 1) { return {}; }
      return emp::SVGStyle{"#123456"};
    },
    emp::SVGCellShape::Hex));
  REQUIRE(emp::DrawWrappedCircleSVG(svg, 0, 0, 1, 10, 10, {"red"}));
  auto text = svg.ToString();
  REQUIRE(text);
  CHECK(text->find("<polygon") != std::string::npos);
  size_t count = 0, pos = 0;
  while ((pos = text->find("<circle", pos)) != std::string::npos) {
    ++count;
    ++pos;
  }
  CHECK(count == 4);
  CHECK_FALSE(emp::DrawWrappedCircleSVG(svg, 1, 1, 20, 10, 10));
  emp::SVG invalid(0, 10);
  CHECK_FALSE(invalid.ToString());
  emp::SVG escaped(10, 10, "<&");
  escaped.Text(1, 2, "\"hello\" & <world>");
  auto safe = escaped.ToString();
  REQUIRE(safe);
  CHECK(safe->find("&lt;world&gt;") != std::string::npos);
  REQUIRE(emp::AtomicWriteFile("/tmp/empirical-geometry-test.svg", *text));
}
