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

// CDropHint - shows what happens with a file that is dragged into the window

class CDropHint : public CLayerWindow
{
public:
	enum zone_t : int {
		ZONE_NONE,     // the window is too small or the mouse is not above the video
		ZONE_PLAY,
		ZONE_APPEND,
		ZONE_SUBTITLE, // the only zone
	};

private:
	bool   m_bSubtitle = false;
	zone_t m_zone = ZONE_NONE;
	CRect  m_rect;

public:
	CDropHint(CMainFrame* pMainFrame) : CLayerWindow(pMainFrame) {}

	bool Create() { return CreateLayer(WS_EX_TRANSPARENT); }
	void Show(const CRect& rect, const bool bSubtitle); // screen coordinates
	void Move(const CPoint& point);
	void Hide();
	zone_t GetZone() const { return m_zone; }

private:
	void Draw();
};
