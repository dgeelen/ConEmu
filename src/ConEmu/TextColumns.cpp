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

THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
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

#include "TextColumns.h"

#include <algorithm>

SHORT TextIndexToConsoleColumn(const CharAttr* attrLine, unsigned textWidth, SHORT textIndex)
{
	if (!attrLine || textIndex <= 0)
		return textIndex;

	// Only a cell carrying BOTH flags is a compacted pair: ConsoleRead ORs
	// TRAILING onto the lead cell it keeps. An uncompacted pair (lead-only
	// followed by trail-only cells) still occupies one GUI cell per console
	// column and needs no correction; underline/grid attributes use
	// different COMMON_LVB bits entirely.
	const unsigned lvbPair = COMMON_LVB_LEADING_BYTE | COMMON_LVB_TRAILING_BYTE;

	const SHORT scanEnd = std::min<SHORT>(textIndex, static_cast<SHORT>(textWidth));
	SHORT column = textIndex;
	for (SHORT j = 0; j < scanEnd; ++j)
	{
		if ((attrLine[j].ConAttr & lvbPair) == lvbPair)
			++column;
	}
	return column;
}
