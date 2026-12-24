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

#include <functional>

class CPPageBase;

// COptionsDot - marks a changed option, a click restores the previous value

class COptionsDot : public CWnd
{
	std::function<void()> m_onClick;

public:
	bool Create(CWnd* pParent, const CRect& rect, std::function<void()> onClick);

protected:
	DECLARE_MESSAGE_MAP()
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC) { return TRUE; }
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
};

// COptionsTracker - remembers the values of the controls of a page and shows which ones were changed

class COptionsTracker
{
public:
	enum kind_t {
		KIND_CHECK,
		KIND_RADIO,
		KIND_COMBO,
		KIND_COMBOTEXT,
		KIND_EDIT,
		KIND_SLIDER,
		KIND_CHECKLIST,
		KIND_LISTVIEW,
		KIND_EXTRA, // value that has no control, see CPPageBase::GetExtraValues
	};
	struct state_t {
		kind_t   kind  = KIND_CHECK;
		HWND     hWnd  = nullptr;
		UINT     id    = 0;
		int      value = 0;     // index of the value for KIND_EXTRA is in 'extra'
		int      extra = -1;
		CStringW text;
		std::vector<int> list;

		bool SameValue(const state_t& other) const
		{
			return value == other.value && text == other.text && list == other.list;
		}
	};

private:
	std::vector<state_t> m_states;
	std::map<HWND, std::unique_ptr<COptionsDot>> m_dots;

	static void Restore(CPPageBase* pPage, const state_t& state, const bool bNotify);
	std::vector<const state_t*> GetChanges(CPPageBase* pPage);
	void Undo(CPPageBase* pPage, HWND hWnd);

public:
	static std::vector<state_t> Read(CPPageBase* pPage);

	bool IsTaken() const { return !m_states.empty(); }
	void Take(CPPageBase* pPage);
	void Reset(); // forget the values, for example after "Apply"
	int  Update(CPPageBase* pPage, const bool bShowDots); // returns the number of changed options
	bool IsChanged(CPPageBase* pPage, HWND hWnd);
	void ClearDots() { m_dots.clear(); } // they are created again at the new position
	void UndoAll(CPPageBase* pPage);
	// sets the values that were read from another object of the same page
	static void SetValues(CPPageBase* pPage, const std::vector<state_t>& states);
};

// Sets a value like a click of the user.
void SetPageCheck(CPPageBase* pPage, const UINT id, const bool bCheck);
void SetPageCombo(CPPageBase* pPage, const UINT id, const int index);
void SetPageSlider(CPPageBase* pPage, const UINT id, const int pos, const bool bEnd = true);
