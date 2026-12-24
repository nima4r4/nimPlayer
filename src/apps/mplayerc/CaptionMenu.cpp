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
#include <uxtheme.h>
#include "MainFrm.h"
#include "Misc.h"
#include "DSUtil/SysVersion.h"
#include "CaptionMenu.h"

// CCaptionMenu

CCaptionMenu* CCaptionMenu::s_pOpen = nullptr;

BEGIN_MESSAGE_MAP(CCaptionMenu, CLayerWindow)
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_LBUTTONDOWN()
END_MESSAGE_MAP()

CMenu* CCaptionMenu::GetMainMenu() const
{
	CMenu* pMenu = m_pMainFrame->GetMenu();
	return pMenu && ::IsMenu(pMenu->m_hMenu) ? pMenu : nullptr;
}

// The part of the title bar between the icon and the buttons.
bool CCaptionMenu::GetCaptionRect(CRect& rect) const
{
	TITLEBARINFOEX info = { sizeof(info) };
	m_pMainFrame->SendMessageW(WM_GETTITLEBARINFOEX, 0, (LPARAM)&info);
	rect = info.rcTitleBar;
	if (rect.IsRectEmpty()) {
		return false;
	}

	const CRect rcMinimize(info.rgrect[2]);
	const CRect rcClose(info.rgrect[5]);
	if (!rcMinimize.IsRectEmpty()) {
		rect.right = std::min(rect.right, rcMinimize.left);
	} else if (!rcClose.IsRectEmpty()) {
		rect.right = std::min(rect.right, rcClose.left);
	} else {
		rect.right -= GetSystemMetrics(SM_CXSIZE) * 3;
	}
	rect.left += GetSystemMetrics(SM_CXSMICON) + Scale(6);

	return rect.Width() > 0;
}

void CCaptionMenu::HideCaption(const bool bHide)
{
	if (m_bCaptionHidden != bHide) {
		m_bCaptionHidden = bHide;
		::SetWindowThemeNonClientAttributes(m_pMainFrame->m_hWnd, WTNCA_NODRAWCAPTION, bHide ? WTNCA_NODRAWCAPTION : 0);
	}
}

void CCaptionMenu::Update()
{
	if (!m_hWnd) {
		return;
	}

	const auto& s = AfxGetAppSettings();
	CMenu* pMenu = m_pMainFrame->IsMenuInCaption() ? GetMainMenu() : nullptr;
	HideCaption(pMenu != nullptr);

	CRect rect;
	if (!pMenu || !m_pMainFrame->IsWindowVisible() || m_pMainFrame->IsIconic() || !GetCaptionRect(rect)) {
		if (IsWindowVisible()) {
			ShowWindow(SW_HIDE);
		}
		return;
	}

	CString title;
	m_pMainFrame->GetWindowTextW(title);
	const bool bDark = s.bUseDarkTheme && s.bDarkTitle && SysVersion::IsWin10v1809orLater();

	CString state;
	state.Format(L"%d,%d,%d,%d,%d,%d,%06x,%s", rect.Width(), rect.Height(), m_hot, m_open, m_bActive, bDark, s.clrAccent, title.GetString());
	const int count = pMenu->GetMenuItemCount();
	std::vector<CString> names;
	for (int i = 0; i < count; i++) {
		CString name;
		pMenu->GetMenuStringW(i, name, MF_BYPOSITION);
		name.Remove(L'&');
		names.emplace_back(name);
		state += L"|" + name;
	}

	if (state != m_state) {
		CFont font;
		CreateTextFont(font, std::min(Scale(12), rect.Height() * 2 / 3), FW_NORMAL);
		CDC dc;
		dc.CreateCompatibleDC(nullptr);
		CFont* pOldFont = dc.SelectObject(&font);

		const COLORREF back = bDark ? RGB(30, 30, 30) : RGB(255, 255, 255);
		const COLORREF ink  = bDark ? RGB(235, 235, 240) : RGB(20, 20, 20);
		const COLORREF text = m_bActive ? ink : BlendColor(ink, back, 45);

		CSvgDraw svg(rect.Width(), rect.Height(), rect.Width() * 10, rect.Height() * 10);
		std::vector<text_t> texts;
		m_items.clear();
		const int top    = std::max((rect.Height() - Scale(24)) / 2, 0);
		const int bottom = rect.Height() - top;
		int x = 0;
		for (int i = 0; i < count; i++) {
			const CRect rc(x, top, x + dc.GetTextExtent(names[i]).cx + Scale(14), bottom);
			if (rc.right > rect.Width()) {
				break;
			}
			// a part that is nearly transparent still gets the mouse messages
			const bool bMarked = i == m_open || (i == m_hot && m_open < 0);
			svg.Rect(rc.left * 10, rc.top * 10, rc.right * 10, rc.bottom * 10, Scale(4) * 10, bMarked ? s.clrAccent : back, bMarked ? (i == m_open ? 100 : 40) : 2);
			texts.push_back({ rc, names[i], i == m_open ? ContrastTextColor(s.clrAccent) : text });
			m_items.push_back({ names[i], rc, pMenu->GetMenuItemID(i) == ID_VIEW_OPTIONS ? (UINT)ID_VIEW_OPTIONS : 0u });
			x = rc.right;
		}
		dc.SelectObject(pOldFont);

		const CRect rcTitle(x + Scale(14), 0, rect.Width() - Scale(10), rect.Height());
		if (rcTitle.Width() > Scale(24)) {
			texts.push_back({ rcTitle, title, BlendColor(text, back, 35), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS });
		}

		if (!SetImage(rect, svg, texts, font)) {
			return;
		}
		m_state = state;
		m_rect  = rect;
	} else if (rect != m_rect) {
		SetWindowPos(nullptr, rect.left, rect.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
		m_rect = rect;
	}

	if (!IsWindowVisible()) {
		ShowWindow(SW_SHOWNA);
	}
}

int CCaptionMenu::GetMinWidth() const
{
	if (m_items.empty() || !m_pMainFrame->IsMenuInCaption()) {
		return 0;
	}
	return m_items.back().rect.right + GetSystemMetrics(SM_CXSMICON) + GetSystemMetrics(SM_CXSIZE) * 4 + Scale(60);
}

int CCaptionMenu::HitTest(CPoint point) const
{
	point -= m_rect.TopLeft();
	for (size_t i = 0; i < m_items.size(); i++) {
		if (m_items[i].rect.PtInRect(point)) {
			return (int)i;
		}
	}
	return -1;
}

// While a menu is open all messages of the mouse go to the menu.
LRESULT CALLBACK CCaptionMenu::MenuFilterProc(int code, WPARAM wParam, LPARAM lParam)
{
	if (code == MSGF_MENU && s_pOpen) {
		const MSG* pMsg = reinterpret_cast<const MSG*>(lParam);
		if (pMsg->message == WM_MOUSEMOVE || pMsg->message == WM_LBUTTONDOWN) {
			CPoint point;
			::GetCursorPos(&point);
			const int index = s_pOpen->HitTest(point);
			if (pMsg->message == WM_MOUSEMOVE && index >= 0 && index != s_pOpen->m_open && !s_pOpen->m_items[index].command) {
				s_pOpen->m_next = index;
				::EndMenu();
				return 1;
			}
			if (pMsg->message == WM_LBUTTONDOWN && index >= 0 && s_pOpen->m_items[index].command) {
				s_pOpen->m_command = s_pOpen->m_items[index].command;
				::EndMenu();
				return 1;
			}
			if (pMsg->message == WM_LBUTTONDOWN && index >= 0 && index == s_pOpen->m_open) {
				::EndMenu();
				return 1;
			}
		}
	}
	return ::CallNextHookEx(nullptr, code, wParam, lParam);
}

void CCaptionMenu::OpenMenu(const int index)
{
	if (s_pOpen) {
		return;
	}

	m_pMainFrame->SetForegroundWindow();
	s_pOpen = this;
	HHOOK hHook = ::SetWindowsHookExW(WH_MSGFILTER, MenuFilterProc, nullptr, ::GetCurrentThreadId());

	m_open    = index;
	m_command = 0;
	while (m_open >= 0 && m_open < (int)m_items.size()) {
		m_next = -1;
		Update();
		CMenu* pMenu = GetMainMenu();
		if (pMenu) {
			// fills the submenus "Navigate" and "Favorites"
			m_pMainFrame->SendMessageW(WM_INITMENU, (WPARAM)pMenu->m_hMenu);
		}
		CMenu* pSubMenu = pMenu ? pMenu->GetSubMenu(m_open) : nullptr;
		if (!pSubMenu) {
			break;
		}
		const CRect rc = m_items[m_open].rect + m_rect.TopLeft();
		pSubMenu->TrackPopupMenu(TPM_LEFTALIGN | TPM_TOPALIGN | TPM_LEFTBUTTON, rc.left, rc.bottom, m_pMainFrame);
		m_open = m_next;
	}

	if (hHook) {
		::UnhookWindowsHookEx(hHook);
	}
	s_pOpen = nullptr;
	m_open  = -1;
	m_hot   = -1;
	Update();

	if (m_command) {
		m_pMainFrame->PostMessageW(WM_COMMAND, m_command);
	}
}

void CCaptionMenu::OnMouseMove(UINT nFlags, CPoint point)
{
	ClientToScreen(&point);
	const int hot = HitTest(point);
	if (hot != m_hot) {
		m_hot = hot;
		TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hWnd, 0 };
		::TrackMouseEvent(&tme);
		Update();
	}
}

void CCaptionMenu::OnMouseLeave()
{
	if (m_hot >= 0) {
		m_hot = -1;
		Update();
	}
}

void CCaptionMenu::OnLButtonDown(UINT nFlags, CPoint point)
{
	ClientToScreen(&point);
	const int index = HitTest(point);
	if (index >= 0 && m_items[index].command) {
		m_pMainFrame->PostMessageW(WM_COMMAND, m_items[index].command);
	} else if (index >= 0) {
		OpenMenu(index);
	}
}
