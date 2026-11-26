#include "emp/data/SVGPlot.hpp"

#include "emp/web/color_map.hpp"
#include "third-party/Catch/single_include/catch2/catch.hpp"

TEST_CASE("SVG plots escape labels and omit ineligible logarithmic samples", "[data][io]") {
  std::vector<emp::SVGPlotSeries> series{
    {"measure", {{1, 2, {{1, 3}}}, {2, NAN, {}}, {3, 4, {}}, {4, -1, {}}}, "#123456"}};
  auto svg =
    emp::PlotSVG(series,
                 {.log_y = true, .title = "A < B & C", .x_label = "time", .y_label = "value"});
  REQUIRE(svg);
  CHECK(svg->find("A &lt; B &amp; C") != std::string::npos);
  CHECK(svg->find("nan") == std::string::npos);
  CHECK(svg->find("<circle") != std::string::npos);
  CHECK_FALSE(emp::PlotSVG(series, {.width = 1}));
  auto empty = emp::PlotSVG({});
  REQUIRE(empty);
  CHECK(empty->find("No eligible samples") != std::string::npos);
  REQUIRE(emp::AtomicWriteFile("/tmp/empirical-plot-test.svg", *svg));
  auto tree = emp::TreeSVG({{"root", "Root", {}}, {"child", "Child < 2", "root"}});
  REQUIRE(tree);
  CHECK_FALSE(emp::TreeSVG({{"a", "A", "b"}, {"b", "B", "a"}}));
  CHECK_FALSE(emp::TreeSVG({{"a", "A", "missing"}}));
}

TEST_CASE("Native color maps clamp and handle missing or invalid domains", "[web][data]") {
  emp::ContinuousColorMap map({{0, emp::Color("#000")}, {1, emp::Color("#fff")}},
                              emp::Color("#ff00ff"));
  REQUIRE(map.IsValid());
  CHECK(map(.5).ToString() == "#808080");
  CHECK(map(-1).ToString() == "#000");
  CHECK(map(NAN).ToString() == "#ff00ff");
  CHECK(map(1, 2, 1).ToString() == "#ff00ff");
  emp::ContinuousColorMap invalid({{0, emp::Color("red")}});
  CHECK_FALSE(invalid.IsValid());
  emp::CategoricalColorMap categories({emp::Color("red"), emp::Color("blue")});
  CHECK(categories(3).ToString() == "blue");
}

TEST_CASE("SVG output rejects malformed Unicode and XML controls", "[io]") {
  emp::SVG bad(10, 10, std::string("bad\0title", 9));
  CHECK_FALSE(bad.ToString());
  emp::SVG broken(10, 10);
  broken.Text(1, 1, std::string("\xc0\x80", 2));
  CHECK_FALSE(broken.ToString());
  emp::SVG unicode(10, 10, "α < β");
  CHECK(unicode.ToString());
  emp::ContinuousColorMap nan_stop({{NAN, emp::Color("#000")}, {1, emp::Color("#fff")}});
  CHECK_FALSE(nan_stop.IsValid());
}
