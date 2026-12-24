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
#include "FolderMenu.h"

constexpr int MAX_VISIBLE_ROWS = 14;

// CFolderMenu

IMPLEMENT_DYNAMIC(CFolderMenu, CWnd)

BEGIN_MESSAGE_MAP(CFolderMenu, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_MOUSEACTIVATE()
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_RBUTTONDOWN()
	ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

CFolderMenu::CFolderMenu(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
{
}

int CFolderMenu::Scale(const int value) const
{
	return m_pMainFrame->ScaleY(value);
}

bool CFolderMenu::Open(const CRect& anchor, const CString& title, const std::vector<CString>& names, const int current, select_t onSelect)
{
	Close();
	if (names.empty()) {
		return false;
	}
	if (!m_hWnd) {
		const LPCWSTR className = AfxRegisterWndClass(CS_DROPSHADOW, ::LoadCursorW(nullptr, IDC_ARROW));
		if (!CreateEx(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, className, L"FolderMenu", WS_POPUP, CRect(0, 0, 0, 0), m_pMainFrame, 0)) {
			DLog(L"Failed to create the folder menu");
			return false;
		}
		ModifyStyleEx(WS_EX_LAYOUTRTL, 0);
	}

	m_title    = title;
	m_names    = names;
	m_onSelect = std::move(onSelect);
	m_current  = current;
	m_hot      = current;
	m_thumbOffset = -1;

	LOGFONTW lf = {};
	lf.lfHeight  = -Scale(14);
	lf.lfWeight  = FW_NORMAL;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = CLEARTYPE_QUALITY;
	wcscpy_s(lf.lfFaceName, L"Segoe UI");
	m_font.DeleteObject();
	m_font.CreateFontIndirectW(&lf);
	lf.lfWeight = FW_SEMIBOLD;
	m_fontCurrent.DeleteObject();
	m_fontCurrent.CreateFontIndirectW(&lf);

	// size
	int textWidth = 0;
	{
		CClientDC dc(this);
		CFont* pOldFont = dc.SelectObject(&m_fontCurrent);
		for (const auto& name : m_names) {
			textWidth = std::max(textWidth, (int)dc.GetTextExtent(name).cx);
		}
		dc.SelectObject(pOldFont);
	}
	MONITORINFO mi = { sizeof(mi) };
	::GetMonitorInfoW(::MonitorFromRect(anchor, MONITOR_DEFAULTTONEAREST), &mi);
	const CRect rcScreen(m_pMainFrame->m_bFullScreen ? mi.rcMonitor : mi.rcWork);

	m_rowHeight = Scale(30);
	const int border = std::max(Scale(1), 1);
	const int titleHeight = Scale(30);
	const int gap = Scale(4);

	// the side of the button with more space
	const int below  = rcScreen.bottom - anchor.bottom - gap;
	const int above  = anchor.top - rcScreen.top - gap;
	const int wanted = titleHeight + border * 2 + m_rowHeight * std::min((int)m_names.size(), MAX_VISIBLE_ROWS);
	const bool bBelow = below >= wanted || below >= above;
	const int space  = (bBelow ? below : above) - titleHeight - border * 2;
	const int rows   = std::clamp(space / m_rowHeight, 1, std::min((int)m_names.size(), MAX_VISIBLE_ROWS));

	m_scrollWidth = rows < (int)m_names.size() ? Scale(14) : 0;
	const int width  = std::min(std::clamp(textWidth + Scale(56) + m_scrollWidth, Scale(240), Scale(520)), rcScreen.Width());
	const int height = titleHeight + rows * m_rowHeight + border * 2;

	CRect rc;
	rc.left   = std::max(std::min(anchor.left, rcScreen.right - width), rcScreen.left);
	rc.top    = bBelow ? anchor.bottom + gap : anchor.top - gap - height;
	rc.right  = rc.left + width;
	rc.bottom = rc.top + height;

	m_rcTitle.SetRect(border, border, width - border, border + titleHeight);
	m_rcList.SetRect(border, m_rcTitle.bottom, width - border, height - border);

	// the marked folder is in the middle
	m_scrollPos = 0;
	SetScrollPos(m_current * m_rowHeight - (m_rcList.Height() - m_rowHeight) / 2);

	// the keys go to the main window
	m_pMainFrame->SetForegroundWindow();
	m_pMainFrame->SetFocus();

	m_bOpen = true;
	::GetCursorPos(&m_lastPoint);
	SetWindowPos(&wndTopMost, rc.left, rc.top, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
	Invalidate(FALSE);
	SetCapture(); // a click anywhere else closes the list

	return true;
}

void CFolderMenu::Close()
{
	if (!m_bOpen) {
		return;
	}
	m_bOpen = false;
	if (GetCapture() == this) {
		ReleaseCapture();
	}
	ShowWindow(SW_HIDE);
}

int CFolderMenu::GetMaxScrollPos() const
{
	return std::max((int)m_names.size() * m_rowHeight - m_rcList.Height(), 0);
}

CRect CFolderMenu::GetThumbRect() const
{
	if (!m_scrollWidth) {
		return CRect(0, 0, 0, 0);
	}
	const int track  = m_rcList.Height();
	const int height = std::max(track * track / std::max((int)m_names.size() * m_rowHeight, 1), Scale(28));
	const int top    = m_rcList.top + MulDiv(track - height, m_scrollPos, std::max(GetMaxScrollPos(), 1));
	return CRect(m_rcList.right - m_scrollWidth, top, m_rcList.right, top + height);
}

void CFolderMenu::SetScrollPos(const int pos)
{
	const int newPos = std::clamp(pos, 0, GetMaxScrollPos());
	if (newPos != m_scrollPos) {
		m_scrollPos = newPos;
		Invalidate(FALSE);
	}
}

void CFolderMenu::SetHot(const int index, const bool bVisible)
{
	if (index != m_hot) {
		m_hot = index;
		Invalidate(FALSE);
	}
	if (bVisible && m_hot >= 0) {
		const int top = m_hot * m_rowHeight;
		SetScrollPos(std::clamp(m_scrollPos, top + m_rowHeight - m_rcList.Height(), top));
	}
}

int CFolderMenu::HitTest(const CPoint& point) const
{
	CRect rc(m_rcList);
	rc.right -= m_scrollWidth;
	if (!rc.PtInRect(point)) {
		return -1;
	}
	const int index = (point.y - rc.top + m_scrollPos) / m_rowHeight;
	return index < (int)m_names.size() ? index : -1;
}

void CFolderMenu::Select(const int index)
{
	if (index < 0 || index >= (int)m_names.size()) {
		return;
	}
	const select_t onSelect = std::move(m_onSelect);
	const bool bOther = index != m_current;
	Close();
	if (bOther && onSelect) {
		onSelect(index);
	}
}

// The next folder that starts with the letter.
void CFolderMenu::Search(const wchar_t ch)
{
	const int count = (int)m_names.size();
	for (int i = 1; i <= count; i++) {
		const int index = (std::max(m_hot, -1) + i) % count;
		if (_wcsnicmp(m_names[index], &ch, 1) == 0) {
			SetHot(index, true);
			return;
		}
	}
}

void CFolderMenu::OnKey(const UINT key)
{
	const int last = (int)m_names.size() - 1;
	const int page = std::max(m_rcList.Height() / m_rowHeight - 1, 1);
	switch (key) {
	case VK_ESCAPE: Close();                                            break;
	case VK_RETURN: Select(m_hot);                                      break;
	case VK_UP:     SetHot(std::max(m_hot - 1, 0), true);               break;
	case VK_DOWN:   SetHot(std::min(m_hot + 1, last), true);            break;
	case VK_PRIOR:  SetHot(std::max(m_hot - page, 0), true);            break;
	case VK_NEXT:   SetHot(std::min(m_hot + page, last), true);         break;
	case VK_HOME:   SetHot(0, true);                                    break;
	case VK_END:    SetHot(last, true);                                 break;
	}
}

bool CFolderMenu::HandleMessage(MSG* pMsg)
{
	if (!m_bOpen) {
		return false;
	}

	switch (pMsg->message) {
	case WM_KEYDOWN:
		::TranslateMessage(pMsg); // creates WM_CHAR
		OnKey((UINT)pMsg->wParam);
		return true;
	case WM_CHAR:
		if (pMsg->wParam > L' ') {
			Search((wchar_t)pMsg->wParam);
		}
		return true;
	case WM_KEYUP:
		return true;
	case WM_SYSKEYDOWN:
		Close();
		return false;
	case WM_MOUSEWHEEL:
		SetScrollPos(m_scrollPos - GET_WHEEL_DELTA_WPARAM(pMsg->wParam) * m_rowHeight * 3 / WHEEL_DELTA);
		{
			CPoint point(pMsg->lParam);
			ScreenToClient(&point);
			const int index = HitTest(point);
			if (index >= 0) {
				SetHot(index, false);
			}
		}
		return true;
	case WM_LBUTTONDOWN:
	case WM_RBUTTONDOWN:
	case WM_MBUTTONDOWN:
		if (pMsg->hwnd != m_hWnd) {
			Close();
			return true;
		}
		break;
	}
	return false;
}

void CFolderMenu::OnMouseMove(UINT nFlags, CPoint point)
{
	if (m_thumbOffset >= 0) {
		const int range = m_rcList.Height() - GetThumbRect().Height();
		if (range > 0) {
			SetScrollPos(MulDiv(point.y - m_thumbOffset - m_rcList.top, GetMaxScrollPos(), range));
		}
		return;
	}

	// this message is also sent if only the window has changed
	CPoint screenPoint(point);
	ClientToScreen(&screenPoint);
	if (screenPoint == m_lastPoint) {
		return;
	}
	m_lastPoint = screenPoint;

	const int index = HitTest(point);
	if (index >= 0) {
		SetHot(index, false);
	}
}

void CFolderMenu::OnLButtonDown(UINT nFlags, CPoint point)
{
	CRect rc;
	GetClientRect(&rc);
	if (!rc.PtInRect(point)) {
		Close();
		return;
	}

	if (m_scrollWidth && m_rcList.PtInRect(point) && point.x >= m_rcList.right - m_scrollWidth) {
		const CRect rcThumb = GetThumbRect();
		if (rcThumb.PtInRect(point)) {
			m_thumbOffset = point.y - rcThumb.top;
			Invalidate(FALSE);
		} else {
			SetScrollPos(m_scrollPos + (point.y < rcThumb.top ? -m_rcList.Height() : m_rcList.Height()));
		}
	}
}

void CFolderMenu::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_thumbOffset >= 0) {
		m_thumbOffset = -1;
		Invalidate(FALSE);
		return;
	}
	Select(HitTest(point));
}

void CFolderMenu::OnRButtonDown(UINT nFlags, CPoint point)
{
	CRect rc;
	GetClientRect(&rc);
	if (!rc.PtInRect(point)) {
		Close();
	}
}

void CFolderMenu::OnCaptureChanged(CWnd* pWnd)
{
	if (pWnd != this) {
		Close();
	}
	__super::OnCaptureChanged(pWnd);
}

void CFolderMenu::OnPaint()
{
	CPaintDC paintDC(this);

	CRect rc;
	GetClientRect(&rc);
	if (rc.IsRectEmpty()) {
		return;
	}

	const auto& s = AfxGetAppSettings();
	const bool bDark = s.bUseDarkTheme;
	const COLORREF back   = bDark ? ThemeRGB(20, 22, 28) : RGB(250, 250, 250);
	const COLORREF text   = bDark ? RGB(240, 238, 248) : RGB(20, 20, 20);
	const COLORREF dim    = BlendColor(text, back, 45);
	const COLORREF accent = s.clrAccent;

	CDC dc;
	dc.CreateCompatibleDC(&paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&paintDC, rc.Width(), rc.Height());
	CBitmap* pOldBitmap = dc.SelectObject(&bitmap);
	CFont* pOldFont = dc.SelectObject(&m_font);
	dc.SetBkMode(TRANSPARENT);

	// the border and the list
	dc.FillSolidRect(rc, BlendColor(back, text, 22));
	dc.FillSolidRect(CRect(m_rcTitle.left, m_rcTitle.top, m_rcTitle.right, m_rcList.bottom), back);

	CRect rcText(m_rcTitle);
	rcText.DeflateRect(Scale(12), 0);
	dc.SetTextColor(dim);
	dc.DrawTextW(m_title, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_PATH_ELLIPSIS);
	dc.FillSolidRect(m_rcTitle.left, m_rcTitle.bottom - 1, m_rcTitle.Width(), 1, BlendColor(back, text, 14));

	const int saved = dc.SaveDC();
	dc.IntersectClipRect(m_rcList);
	const int iconSize = Scale(18);
	const int first = m_scrollPos / m_rowHeight;
	for (int i = first; i < (int)m_names.size(); i++) {
		CRect rcRow(m_rcList);
		rcRow.top    = m_rcList.top + i * m_rowHeight - m_scrollPos;
		rcRow.bottom = rcRow.top + m_rowHeight;
		rcRow.right -= m_scrollWidth;
		if (rcRow.top >= m_rcList.bottom) {
			break;
		}

		COLORREF color = text;
		if (i == m_current) {
			dc.FillSolidRect(rcRow, i == m_hot ? BlendColor(accent, RGB(255, 255, 255), 18) : accent);
			color = ContrastTextColor(accent);
		} else if (i == m_hot) {
			dc.FillSolidRect(rcRow, BlendColor(back, accent, 24));
		}

		const CPoint pt(rcRow.left + Scale(12), rcRow.top + (m_rowHeight - iconSize) / 2);
		DrawTileIcon(dc, CRect(pt, CSize(iconSize, iconSize)), TILE_ICON_FOLDER, i == m_current ? color : i == m_hot ? accent : dim);

		rcText = rcRow;
		rcText.left   = pt.x + iconSize + Scale(8);
		rcText.right -= Scale(10);
		dc.SelectObject(i == m_current ? &m_fontCurrent : &m_font);
		dc.SetTextColor(color);
		dc.DrawTextW(m_names[i], &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	}

	if (m_scrollWidth) {
		CRect rcThumb = GetThumbRect();
		rcThumb.DeflateRect(Scale(4), Scale(2));
		dc.FillSolidRect(rcThumb, m_thumbOffset >= 0 ? accent : dim);
	}
	dc.RestoreDC(saved);

	paintDC.BitBlt(0, 0, rc.Width(), rc.Height(), &dc, 0, 0, SRCCOPY);
	dc.SelectObject(pOldFont);
	dc.SelectObject(pOldBitmap);
}
