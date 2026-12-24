/*
 * (C) 2025 see Authors.txt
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

#include "BarStyle.h"

// CThemeOSD
// A message on the video in the style of the theme. It is a transparent layer above the video that fades in and out.
// "Show" and "Hide" can be used in every thread.

class CMainFrame;

class CThemeOSD : public CWnd
{
	DECLARE_DYNAMIC(CThemeOSD)

public:
	enum kind_t {
		KIND_TEXT,   // plate in the corner
		KIND_VOLUME, // volume steps in the center
		KIND_SIGN,   // big icon in the center
		KIND_JUMP    // text and time at the left or right side
	};

	struct content_t {
		kind_t      kind     = KIND_TEXT;
		CString     text;
		CString     text2;            // second line, only for "jump"
		tile_icon_t icon     = TILE_ICON_COUNT;
		bool        bRight   = false; // position of "text" and "jump"
		int         volume   = 0;
		bool        bMuted   = false;
		CString     fontName;
		int         fontSize = 0;     // points
		int         duration = 0;     // ms, -1: until it is replaced or hidden
	};

	struct pixels_t {
		CSize size;
		std::vector<uint32_t> data; // premultiplied
	};
	static bool DrawText(pixels_t& pixels, const CString& text, CRect rect, CFont& font, const COLORREF color, const UINT format);

private:
	CMainFrame* m_pMainFrame;
	CWnd*      m_pParent = nullptr;

	CCritSec   m_lock;
	content_t  m_next; // protected by the lock

	content_t  m_content;
	CSize      m_size;
	CBitmap    m_bitmap;
	int        m_rightSpace = 0;
	int        m_topSpace = 0;
	int        m_alpha    = 0;
	bool       m_bFadeOut = false;
	std::atomic_bool m_bActive = false;

	int  Scale(const int value) const;
	bool Render();
	void SetPosition();
	void UpdateLayer();

public:
	CThemeOSD(CMainFrame* pMainFrame);
	~CThemeOSD();

	bool Create(CWnd* pParent);

	void Show(const content_t& content);
	void Hide(const bool bFade);
	// The message is visible and it does not disappear at the moment.
	bool IsActive() const { return m_bActive; }

	// The size of the parent window has changed.
	void Reposition(const int rightSpace, const int topSpace);

protected:
	DECLARE_MESSAGE_MAP()

	afx_msg LRESULT OnShowMessage(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnHideMessage(WPARAM wParam, LPARAM lParam);
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg LRESULT OnNcHitTest(CPoint point) { return HTTRANSPARENT; }
};
