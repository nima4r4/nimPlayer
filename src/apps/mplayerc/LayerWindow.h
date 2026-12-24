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

#include "ThemeOSD.h"
#include "OptionsDraw.h"

// CLayerWindow - transparent window above the main window. It never gets the focus.

class CLayerWindow : public CWnd
{
	DECLARE_DYNAMIC(CLayerWindow)

protected:
	struct text_t {
		CRect    rect;
		CString  text;
		COLORREF color;
		UINT     format = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
	};

	CMainFrame* m_pMainFrame;

	int  Scale(const int value) const;
	void CreateTextFont(CFont& font, const int height, const int weight) const;
	bool CreateLayer(const DWORD exStyle);
	// The size of the window is the size of the image.
	bool SetImage(const CRect& rect, const CSvgDraw& svg, const std::vector<text_t>& texts, CFont& font);

public:
	CLayerWindow(CMainFrame* pMainFrame);

protected:
	DECLARE_MESSAGE_MAP()
	afx_msg int OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message) { return MA_NOACTIVATE; }
};
