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

#include <array>
#include "BarStyle.h"

// CPlayerTileBar
// Control bar with slanted tiles, it covers the toolbar if the theme uses this style.
// The toolbar below keeps working: it still manages the volume and the states of the commands.

class CMainFrame;

class CPlayerTileBar : public CWnd
{
	DECLARE_DYNAMIC(CPlayerTileBar)

	enum part_t : int {
		PART_NONE = -1,
		PART_PREVIOUS,
		PART_BACKWARD,
		PART_PLAY,
		PART_FORWARD,
		PART_NEXT,
		PART_STOP,
		PART_FOLDER,
		PART_FOLDERS,    // small tile with an arrow, opens the list with the other folders
		PART_PLAYLIST,
		PART_FULLSCREEN,
		PART_HIDE,       // only in fullscreen, hides the bars
		PART_MUTE,       // small tile next to the volume
		PART_VOLUME,
		PART_COUNT
	};
	static constexpr int TILE_COUNT = PART_VOLUME;

	CMainFrame*  m_pMainFrame;
	const bool   m_bHideTile; // the bar has the tile "Hide"

	CRect        m_rects[PART_COUNT];
	CRect        m_rcIcons[TILE_COUNT];
	CRect        m_rcLabels[TILE_COUNT];
	CRect        m_rcClock;
	CRect        m_rcVolumeText;
	CRect        m_rcBeat; // heartbeat in the "Play" tile
	CString      m_labels[TILE_COUNT];
	bool         m_bLabels = false;
	CSize        m_layoutSize;
	int          m_layoutScale = 0;
	int          m_layoutClock = 0;
	int          m_layoutBarSize = -1;
	int          m_layoutJump = 0;
	bool         m_bLayoutRunning = false;

	CFont        m_fontTime;
	CFont        m_fontDuration;
	CFont        m_fontLabel;
	CFont        m_fontVolume;
	CString      m_strTime;
	CToolTipCtrl m_tooltip;

	// everything that changes the look of the bar except for the texts
	using state_t = std::array<int, 24>;
	state_t      m_state = {};
	CBitmap      m_bitmap;

	part_t       m_hot     = PART_NONE;
	part_t       m_pressed = PART_NONE;
	bool         m_bTrackingMouseLeave = false;

	int  Scale(const int value) const;
	bool IsRunning() const;
	bool IsLoaded() const;
	bool IsPartEnabled(const part_t part) const;
	bool IsPartOn(const part_t part) const;
	static bool HasText(const part_t part) { return part != PART_FOLDERS && part != PART_MUTE; }
	bool IsPartUsed(const part_t part) const { return part != PART_HIDE || m_bHideTile; }
	state_t GetState() const;

	CString GetVolumeText() const;
	int  GetTextWidth(CDC& dc, CString text, const CFont& font) const;
	void UpdateLayout(CDC& dc);
	void UpdateImage();
	void UpdateTooltips();
	void DrawBeat(CDC& dc);

	part_t HitTest(const CPoint& point) const;
	COLORREF GetTileColor(const part_t part) const;
	COLORREF GetTileInk(const part_t part) const;

	static UINT GetCommand(const part_t part);
	void Execute(const part_t part);
	void SetVolumeFromPoint(const CPoint& point);

public:
	CPlayerTileBar(CMainFrame* pMainFrame, const bool bHideTile = false);

	bool CreateBar(CWnd* pToolBar);
	// "position / duration"
	void SetTime(const CString& strTime);

	static int GetHeight(CMainFrame* pMainFrame);
	int GetMinWidth() const;
	// The tile "Folder" in screen coordinates.
	CRect GetFolderRect() const;

protected:
	DECLARE_MESSAGE_MAP()

	virtual BOOL PreTranslateMessage(MSG* pMsg);

	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC) { return TRUE; }
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnRButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint point);
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnCaptureChanged(CWnd* pWnd);
};
