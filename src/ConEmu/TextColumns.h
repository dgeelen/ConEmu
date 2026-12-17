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

#pragma once

#include "../common/Common.h"
#include "../common/RgnDetect.h"

// WinAPI-mode reads compact each wide glyph the console stored as an LVB
// pair into a single GUI text cell carrying both COMMON_LVB_LEADING_BYTE
// and COMMON_LVB_TRAILING_BYTE (ConsoleRead.cpp). GUI text indices are
// therefore smaller than real console columns by the number of compacted
// cells to the left. Anything addressed to the console application - most
// notably mouse coordinates - must be converted back, or every click to
// the right of a wide glyph lands one column short per glyph.
//
// A cell collapsed from more than two console columns (exotic 4-cell DBCS
// sequences) still counts as one; the compaction discards how many columns
// it swallowed, so 2-to-1 - the only form produced for FFFD pairs, CJK and
// emoji - is what this can recover.
SHORT TextIndexToConsoleColumn(const CharAttr* attrLine, unsigned textWidth, SHORT textIndex);
