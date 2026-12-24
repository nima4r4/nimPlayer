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

#include "OptionsDraw.h"
#include <functional>

// Colors of the options, they follow the theme
namespace OptionsColor
{
	COLORREF Back();
	COLORREF Card();
	COLORREF CardHot();
	COLORREF Text();
	COLORREF DimText();
	COLORREF Accent();
	COLORREF AccentText();   // on the accent color
	COLORREF AccentInk();    // accent color for lines and texts, readable on the background
	switch_colors_t Switch();
}

// COptionsCanvas - control that draws itself and has several parts that can be clicked.
// The coordinates of the parts are 1/10 units. The size of a unit depends on the size of the control.

class COptionsCanvas : public CWnd
{
	DECLARE_DYNAMIC(COptionsCanvas)

	struct item_t {
		int   id;
		CRect rect;
	};
	struct text_t {
		CRect    rect;
		CStringW text;
		int      size;
		COLORREF color;
		UINT     format;
		bool     bBold;
	};
	std::vector<item_t> m_items;
	std::vector<text_t> m_texts;

	int  m_hot       = 0;
	int  m_pressed   = 0;
	int  m_focus     = 0;
	bool m_bKeyboard = false; // show the focus

	int  HitTest(const CPoint& point) const; // client coordinates
	CPoint ToUnits(const CPoint& point) const;

protected:
	int m_scale = 1000; // pixels per 1000 units
	int m_baseScale = 1000;
	int m_unitsX = 0;
	int m_unitsY = 0;
	bool m_bZoom = false;
	int m_width = 0;    // size of the control in 1/10 units
	int m_height = 0;

	// These functions are only used in Build().
	void AddItem(const int id, const CRect& rect);
	void AddText(const CRect& rect, const CStringW& text, const int size, const COLORREF color,
		const UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, const bool bBold = false);
	void AddButton(CSvgDraw& svg, const int id, const CRect& rect, const CStringW& text, const bool bAccent = false);
	int  GetTextWidth(const CStringW& text, const int size, const bool bBold);

	virtual void Build(CSvgDraw& svg) = 0;
	virtual void OnItem(const int id, const CPoint& point) = 0; // the position is relative to the control
	virtual void OnItemKey(const int id, const int direction) {}
	virtual bool IsSlider(const int id) const { return false; }
	virtual void OnSliderEnd(const int id) {} // the mouse button was released

public:
	bool Create(CWnd* pParent, const CRect& rect, const int unitsX, const int unitsY, const UINT id);
	int  GetHotItem() const { return m_hot; }
	void SetZoom(const bool bZoom) { m_bZoom = bZoom; } // the drawing grows with the control
	void SetContentZoom(const double zoom);                // the size of the drawing does not depend on the control
	double GetContentZoom() const { return (double)m_scale / m_baseScale; }
	virtual CStringW GetHelp() const { return {}; } // for the part below the mouse

protected:
	DECLARE_MESSAGE_MAP()
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC) { return TRUE; }
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnCaptureChanged(CWnd* pWnd);
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnSetFocus(CWnd* pOldWnd);
	afx_msg void OnKillFocus(CWnd* pNewWnd);
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg UINT OnGetDlgCode();
};

// COptionsSegments - two or more texts side by side, one is selected

class COptionsSegments : public COptionsCanvas
{
	std::vector<CStringW> m_segments;
	int m_selected = 0;
	std::function<void(int)> m_onSelect;

public:
	void Init(const std::vector<CStringW>& segments, const int selected, std::function<void(int)> onSelect);
	void SetSelected(const int selected);
	int  GetSelected() const { return m_selected; }

protected:
	void Build(CSvgDraw& svg) override;
	void OnItem(const int id, const CPoint& point) override;
	void OnItemKey(const int id, const int direction) override;
};
