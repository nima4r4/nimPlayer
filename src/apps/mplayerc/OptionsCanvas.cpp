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
#include "BarStyle.h"
#include "SvgHelper.h"
#include "controls/DarkTheme.h"
#include "OptionsCanvas.h"
#include "OptionsLayout.h"

namespace OptionsColor
{
	COLORREF Back()
	{
		return DarkTheme::IsActive() ? DarkTheme::FaceColor() : GetSysColor(COLOR_WINDOW);
	}

	COLORREF Card()
	{
		return DarkTheme::IsActive() ? DarkTheme::ButtonFaceColor(false, false, false) : BlendColor(GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_BTNSHADOW), 20);
	}

	COLORREF CardHot()
	{
		return DarkTheme::IsActive() ? DarkTheme::ButtonFaceColor(false, false, true) : BlendColor(GetSysColor(COLOR_WINDOW), GetSysColor(COLOR_BTNSHADOW), 35);
	}

	COLORREF Text()
	{
		return DarkTheme::IsActive() ? DarkTheme::TextColor() : GetSysColor(COLOR_WINDOWTEXT);
	}

	COLORREF DimText()
	{
		return BlendColor(Text(), Back(), 30);
	}

	COLORREF Accent()
	{
		return AfxGetAppSettings().clrAccent;
	}

	COLORREF AccentText()
	{
		return ContrastTextColor(Accent());
	}

	COLORREF AccentInk()
	{
		return DarkTheme::IsActive() ? Accent() : BlendColor(Accent(), RGB(0, 0, 0), 40);
	}

	switch_colors_t Switch()
	{
		return { Accent(), AccentText(), BlendColor(Card(), Text(), 25), RGB(240, 240, 248) };
	}
}

// COptionsCanvas

IMPLEMENT_DYNAMIC(COptionsCanvas, CWnd)

BEGIN_MESSAGE_MAP(COptionsCanvas, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_CAPTURECHANGED()
	ON_WM_SETCURSOR()
	ON_WM_SETFOCUS()
	ON_WM_KILLFOCUS()
	ON_WM_KEYDOWN()
	ON_WM_GETDLGCODE()
END_MESSAGE_MAP()

bool COptionsCanvas::Create(CWnd* pParent, const CRect& rect, const int unitsX, const int unitsY, const UINT id)
{
	m_unitsX = unitsX;
	m_unitsY = unitsY;
	m_scale = std::max(std::min(rect.Width() * 1000 / unitsX, rect.Height() * 1000 / unitsY), 100);
	m_baseScale = m_scale;

	return !!CWnd::Create(AfxRegisterWndClass(0, ::LoadCursorW(nullptr, IDC_ARROW)), L"",
		WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP, rect, pParent, id);
}

void COptionsCanvas::SetContentZoom(const double zoom)
{
	m_scale = std::max((int)std::lround(m_baseScale * zoom), 100);
	if (m_hWnd) {
		Invalidate();
	}
}

CPoint COptionsCanvas::ToUnits(const CPoint& point) const
{
	return CPoint(point.x * 10000 / m_scale, point.y * 10000 / m_scale);
}

int COptionsCanvas::HitTest(const CPoint& point) const
{
	const CPoint pt = ToUnits(point);
	// the last item is on top
	for (auto it = m_items.crbegin(); it != m_items.crend(); ++it) {
		if (it->rect.PtInRect(pt)) {
			return it->id;
		}
	}
	return 0;
}

void COptionsCanvas::AddItem(const int id, const CRect& rect)
{
	m_items.push_back({ id, rect });
}

void COptionsCanvas::AddText(const CRect& rect, const CStringW& text, const int size, const COLORREF color, const UINT format, const bool bBold)
{
	m_texts.push_back({ rect, text, size, color, format | DT_NOPREFIX, bBold });
}

void COptionsCanvas::AddButton(CSvgDraw& svg, const int id, const CRect& rect, const CStringW& text, const bool bAccent)
{
	COLORREF color = GetHotItem() == id ? OptionsColor::CardHot() : OptionsColor::Card();
	if (bAccent) {
		color = GetHotItem() == id ? BlendColor(OptionsColor::Accent(), RGB(255, 255, 255), 20) : OptionsColor::Accent();
	}
	svg.Rect(rect.left, rect.top, rect.right, rect.bottom, 50, color);
	AddItem(id, rect);
	AddText(rect, text, 120, bAccent ? ContrastTextColor(color) : OptionsColor::Text(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, bAccent);
}

static void CreateCanvasFont(CFont& font, CWnd* pWnd, const int height, const bool bBold)
{
	LOGFONTW lf = {};
	CFont* pFont = pWnd->GetParent() ? pWnd->GetParent()->GetFont() : nullptr;
	if (!pFont || !pFont->GetLogFont(&lf)) {
		wcscpy_s(lf.lfFaceName, L"Segoe UI");
	}
	COptionsLayout::UseTextFont(lf);
	lf.lfHeight  = -height;
	lf.lfWidth   = 0;
	lf.lfWeight  = bBold ? FW_BOLD : FW_NORMAL;
	lf.lfQuality = CLEARTYPE_QUALITY;
	font.CreateFontIndirectW(&lf);
}

int COptionsCanvas::GetTextWidth(const CStringW& text, const int size, const bool bBold)
{
	CFont font;
	CreateCanvasFont(font, this, MulDiv(size, m_scale, 10000), bBold);
	CClientDC dc(this);
	CFont* pOldFont = dc.SelectObject(&font);
	const int width = dc.GetTextExtent(text).cx;
	dc.SelectObject(pOldFont);

	return MulDiv(width, 10000, m_scale);
}

void COptionsCanvas::OnPaint()
{
	CPaintDC paintDC(this);
	CRect rc;
	GetClientRect(&rc);
	if (rc.IsRectEmpty()) {
		return;
	}

	CDC dc;
	CBitmap bitmap;
	dc.CreateCompatibleDC(&paintDC);
	bitmap.CreateCompatibleBitmap(&paintDC, rc.Width(), rc.Height());
	CBitmap* pOldBitmap = dc.SelectObject(&bitmap);
	dc.FillSolidRect(&rc, OptionsColor::Back());

	m_items.clear();
	m_texts.clear();
	m_width  = rc.Width() * 10000 / m_scale;
	m_height = rc.Height() * 10000 / m_scale;
	CSvgDraw svg(rc.Width(), rc.Height(), m_width, m_height);
	Build(svg);

	if (m_bKeyboard && GetFocus() == this) {
		for (const auto& item : m_items) {
			if (item.id == m_focus) {
				svg.Frame(item.rect.left - 20, item.rect.top - 20, item.rect.right + 20, item.rect.bottom + 20, 60, OptionsColor::Text(), 12);
			}
		}
	}
	DrawSvg(&dc, 0, 0, svg.Get());

	auto Pixels = [&](const int value) { return MulDiv(value, m_scale, 10000); };

	dc.SetBkMode(TRANSPARENT);
	for (const auto& text : m_texts) {
		CFont font;
		CRect rcText(Pixels(text.rect.left), Pixels(text.rect.top), Pixels(text.rect.right), Pixels(text.rect.bottom));
		// a text that is a little too long gets smaller, a longer one ends with "..."
		int size = Pixels(text.size);
		if ((text.format & DT_SINGLELINE) && (text.format & DT_END_ELLIPSIS)) {
			const int width = Pixels(GetTextWidth(text.text, text.size, text.bBold));
			if (width > rcText.Width()) {
				size = std::max(size * rcText.Width() / std::max(width, 1), size * 78 / 100);
			}
		}
		CreateCanvasFont(font, this, size, text.bBold);
		CFont* pOldFont = dc.SelectObject(&font);
		dc.SetTextColor(text.color);
		dc.DrawTextW(text.text, rcText, text.format);
		dc.SelectObject(pOldFont);
	}

	paintDC.BitBlt(0, 0, rc.Width(), rc.Height(), &dc, 0, 0, SRCCOPY);
	dc.SelectObject(pOldBitmap);
}

void COptionsCanvas::OnSize(UINT nType, int cx, int cy)
{
	__super::OnSize(nType, cx, cy);
	if (m_bZoom && m_unitsX > 0 && m_unitsY > 0) {
		m_scale = std::max(std::min(cx * 1000 / m_unitsX, cy * 1000 / m_unitsY), 100);
	}
	Invalidate();
}

void COptionsCanvas::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_pressed && IsSlider(m_pressed)) {
		OnItem(m_pressed, ToUnits(point));
		Invalidate();
		return;
	}

	const int hot = HitTest(point);
	if (hot != m_hot) {
		if (!m_hot) {
			TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hWnd, 0 };
			::TrackMouseEvent(&tme);
		}
		m_hot = hot;
		Invalidate();
	}
}

void COptionsCanvas::OnMouseLeave()
{
	if (m_hot) {
		m_hot = 0;
		Invalidate();
	}
}

void COptionsCanvas::OnLButtonDown(UINT nFlags, CPoint point)
{
	m_bKeyboard = false;
	SetFocus();

	m_pressed = HitTest(point);
	if (m_pressed) {
		m_focus = m_pressed;
		SetCapture();
		if (IsSlider(m_pressed)) {
			OnItem(m_pressed, ToUnits(point));
		}
		Invalidate();
	}
}

void COptionsCanvas::OnLButtonUp(UINT nFlags, CPoint point)
{
	const int pressed = m_pressed;
	m_pressed = 0;
	if (GetCapture() == this) {
		ReleaseCapture();
	}
	if (pressed && IsSlider(pressed)) {
		OnSliderEnd(pressed);
	} else if (pressed && HitTest(point) == pressed) {
		OnItem(pressed, ToUnits(point));
		if (m_hWnd) {
			Invalidate();
		}
	}
}

void COptionsCanvas::OnCaptureChanged(CWnd* pWnd)
{
	m_pressed = 0;
}

BOOL COptionsCanvas::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	CPoint point;
	::GetCursorPos(&point);
	ScreenToClient(&point);
	::SetCursor(::LoadCursorW(nullptr, HitTest(point) ? IDC_HAND : IDC_ARROW));
	return TRUE;
}

void COptionsCanvas::OnSetFocus(CWnd* pOldWnd)
{
	__super::OnSetFocus(pOldWnd);
	if (GetKeyState(VK_TAB) & 0x8000) {
		m_bKeyboard = true;
	}
	if (!m_focus && m_items.size()) {
		m_focus = m_items.front().id;
	}
	Invalidate();
}

void COptionsCanvas::OnKillFocus(CWnd* pNewWnd)
{
	__super::OnKillFocus(pNewWnd);
	Invalidate();
}

UINT COptionsCanvas::OnGetDlgCode()
{
	return DLGC_WANTARROWS;
}

void COptionsCanvas::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
	auto it = std::find_if(m_items.cbegin(), m_items.cend(), [&](const item_t& item) { return item.id == m_focus; });
	if (it == m_items.cend()) {
		return;
	}

	m_bKeyboard = true;
	const bool bForward = nChar == VK_RIGHT || nChar == VK_DOWN;
	if (nChar == VK_SPACE) {
		if (!IsSlider(m_focus)) {
			OnItem(m_focus, it->rect.CenterPoint());
		}
	} else if (IsSlider(m_focus) && (nChar == VK_LEFT || nChar == VK_RIGHT)) {
		OnItemKey(m_focus, bForward ? 1 : -1);
	} else if (bForward) {
		m_focus = ++it != m_items.cend() ? it->id : m_items.front().id;
	} else if (nChar == VK_LEFT || nChar == VK_UP) {
		m_focus = it != m_items.cbegin() ? (--it)->id : m_items.back().id;
	}
	if (m_hWnd) {
		Invalidate();
	}
}

// COptionsSegments

void COptionsSegments::Init(const std::vector<CStringW>& segments, const int selected, std::function<void(int)> onSelect)
{
	m_segments = segments;
	m_selected = selected;
	m_onSelect = onSelect;
	if (m_hWnd) {
		Invalidate();
	}
}

void COptionsSegments::SetSelected(const int selected)
{
	if (m_selected != selected) {
		m_selected = selected;
		Invalidate();
	}
}

void COptionsSegments::Build(CSvgDraw& svg)
{
	const int count = (int)m_segments.size();
	svg.Rect(0, 0, m_width, m_height, 60, OptionsColor::Card());
	for (int i = 0; i < count; i++) {
		const CRect rect(m_width * i / count, 0, m_width * (i + 1) / count, m_height);
		const bool bSelected = i == m_selected;
		if (bSelected || GetHotItem() == i + 1) {
			svg.Rect(rect.left, rect.top, rect.right, rect.bottom, 60, bSelected ? OptionsColor::Accent() : OptionsColor::CardHot());
		}
		AddItem(i + 1, rect);
		AddText(rect, m_segments[i], 130, bSelected ? OptionsColor::AccentText() : OptionsColor::Text(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, bSelected);
	}
}

void COptionsSegments::OnItem(const int id, const CPoint& point)
{
	if (id - 1 != m_selected) {
		m_selected = id - 1;
		if (m_onSelect) {
			m_onSelect(m_selected);
		}
	}
}

void COptionsSegments::OnItemKey(const int id, const int direction)
{
}
