/*
 *  This file is part of Empirical, https://github.com/devosoft/Empirical
 *  Copyright (C) Michigan State University, MIT Software license; see doc/LICENSE.md
 *  date: 2025
*/
/**
 *  @file
 */

#include "third-party/Catch/single_include/catch2/catch.hpp"

#include "emp/geometry/Angle.hpp"

TEST_CASE("Test Angle2D", "[geometry]")
{
  emp::Angle angle;
  CHECK(angle == emp::Angle::UP());
  angle.RotateRight();
  CHECK(angle == emp::Angle::RIGHT());
  angle.RotateUTurn();
  CHECK(angle == emp::Angle::LEFT());
  angle.RotateLeft();
  CHECK(angle == emp::Angle::DOWN());

  CHECK(angle.AsPortion() == 0.5);
  CHECK(angle.AsRadians() == emp::PI);
  CHECK(angle.AsDegrees() == 180);

  angle = emp::Angle::RIGHT() * 3;
  CHECK(angle == emp::Angle::LEFT());
}

TEST_CASE("Deterministic angle directions cover the entire discrete domain", "[geometry]") {
  double maximum_error=0;
  for(size_t tick=0;tick<65536;++tick) {
    emp::Angle angle;angle.SetPortion(double(tick)/65536);
    const auto point=angle.GetPointDeterministic();
    const double radians=angle.AsPortion()*2*std::acos(-1.);
    maximum_error=std::max({maximum_error,std::abs(point.X()-std::sin(radians)),std::abs(point.Y()-std::cos(radians))});
  }
  CHECK(maximum_error<2e-15);
  CHECK(emp::Angle::RIGHT().GetPointDeterministic(3).X()==3);
  CHECK(emp::Angle::UP().GetPointDeterministic(3).Y()==3);
}
