/*
 * This file is part of the CMaNGOS Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "Maps/GridDefines.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <limits>

// A grid is 533.33 yards and a cell 33.33 yards. Coordinate 0 is the start of grid 32 and of cell
// 512, the centre of the 64 by 64 grids and the 1024 by 1024 cells.
TEST_CASE("Grid: a coordinate falls in the grid that holds it", "[unit][grid]")
{
    auto [coord, grid] = GENERATE(table<float, uint32>({
        {0.0f, 32},
        {533.0f, 32},
        {534.0f, 33},       // 533.33 starts grid 33
        {-1.0f, 31},
        {-533.0f, 31},
        {-534.0f, 30},
        {17000.0f, 63},     // the last grid
        {-17000.0f, 0},     // the first grid
    }));
    CAPTURE(coord);
    GridPair const pair = MaNGOS::ComputeGridPair(coord, coord);
    CHECK(pair.x_coord == grid);
    CHECK(pair.y_coord == grid);
}

TEST_CASE("Grid: a coordinate falls in the cell that holds it", "[unit][grid]")
{
    auto [coord, cell] = GENERATE(table<float, uint32>({
        {0.0f, 512},
        {33.0f, 512},
        {34.0f, 513},    // 33.33 starts cell 513
        {-1.0f, 511},
    }));
    CAPTURE(coord);
    CHECK(MaNGOS::ComputeCellPair(coord, 0.0f).x_coord == cell);
}

TEST_CASE("Grid: moving a grid pair stops at the map edges", "[unit][grid]")
{
    GridPair pair(1, 62);

    pair << 5;    // x down
    CHECK(pair.x_coord == 0);
    pair >> 70;    // x up
    CHECK(pair.x_coord == 63);
    pair += 5;    // y up
    CHECK(pair.y_coord == 63);
    pair -= 70;    // y down
    CHECK(pair.y_coord == 0);
}

TEST_CASE("Grid: normalize caps both coordinates at the last grid", "[unit][grid]")
{
    GridPair pair(100, 5);
    pair.normalize();
    CHECK(pair == GridPair(63, 5));
}

TEST_CASE("Grid: a map coordinate is valid inside half the map size, and finite", "[unit][grid]")
{
    // MAP_HALFSIZE is 533.33333 * 64 / 2 = 17066.67, and valid stops half a yard short of it.
    CHECK(MaNGOS::IsValidMapCoord(17066.0f));
    CHECK_FALSE(MaNGOS::IsValidMapCoord(17066.5f));
    CHECK(MaNGOS::IsValidMapCoord(-17066.0f));
    CHECK_FALSE(MaNGOS::IsValidMapCoord(std::numeric_limits<float>::quiet_NaN()));
    CHECK_FALSE(MaNGOS::IsValidMapCoord(std::numeric_limits<float>::infinity()));
    CHECK(MaNGOS::IsValidMapCoord(1.0f, 2.0f, 3.0f, std::optional<float>()));
    CHECK_FALSE(MaNGOS::IsValidMapCoord(1.0f, 2.0f, std::numeric_limits<float>::infinity()));
}

TEST_CASE("Grid: NormalizeMapCoord clamps to the valid range", "[unit][grid]")
{
    float high = 20000.0f, low = -20000.0f, inside = 100.0f;
    MaNGOS::NormalizeMapCoord(high);
    MaNGOS::NormalizeMapCoord(low);
    MaNGOS::NormalizeMapCoord(inside);

    CHECK(MaNGOS::IsValidMapCoord(high));
    CHECK(high > 17066.0f);
    CHECK(low == -high);
    CHECK(inside == 100.0f);
}
