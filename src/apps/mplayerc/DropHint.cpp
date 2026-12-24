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

#include "stdafx.h"
#include "MainFrm.h"
#include "Misc.h"
#include "DropHint.h"

// CDropHint

void CDropHint::Show(const CRect& rect, const bool bSubtitle)
{
	m_zone = ZONE_NONE;
	m_bSubtitle = bSubtitle;
	m_rect = rect;
	if (!m_hWnd || rect.Width() < Scale(260) || rect.Height() < Scale(110)) {
		m_rect.SetRectEmpty();
		return;
	}
	Draw();
	SetWindowPos((m_pMainFrame->GetExStyle() & WS_EX_TOPMOST) ? &wndTopMost : &wndTop, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void CDropHint::Move(const CPoint& point)
{
	if (m_rect.IsRectEmpty()) {
		return;
	}
	zone_t zone = ZONE_NONE;
	if (m_rect.PtInRect(point)) {
		zone = m_bSubtitle ? ZONE_SUBTITLE : point.x < m_rect.CenterPoint().x ? ZONE_PLAY : ZONE_APPEND;
	}
	if (zone != m_zone) {
		m_zone = zone;
		Draw();
	}
}

void CDropHint::Hide()
{
	if (m_hWnd && IsWindowVisible()) {
		ShowWindow(SW_HIDE);
	}
	m_rect.SetRectEmpty();
}

void CDropHint::Draw()
{
	const auto& s = AfxGetAppSettings();
	const COLORREF back = ThemeRGB(14, 10, 24);
	const COLORREF ink  = RGB(240, 238, 248);
	const COLORREF dim  = BlendColor(ink, back, 35);

	const int width  = m_rect.Width();
	const int height = m_rect.Height();
	CSvgDraw svg(width, height, width * 10, height * 10);
	svg.Rect(0, 0, width * 10, height * 10, 0, back, 78);

	CFont font;
	CreateTextFont(font, Scale(16), FW_BOLD);

	struct field_t {
		zone_t zone;
		UINT   text;
	};
	std::vector<field_t> fields;
	if (m_bSubtitle) {
		fields.push_back({ ZONE_SUBTITLE, IDS_DROP_SUBTITLE });
	} else {
		fields.push_back({ ZONE_PLAY,   IDS_DROP_PLAY });
		fields.push_back({ ZONE_APPEND, IDS_DROP_APPEND });
	}

	std::vector<text_t> texts;
	const int gap = Scale(16);
	const int fieldWidth = (width - gap * ((int)fields.size() + 1)) / (int)fields.size();
	for (int i = 0; i < (int)fields.size(); i++) {
		const auto& field = fields[i];
		const bool bHot = field.zone == m_zone;
		const COLORREF color = bHot ? s.clrAccent : dim;
		const CRect rc(CPoint(gap + (fieldWidth + gap) * i, gap), CSize(fieldWidth, height - gap * 2));

		if (bHot) {
			svg.Rect(rc.left * 10, rc.top * 10, rc.right * 10, rc.bottom * 10, Scale(9) * 10, s.clrAccent, 22);
		}
		svg.Frame(rc.left * 10, rc.top * 10, rc.right * 10, rc.bottom * 10, Scale(9) * 10, color, Scale(bHot ? 3 : 1) * 10);

		const int size = std::min(Scale(44), rc.Height() / 3) * 10;
		const int x = rc.CenterPoint().x * 10;
		const int y = rc.CenterPoint().y * 10 - size / 2;
		CStringA path;
		if (field.zone == ZONE_PLAY) {
			path.Format("M%d %dL%d %dL%d %dz", x - size / 3, y - size / 2, x + size / 2, y, x - size / 3, y + size / 2);
			svg.Fill(path, color);
		} else if (field.zone == ZONE_APPEND) {
			path.Format("M%d %dH%dM%d %dH%dM%d %dH%dM%d %dH%dM%d %dV%d",
				x - size / 2, y - size * 2 / 5, x + size / 2,
				x - size / 2, y, x + size / 2,
				x - size / 2, y + size * 2 / 5, x,
				x + size / 6, y + size * 2 / 5, x + size * 7 / 12,
				x + size * 3 / 8, y + size / 5, y + size * 3 / 5);
			svg.Line(path, color, size / 10);
		} else {
			svg.Icon(x - size / 2, y - size / 2, size, OPTION_ICON_SUBTITLES, color);
		}
		texts.push_back({ CRect(rc.left + Scale(6), rc.CenterPoint().y + Scale(8), rc.right - Scale(6), rc.CenterPoint().y + Scale(40)), ResStr(field.text), bHot ? ink : dim });
	}

	SetImage(m_rect, svg, texts, font);
}
