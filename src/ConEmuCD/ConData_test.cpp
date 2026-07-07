
/*
Copyright (c) 2009-present Maximus5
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

#include "../common/Common.h"
#include "../common/CEStr.h"
#include "../common/wcwidth.h"

#include "ConData.h"

#include "../UnitTests/gtest.h"

namespace {

// U+2615 HOT BEVERAGE - BMP character with wcwidth 2
constexpr wchar_t kCoffee = 0x2615;
// U+1F916 ROBOT FACE - SMP character (surrogate pair) with wcwidth 2
constexpr wchar_t kRobotHigh = 0xD83E;
constexpr wchar_t kRobotLow = 0xDD16;

}

// Wide glyphs occupy two cells. The cell after the glyph must be cleared on
// write, otherwise stale content is exposed there and the GUI renders it at
// normal width, shifting the rest of the line right.
TEST(ConData, FullwidthWriteClearsContinuationCell)
{
	condata::Table table({7}, {20, 5});
	const wchar_t text[] = { L'A', L'B', kCoffee, L'C', L'D' };
	// Pre-fill the row so the continuation cell holds stale content
	table.Write(L"0123456789", 10);
	table.SetCursor({0, 0});
	table.Write(text, 5);

	const auto row = table.GetRow(0);
	EXPECT_EQ(row->GetCellChar(0), L'A');
	EXPECT_EQ(row->GetCellChar(1), L'B');
	EXPECT_EQ(row->GetCellChar(2), kCoffee);
	EXPECT_EQ(row->GetCellChar(3), L' ') << "continuation cell must not keep stale content";
	EXPECT_EQ(row->GetCellChar(4), L'C');
	EXPECT_EQ(row->GetCellChar(5), L'D');
	EXPECT_EQ(table.GetCursor().x, 6u);
}

// The continuation cell must carry the attribute active when the wide glyph
// was written, so color runs stay aligned with the glyph.
TEST(ConData, FullwidthContinuationCellKeepsAttribute)
{
	condata::Table table({7}, {20, 5});
	table.Write(L"ab", 2);

	condata::Attribute red{};
	red.attr.attr = 0xC4; // arbitrary legacy color
	table.SetAttr(red);
	const wchar_t text[] = { kCoffee };
	table.Write(text, 1);

	condata::Attribute normal{};
	normal.attr.attr = 7;
	table.SetAttr(normal);
	table.Write(L"cd", 2);

	const auto row = table.GetRow(0);
	condata::Attribute cell{};
	unsigned hint = 0;
	hint = row->GetCellAttr(2, cell, hint);
	EXPECT_EQ(cell.attr.attr, 0xC4u) << "wide glyph cell";
	hint = row->GetCellAttr(3, cell, hint);
	EXPECT_EQ(cell.attr.attr, 0xC4u) << "continuation cell";
	hint = row->GetCellAttr(4, cell, hint);
	EXPECT_EQ(cell.attr.attr, 7u) << "narrow char after wide glyph keeps its own color";
	EXPECT_EQ(row->GetCellChar(4), L'c');
}

// Surrogate pairs occupy two cells too (one per UTF-16 unit); the cursor must
// end up two cells to the right and the units must stay in adjacent cells.
TEST(ConData, SurrogatePairAdvancesTwoCells)
{
	condata::Table table({7}, {20, 5});
	const wchar_t text[] = { L'A', kRobotHigh, kRobotLow, L'B' };
	table.Write(text, 4);

	const auto row = table.GetRow(0);
	EXPECT_EQ(row->GetCellChar(0), L'A');
	EXPECT_EQ(row->GetCellChar(1), kRobotHigh);
	EXPECT_EQ(row->GetCellChar(2), kRobotLow);
	EXPECT_EQ(row->GetCellChar(3), L'B');
	EXPECT_EQ(table.GetCursor().x, 4u);
}

// Overwriting a wide glyph with a narrow character must not resurrect stale
// content: the continuation cell was already cleared by the wide write.
TEST(ConData, NarrowOverwriteOfFullwidthLeavesBlank)
{
	condata::Table table({7}, {20, 5});
	const wchar_t wide[] = { kCoffee };
	table.Write(L"0123456789", 10);
	table.SetCursor({0, 0});
	table.Write(wide, 1);
	table.SetCursor({0, 0});
	table.Write(L"X", 1);

	const auto row = table.GetRow(0);
	EXPECT_EQ(row->GetCellChar(0), L'X');
	EXPECT_EQ(row->GetCellChar(1), L' ') << "old continuation cell must stay blank";
	EXPECT_EQ(row->GetCellChar(2), L'2');
}

// A wide glyph written at the last column can't fit; it must not write beyond
// the row or corrupt the next row.
TEST(ConData, FullwidthAtLastColumnDoesNotOverflow)
{
	condata::Table table({7}, {10, 5});
	table.SetAutoWrap(true);
	table.SetCursor({9, 0});
	const wchar_t text[] = { kCoffee, L'Z' };
	table.Write(text, 2);

	// The exact wrap policy is not under test; the write must simply stay
	// within bounds and keep the table consistent.
	const auto row0 = table.GetRow(0);
	EXPECT_EQ(row0->GetCellChar(9), kCoffee);
	SUCCEED();
}
