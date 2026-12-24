/*
 * (C) 2012-2025 see Authors.txt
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
#include "PlayerFlyBar.h"

namespace
{
	COLORREF BarColor() { return ThemeRGB(10, 10, 14); }
}

// CFlyBar

IMPLEMENT_DYNAMIC(CFlyBar, CWnd)

BEGIN_MESSAGE_MAP(CFlyBar, CWnd)
	ON_WM_MOUSEACTIVATE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_MOUSEWHEEL()
	ON_WM_SETCURSOR()
	ON_WM_CAPTURECHANGED()
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
END_MESSAGE_MAP()

CFlyBar::CFlyBar(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
{
}

HRESULT CFlyBar::Create(CWnd* pWnd)
{
	const LPCWSTR className = AfxRegisterWndClass(0, ::LoadCursorW(nullptr, IDC_ARROW));
	if (!CreateEx(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, className, L"FlyBar", WS_POPUP, CRect(0, 0, 0, 0), pWnd, 0)) {
		DLog(L"Failed to create Flybar Window");
		return E_FAIL;
	}
	ModifyStyleEx(WS_EX_LAYOUTRTL, WS_EX_NOINHERITLAYOUT);

	m_tooltip.Create(this, TTS_ALWAYSTIP);
	for (int i = 0; i < PART_COUNT; i++) {
		m_tooltip.AddTool(this, L"", CRect(0, 0, 0, 0), i + 1);
	}
	m_tooltip.Activate(TRUE);
	m_opacity = 0;
	m_state.Empty();

	return S_OK;
}

BOOL CFlyBar::PreCreateWindow(CREATESTRUCT& cs)
{
	if (!__super::PreCreateWindow(cs)) {
		return FALSE;
	}
	cs.style &= ~WS_BORDER;

	return TRUE;
}

BOOL CFlyBar::PreTranslateMessage(MSG* pMsg)
{
	if (m_tooltip.m_hWnd) {
		m_tooltip.RelayEvent(pMsg);
	}

	return __super::PreTranslateMessage(pMsg);
}

int CFlyBar::Scale(const int value) const
{
	return m_pMainFrame->ScaleY(value);
}

bool CFlyBar::IsFullWidth() const
{
	return m_pMainFrame->m_bFullScreen;
}

void CFlyBar::SetPosition(const CRect& rcView)
{
	const auto& s = AfxGetAppSettings();
	const int height = Scale(36);
	const int margin = Scale(10);

	CRect rc(rcView);
	if (!IsFullWidth()) {
		rc.right -= margin;
		rc.top   += margin;
		rc.left   = std::max(rcView.left, rc.right - Scale(3 + 6 * 2) - height * PART_COUNT);
	}
	rc.bottom = rc.top + height;

	if (m_opacity != s.iFullscreenBarOpacity) {
		m_opacity = s.iFullscreenBarOpacity;
		SetLayeredWindowAttributes(0, (BYTE)(m_opacity * 255 / 100), LWA_ALPHA);
	}

	CRect rcOld;
	GetWindowRect(&rcOld);
	if (rcOld != rc) {
		MoveWindow(rc);
	}
	Refresh();
}

void CFlyBar::Refresh()
{
	if (m_hWnd && GetState() != m_state) {
		CalcButtonsRect();
		UpdateToolTips();
		Invalidate(FALSE);
	}
}

int CFlyBar::GetRightSpace() const
{
	if (!m_hWnd || !IsWindowVisible() || IsFullWidth()) {
		return 0;
	}
	CRect rc;
	GetWindowRect(&rc);
	return rc.Width() + Scale(20);
}

int CFlyBar::GetTopSpace() const
{
	if (!m_hWnd || !IsWindowVisible() || !IsFullWidth()) {
		return 0;
	}
	CRect rc;
	GetWindowRect(&rc);
	return rc.Height();
}

CString CFlyBar::GetTitle() const
{
	return IsFullWidth() && m_pMainFrame->GetLoadState() == MLS_LOADED ? CString(m_pMainFrame->GetFileNameOrTitleOrPath()) : CString();
}

CString CFlyBar::GetState() const
{
	const auto& s = AfxGetAppSettings();
	CRect rc;
	GetClientRect(&rc);

	CString state;
	state.Format(L"%d,%d,%d,%d,%d,%d,%d,%06x,%06x,%d,%s", rc.Width(), rc.Height(), m_hot, m_pressed, s.fFlybarOnTop, m_pMainFrame->m_bFullScreen,
		m_pMainFrame->IsZoomed(), s.clrAccent, BarColor(), IsPartEnabled(PART_INFO), GetTitle().GetString());
	return state;
}

void CFlyBar::CalcButtonsRect()
{
	CRect rc;
	GetClientRect(&rc);

	int x = rc.right - Scale(6);
	for (int i = PART_COUNT - 1; i >= 0; i--) {
		m_rects[i].SetRect(x - rc.Height(), rc.top, x, rc.bottom);
		x -= rc.Height();
	}
}

void CFlyBar::UpdateToolTips()
{
	const UINT tips[PART_COUNT] = {
		(UINT)(AfxGetAppSettings().fFlybarOnTop ? IDS_TOOLTIP_UNLOCK : IDS_TOOLTIP_LOCK),
		IDS_AG_OPTIONS,
		IDS_AG_PROPERTIES,
		(UINT)(m_pMainFrame->m_bFullScreen ? IDS_TOOLTIP_WINDOW : IDS_TOOLTIP_FULLSCREEN),
		IDS_TOOLTIP_MINIMIZE,
		(UINT)(m_pMainFrame->IsZoomed() ? IDS_TOOLTIP_RESTORE : IDS_TOOLTIP_MAXIMIZE),
		IDS_AG_EXIT
	};
	for (int i = 0; i < PART_COUNT; i++) {
		m_tooltip.SetToolRect(this, i + 1, m_rects[i]);
		m_tooltip.UpdateTipText(ResStr(tips[i]), this, i + 1);
	}
}

bool CFlyBar::IsPartEnabled(const part_t part) const
{
	return part != PART_INFO || m_pMainFrame->GetLoadState() == MLS_LOADED;
}

CFlyBar::part_t CFlyBar::HitTest(const CPoint& point) const
{
	for (int i = 0; i < PART_COUNT; i++) {
		if (m_rects[i].PtInRect(point)) {
			return (part_t)i;
		}
	}
	return PART_NONE;
}

void CFlyBar::Execute(const part_t part)
{
	switch (part) {
	case PART_LOCK: {
		auto& s = AfxGetAppSettings();
		s.fFlybarOnTop = !s.fFlybarOnTop;
		break;
	}
	case PART_OPTIONS:
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_VIEW_OPTIONS);
		break;
	case PART_INFO:
		if (IsPartEnabled(part)) {
			m_pMainFrame->PostMessageW(WM_COMMAND, ID_FILE_PROPERTIES);
		}
		break;
	case PART_FULLSCREEN:
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_VIEW_FULLSCREEN);
		break;
	case PART_MINIMIZE:
		m_pMainFrame->m_bTrayIcon ? m_pMainFrame->SendMessageW(WM_SYSCOMMAND, SC_MINIMIZE, -1) : m_pMainFrame->ShowWindow(SW_SHOWMINIMIZED);
		m_pMainFrame->RepaintVideo();
		break;
	case PART_RESTORE:
		if (m_pMainFrame->m_bFullScreen) {
			m_pMainFrame->ToggleFullscreen(true, true);
		}
		m_pMainFrame->ShowWindow(m_pMainFrame->IsZoomed() ? SW_SHOWNORMAL : SW_SHOWMAXIMIZED);
		m_pMainFrame->RepaintVideo();
		break;
	case PART_EXIT:
		ShowWindow(SW_HIDE);
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_FILE_EXIT);
		break;
	}
}

int CFlyBar::OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message)
{
	// the keyboard focus stays in the main window
	return MA_NOACTIVATE;
}

void CFlyBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (!m_pMainFrame->IsWindowEnabled()) {
		return; // a dialog is open
	}

	m_pMainFrame->SetFocus();
	m_pressed = HitTest(point);
	if (m_pressed != PART_NONE) {
		SetCapture();
	}
	Refresh();
}

void CFlyBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	const part_t pressed = m_pressed;
	if (pressed == PART_NONE) {
		return;
	}
	m_pressed = PART_NONE;
	ReleaseCapture();

	if (pressed == HitTest(point)) {
		Execute(pressed);
	}
	Refresh();
}

void CFlyBar::OnMouseMove(UINT nFlags, CPoint point)
{
	if (!m_bTrackingMouseLeave) {
		TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hWnd };
		m_bTrackingMouseLeave = !!TrackMouseEvent(&tme);
	}

	m_hot = HitTest(point);
	Refresh();
}

void CFlyBar::OnMouseLeave()
{
	m_bTrackingMouseLeave = false;
	m_hot = PART_NONE;
	Refresh();
}

BOOL CFlyBar::OnMouseWheel(UINT nFlags, short zDelta, CPoint point)
{
	m_pMainFrame->PostMessageW(WM_MOUSEWHEEL, MAKEWPARAM(nFlags, zDelta), MAKELPARAM(point.x, point.y));
	return TRUE;
}

BOOL CFlyBar::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	CPoint point;
	GetCursorPos(&point);
	ScreenToClient(&point);
	const part_t part = HitTest(point);
	::SetCursor(::LoadCursorW(nullptr, part != PART_NONE && IsPartEnabled(part) ? IDC_HAND : IDC_ARROW));
	return TRUE;
}

void CFlyBar::OnCaptureChanged(CWnd* pWnd)
{
	if (pWnd != this) {
		m_pressed = PART_NONE;
	}
	__super::OnCaptureChanged(pWnd);
}

void CFlyBar::OnPaint()
{
	CPaintDC paintDC(this);

	CRect rc;
	GetClientRect(&rc);
	if (rc.IsRectEmpty()) {
		return;
	}
	m_state = GetState();

	const auto& s = AfxGetAppSettings();
	const COLORREF back = BarColor();
	const COLORREF text = RGB(245, 240, 255);

	CDC dc;
	dc.CreateCompatibleDC(&paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&paintDC, rc.Width(), rc.Height());
	CBitmap* pOldBitmap = dc.SelectObject(&bitmap);
	dc.FillSolidRect(rc, back);
	if (!IsFullWidth()) {
		dc.FillSolidRect(rc.left, rc.top, Scale(3), rc.Height(), s.clrAccent);
	}

	const tile_icon_t icons[PART_COUNT] = {
		s.fFlybarOnTop ? TILE_ICON_LOCKED : TILE_ICON_UNLOCKED,
		TILE_ICON_OPTIONS,
		TILE_ICON_INFO,
		m_pMainFrame->m_bFullScreen ? TILE_ICON_WINDOWED : TILE_ICON_FULLSCREEN,
		TILE_ICON_MINIMIZE,
		m_pMainFrame->IsZoomed() ? TILE_ICON_RESTORE : TILE_ICON_MAXIMIZE,
		TILE_ICON_CLOSE
	};
	const int size = Scale(20);
	for (int i = 0; i < PART_COUNT; i++) {
		COLORREF color = BlendColor(text, back, 25);
		if (!IsPartEnabled((part_t)i)) {
			color = BlendColor(text, back, 70);
		} else if (i == m_hot) {
			color = s.clrAccent;
			CRect rcHot(m_rects[i]);
			rcHot.DeflateRect(Scale(3), Scale(3));
			dc.FillSolidRect(rcHot, BlendColor(back, s.clrAccent, i == m_pressed ? 32 : 18));
		}
		const CPoint pt(m_rects[i].left + (m_rects[i].Width() - size) / 2, m_rects[i].top + (m_rects[i].Height() - size) / 2);
		DrawTileIcon(dc, CRect(pt, CSize(size, size)), icons[i], color);
	}

	const CString title = GetTitle();
	if (!title.IsEmpty()) {
		const int fontHeight = Scale(16);
		if (m_fontHeight != fontHeight) {
			m_fontHeight = fontHeight;
			LOGFONTW lf = {};
			lf.lfHeight  = -fontHeight;
			lf.lfWeight  = FW_SEMIBOLD;
			lf.lfItalic  = TRUE;
			lf.lfCharSet = DEFAULT_CHARSET;
			lf.lfQuality = ANTIALIASED_QUALITY;
			wcscpy_s(lf.lfFaceName, L"Segoe UI");
			m_font.DeleteObject();
			m_font.CreateFontIndirectW(&lf);
		}
		CFont* pOldFont = dc.SelectObject(&m_font);
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(text);
		CRect rcText(rc.left + Scale(14), rc.top, m_rects[0].left - Scale(10), rc.bottom);
		dc.DrawTextW(title, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
		dc.SelectObject(pOldFont);
	}

	paintDC.BitBlt(0, 0, rc.Width(), rc.Height(), &dc, 0, 0, SRCCOPY);
	dc.SelectObject(pOldBitmap);
}
