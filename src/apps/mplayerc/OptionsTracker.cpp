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
#include <map>
#include <set>
#include "MainFrm.h"
#include "PPageBase.h"
#include "SvgHelper.h"
#include "OptionsCanvas.h"
#include "OptionsTracker.h"

// COptionsDot

BEGIN_MESSAGE_MAP(COptionsDot, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_LBUTTONUP()
END_MESSAGE_MAP()

bool COptionsDot::Create(CWnd* pParent, const CRect& rect, std::function<void()> onClick)
{
	m_onClick = onClick;
	return !!CWnd::Create(AfxRegisterWndClass(0, ::LoadCursorW(nullptr, IDC_HAND)), L"OptionsDot",
		WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, rect, pParent, IDC_OPTIONS_DOT);
}

void COptionsDot::OnPaint()
{
	CPaintDC dc(this);
	CRect rc;
	GetClientRect(&rc);
	dc.FillSolidRect(&rc, OptionsColor::Back());

	CSvgDraw svg(rc.Width(), rc.Height(), rc.Width() * 10, rc.Height() * 10);
	svg.Circle(rc.Width() * 5, rc.Height() * 5, std::min(rc.Width(), rc.Height()) * 5 - 5, OptionsColor::AccentInk());
	DrawSvg(&dc, 0, 0, svg.Get());
}

void COptionsDot::OnLButtonUp(UINT nFlags, CPoint point)
{
	// The dot is destroyed by the function.
	const auto onClick = m_onClick;
	onClick();
}

// COptionsTracker

std::vector<COptionsTracker::state_t> COptionsTracker::Read(CPPageBase* pPage)
{
	std::vector<state_t> states;

	for (CWnd* pChild = pPage->GetWindow(GW_CHILD); pChild; pChild = pChild->GetWindow(GW_HWNDNEXT)) {
		state_t state;
		state.hWnd = pChild->m_hWnd;
		state.id   = pChild->GetDlgCtrlID();
		if (!pPage->IsTracked(state.id)) {
			continue;
		}

		wchar_t cls[32] = {};
		::GetClassNameW(state.hWnd, cls, std::size(cls));
		const DWORD style = pChild->GetStyle();

		if (_wcsicmp(cls, WC_BUTTONW) == 0) {
			const DWORD type = style & BS_TYPEMASK;
			if (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX || type == BS_3STATE || type == BS_AUTO3STATE) {
				state.kind = KIND_CHECK;
			} else if (type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON) {
				state.kind = KIND_RADIO;
			} else {
				continue;
			}
			state.value = (int)pChild->SendMessageW(BM_GETCHECK);
		} else if (_wcsicmp(cls, WC_COMBOBOXW) == 0) {
			if ((style & 3) == CBS_DROPDOWNLIST) {
				state.kind  = KIND_COMBO;
				state.value = (int)pChild->SendMessageW(CB_GETCURSEL);
			} else {
				state.kind = KIND_COMBOTEXT;
				CString str;
				pChild->GetWindowTextW(str);
				state.text = str;
			}
		} else if (_wcsicmp(cls, WC_EDITW) == 0) {
			if (style & ES_READONLY) {
				continue;
			}
			state.kind = KIND_EDIT;
			CString str;
			pChild->GetWindowTextW(str);
			state.text = str;
		} else if (_wcsicmp(cls, TRACKBAR_CLASSW) == 0) {
			state.kind  = KIND_SLIDER;
			state.value = (int)pChild->SendMessageW(TBM_GETPOS);
		} else if (auto pList = dynamic_cast<CCheckListBox*>(CWnd::FromHandlePermanent(state.hWnd))) {
			state.kind = KIND_CHECKLIST;
			for (int i = 0; i < pList->GetCount(); i++) {
				state.list.emplace_back(pList->GetCheck(i));
			}
		} else if (_wcsicmp(cls, WC_LISTVIEWW) == 0 && (ListView_GetExtendedListViewStyle(state.hWnd) & LVS_EX_CHECKBOXES)) {
			state.kind = KIND_LISTVIEW;
			const int count = ListView_GetItemCount(state.hWnd);
			for (int i = 0; i < count; i++) {
				state.list.emplace_back(ListView_GetCheckState(state.hWnd, i) ? 1 : 0);
			}
		} else {
			continue;
		}
		states.emplace_back(std::move(state));
	}

	const auto values = pPage->GetExtraValues();
	for (size_t i = 0; i < values.size(); i++) {
		state_t state;
		state.kind  = KIND_EXTRA;
		state.id    = pPage->GetExtraControl(i);
		state.hWnd  = state.id ? ::GetDlgItem(pPage->m_hWnd, state.id) : nullptr;
		state.value = values[i];
		state.extra = (int)i;
		states.emplace_back(std::move(state));
	}

	return states;
}

void COptionsTracker::Take(CPPageBase* pPage)
{
	Reset();
	if (pPage->m_hWnd) {
		m_states = Read(pPage);
	}
}

void COptionsTracker::Reset()
{
	m_states.clear();
	m_dots.clear();
}

std::vector<const COptionsTracker::state_t*> COptionsTracker::GetChanges(CPPageBase* pPage)
{
	std::vector<const state_t*> changes;
	if (m_states.empty() || !pPage->m_hWnd) {
		return changes;
	}

	const auto states = Read(pPage);
	for (const auto& old : m_states) {
		const auto it = std::find_if(states.cbegin(), states.cend(), [&](const state_t& state) {
			return state.kind == old.kind && state.hWnd == old.hWnd && state.extra == old.extra;
		});
		if (it != states.cend() && !it->SameValue(old)) {
			changes.emplace_back(&old);
		}
	}

	return changes;
}

int COptionsTracker::Update(CPPageBase* pPage, const bool bShowDots)
{
	int count = 0;
	std::set<HWND> marked;

	for (const auto* pState : GetChanges(pPage)) {
		// The button that is not selected any more belongs to the one that is selected now.
		if (pPage->IsDependent(pState->id, pState->extra) || (pState->kind == KIND_RADIO && pState->value == BST_CHECKED)) {
			continue;
		}
		count++;
		if (pState->hWnd && ::IsWindowVisible(pState->hWnd)) {
			marked.emplace(pState->hWnd);
		}
	}

	if (!bShowDots) {
		return count;
	}

	for (auto it = m_dots.begin(); it != m_dots.end();) {
		if (marked.count(it->first)) {
			++it;
		} else {
			it = m_dots.erase(it);
		}
	}
	for (const HWND hWnd : marked) {
		if (m_dots.count(hWnd)) {
			continue;
		}
		CRect rc;
		::GetWindowRect(hWnd, &rc);
		pPage->ScreenToClient(&rc);
		CRect rcSize(0, 0, 0, 8);
		pPage->MapDialogRect(&rcSize);
		const int size = std::lround(rcSize.Height() * 0.6 * pPage->GetFontZoom());
		const int left = std::max<int>(rc.left - size - 1, 0);
		wchar_t cls[32] = {};
		::GetClassNameW(hWnd, cls, std::size(cls));
		const int height = _wcsicmp(cls, WC_COMBOBOXW) == 0 || rc.Height() < size * 4 ? rc.Height() : size;
		const int top = rc.top + (height - size) / 2;

		auto pDot = std::make_unique<COptionsDot>();
		if (pDot->Create(pPage, CRect(left, top, left + size, top + size), [this, pPage, hWnd] { Undo(pPage, hWnd); })) {
			pDot->SetWindowPos(&CWnd::wndTop, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			m_dots[hWnd] = std::move(pDot);
		}
	}

	return count;
}

bool COptionsTracker::IsChanged(CPPageBase* pPage, HWND hWnd)
{
	for (const auto* pState : GetChanges(pPage)) {
		if (pState->hWnd == hWnd) {
			return true;
		}
	}
	return false;
}

void COptionsTracker::Restore(CPPageBase* pPage, const state_t& state, const bool bNotify)
{
	auto Notify = [&](const WORD code) {
		if (bNotify) {
			pPage->SendMessageW(WM_COMMAND, MAKEWPARAM(state.id, code), (LPARAM)state.hWnd);
		}
	};

	switch (state.kind) {
		case KIND_CHECK:
			::SendMessageW(state.hWnd, BM_SETCHECK, state.value, 0);
			Notify(BN_CLICKED);
			break;
		case KIND_RADIO:
			::SendMessageW(state.hWnd, BM_SETCHECK, state.value, 0);
			if (state.value == BST_CHECKED) {
				Notify(BN_CLICKED);
			}
			break;
		case KIND_COMBO:
			::SendMessageW(state.hWnd, CB_SETCURSEL, state.value, 0);
			Notify(CBN_SELCHANGE);
			break;
		case KIND_COMBOTEXT:
			::SetWindowTextW(state.hWnd, state.text);
			Notify(CBN_EDITCHANGE);
			break;
		case KIND_EDIT:
			if (bNotify) { // sends EN_CHANGE
				::SetWindowTextW(state.hWnd, state.text);
			}
			break;
		case KIND_SLIDER:
			::SendMessageW(state.hWnd, TBM_SETPOS, TRUE, state.value);
			if (bNotify) {
				const bool bVertical = (::GetWindowLongW(state.hWnd, GWL_STYLE) & TBS_VERT) != 0;
				pPage->SendMessageW(bVertical ? WM_VSCROLL : WM_HSCROLL, MAKEWPARAM(SB_ENDSCROLL, 0), (LPARAM)state.hWnd);
			}
			break;
		case KIND_CHECKLIST:
			if (auto pList = dynamic_cast<CCheckListBox*>(CWnd::FromHandlePermanent(state.hWnd))) {
				for (int i = 0; i < pList->GetCount() && i < (int)state.list.size(); i++) {
					pList->SetCheck(i, state.list[i]);
				}
				Notify(CLBN_CHKCHANGE);
			}
			break;
		case KIND_LISTVIEW:
			for (int i = 0; i < (int)state.list.size(); i++) {
				ListView_SetCheckState(state.hWnd, i, state.list[i]);
			}
			break;
		case KIND_EXTRA:
			if (bNotify) {
				pPage->SetExtraValue(state.extra, state.value);
			}
			break;
	}
}

void COptionsTracker::Undo(CPPageBase* pPage, HWND hWnd)
{
	std::vector<state_t> states;
	const bool bAll = pPage->GetMainControl() && hWnd == ::GetDlgItem(pPage->m_hWnd, pPage->GetMainControl());

	for (const auto* pState : GetChanges(pPage)) {
		if (pState->hWnd == hWnd || (bAll && pPage->IsDependent(pState->id, pState->extra))) {
			states.emplace_back(*pState);
			if (pState->kind == KIND_RADIO) {
				// restore the whole group
				for (HWND h = ::GetNextDlgGroupItem(pPage->m_hWnd, hWnd, FALSE); h && h != hWnd; h = ::GetNextDlgGroupItem(pPage->m_hWnd, h, FALSE)) {
					const auto it = std::find_if(m_states.cbegin(), m_states.cend(), [&](const state_t& state) { return state.hWnd == h && state.kind == KIND_RADIO; });
					if (it == m_states.cend() || states.size() > 50) {
						break;
					}
					states.emplace_back(*it);
				}
			}
		}
	}

	for (const auto& state : states) {
		Restore(pPage, state, true);
	}
	// The dot that was clicked must not be deleted here, it is still in use. The next update removes it.
}

void COptionsTracker::UndoAll(CPPageBase* pPage)
{
	std::vector<state_t> states;
	for (const auto* pState : GetChanges(pPage)) {
		states.emplace_back(*pState);
	}
	for (const bool bNotify : { true, false }) { // the reaction to a value can change other values
		for (const auto& state : states) {
			Restore(pPage, state, bNotify);
		}
	}
	Update(pPage, !!pPage->IsWindowVisible());
}

void COptionsTracker::SetValues(CPPageBase* pPage, const std::vector<state_t>& states)
{
	const auto current = Read(pPage);
	std::vector<state_t> changes;

	for (const auto& state : states) {
		const auto it = std::find_if(current.cbegin(), current.cend(), [&](const state_t& cur) {
			return cur.kind == state.kind && cur.id == state.id && cur.extra == state.extra;
		});
		if (it != current.cend() && LOWORD(state.id) != 0xFFFF && !it->SameValue(state)) {
			changes.emplace_back(state);
			changes.back().hWnd = it->hWnd;
		}
	}
	for (const bool bNotify : { true, false }) {
		for (const auto& state : changes) {
			Restore(pPage, state, bNotify);
		}
	}
	if (!changes.empty()) {
		pPage->SetModified();
	}
}

//

void SetPageCheck(CPPageBase* pPage, const UINT id, const bool bCheck)
{
	if (CWnd* pWnd = pPage->GetDlgItem(id)) {
		pWnd->SendMessageW(BM_SETCHECK, bCheck ? BST_CHECKED : BST_UNCHECKED);
		pPage->SendMessageW(WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), (LPARAM)pWnd->m_hWnd);
		pPage->SetModified();
	}
}

void SetPageCombo(CPPageBase* pPage, const UINT id, const int index)
{
	if (CWnd* pWnd = pPage->GetDlgItem(id)) {
		pWnd->SendMessageW(CB_SETCURSEL, index);
		pPage->SendMessageW(WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), (LPARAM)pWnd->m_hWnd);
		pPage->SetModified();
	}
}

void SetPageSlider(CPPageBase* pPage, const UINT id, const int pos, const bool bEnd)
{
	if (CWnd* pWnd = pPage->GetDlgItem(id)) {
		pWnd->SendMessageW(TBM_SETPOS, TRUE, pos);
		pPage->SendMessageW(WM_HSCROLL, MAKEWPARAM(bEnd ? SB_ENDSCROLL : SB_THUMBTRACK, 0), (LPARAM)pWnd->m_hWnd);
		pPage->SetModified();
	}
}
