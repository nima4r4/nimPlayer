/*
 * (C) 2026 see Authors.txt
 *
 * This file is part of MPC-BE.
 *
 * MPC-BE is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * MPC-BE is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#pragma once

class CPPageBase;

// COptionsLayout - uses the space of a page that is larger than its dialog template.
// The width of the controls grows with the page. Additional height is given to the lists.
// The rows of a page without a list get a larger distance.

class COptionsLayout
{
	enum kind_t {
		KIND_FIXED,   // keeps its size
		KIND_WIDE,    // gets wider
		KIND_ELASTIC, // gets wider and higher
		KIND_PICTURE, // icon, its size never changes
		KIND_FRAME,   // group box around other controls
		KIND_SPIN,    // stays at its edit control
		KIND_CANVAS,  // covers the page
	};
	struct item_t {
		HWND   hWnd  = nullptr;
		CRect  rect;            // position in the template
		kind_t kind  = KIND_FIXED;
		int    buddy = -1;      // index of the edit control
		int    font  = -1;      // index of the font
		int    row   = 0;       // height of a line in a list box or a combo box
		int    drop  = 0;       // height of a combo box with its list
	};
	struct cut_t {
		int y      = 0; // the additional height is inserted here
		int weight = 0;
	};

	std::vector<item_t> m_items;
	std::vector<cut_t>  m_cuts;
	std::vector<LOGFONTW> m_logfonts;                // fonts of the template
	std::vector<std::unique_ptr<CFont>> m_fonts;     // the same fonts with the current size
	std::vector<std::unique_ptr<CFont>> m_smallFonts; // for texts without enough space
	CSize  m_size;           // size of the page that was used
	double m_zoom     = 0.0; // size of the controls
	double m_fontZoom = 1.0;
	CFont  m_font;           // for an edit control on a canvas

	static kind_t GetKind(const HWND hWnd, const CRect& rect, const int smallWidth);
	void FindCuts();
	void SetFonts(const double zoom);
	void FitTexts();
	void ApplyCanvas(CPPageBase* pPage, const item_t& canvas, const CSize& size);

public:
	bool IsTaken() const { return !m_items.empty(); }
	// Remembers the positions, the controls must not be moved before.
	void Take(CPPageBase* pPage, const int width);
	// zoom is the size of the controls, the remaining space is distributed between them.
	void Apply(CPPageBase* pPage, const CSize& baseSize, const CSize& size, const double zoom);
	double GetFontZoom() const { return m_fontZoom; }

	// The texts grow slower than the controls, so they get more space.
	static double FontZoom(const double zoom) { return 1.0 + (zoom - 1.0) * 0.8; }
	static void   UseTextFont(LOGFONTW& lf); // replaces the old bitmap-like font of the templates
};
