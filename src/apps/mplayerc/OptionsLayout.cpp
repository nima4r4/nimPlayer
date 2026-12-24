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
#include "resource.h"
#include "PPageBase.h"
#include "OptionsLayout.h"
#include "OptionsCanvas.h"
#include "controls/DarkTheme.h"

// COptionsLayout

static bool IsClass(const HWND hWnd, LPCWSTR name)
{
	wchar_t cls[64] = {};
	::GetClassNameW(hWnd, cls, std::size(cls));
	return _wcsicmp(cls, name) == 0;
}

static bool IsComboBox(const HWND hWnd)
{
	return IsClass(hWnd, WC_COMBOBOXW);
}

static bool IsOwnerDrawnListBox(const HWND hWnd)
{
	// the class of MFC is a list box too
	return IsClass(hWnd, WC_LISTBOXW) && (::GetWindowLongW(hWnd, GWL_STYLE) & LBS_OWNERDRAWFIXED);
}

static bool IsText(const HWND hWnd)
{
	const LONG type = ::GetWindowLongW(hWnd, GWL_STYLE) & SS_TYPEMASK;
	return IsClass(hWnd, WC_STATICW) && ::GetWindowTextLengthW(hWnd) > 0
		&& (type == SS_LEFT || type == SS_CENTER || type == SS_RIGHT || type == SS_LEFTNOWORDWRAP);
}

static int GetLineHeight(const HWND hWnd)
{
	CWnd* pWnd = CWnd::FromHandle(hWnd);
	CClientDC dc(pWnd);
	CFont* pOldFont = dc.SelectObject(pWnd->GetFont());
	TEXTMETRICW tm = {};
	dc.GetTextMetricsW(&tm);
	dc.SelectObject(pOldFont);
	return tm.tmHeight;
}

void COptionsLayout::UseTextFont(LOGFONTW& lf)
{
	if (_wcsicmp(lf.lfFaceName, L"MS Shell Dlg") == 0 || _wcsicmp(lf.lfFaceName, L"MS Shell Dlg 2") == 0
			|| _wcsicmp(lf.lfFaceName, L"Microsoft Sans Serif") == 0 || _wcsicmp(lf.lfFaceName, L"MS Sans Serif") == 0) {
		wcscpy_s(lf.lfFaceName, L"Segoe UI");
	}
	lf.lfWidth   = 0;
	lf.lfQuality = CLEARTYPE_QUALITY;
}

COptionsLayout::kind_t COptionsLayout::GetKind(const HWND hWnd, const CRect& rect, const int smallWidth)
{
	const LONG style = ::GetWindowLongW(hWnd, GWL_STYLE);
	const int id = ::GetDlgCtrlID(hWnd);

	if (id == IDC_OPTIONS_CANVAS) {
		return KIND_CANVAS;
	}
	if (id == IDC_OPTIONS_MOUSEPICTURE || id == IDC_LOGOPREVIEW) {
		return KIND_ELASTIC;
	}
	if (IsClass(hWnd, WC_BUTTONW)) {
		switch (style & BS_TYPEMASK) {
			case BS_GROUPBOX:
				return KIND_FRAME;
			case BS_CHECKBOX:
			case BS_AUTOCHECKBOX:
			case BS_3STATE:
			case BS_AUTO3STATE:
			case BS_RADIOBUTTON:
			case BS_AUTORADIOBUTTON:
				return (style & BS_PUSHLIKE) ? KIND_FIXED : KIND_WIDE;
		}
		return KIND_FIXED;
	}
	if (IsClass(hWnd, WC_TABCONTROLW)) {
		return KIND_FRAME;
	}
	if (IsClass(hWnd, WC_LISTVIEWW) || IsClass(hWnd, WC_TREEVIEWW) || IsClass(hWnd, WC_LISTBOXW)) {
		return KIND_ELASTIC;
	}
	if (IsClass(hWnd, UPDOWN_CLASSW)) {
		return KIND_SPIN;
	}
	if (IsClass(hWnd, WC_EDITW)) {
		if (style & ES_MULTILINE) {
			return KIND_ELASTIC;
		}
		return rect.Width() < smallWidth ? KIND_FIXED : KIND_WIDE;
	}
	if (IsClass(hWnd, WC_STATICW)) {
		const LONG type = style & SS_TYPEMASK;
		return type == SS_ICON || type == SS_BITMAP ? KIND_FIXED : KIND_WIDE;
	}
	return KIND_WIDE;
}

void COptionsLayout::Take(CPPageBase* pPage, const int width)
{
	m_items.clear();
	m_logfonts.clear();
	m_size = CSize(0, 0);
	m_zoom = 0.0;

	CRect rcSmall(0, 0, 60, 8);
	pPage->MapDialogRect(&rcSmall);

	for (HWND hWnd = ::GetWindow(pPage->m_hWnd, GW_CHILD); hWnd; hWnd = ::GetWindow(hWnd, GW_HWNDNEXT)) {
		if (::GetDlgCtrlID(hWnd) == IDC_OPTIONS_DOT || ::GetDlgCtrlID(hWnd) == IDC_PLACEHOLDER) {
			continue;
		}
		item_t item;
		item.hWnd = hWnd;
		::GetWindowRect(hWnd, &item.rect);
		pPage->ScreenToClient(&item.rect);
		if (item.rect.left < width && item.rect.right > width) {
			item.rect.right = width; // was enlarged for its text
		}
		item.kind = GetKind(hWnd, item.rect, rcSmall.Width());
		if (item.kind == KIND_FIXED && IsClass(hWnd, WC_STATICW)) {
			item.kind = KIND_PICTURE;
		}
		if (IsOwnerDrawnListBox(hWnd)) {
			item.row = (int)::SendMessageW(hWnd, LB_GETITEMHEIGHT, 0, 0);
		} else if (IsComboBox(hWnd)) {
			CRect rcList;
			if (::SendMessageW(hWnd, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&rcList)) {
				item.drop = rcList.Height();
			}
		}

		LOGFONTW lf = {};
		auto hFont = (HFONT)::SendMessageW(hWnd, WM_GETFONT, 0, 0);
		if (!hFont) {
			hFont = (HFONT)pPage->SendMessageW(WM_GETFONT);
		}
		if (hFont && ::GetObjectW(hFont, sizeof(lf), &lf)) {
			UseTextFont(lf);
			const auto it = std::find_if(m_logfonts.cbegin(), m_logfonts.cend(), [&](const LOGFONTW& font) { return memcmp(&font, &lf, sizeof(lf)) == 0; });
			item.font = (int)(it - m_logfonts.cbegin());
			if (it == m_logfonts.cend()) {
				m_logfonts.emplace_back(lf);
			}
		}
		m_items.emplace_back(item);
	}

	for (auto& item : m_items) {
		if (item.kind != KIND_SPIN) {
			continue;
		}
		const HWND hBuddy = (HWND)::SendMessageW(item.hWnd, UDM_GETBUDDY, 0, 0);
		for (size_t i = 0; i < m_items.size() && item.buddy < 0; i++) {
			const auto& other = m_items[i];
			if (hBuddy ? other.hWnd == hBuddy
					: (other.kind == KIND_FIXED || other.kind == KIND_WIDE) && abs(other.rect.right - item.rect.left) <= item.rect.Width() + 2
						&& abs(other.rect.CenterPoint().y - item.rect.CenterPoint().y) <= item.rect.Height() / 2) {
				item.buddy = (int)i;
			}
		}
		if (item.buddy < 0) {
			item.kind = KIND_FIXED;
		}
	}

	FindCuts();
}

void COptionsLayout::FindCuts()
{
	m_cuts.clear();

	std::vector<const item_t*> lists;
	for (const auto& item : m_items) {
		if (item.kind == KIND_ELASTIC) {
			lists.emplace_back(&item);
		}
	}
	std::stable_sort(lists.begin(), lists.end(), [](const item_t* a, const item_t* b) { return a->rect.Height() > b->rect.Height(); });

	for (const auto* pList : lists) {
		const CRect& rc = pList->rect;
		if (std::any_of(m_cuts.cbegin(), m_cuts.cend(), [&](const cut_t& cut) { return cut.y > rc.top && cut.y < rc.bottom; })) {
			continue; // gets higher already
		}
		// The best position does not go through the controls beside the list.
		int y = rc.bottom - 1;
		for (int pos = rc.bottom - 1; pos > rc.top; pos--) {
			const bool bFree = std::none_of(m_items.cbegin(), m_items.cend(), [&](const item_t& item) {
				return item.kind != KIND_ELASTIC && item.kind != KIND_FRAME && pos > item.rect.top && pos < item.rect.bottom;
			});
			if (bFree) {
				y = pos;
				break;
			}
		}
		// A label stays together with the control below it.
		for (const auto& item : m_items) {
			if (item.kind != KIND_WIDE || item.rect.bottom > y || item.rect.top <= rc.top || (item.rect.left < rc.right && item.rect.right > rc.left)) {
				continue;
			}
			const bool bLast = std::none_of(m_items.cbegin(), m_items.cend(), [&](const item_t& other) {
				return other.kind != KIND_ELASTIC && other.kind != KIND_FRAME && other.rect.top >= item.rect.bottom && other.rect.bottom <= y;
			});
			const bool bFree = std::none_of(m_items.cbegin(), m_items.cend(), [&](const item_t& other) {
				return other.kind != KIND_ELASTIC && other.kind != KIND_FRAME && item.rect.top > other.rect.top && item.rect.top < other.rect.bottom;
			});
			if (IsClass(item.hWnd, WC_STATICW) && bLast && bFree) {
				y = item.rect.top;
				break;
			}
		}
		m_cuts.push_back({ y, std::max((int)rc.Height(), 1) });
	}
}

// The canvas enlarges its drawing. The other controls belong to a position of the drawing.
void COptionsLayout::ApplyCanvas(CPPageBase* pPage, const item_t& canvas, const CSize& size)
{
	::SetWindowPos(canvas.hWnd, nullptr, 0, 0, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);

	auto pCanvas = dynamic_cast<COptionsCanvas*>(CWnd::FromHandlePermanent(canvas.hWnd));
	const double zoom = pCanvas ? pCanvas->GetContentZoom() : 1.0;

	LOGFONTW lf;
	CFont* pFont = pPage->GetFont();
	CFont font;
	if (pFont && pFont->GetLogFont(&lf)) {
		UseTextFont(lf);
		lf.lfHeight = (LONG)(lf.lfHeight * zoom);
		font.CreateFontIndirectW(&lf);
	}
	for (const auto& item : m_items) {
		if (item.kind != KIND_CANVAS) {
			if (font.GetSafeHandle()) {
				::SendMessageW(item.hWnd, WM_SETFONT, (WPARAM)font.GetSafeHandle(), FALSE);
			}
			::SetWindowPos(item.hWnd, nullptr, (int)(item.rect.left * zoom), (int)(item.rect.top * zoom),
				(int)(item.rect.Width() * zoom), (int)(item.rect.Height() * zoom), SWP_NOZORDER | SWP_NOACTIVATE);
		}
	}
	// the previous font is not used any more
	if (font.GetSafeHandle()) {
		m_font.DeleteObject();
		m_font.Attach(font.Detach());
	}
}

void COptionsLayout::SetFonts(const double zoom)
{
	std::vector<std::unique_ptr<CFont>> fonts;
	for (LOGFONTW lf : m_logfonts) {
		lf.lfHeight = std::lround(lf.lfHeight * zoom);
		fonts.emplace_back(std::make_unique<CFont>());
		fonts.back()->CreateFontIndirectW(&lf);
	}
	for (const auto& item : m_items) {
		if (!::IsWindow(item.hWnd)) {
			continue;
		}
		if (item.font >= 0 && fonts[item.font]->GetSafeHandle()) {
			::SendMessageW(item.hWnd, WM_SETFONT, (WPARAM)fonts[item.font]->GetSafeHandle(), FALSE);
		}
		if (item.row > 0) {
			::SendMessageW(item.hWnd, LB_SETITEMHEIGHT, 0, std::clamp(std::lround(item.row * zoom), 1L, 255L));
		}
		if (IsClass(item.hWnd, WC_LISTVIEWW) && (::GetWindowLongW(item.hWnd, GWL_STYLE) & LVS_TYPEMASK) == LVS_REPORT) {
			const HWND hHeader = ListView_GetHeader(item.hWnd);
			const int count = hHeader ? Header_GetItemCount(hHeader) : 0;
			for (int col = 0; col < count; col++) {
				const int width = ListView_GetColumnWidth(item.hWnd, col);
				if (width > 0) {
					ListView_SetColumnWidth(item.hWnd, col, std::lround(width * zoom / m_fontZoom));
				}
			}
		}
	}
	// the previous fonts are not used any more
	m_fonts.swap(fonts);
	m_fontZoom = zoom;
}

// Gives a text the free space on its right side if it is longer than its control.
// If that is not enough, the text gets a little smaller.
void COptionsLayout::FitTexts()
{
	std::vector<std::unique_ptr<CFont>> smallFonts;
	for (const auto& item : m_items) {
		if (item.kind != KIND_WIDE || !IsClass(item.hWnd, WC_STATICW)) {
			continue;
		}
		const LONG type = ::GetWindowLongW(item.hWnd, GWL_STYLE) & SS_TYPEMASK;
		if ((type != SS_LEFT && type != SS_LEFTNOWORDWRAP) || !(::GetWindowLongW(item.hWnd, GWL_STYLE) & WS_VISIBLE)) {
			continue;
		}
		CStringW text;
		CWnd* pWnd = CWnd::FromHandle(item.hWnd);
		if (item.font >= 0 && item.font < (int)m_fonts.size() && m_fonts[item.font]->GetSafeHandle()) {
			pWnd->SetFont(m_fonts[item.font].get(), FALSE); // was maybe smaller
		}
		pWnd->GetWindowTextW(text);
		if (text.IsEmpty()) {
			continue;
		}
		auto GetRect = [&](const HWND hWnd) {
			CRect rc;
			::GetWindowRect(hWnd, &rc);
			::MapWindowPoints(nullptr, ::GetParent(item.hWnd), (LPPOINT)&rc, 2);
			return rc;
		};
		const CRect rc = GetRect(item.hWnd);

		CClientDC dc(pWnd);
		CFont* pOldFont = dc.SelectObject(pWnd->GetFont());
		CRect rcText(0, 0, rc.Width(), 0);
		dc.DrawTextW(text, rcText, DT_CALCRECT | DT_WORDBREAK | DT_EXPANDTABS);
		CRect rcLine;
		dc.DrawTextW(text, rcLine, DT_CALCRECT | DT_EXPANDTABS);
		dc.SelectObject(pOldFont);
		if (rcText.Height() <= rc.Height() && rcText.Width() <= rc.Width()) {
			continue;
		}

		CRect rcPage;
		::GetClientRect(::GetParent(item.hWnd), &rcPage);
		int limit = rcPage.right - 4;
		for (const auto& other : m_items) {
			if (other.hWnd == item.hWnd || !(::GetWindowLongW(other.hWnd, GWL_STYLE) & WS_VISIBLE)) {
				continue;
			}
			const CRect rcOther = GetRect(other.hWnd);
			if (rcOther.bottom <= rc.top || rcOther.top >= rc.bottom) {
				continue;
			}
			if (other.kind == KIND_FRAME && rcOther.left <= rc.left) {
				if (rcOther.right > rc.left) {
					limit = std::min(limit, (int)rcOther.right - 4);
				}
			} else if (rcOther.left > rc.left + 4) {
				limit = std::min(limit, (int)rcOther.left - 3);
			}
		}
		const int width = std::min((int)rcLine.Width() + 2, limit - (int)rc.left);
		if (width > rc.Width()) {
			::SetWindowPos(item.hWnd, nullptr, 0, 0, width, rc.Height(), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		}

		const int available = std::max(width, (int)rc.Width());
		LOGFONTW lf;
		if (rcLine.Width() > available && available > 0 && rc.Height() < GetLineHeight(item.hWnd) * 3 / 2 && pWnd->GetFont()->GetLogFont(&lf)) {
			lf.lfHeight = lf.lfHeight * std::max(available * 100 / (rcLine.Width() + 2), 75) / 100;
			auto font = std::make_unique<CFont>();
			if (font->CreateFontIndirectW(&lf)) {
				pWnd->SetFont(font.get(), FALSE);
				smallFonts.emplace_back(std::move(font));
			}
		}
	}
	m_smallFonts.swap(smallFonts);
}

void COptionsLayout::Apply(CPPageBase* pPage, const CSize& templateSize, const CSize& size, const double zoom)
{
	if (m_items.empty() || (m_size == size && m_zoom == zoom) || templateSize.cx <= 0 || templateSize.cy <= 0 || size.cx <= 0 || size.cy <= 0) {
		return;
	}
	m_size = size;

	for (const auto& item : m_items) {
		if (item.kind == KIND_CANVAS) {
			ApplyCanvas(pPage, item, size);
			return;
		}
	}

	if (m_zoom != zoom) {
		m_zoom = zoom;
		SetFonts(FontZoom(zoom));
	}
	const double fontZoom = m_fontZoom;
	const CSize baseSize(std::lround(templateSize.cx * zoom), std::lround(templateSize.cy * zoom));

	// The positions of the template with the current size of the controls. A line of text
	// gets only the height that it needs, so the distance to the next line is larger.
	std::vector<CRect> bases;
	for (const auto& item : m_items) {
		CRect rc(std::lround(item.rect.left * zoom), std::lround(item.rect.top * zoom), std::lround(item.rect.right * zoom), std::lround(item.rect.bottom * zoom));
		int height = rc.Height();
		if (item.kind == KIND_PICTURE) {
			rc.right = rc.left + item.rect.Width();
			height = item.rect.Height();
		} else if (IsComboBox(item.hWnd)) {
			CRect rcCombo;
			::GetWindowRect(item.hWnd, &rcCombo);
			height = rcCombo.Height();
		} else if (item.kind == KIND_FIXED || item.kind == KIND_WIDE || item.kind == KIND_SPIN) {
			height = std::max(std::lround(item.rect.Height() * fontZoom), 1L);
			if (IsText(item.hWnd)) {
				height = std::max(height, GetLineHeight(item.hWnd)); // otherwise the letters are cut at the bottom
			}
		}
		rc.top   += (rc.Height() - height) / 2;
		rc.bottom = rc.top + height;
		bases.emplace_back(rc);
	}

	const double sx = std::max((double)size.cx / baseSize.cx, 1.0);
	const double sy = m_cuts.empty() ? std::clamp((double)size.cy / baseSize.cy, 1.0, 1.35) : 1.0;
	const int extra = std::max((int)(size.cy - baseSize.cy), 0);
	int weight = 0;
	for (const auto& cut : m_cuts) {
		weight += cut.weight;
	}

	// calculates the positions
	std::vector<CRect> rects;
	for (size_t i = 0; i < m_items.size(); i++) {
		const auto& item = m_items[i];
		const CRect& rc = bases[i];
		CRect rect(rc);

		rect.left = (int)(rc.left * sx);
		if (item.kind == KIND_FIXED || item.kind == KIND_PICTURE || item.kind == KIND_SPIN) {
			// a control at the left edge stays there, a control at the right edge too
			const double space = rc.Width() * (sx - 1.0);
			const int rest = baseSize.cx - rc.Width();
			rect.left += (int)(space * std::clamp(rest > 0 ? (double)rc.left / rest : 0.0, 0.0, 1.0));
			rect.right = rect.left + rc.Width();
		} else {
			rect.right = (int)(rc.right * sx);
		}

		if (m_cuts.empty()) {
			if (item.kind == KIND_FRAME) {
				rect.top    = (int)(rc.top * sy);
				rect.bottom = (int)(rc.bottom * sy);
			} else {
				rect.top    = (int)((rc.top + rc.bottom) * sy / 2) - rc.Height() / 2;
				rect.bottom = rect.top + rc.Height();
			}
		} else {
			int move = 0;
			int grow = 0;
			for (const auto& cut : m_cuts) {
				const int height = extra * cut.weight / weight;
				if (cut.y <= item.rect.top) {
					move += height;
				} else if (cut.y < item.rect.bottom && (item.kind == KIND_ELASTIC || item.kind == KIND_FRAME)) {
					grow += height;
				}
			}
			rect.top    += move;
			rect.bottom += move + grow;
		}
		rects.emplace_back(rect);
	}
	for (size_t i = 0; i < m_items.size(); i++) {
		const auto& item = m_items[i];
		if (item.kind == KIND_SPIN) {
			const CRect& rcOld = bases[item.buddy];
			const CRect& rcNew = rects[item.buddy];
			rects[i] = bases[i];
			rects[i].OffsetRect(rcNew.right - rcOld.right, rcNew.top - rcOld.top);
		}
	}

	// moves the controls
	for (size_t i = 0; i < m_items.size(); i++) {
		const HWND hWnd = m_items[i].hWnd;
		CRect rc(rects[i]);
		if (!::IsWindow(hWnd)) {
			continue;
		}

		if (IsComboBox(hWnd)) {
			// the height contains the list
			rc.bottom = rc.top + std::max((int)(m_items[i].drop * zoom), (int)rc.Height());
		}
		const bool bListView = IsClass(hWnd, WC_LISTVIEWW) && (::GetWindowLongW(hWnd, GWL_STYLE) & LVS_TYPEMASK) == LVS_REPORT;
		CRect rcOldClient;
		::GetClientRect(hWnd, &rcOldClient);

		::SetWindowPos(hWnd, nullptr, rc.left, rc.top, rc.Width(), rc.Height(), SWP_NOZORDER | SWP_NOACTIVATE);

		if (bListView) {
			CRect rcClient;
			::GetClientRect(hWnd, &rcClient);
			const HWND hHeader = ListView_GetHeader(hWnd);
			const int count = hHeader ? Header_GetItemCount(hHeader) : 0;
			int total = 0;
			for (int col = 0; col < count; col++) {
				total += ListView_GetColumnWidth(hWnd, col);
			}
			const int width = rcClient.Width();
			if (total > 0 && ((width > rcOldClient.Width() && total < width) || (width < rcOldClient.Width() && total <= rcOldClient.Width() + 2))) {
				for (int col = 0; col < count; col++) {
					const int colWidth = ListView_GetColumnWidth(hWnd, col);
					if (colWidth > 0) {
						ListView_SetColumnWidth(hWnd, col, colWidth * width / total);
					}
				}
			}
		}
	}

	FitTexts();
	DarkTheme::FitCheckBoxes(pPage->GetSafeHwnd());

	pPage->RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
