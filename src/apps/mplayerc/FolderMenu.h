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

#include <functional>

class CMainFrame;

// CFolderMenu
// List of folders that opens at a button, one of them is marked. It scrolls if there are many folders.
// It never gets the focus: the main window passes the keys and the mouse wheel to it.

class CFolderMenu : public CWnd
{
	DECLARE_DYNAMIC(CFolderMenu)

public:
	using select_t = std::function<void(const int index)>;

private:
	CMainFrame* m_pMainFrame;

	CString              m_title;
	std::vector<CString> m_names;
	select_t             m_onSelect;
	int                  m_current = -1; // the marked folder
	int                  m_hot     = -1;
	bool                 m_bOpen   = false;

	CFont m_font;
	CFont m_fontCurrent;
	int   m_rowHeight = 1;
	CRect m_rcTitle;
	CRect m_rcList;            // includes the scroll bar
	int   m_scrollWidth = 0;   // 0 if all folders are visible
	int   m_scrollPos   = 0;   // pixels
	int   m_thumbOffset = -1;  // position of the mouse in the thumb while it is moved
	CPoint m_lastPoint;

	int  Scale(const int value) const;
	int  GetMaxScrollPos() const;
	CRect GetThumbRect() const;
	void SetScrollPos(const int pos);
	void SetHot(const int index, const bool bVisible);
	int  HitTest(const CPoint& point) const;
	void Select(const int index);
	void Search(const wchar_t ch);
	void OnKey(const UINT key);

public:
	CFolderMenu(CMainFrame* pMainFrame);

	// "anchor" is the button in screen coordinates.
	bool Open(const CRect& anchor, const CString& title, const std::vector<CString>& names, const int current, select_t onSelect);
	void Close();
	// Returns true if the message was meant for the open list.
	bool HandleMessage(MSG* pMsg);

protected:
	DECLARE_MESSAGE_MAP()

	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC) { return TRUE; }
	afx_msg int OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message) { return MA_NOACTIVATE; }
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnCaptureChanged(CWnd* pWnd);
};
