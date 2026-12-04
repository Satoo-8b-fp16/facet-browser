#pragma once
#include <functional>

namespace fb {

	// Type-to-find, for list panes and album art panes alike. Like libPPUI's (the label text, from the
	// focused item on, whole-start matches before matches inside the text, one letter typed repeatedly
	// steps through the items starting with it), but with a longer pause before a new word starts, and
	// the summary item never matches: "All (...)" doesn't catch every word starting with A.
	class TypeFinder {
	public:
		enum Result { Ignored, Swallowed, NotFound, Found };   // Ignored: let the window handle the key
		static const DWORD kTimeout = 1500;   // ms between keys before a new word starts

		// A WM_CHAR. n items, base = the focused one, skip(i) = the summary item, text(i, out) = its label.
		Result OnChar(UINT ch, size_t n, size_t base, const std::function<bool(size_t)>& skip,
			const std::function<void(size_t, pfc::string8&)>& text, size_t& found) {
			if (ch < 32) { m_typed.reset(); return Ignored; }
			const DWORD t = (DWORD)::GetMessageTime();   // when the key was pressed, not when we got to it
			if (!m_typed.is_empty() && t - m_time >= kTimeout) m_typed.reset();
			if (ch == ' ' && m_typed.is_empty()) return Swallowed;   // a space alone does nothing
			m_time = t;
			char buf[8] = {};
			pfc::utf8_encode_char(ch, buf);
			m_typed += buf;
			found = Find(n, base, skip, text);
			return found == SIZE_MAX ? NotFound : Found;
		}
		void Reset() { m_typed.reset(); }

	private:
		size_t Find(size_t n, size_t base, const std::function<bool(size_t)>& skip, const std::function<void(size_t, pfc::string8&)>& text) const {
			if (n == 0 || m_typed.is_empty()) return SIZE_MAX;
			static SmartStrStr tool;
			if (base >= n) base = 0;
			pfc::string8 repeated;   // the letter, when the same one was typed several times
			{
				unsigned first = 0; size_t count = 0; bool same = true;
				for (const char* p = m_typed.c_str(); *p; ) {
					unsigned c = 0;
					const size_t d = pfc::utf8_decode_char(p, c);
					if (d == 0) break;
					if (count == 0) first = c; else if (c != first) { same = false; break; }
					++count; p += d;
				}
				if (same && count > 1) repeated.add_char(first);
			}
			size_t partial = SIZE_MAX, repetition = SIZE_MAX;
			pfc::string8 s;
			for (size_t w = 0; w < n; ++w) {
				const size_t idx = (base + w) % n;
				if (skip && skip(idx)) continue;
				s.reset();
				text(idx, s);
				if (s.is_empty()) continue;
				if (partial == SIZE_MAX) {
					size_t at = 0;
					if (tool.strStrEnd(s, m_typed, &at) != nullptr) {
						if (at == 0) return idx;
						partial = idx;
					}
				} else if (tool.matchHere(s, m_typed)) return idx;
				if (!repeated.is_empty() && repetition == SIZE_MAX && idx != base && tool.matchHere(s, repeated)) repetition = idx;
			}
			if (partial != SIZE_MAX) return partial;
			return repetition;
		}

		pfc::string8 m_typed;
		DWORD m_time = 0;
	};
}
