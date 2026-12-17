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

#pragma once

#include <algorithm>

// An OSC string (ESC ] ... BEL or ESC ] ... ESC \) that is too long for
// CEAnsi's partial-sequence buffer can't be parsed, so its remainder is skipped
// up to the terminator instead. The skip may span several WriteConsole calls,
// so the state lives with the caller between calls.
struct AnsiStringSkip
{
	bool active = false;
	// The previous chunk ended with ESC, which may be the first half of ESC '\'.
	bool pendingEsc = false;

	// Consumes the string's remainder from [p, end). Returns the first character
	// after what was consumed. Clears `active` once the string has ended.
	const wchar_t* Skip(const wchar_t* p, const wchar_t* end)
	{
		if (pendingEsc && p < end)
		{
			pendingEsc = false;
			active = false;
			// ESC followed by anything but '\' cancels the string, and that
			// character belongs to whatever comes next.
			return (*p == L'\\') ? (p + 1) : p;
		}

		const wchar_t* const hit = std::find_if(p, end, [](const wchar_t c)
		{
			return (c == 7) || (c == 27);
		});
		if (hit == end)
		{
			return end;
		}
		if (*hit == 7)
		{
			active = false;
			return hit + 1;
		}
		if ((hit + 1) >= end)
		{
			pendingEsc = true;
			return end;
		}
		active = false;
		// Any other escape starts a new sequence: leave it to the parser.
		return (hit[1] == L'\\') ? (hit + 2) : hit;
	}
};
