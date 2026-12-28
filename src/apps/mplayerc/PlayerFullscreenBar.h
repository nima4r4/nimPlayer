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

#include "PlayerTileBar.h"

class CMainFrame;

// CFullscreenBar
// Slim control bar at the bottom edge of the fullscreen window.
// It is opened when fullscreen mode starts or by a click at the bottom edge and stays until fullscreen mode ends.

class CFullscreenBar : public CWnd
{
	DECLARE_DYNAMIC(CFullscreenBar)

	enum part_t : int {
		PART_NONE = -1,
		PART_VOLUME,
		PART_SEEK,
		PART_START,
		PART_PREVIOUS,
		PART_PLAY,
		PART_NEXT,
		PART_OPEN,
		PART_PLAYLIST,
		PART_FULLSCREEN,
		PART_CLOSE,
		PART_COUNT
	};

	struct image_t {
		CBitmap bitmap; // premultiplied alpha
		int w = 0;
		int h = 0;
	};

	CMainFrame* m_pMainFrame;

	// Themes with tiles: the seek bar with the heartbeats and below it the same buttons as in the window.
	CPlayerTileBar m_tileBar;
	bool m_bTiles = false;
	CHeartbeatBar m_heartbeatBar;

	CRect m_rects[PART_COUNT];
	image_t m_icons;
	image_t m_playIcons;
	image_t m_channel;
	image_t m_channelFill;
	CFont m_font;
	CToolTipCtrl m_tooltip;

	CRect m_rcBar; // screen coordinates
	COLORREF m_clrAccent = CLR_INVALID;
	COLORREF m_clrBar    = CLR_INVALID;
	int m_opacity        = 0;

	part_t m_hot     = PART_NONE;
	part_t m_pressed = PART_NONE;
	bool m_bTrackingMouseLeave = false;
	REFERENCE_TIME m_rtSeek    = 0; // position while dragging
	ULONGLONG m_lastActivity   = 0;
	REFERENCE_TIME m_rtPreview = -1; // position of the preview picture, -1: this bar does not show it
	bool m_bPreviewTimer       = false;
	bool m_bHiddenByUser       = false;
	bool m_bLeftEdge           = false; // the mouse was away from the edges since then

	bool CreateBar();
	bool IsAllowed() const;
	int GetBarHeight() const;
	bool UpdateLayout();
	bool UpdateVisibility();
	bool IsMouseAtEdge() const;
	void UpdateImages();
	void PaintSeekBar(CDC& dc);
	void UpdatePreview(const CPoint& point);
	void HidePreview();

	part_t HitTest(const CPoint& point) const;
	REFERENCE_TIME GetDuration() const;
	REFERENCE_TIME PositionFromPoint(const CPoint& point) const;
	void Execute(const part_t part);

	void DrawImage(CDC& dc, image_t& image, const int index, const CRect& rect);

public:
	CFullscreenBar(CMainFrame* pMainFrame);

	// Opens the bar as soon as the fullscreen window allows it.
	bool Show();
	// Opens the bar if the click is at the bottom edge or in the black area below the video.
	bool OnFrameClick(const CPoint& screenPoint);
	void Hide();
	// The button "Hide": hides also the bar at the top, until the mouse is moved to the upper or lower edge of the screen.
	void HideByUser();
	bool IsHiddenByUser() const { return m_bHiddenByUser; }
	void UpdateBeat(); // the heartbeats have moved
	bool IsShown() const { return m_hWnd && IsWindowVisible(); }

protected:
	DECLARE_MESSAGE_MAP()

	virtual BOOL PreTranslateMessage(MSG* pMsg);

	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC) { return TRUE; }
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg int OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnMouseMove(UINT nFlags, CPoint point);
	afx_msg void OnMouseLeave();
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint point);
	afx_msg void OnCaptureChanged(CWnd* pWnd);
};
