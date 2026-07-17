/*
Copyright (c) 2026-present Maximus5
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.
3. The name of the authors may not be used to endorse or promote products
   derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE AUTHOR ''AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#define HIDE_USE_EXCEPTION_INFO
#define SHOWDEBUGSTR

#include "TextColumns.h"

#include "../UnitTests/gtest.h"

#include <vector>

namespace {

constexpr WORD kLvbPair = COMMON_LVB_LEADING_BYTE | COMMON_LVB_TRAILING_BYTE;

std::vector<CharAttr> MakeRow(unsigned width)
{
	std::vector<CharAttr> row(width);
	for (auto& cell : row)
	{
		cell = {};
		cell.ConAttr = 0x07; // plain white-on-black
	}
	return row;
}

void MarkCompactedPair(std::vector<CharAttr>& row, unsigned at)
{
	row[at].ConAttr |= kLvbPair;
	row[at].Flags2 |= CharAttr2_DoubleSpaced;
}

TEST(TextColumns, NullRowIsIdentity)
{
	EXPECT_EQ(5, TextIndexToConsoleColumn(nullptr, 80, 5));
}

TEST(TextColumns, IndexZeroIsAlwaysColumnZero)
{
	auto row = MakeRow(80);
	MarkCompactedPair(row, 0);
	EXPECT_EQ(0, TextIndexToConsoleColumn(row.data(), 80, 0));
}

TEST(TextColumns, PlainAsciiRowIsIdentity)
{
	const auto row = MakeRow(80);
	for (SHORT i = 0; i < 80; ++i)
	{
		EXPECT_EQ(i, TextIndexToConsoleColumn(row.data(), 80, i));
	}
}

TEST(TextColumns, IndexLeftOfPairIsUnchanged)
{
	auto row = MakeRow(80);
	MarkCompactedPair(row, 10);
	EXPECT_EQ(9, TextIndexToConsoleColumn(row.data(), 80, 9));
}

TEST(TextColumns, IndexOnThePairReportsItsLeadColumn)
{
	auto row = MakeRow(80);
	MarkCompactedPair(row, 10);
	// The glyph starts at console column 10; cells left of it are 1:1.
	EXPECT_EQ(10, TextIndexToConsoleColumn(row.data(), 80, 10));
}

TEST(TextColumns, IndexRightOfPairShiftsByOne)
{
	auto row = MakeRow(80);
	MarkCompactedPair(row, 10);
	EXPECT_EQ(12, TextIndexToConsoleColumn(row.data(), 80, 11));
	EXPECT_EQ(21, TextIndexToConsoleColumn(row.data(), 80, 20));
}

TEST(TextColumns, MultiplePairsAccumulate)
{
	auto row = MakeRow(80);
	MarkCompactedPair(row, 2);
	MarkCompactedPair(row, 5);
	MarkCompactedPair(row, 9);
	EXPECT_EQ(2, TextIndexToConsoleColumn(row.data(), 80, 2));   // on 1st pair
	EXPECT_EQ(4, TextIndexToConsoleColumn(row.data(), 80, 3));   // after 1st
	EXPECT_EQ(6, TextIndexToConsoleColumn(row.data(), 80, 5));   // on 2nd pair
	EXPECT_EQ(8, TextIndexToConsoleColumn(row.data(), 80, 6));   // after 2nd
	EXPECT_EQ(13, TextIndexToConsoleColumn(row.data(), 80, 10)); // after all 3
}

TEST(TextColumns, AdjacentPairsAccumulate)
{
	auto row = MakeRow(80);
	MarkCompactedPair(row, 0);
	MarkCompactedPair(row, 1);
	EXPECT_EQ(0, TextIndexToConsoleColumn(row.data(), 80, 0));
	EXPECT_EQ(2, TextIndexToConsoleColumn(row.data(), 80, 1));
	EXPECT_EQ(4, TextIndexToConsoleColumn(row.data(), 80, 2));
}

// An uncompacted DBCS pair (separate lead-only and trail-only cells) keeps
// one GUI cell per console column; it must not be counted.
TEST(TextColumns, UncompactedPairNeedsNoCorrection)
{
	auto row = MakeRow(80);
	row[10].ConAttr |= COMMON_LVB_LEADING_BYTE;
	row[11].ConAttr |= COMMON_LVB_TRAILING_BYTE;
	EXPECT_EQ(12, TextIndexToConsoleColumn(row.data(), 80, 12));
	EXPECT_EQ(20, TextIndexToConsoleColumn(row.data(), 80, 20));
}

// xterm/Table mode keeps a hidden NonSpacing continuation cell after a wide
// glyph (indices already match console columns) and sets no LVB flags.
TEST(TextColumns, TableModeWideGlyphNeedsNoCorrection)
{
	auto row = MakeRow(80);
	row[10].Flags2 |= CharAttr2_DoubleSpaced;
	row[11].Flags2 |= CharAttr2_NonSpacing;
	EXPECT_EQ(12, TextIndexToConsoleColumn(row.data(), 80, 12));
}

TEST(TextColumns, OtherLvbBitsAreNotCounted)
{
	auto row = MakeRow(80);
	row[3].ConAttr |= COMMON_LVB_UNDERSCORE;
	row[4].ConAttr |= COMMON_LVB_GRID_HORIZONTAL;
	row[5].ConAttr |= COMMON_LVB_GRID_LVERTICAL | COMMON_LVB_GRID_RVERTICAL;
	row[6].ConAttr |= COMMON_LVB_REVERSE_VIDEO;
	EXPECT_EQ(10, TextIndexToConsoleColumn(row.data(), 80, 10));
}

TEST(TextColumns, IndexBeyondRowWidthScansOnlyTheRow)
{
	auto row = MakeRow(10);
	MarkCompactedPair(row, 4);
	// Defensive: an index past the row must not read out of bounds and
	// still applies the corrections found inside the row.
	EXPECT_EQ(16, TextIndexToConsoleColumn(row.data(), 10, 15));
}

TEST(TextColumns, PairInTrailingPaddingRegionStillCounts)
{
	// After compaction ConsoleRead pads the row tail with spaces; a click in
	// that padding is still shifted by every pair on the row.
	auto row = MakeRow(80);
	MarkCompactedPair(row, 70);
	EXPECT_EQ(80, TextIndexToConsoleColumn(row.data(), 80, 79));
}

}  // namespace
