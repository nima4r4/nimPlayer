/*
 * (C) 2012-2023 see Authors.txt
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

class CMainFrame;

// CFlyBar
// Icons for the window and for the options above the video.
// In fullscreen mode it is a bar over the whole width with the file name on the left side.

class CFlyBar : public CWnd
{
	DECLARE_DYNAMIC(CFlyBar)

	enum part_t : int {
		PART_NONE = -1,
		PART_LOCK,
		PART_OPTIONS,
		PART_INFO,
		PART_FULLSCREEN,
		PART_MINIMIZE,
		PART_RESTORE,
		PART_EXIT,
		PART_COUNT
	};

	CMainFrame* m_pMainFrame;

	CRect        m_rects[PART_COUNT]; // client coordinates
	CToolTipCtrl m_tooltip;
	CFont        m_font;
	int          m_fontHeight = 0;
	int          m_opacity    = 0;

	part_t       m_hot     = PART_NONE;
	part_t       m_pressed = PART_NONE;
	bool         m_bTrackingMouseLeave = false;
	CString      m_state; // everything that is visible

	int     Scale(const int value) const;
	bool    IsFullWidth() const;
	bool    IsPartEnabled(const part_t part) const;
	part_t  HitTest(const CPoint& point) const;
	CString GetTitle() const;
	CString GetState() const;
	void    CalcButtonsRect();
	void    UpdateToolTips();
	void    Execute(const part_t part);

public:
	CFlyBar(CMainFrame* pMainFrame);

	HRESULT Create(CWnd* pWnd);

	// Moves the bar to the top of the window with the video.
	void SetPosition(const CRect& rcView);
	void Refresh();
	// Space that is covered by the visible bar.
	int GetRightSpace() const;
	int GetTopSpace() const;

protected:
	DECLARE_MESSAGE_MAP()

	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	virtual BOOL PreTranslateMessage(MSG* pMsg);

	afx_msg int OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint point);
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnCaptureChanged(CWnd* pWnd);
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC) { return TRUE; }
};
