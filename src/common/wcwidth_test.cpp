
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

#include "defines.h"
#include "../UnitTests/gtest.h"

#include "wcwidth.h"

TEST(WcWidth, AsciiAndControls)
{
	EXPECT_EQ(1, get_wcwidth(L'A'));
	EXPECT_EQ(1, get_wcwidth(L' '));
	EXPECT_EQ(1, get_wcwidth(L'~'));
	// C0/C1 controls render as 1-cell surrogates, not 0/-1.
	EXPECT_EQ(1, get_wcwidth(0));
	EXPECT_EQ(1, get_wcwidth(0x07)); // bell
	EXPECT_EQ(1, get_wcwidth(0x1b)); // escape
	EXPECT_EQ(1, get_wcwidth(0x80)); // C1
}

TEST(WcWidth, Combining)
{
	EXPECT_EQ(0, get_wcwidth(0x0300)); // combining grave accent
	EXPECT_EQ(0, get_wcwidth(0x036F)); // end of the combining diacriticals block
}

TEST(WcWidth, CjkStaysWide)
{
	EXPECT_EQ(2, get_wcwidth(0x3131));  // Hangul letter kiyeok
	EXPECT_EQ(2, get_wcwidth(0x4E00));  // CJK ideograph "one"
	EXPECT_EQ(2, get_wcwidth(0xFF21));  // fullwidth 'A'
}

// The set the Windows console renders width-2; regressions here desync
// ConEmu's layout from the console. See fix-decawm-wrap.md (Fix 3).
TEST(WcWidth, ConsoleWideSymbolsAndEmoji)
{
	EXPECT_EQ(2, get_wcwidth(0x2705));  // white heavy check mark
	EXPECT_EQ(2, get_wcwidth(0x274C));  // cross mark
	EXPECT_EQ(2, get_wcwidth(0x2B50));  // white medium star
	EXPECT_EQ(2, get_wcwidth(0x2B55));  // heavy large circle
	EXPECT_EQ(2, get_wcwidth(0x1F300)); // first cell in the SMP table
	EXPECT_EQ(2, get_wcwidth(0x1F504)); // counterclockwise arrows
	EXPECT_EQ(2, get_wcwidth(0x1F600)); // emoticon (above the old 0x1F5FF cutoff)
	EXPECT_EQ(2, get_wcwidth(0x1F680)); // rocket
	EXPECT_EQ(2, get_wcwidth(0x1F9FF)); // last cell in the SMP table
}

// Codepoints inside the old blanket 0x1F300-0x1F5FF rule that the console
// actually renders width-1; the precise table must not over-report them.
TEST(WcWidth, NarrowSymbolsNotOverReported)
{
	EXPECT_EQ(1, get_wcwidth(0x1F321)); // thermometer
	EXPECT_EQ(1, get_wcwidth(0x1F336)); // hot pepper
	EXPECT_EQ(1, get_wcwidth(0x1F3D4)); // snow-capped mountain
	EXPECT_EQ(1, get_wcwidth(0x1F4FD)); // film projector
	EXPECT_EQ(1, get_wcwidth(0x1F5FA)); // world map
	EXPECT_EQ(1, get_wcwidth(0x1F650)); // ornamental dingbat (above emoticons)
}

TEST(WcWidth, RangeBoundaries)
{
	EXPECT_EQ(1, get_wcwidth(0x2613)); // just below U+2614
	EXPECT_EQ(2, get_wcwidth(0x2614));
	EXPECT_EQ(2, get_wcwidth(0x2615));
	EXPECT_EQ(1, get_wcwidth(0x2616)); // just above U+2615
	EXPECT_EQ(1, get_wcwidth(0x1F2FF)); // just below the SMP table
	EXPECT_EQ(1, get_wcwidth(0x1FA00)); // just above the SMP table
}
