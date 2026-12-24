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

// COptionsLayout

COptionsLayout::kind_t COptionsLayout::GetKind(const HWND hWnd, const CRect& rect, const int smallWidth)
{
	const LONG style = ::GetWindowLongW(hWnd, GWL_STYLE);
	const int id = ::GetDlgCtrlID(hWnd);
	wchar_t cls[64] = {};
	::GetClassNameW(hWnd, cls, std::size(cls));
	auto IsClass = [&](LPCWSTR name) { return _wcsicmp(cls, name) == 0; };

	if (id == IDC_OPTIONS_CANVAS) {
		return KIND_CANVAS;
	}
	if (id == IDC_OPTIONS_MOUSEPICTURE || id == IDC_LOGOPREVIEW) {
		return KIND_ELASTIC;
	}
	if (IsClass(WC_BUTTONW)) {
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
	if (IsClass(WC_TABCONTROLW)) {
		return KIND_FRAME;
	}
	if (IsClass(WC_LISTVIEWW) || IsClass(WC_TREEVIEWW) || IsClass(WC_LISTBOXW)) {
		return KIND_ELASTIC;
	}
	if (IsClass(UPDOWN_CLASSW)) {
		return KIND_SPIN;
	}
	if (IsClass(WC_EDITW)) {
		if (style & ES_MULTILINE) {
			return KIND_ELASTIC;
		}
		return rect.Width() < smallWidth ? KIND_FIXED : KIND_WIDE;
	}
	if (IsClass(WC_STATICW)) {
		const LONG type = style & SS_TYPEMASK;
		return type == SS_ICON || type == SS_BITMAP ? KIND_FIXED : KIND_WIDE;
	}
	return KIND_WIDE;
}

void COptionsLayout::Take(CPPageBase* pPage, const int width)
{
	m_items.clear();
	m_size = CSize(0, 0);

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
			wchar_t cls[64] = {};
			::GetClassNameW(item.hWnd, cls, std::size(cls));
			const bool bLast = std::none_of(m_items.cbegin(), m_items.cend(), [&](const item_t& other) {
				return other.kind != KIND_ELASTIC && other.kind != KIND_FRAME && other.rect.top >= item.rect.bottom && other.rect.bottom <= y;
			});
			const bool bFree = std::none_of(m_items.cbegin(), m_items.cend(), [&](const item_t& other) {
				return other.kind != KIND_ELASTIC && other.kind != KIND_FRAME && item.rect.top > other.rect.top && item.rect.top < other.rect.bottom;
			});
			if (_wcsicmp(cls, WC_STATICW) == 0 && bLast && bFree) {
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
	const int w = std::max((int)canvas.rect.Width(), 1);
	const int h = std::max((int)canvas.rect.Height(), 1);
	const double zoom = std::max(std::min((double)size.cx / w, (double)size.cy / h), 0.1);

	::SetWindowPos(canvas.hWnd, nullptr, 0, 0, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);

	LOGFONTW lf;
	CFont* pFont = pPage->GetFont();
	CFont font;
	if (pFont && pFont->GetLogFont(&lf)) {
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

void COptionsLayout::Apply(CPPageBase* pPage, const CSize& baseSize, const CSize& size)
{
	if (m_items.empty() || m_size == size || baseSize.cx <= 0 || baseSize.cy <= 0 || size.cx <= 0 || size.cy <= 0) {
		return;
	}
	m_size = size;

	for (const auto& item : m_items) {
		if (item.kind == KIND_CANVAS) {
			ApplyCanvas(pPage, item, size);
			return;
		}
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
	for (const auto& item : m_items) {
		const CRect& rc = item.rect;
		CRect rect(rc);

		rect.left = (int)(rc.left * sx);
		if (item.kind == KIND_FIXED || item.kind == KIND_SPIN) {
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
				if (cut.y <= rc.top) {
					move += height;
				} else if (cut.y < rc.bottom && (item.kind == KIND_ELASTIC || item.kind == KIND_FRAME)) {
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
			const CRect& rcOld = m_items[item.buddy].rect;
			const CRect& rcNew = rects[item.buddy];
			rects[i] = item.rect;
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

		wchar_t cls[64] = {};
		::GetClassNameW(hWnd, cls, std::size(cls));
		if (_wcsicmp(cls, WC_COMBOBOXW) == 0) {
			// the height contains the list
			CRect rcList;
			if (::SendMessageW(hWnd, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&rcList)) {
				rc.bottom = rc.top + std::max(rcList.Height(), rc.Height());
			}
		}
		const bool bListView = _wcsicmp(cls, WC_LISTVIEWW) == 0 && (::GetWindowLongW(hWnd, GWL_STYLE) & LVS_TYPEMASK) == LVS_REPORT;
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

	pPage->RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}
