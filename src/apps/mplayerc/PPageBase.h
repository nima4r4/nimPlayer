/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2021 see Authors.txt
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

#include <ExtLib/ui/ResizableLib/ResizableDialog.h>
#include "OptionsTracker.h"
#include "OptionsLayout.h"


// CPPageBase dialog

class CPPageBase : public CCmdUIPropertyPage
{
	DECLARE_DYNAMIC(CPPageBase)

protected:
	CToolTipCtrl m_wndToolTip;
	void CreateToolTip();

	// dark theme: apply the dark visual style to child controls once, on first activation
	bool m_bDarkThemeApplied = false;

public:
	CPPageBase(UINT nIDTemplate, UINT nIDCaption = 0);
	virtual ~CPPageBase();

	COptionsTracker m_tracker;
	COptionsLayout m_layout;
	void UpdateLayout();
	double GetFontZoom() const { return m_layout.GetFontZoom(); }
	UINT GetTemplateID() const { return (UINT)(UINT_PTR)m_pPSP->pszTemplate; }

	// Controls that are no settings, for example filters of a list, are not tracked.
	virtual bool IsTracked(const UINT id) { return true; }
	// Settings that are not visible as the value of a control. They are shown beside the control with the returned id.
	virtual std::vector<int> GetExtraValues() { return {}; }
	virtual void SetExtraValue(const size_t index, const int value) {}
	virtual UINT GetExtraControl(const size_t index) { return 0; }
	// A main control can change other values of the page. These changes are not counted.
	virtual UINT GetMainControl() { return 0; }
	virtual bool IsDependent(const UINT id, const int extra) { return false; }

	enum reset_t {
		RESET_NONE,     // not available
		RESET_CONTROLS, // set the default values of the controls
		RESET_OWN,      // the function ResetPage() does it
	};
	virtual reset_t GetResetType() { return RESET_CONTROLS; }
	virtual void ResetPage() {}
	// Text for the part below the mouse, only for controls with several parts
	virtual CStringW GetHelp(CWnd* pChild) { return {}; }

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	virtual BOOL OnInitDialog();
	virtual BOOL OnSetActive();
	virtual BOOL OnApply();
	virtual BOOL OnNotify(WPARAM wParam, LPARAM lParam, LRESULT* pResult);

	int ScaleY(int y);

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnDestroy();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnWindowPosChanging(WINDOWPOS* lpwndpos);
	afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
};
