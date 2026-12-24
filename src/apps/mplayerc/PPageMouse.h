/*
 * (C) 2020-2026 see Authors.txt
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

#include "PPageBase.h"
#include "OptionsCanvas.h"


// CPPageMouse dialog

class CPPageMouse : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageMouse)

	CComboBox m_cmbLeftButtonClick;
	CComboBox m_cmbLeftButtonDblClick;
	CComboBox m_cmbRightButtonClick;
	CComboBox m_cmbMouseLongPressLeftSpeedRate;
	CComboBox m_cmbMouseLongPressLeftSpeedDelay;

	CButton m_chkMouseLeftClickOpenRecent;
	CButton m_chkMouseEasyMove;
	CButton m_chkMouseLongPressLeftSpeed;

	// picture of the mouse with the functions of the buttons
	class CPicture : public COptionsCanvas
	{
		CPPageMouse* m_pPage;
		int m_wheelSet = 0; // the set that is shown

	public:
		CPicture(CPPageMouse* pPage) : m_pPage(pPage) {}

	protected:
		void Build(CSvgDraw& svg) override;
		void OnItem(const int id, const CPoint& point) override;
	} m_picture{ this };

	COptionsSegments m_mode; // picture or table
	void SetMode(const bool bPicture);

	CPlayerListCtrl m_list;
	enum {
		ROW_BTN_M,
		ROW_BTN_X1,
		ROW_BTN_X2,
		ROW_WHL_U,
		ROW_WHL_D,
		ROW_WHL_U2,
		ROW_WHL_D2,
		ROW_WHL_U3,
		ROW_WHL_D3,
		ROW_WHL_U4,
		ROW_WHL_D4,
		ROW_WHL_L,
		ROW_WHL_R,
		ROW_GST_L,
		ROW_GST_R,
		ROW_COUNT
	};
	enum {
		COL_ACTION = 0,
		COL_CMD,
		COL_CTRL,
		COL_SHIFT,
		COL_RBTN,
		COL_COUNT
	};

	struct MOUSE_COMMANDS {
		std::vector<WORD> ids;
		std::list<CString> str_list;
		bool bEllipsisEnd = false;

		void Add(const WORD id)
		{
			if (id == 0) {
				ids.emplace_back(id);
				str_list.emplace_back(L"");
			} else {
				auto& wmcmds = AfxGetAppSettings().wmcmds;
				for (const auto& wc : wmcmds) {
					if (id == wc.cmd) {
						ids.emplace_back(id);
						if (bEllipsisEnd) {
							str_list.emplace(--str_list.end(), ResStr(wc.dwname));
						} else {
							str_list.emplace_back(ResStr(wc.dwname));
						}
						break;
					}
				}
			}
		}

		void AddEllipsisEnd()
		{
			if (!bEllipsisEnd) {
				str_list.emplace_back(L"...");
				bEllipsisEnd = true;
			}
		}
	};

	UINT m_table_values[ROW_COUNT][COL_COUNT] = {};
	UINT m_table_saved[ROW_COUNT][COL_COUNT] = {};

	MOUSE_COMMANDS m_comands_M; // Middle
	MOUSE_COMMANDS m_comands_X; // X1, X2
	MOUSE_COMMANDS m_comands_W; // Wheel Up/Down/Left/Right

	MOUSE_COMMANDS* m_table_comands[ROW_COUNT][COL_COUNT] = {
		{nullptr, &m_comands_M, &m_comands_M, &m_comands_M, &m_comands_M}, // ROW_BTN_M
		{nullptr, &m_comands_X, &m_comands_X, &m_comands_X, &m_comands_X}, // ROW_BTN_X1
		{nullptr, &m_comands_X, &m_comands_X, &m_comands_X, &m_comands_X}, // ROW_BTN_X2
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_U
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_D
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_U2
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_D2
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_U3
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_D3
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_U4
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_D4
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_L
		{nullptr, &m_comands_W, &m_comands_W, &m_comands_W, &m_comands_W}, // ROW_WHL_R
		{nullptr, &m_comands_X, &m_comands_X, &m_comands_X, nullptr},      // ROW_GST_L
		{nullptr, &m_comands_X, &m_comands_X, &m_comands_X, nullptr},      // ROW_GST_R
	};

	LPCWSTR GetCmdString(MOUSE_COMMANDS* mouse_cmds, const WORD id);
	void SyncList();
	void SetCommand(const int row, const int col, size_t index);
	void SelectCommand(const int row, const int col, const CPoint& point);
	void SelectClick(CComboBox& combo, const CPoint& point);
	CStringW GetFunctionName(const int item, bool& bChanged);

public:
	CPPageMouse();
	virtual ~CPPageMouse();

	enum { IDD = IDD_PPAGEMOUSE };

	std::vector<int> GetExtraValues() override;
	void SetExtraValue(const size_t index, const int value) override;
	UINT GetExtraControl(const size_t index) override { return IDC_LIST1; }
	reset_t GetResetType() override { return RESET_OWN; }
	void ResetPage() override { OnBnClickedReset(); }

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual BOOL OnApply();

	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnLeftClickChange();
	afx_msg void OnLongPressLeftSpeedChange();
	afx_msg void OnBeginlabeleditList(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnDolabeleditList(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnEndlabeleditList(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnBnClickedReset();
};
