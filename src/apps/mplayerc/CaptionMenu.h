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

#include "LayerWindow.h"

// CCaptionMenu - shows the main menu and the title in the title bar of the main window.
// The parts without a menu are transparent, so the title bar below works as usual.

class CCaptionMenu : public CLayerWindow
{
	struct item_t {
		CString text;
		CRect   rect;
		UINT    command = 0; // no submenu
	};
	std::vector<item_t> m_items;

	CString m_state;  // everything that is visible
	CRect   m_rect;
	int     m_hot     = -1;
	int     m_open    = -1;
	int     m_next    = -1;
	UINT    m_command = 0;
	bool    m_bActive = true;
	bool    m_bCaptionHidden = false; // the original title is not drawn

	static CCaptionMenu* s_pOpen;
	static LRESULT CALLBACK MenuFilterProc(int code, WPARAM wParam, LPARAM lParam);

	CMenu* GetMainMenu() const;
	bool GetCaptionRect(CRect& rect) const;
	void HideCaption(const bool bHide);
	int  HitTest(CPoint point) const; // screen coordinates
	void OpenMenu(const int index);

public:
	CCaptionMenu(CMainFrame* pMainFrame) : CLayerWindow(pMainFrame) {}

	bool Create() { return CreateLayer(0); }
	// Must be called after each change of the main window.
	void Update();
	void SetActive(const bool bActive) { m_bActive = bActive; }
	int  GetMinWidth() const; // of the main window, 0 if the menu is not visible here

protected:
	DECLARE_MESSAGE_MAP()
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
};
