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

#include "../common/defines.h"
#include "../UnitTests/gtest.h"

#include "AnsiStringSkip.h"
#include <string>

namespace {
// Runs one chunk through an active skip and returns the text it left unconsumed.
std::wstring Rest(AnsiStringSkip& skip, const std::wstring& chunk)
{
	const wchar_t* begin = chunk.c_str();
	const wchar_t* after = skip.Skip(begin, begin + chunk.size());
	return std::wstring(after, begin + chunk.size());
}

AnsiStringSkip Active()
{
	AnsiStringSkip skip;
	skip.active = true;
	return skip;
}
}

TEST(AnsiStringSkip, EndsAtBel)
{
	auto skip = Active();
	EXPECT_EQ(L"text", Rest(skip, L"aaaa\x07text"));
	EXPECT_FALSE(skip.active);
}

TEST(AnsiStringSkip, EndsAtStringTerminator)
{
	auto skip = Active();
	EXPECT_EQ(L"text", Rest(skip, L"aaaa\x1b\\text"));
	EXPECT_FALSE(skip.active);
}

TEST(AnsiStringSkip, StaysActiveUntilTerminatorArrives)
{
	auto skip = Active();
	EXPECT_EQ(L"", Rest(skip, L"aaaa"));
	EXPECT_TRUE(skip.active);
	EXPECT_EQ(L"", Rest(skip, L"bbbb"));
	EXPECT_TRUE(skip.active);
	EXPECT_EQ(L"text", Rest(skip, L"cc\x07text"));
	EXPECT_FALSE(skip.active);
}

TEST(AnsiStringSkip, StringTerminatorSplitAcrossChunks)
{
	auto skip = Active();
	EXPECT_EQ(L"", Rest(skip, L"aaaa\x1b"));
	EXPECT_TRUE(skip.active);
	EXPECT_TRUE(skip.pendingEsc);
	EXPECT_EQ(L"text", Rest(skip, L"\\text"));
	EXPECT_FALSE(skip.active);
	EXPECT_FALSE(skip.pendingEsc);
}

TEST(AnsiStringSkip, OtherEscapeEndsStringAndIsKept)
{
	auto skip = Active();
	EXPECT_EQ(L"\x1b[0mtext", Rest(skip, L"aaaa\x1b[0mtext"));
	EXPECT_FALSE(skip.active);
}

TEST(AnsiStringSkip, PendingEscFollowedByOtherCharEndsString)
{
	auto skip = Active();
	EXPECT_EQ(L"", Rest(skip, L"aaaa\x1b"));
	EXPECT_EQ(L"[0mtext", Rest(skip, L"[0mtext"));
	EXPECT_FALSE(skip.active);
	EXPECT_FALSE(skip.pendingEsc);
}
