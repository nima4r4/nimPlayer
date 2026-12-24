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

#include "stdafx.h"
#include "MainFrm.h"
#include "DSUtil/std_helper.h"
#include "AddCommandDlg.h"
#include "PPageMouse.h"

namespace
{
	enum : int {
		FUNCTION_LEFT  = 100, // the other values are the rows of the table
		FUNCTION_RIGHT = 101,
		ITEM_WHEEL_SET = 301, // and the next ones
	};
}

// CPPageMouse dialog

IMPLEMENT_DYNAMIC(CPPageMouse, CPPageBase)
CPPageMouse::CPPageMouse()
	: CPPageBase(CPPageMouse::IDD, CPPageMouse::IDD)
	, m_list(0)
{
	m_comands_M.Add(0);
	m_comands_M.Add(ID_MOUSE_WHEEL_SWITCH);
	m_comands_M.Add(ID_PLAY_PLAYPAUSE);
	m_comands_M.Add(ID_VIEW_FULLSCREEN);
	m_comands_M.Add(ID_VIEW_FULLSCREEN_2);
	m_comands_M.Add(ID_VIEW_PLAYLIST);
	m_comands_M.Add(ID_BOSS);
	m_comands_M.AddEllipsisEnd();

	m_comands_X.Add(0);
	m_comands_X.Add(ID_NAVIGATE_SKIPFORWARD);
	m_comands_X.Add(ID_NAVIGATE_SKIPBACK);
	m_comands_X.Add(ID_NAVIGATE_SKIPFORWARDFILE);
	m_comands_X.Add(ID_NAVIGATE_SKIPBACKFILE);
	m_comands_X.Add(ID_PLAY_SEEKBACKWARDMED);
	m_comands_X.Add(ID_PLAY_SEEKFORWARDMED);
	m_comands_X.Add(ID_FILE_CLOSEPLAYLIST);
	m_comands_X.Add(ID_MOUSE_WHEEL_SWITCH);
	m_comands_X.AddEllipsisEnd();

	m_comands_W.Add(0);
	m_comands_W.Add(ID_JUMP_FORWARD_20S);
	m_comands_W.Add(ID_JUMP_BACKWARD_20S);
	m_comands_W.Add(ID_JUMP_FORWARD_50S);
	m_comands_W.Add(ID_JUMP_BACKWARD_50S);
	m_comands_W.Add(ID_JUMP_FORWARD_120S);
	m_comands_W.Add(ID_JUMP_BACKWARD_120S);
	m_comands_W.Add(ID_VOLUME_UP);
	m_comands_W.Add(ID_VOLUME_DOWN);
	m_comands_W.Add(ID_PLAY_INCRATE);
	m_comands_W.Add(ID_PLAY_DECRATE);
	m_comands_W.Add(ID_PLAY_SEEKFORWARDMED);
	m_comands_W.Add(ID_PLAY_SEEKBACKWARDMED);
	m_comands_W.Add(ID_NAVIGATE_SKIPFORWARDFILE);
	m_comands_W.Add(ID_NAVIGATE_SKIPBACKFILE);
	m_comands_W.Add(ID_SUB_DELAY_INC);
	m_comands_W.Add(ID_SUB_DELAY_DEC);
	m_comands_W.AddEllipsisEnd();
}

CPPageMouse::~CPPageMouse()
{
}

void CPPageMouse::DoDataExchange(CDataExchange* pDX)
{
	__super::DoDataExchange(pDX);

	DDX_Control(pDX, IDC_COMBO1, m_cmbLeftButtonClick);
	DDX_Control(pDX, IDC_COMBO2, m_cmbLeftButtonDblClick);
	DDX_Control(pDX, IDC_COMBO3, m_cmbRightButtonClick);
	DDX_Control(pDX, IDC_COMBO4, m_cmbMouseLongPressLeftSpeedRate);
	DDX_Control(pDX, IDC_COMBO5, m_cmbMouseLongPressLeftSpeedDelay);
	DDX_Control(pDX, IDC_CHECK1, m_chkMouseLeftClickOpenRecent);
	DDX_Control(pDX, IDC_CHECK2, m_chkMouseEasyMove);
	DDX_Control(pDX, IDC_CHECK3, m_chkMouseLongPressLeftSpeed);
	DDX_Control(pDX, IDC_LIST1, m_list);
}

LPCWSTR CPPageMouse::GetCmdString(MOUSE_COMMANDS* mouse_cmds, const WORD id)
{
	const auto& ids = mouse_cmds->ids;
	const auto& str_list = mouse_cmds->str_list;

	for (size_t i = 0; i < ids.size(); i++) {
		if (id == ids[i]) {
			auto it = str_list.cbegin();
			std::advance(it, i);
			return *it;
		}
	}

	return str_list.front();
}

void CPPageMouse::SyncList()
{
	for (int j = COL_CMD; j < COL_COUNT; j++) {
		for (int i = 0; i < ROW_COUNT; i++) {
			MOUSE_COMMANDS* mouse_cmds = m_table_comands[i][j];
			if (!mouse_cmds) {
				continue;
			}
			WORD id = m_table_values[i][j];
			m_list.SetItemText(i, j, GetCmdString(mouse_cmds, id));
		}

		m_list.SetColumnWidth(j, LVSCW_AUTOSIZE);
	}
}

BOOL CPPageMouse::OnInitDialog()
{
	__super::OnInitDialog();

	SetCursor(m_hWnd, IDC_COMBO1, IDC_HAND);

	CAppSettings& s = AfxGetAppSettings();

	AddStringData(m_cmbLeftButtonClick, L"", 0);
	AddStringData(m_cmbLeftButtonClick, ResStr(IDS_AG_PLAYPAUSE), ID_PLAY_PLAYPAUSE);
	SelectByItemData(m_cmbLeftButtonClick, s.nMouseLeftClick);

	AddStringData(m_cmbLeftButtonDblClick, L"", 0);
	AddStringData(m_cmbLeftButtonDblClick, ResStr(IDS_AG_PLAYPAUSE), ID_PLAY_PLAYPAUSE);
	AddStringData(m_cmbLeftButtonDblClick, ResStr(IDS_AG_FULLSCREEN), ID_VIEW_FULLSCREEN);
	AddStringData(m_cmbLeftButtonDblClick, ResStr(IDS_AG_FULLSCREEN_2), ID_VIEW_FULLSCREEN_2);
	SelectByItemData(m_cmbLeftButtonDblClick, s.nMouseLeftDblClick);

	AddStringData(m_cmbRightButtonClick, ResStr(IDS_AG_MENU_PLAYER_A), 0);
	AddStringData(m_cmbRightButtonClick, ResStr(IDS_AG_MENU_PLAYER_L), ID_MENU_PLAYER_LONG);
	AddStringData(m_cmbRightButtonClick, ResStr(IDS_AG_MENU_PLAYER_S), ID_MENU_PLAYER_SHORT);
	SelectByItemData(m_cmbRightButtonClick, s.nMouseRightClick);

	m_chkMouseLeftClickOpenRecent.SetCheck(s.bMouseLeftClickOpenRecent ? BST_CHECKED : BST_UNCHECKED);
	m_chkMouseEasyMove.SetCheck(s.bMouseEasyMove ? BST_CHECKED : BST_UNCHECKED);
	m_chkMouseLongPressLeftSpeed.SetCheck(s.bMouseLeftLongPressSpeed ? BST_CHECKED : BST_UNCHECKED);

	CStringW str;
	for (int i = 2; i <= 8; i++) {
		str.Format(L"%dx", i);
		AddStringData(m_cmbMouseLongPressLeftSpeedRate, str, i);
	}
	SelectByItemData(m_cmbMouseLongPressLeftSpeedRate, s.nMouseLeftLongPressSpeedRate);
	m_cmbMouseLongPressLeftSpeedRate.EnableWindow(s.bMouseLeftLongPressSpeed ? TRUE : FALSE);

	for (const auto delay : g_LongPressDelays) {
		str.Format(L"%d ms", delay);
		AddStringData(m_cmbMouseLongPressLeftSpeedDelay, str, delay);
	}
	SelectByItemData(m_cmbMouseLongPressLeftSpeedDelay, s.nMouseLeftLongPressSpeedDelay);
	m_cmbMouseLongPressLeftSpeedDelay.EnableWindow(s.bMouseLeftLongPressSpeed ? TRUE : FALSE);

	m_table_values[ROW_BTN_M][COL_CMD]    = s.MouseMiddleClick.normal;
	m_table_values[ROW_BTN_M][COL_CTRL]   = s.MouseMiddleClick.ctrl;
	m_table_values[ROW_BTN_M][COL_SHIFT]  = s.MouseMiddleClick.shift;
	m_table_values[ROW_BTN_M][COL_RBTN]   = s.MouseMiddleClick.rbtn;
	m_table_values[ROW_BTN_X1][COL_CMD]   = s.MouseX1Click.normal;
	m_table_values[ROW_BTN_X1][COL_CTRL]  = s.MouseX1Click.ctrl;
	m_table_values[ROW_BTN_X1][COL_SHIFT] = s.MouseX1Click.shift;
	m_table_values[ROW_BTN_X1][COL_RBTN]  = s.MouseX1Click.rbtn;
	m_table_values[ROW_BTN_X2][COL_CMD]   = s.MouseX2Click.normal;
	m_table_values[ROW_BTN_X2][COL_CTRL]  = s.MouseX2Click.ctrl;
	m_table_values[ROW_BTN_X2][COL_SHIFT] = s.MouseX2Click.shift;
	m_table_values[ROW_BTN_X2][COL_RBTN]  = s.MouseX2Click.rbtn;
	m_table_values[ROW_WHL_U][COL_CMD]    = s.MouseWheelUp.normal;
	m_table_values[ROW_WHL_U][COL_CTRL]   = s.MouseWheelUp.ctrl;
	m_table_values[ROW_WHL_U][COL_SHIFT]  = s.MouseWheelUp.shift;
	m_table_values[ROW_WHL_U][COL_RBTN]   = s.MouseWheelUp.rbtn;
	m_table_values[ROW_WHL_D][COL_CMD]    = s.MouseWheelDown.normal;
	m_table_values[ROW_WHL_D][COL_CTRL]   = s.MouseWheelDown.ctrl;
	m_table_values[ROW_WHL_D][COL_SHIFT]  = s.MouseWheelDown.shift;
	m_table_values[ROW_WHL_D][COL_RBTN]   = s.MouseWheelDown.rbtn;
	m_table_values[ROW_WHL_L][COL_CMD]    = s.MouseWheelLeft.normal;
	m_table_values[ROW_WHL_L][COL_CTRL]   = s.MouseWheelLeft.ctrl;
	m_table_values[ROW_WHL_L][COL_SHIFT]  = s.MouseWheelLeft.shift;
	m_table_values[ROW_WHL_L][COL_RBTN]   = s.MouseWheelLeft.rbtn;
	m_table_values[ROW_WHL_R][COL_CMD]    = s.MouseWheelRight.normal;
	m_table_values[ROW_WHL_R][COL_CTRL]   = s.MouseWheelRight.ctrl;
	m_table_values[ROW_WHL_R][COL_SHIFT]  = s.MouseWheelRight.shift;
	m_table_values[ROW_WHL_R][COL_RBTN]   = s.MouseWheelRight.rbtn;
	m_table_values[ROW_WHL_U2][COL_CMD]   = s.MouseWheelUp2.normal;
	m_table_values[ROW_WHL_U2][COL_CTRL]  = s.MouseWheelUp2.ctrl;
	m_table_values[ROW_WHL_U2][COL_SHIFT] = s.MouseWheelUp2.shift;
	m_table_values[ROW_WHL_U2][COL_RBTN]  = s.MouseWheelUp2.rbtn;
	m_table_values[ROW_WHL_D2][COL_CMD]   = s.MouseWheelDown2.normal;
	m_table_values[ROW_WHL_D2][COL_CTRL]  = s.MouseWheelDown2.ctrl;
	m_table_values[ROW_WHL_D2][COL_SHIFT] = s.MouseWheelDown2.shift;
	m_table_values[ROW_WHL_D2][COL_RBTN]  = s.MouseWheelDown2.rbtn;
	m_table_values[ROW_WHL_U3][COL_CMD]   = s.MouseWheelUp3.normal;
	m_table_values[ROW_WHL_U3][COL_CTRL]  = s.MouseWheelUp3.ctrl;
	m_table_values[ROW_WHL_U3][COL_SHIFT] = s.MouseWheelUp3.shift;
	m_table_values[ROW_WHL_U3][COL_RBTN]  = s.MouseWheelUp3.rbtn;
	m_table_values[ROW_WHL_D3][COL_CMD]   = s.MouseWheelDown3.normal;
	m_table_values[ROW_WHL_D3][COL_CTRL]  = s.MouseWheelDown3.ctrl;
	m_table_values[ROW_WHL_D3][COL_SHIFT] = s.MouseWheelDown3.shift;
	m_table_values[ROW_WHL_D3][COL_RBTN]  = s.MouseWheelDown3.rbtn;
	m_table_values[ROW_WHL_U4][COL_CMD]   = s.MouseWheelUp4.normal;
	m_table_values[ROW_WHL_U4][COL_CTRL]  = s.MouseWheelUp4.ctrl;
	m_table_values[ROW_WHL_U4][COL_SHIFT] = s.MouseWheelUp4.shift;
	m_table_values[ROW_WHL_U4][COL_RBTN]  = s.MouseWheelUp4.rbtn;
	m_table_values[ROW_WHL_D4][COL_CMD]   = s.MouseWheelDown4.normal;
	m_table_values[ROW_WHL_D4][COL_CTRL]  = s.MouseWheelDown4.ctrl;
	m_table_values[ROW_WHL_D4][COL_SHIFT] = s.MouseWheelDown4.shift;
	m_table_values[ROW_WHL_D4][COL_RBTN]  = s.MouseWheelDown4.rbtn;
	m_table_values[ROW_GST_L][COL_CMD]    = s.MouseGestureLeft.normal;
	m_table_values[ROW_GST_L][COL_CTRL]   = s.MouseGestureLeft.ctrl;
	m_table_values[ROW_GST_L][COL_SHIFT]  = s.MouseGestureLeft.shift;
	m_table_values[ROW_GST_L][COL_RBTN]   = s.MouseGestureLeft.rbtn;
	m_table_values[ROW_GST_R][COL_CMD]    = s.MouseGestureRight.normal;
	m_table_values[ROW_GST_R][COL_CTRL]   = s.MouseGestureRight.ctrl;
	m_table_values[ROW_GST_R][COL_SHIFT]  = s.MouseGestureRight.shift;
	m_table_values[ROW_GST_R][COL_RBTN]   = s.MouseGestureRight.rbtn;

	for (int i = ROW_BTN_M; i < ROW_COUNT; i++) {
		for (int j = COL_CMD; j < COL_COUNT; j++) {
			WORD id = (WORD)m_table_values[i][j];
			MOUSE_COMMANDS* mc = m_table_comands[i][j];

			if (mc && !Contains(mc->ids, id)) {
				mc->Add(id);
			}
		}
	}

	m_list.SetExtendedStyle(m_list.GetExtendedStyle() | LVS_EX_GRIDLINES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

	m_list.InsertColumn(COL_ACTION, ResStr(IDS_MOUSE_ACTION));
	m_list.InsertColumn(COL_CMD,    ResStr(IDS_MOUSE_COMMAND));
	m_list.InsertColumn(COL_CTRL,   L"Ctrl");
	m_list.InsertColumn(COL_SHIFT,  L"Shift");
	m_list.InsertColumn(COL_RBTN,   ResStr(IDS_MOUSE_RIGHT_BUTTON));

	m_list.InsertItem(ROW_BTN_M,  ResStr(IDS_MOUSE_CLICK_MIDDLE));
	m_list.InsertItem(ROW_BTN_X1, ResStr(IDS_MOUSE_CLICK_X1));
	m_list.InsertItem(ROW_BTN_X2, ResStr(IDS_MOUSE_CLICK_X2));
	m_list.InsertItem(ROW_WHL_U,  ResStr(IDS_MOUSE_WHEEL_UP));
	m_list.InsertItem(ROW_WHL_D,  ResStr(IDS_MOUSE_WHEEL_DOWN));
	m_list.InsertItem(ROW_WHL_U2, ResStr(IDS_MOUSE_WHEEL_UP_2));
	m_list.InsertItem(ROW_WHL_D2, ResStr(IDS_MOUSE_WHEEL_DOWN_2));
	m_list.InsertItem(ROW_WHL_U3, ResStr(IDS_MOUSE_WHEEL_UP_3));
	m_list.InsertItem(ROW_WHL_D3, ResStr(IDS_MOUSE_WHEEL_DOWN_3));
	m_list.InsertItem(ROW_WHL_U4, ResStr(IDS_MOUSE_WHEEL_UP_4));
	m_list.InsertItem(ROW_WHL_D4, ResStr(IDS_MOUSE_WHEEL_DOWN_4));
	m_list.InsertItem(ROW_WHL_L,  ResStr(IDS_MOUSE_WHEEL_LEFT));
	m_list.InsertItem(ROW_WHL_R,  ResStr(IDS_MOUSE_WHEEL_RIGHT));
	m_list.InsertItem(ROW_GST_L,  ResStr(IDS_MOUSE_GESTURE_LEFT));
	m_list.InsertItem(ROW_GST_R,  ResStr(IDS_MOUSE_GESTURE_RIGHT));

	for (int nCol = COL_ACTION; nCol < COL_COUNT; nCol++) {
		m_list.SetColumnWidth(nCol, LVSCW_AUTOSIZE_USEHEADER);
		const int headerSize = m_list.GetColumnWidth(nCol);

		LVCOLUMNW col;
		col.mask = LVCF_MINWIDTH;
		col.cxMin = headerSize;
		m_list.SetColumn(nCol, &col);
	}

	SyncList();

	m_chkMouseLeftClickOpenRecent.EnableWindow(m_cmbLeftButtonClick.GetCurSel() == 1 ? TRUE : FALSE);

	memcpy(m_table_saved, m_table_values, sizeof(m_table_saved));

	CRect rcPicture(5, 134, 291, 243);
	MapDialogRect(&rcPicture);
	m_picture.SetZoom(true);
	m_picture.Create(this, rcPicture, 572, 218, IDC_OPTIONS_MOUSEPICTURE);

	CRect rcMode(5, 245, 135, 258);
	MapDialogRect(&rcMode);
	m_mode.Init({ ResStr(IDS_MOUSE_PICTURE), ResStr(IDS_MOUSE_TABLE) }, 0, [this](int selected) { SetMode(selected == 0); });
	m_mode.SetZoom(true);
	m_mode.Create(this, rcMode, 260, 26, IDC_OPTIONS_MOUSEMODE);
	SetMode(true);

	return TRUE;
}

BOOL CPPageMouse::OnApply()
{
	UpdateData();

	CAppSettings& s = AfxGetAppSettings();

	s.nMouseLeftClick    = (UINT)GetCurItemData(m_cmbLeftButtonClick);
	s.nMouseLeftDblClick = (UINT)GetCurItemData(m_cmbLeftButtonDblClick);
	s.nMouseRightClick   = (UINT)GetCurItemData(m_cmbRightButtonClick);

	s.bMouseLeftClickOpenRecent = !!m_chkMouseLeftClickOpenRecent.GetCheck();
	s.bMouseEasyMove            = !!m_chkMouseEasyMove.GetCheck();
	s.bMouseLeftLongPressSpeed  = !!m_chkMouseLongPressLeftSpeed.GetCheck();
	s.nMouseLeftLongPressSpeedRate = (int)GetCurItemData(m_cmbMouseLongPressLeftSpeedRate);
	s.nMouseLeftLongPressSpeedDelay = (int)GetCurItemData(m_cmbMouseLongPressLeftSpeedDelay);

	s.MouseMiddleClick.normal = m_table_values[ROW_BTN_M][COL_CMD];
	s.MouseMiddleClick.ctrl   = m_table_values[ROW_BTN_M][COL_CTRL];
	s.MouseMiddleClick.shift  = m_table_values[ROW_BTN_M][COL_SHIFT];
	s.MouseMiddleClick.rbtn   = m_table_values[ROW_BTN_M][COL_RBTN];
	s.MouseX1Click.normal     = m_table_values[ROW_BTN_X1][COL_CMD];
	s.MouseX1Click.ctrl       = m_table_values[ROW_BTN_X1][COL_CTRL];
	s.MouseX1Click.shift      = m_table_values[ROW_BTN_X1][COL_SHIFT];
	s.MouseX1Click.rbtn       = m_table_values[ROW_BTN_X1][COL_RBTN];
	s.MouseX2Click.normal     = m_table_values[ROW_BTN_X2][COL_CMD];
	s.MouseX2Click.ctrl       = m_table_values[ROW_BTN_X2][COL_CTRL];
	s.MouseX2Click.shift      = m_table_values[ROW_BTN_X2][COL_SHIFT];
	s.MouseX2Click.rbtn       = m_table_values[ROW_BTN_X2][COL_RBTN];
	s.MouseWheelUp.normal     = m_table_values[ROW_WHL_U][COL_CMD];
	s.MouseWheelUp.ctrl       = m_table_values[ROW_WHL_U][COL_CTRL];
	s.MouseWheelUp.shift      = m_table_values[ROW_WHL_U][COL_SHIFT];
	s.MouseWheelUp.rbtn       = m_table_values[ROW_WHL_U][COL_RBTN];
	s.MouseWheelDown.normal   = m_table_values[ROW_WHL_D][COL_CMD];
	s.MouseWheelDown.ctrl     = m_table_values[ROW_WHL_D][COL_CTRL];
	s.MouseWheelDown.shift    = m_table_values[ROW_WHL_D][COL_SHIFT];
	s.MouseWheelDown.rbtn     = m_table_values[ROW_WHL_D][COL_RBTN];
	s.MouseWheelLeft.normal   = m_table_values[ROW_WHL_L][COL_CMD];
	s.MouseWheelLeft.ctrl     = m_table_values[ROW_WHL_L][COL_CTRL];
	s.MouseWheelLeft.shift    = m_table_values[ROW_WHL_L][COL_SHIFT];
	s.MouseWheelLeft.rbtn     = m_table_values[ROW_WHL_L][COL_RBTN];
	s.MouseWheelRight.normal  = m_table_values[ROW_WHL_R][COL_CMD];
	s.MouseWheelRight.ctrl    = m_table_values[ROW_WHL_R][COL_CTRL];
	s.MouseWheelRight.shift   = m_table_values[ROW_WHL_R][COL_SHIFT];
	s.MouseWheelRight.rbtn    = m_table_values[ROW_WHL_R][COL_RBTN];
	s.MouseWheelUp2.normal    = m_table_values[ROW_WHL_U2][COL_CMD];
	s.MouseWheelUp2.ctrl      = m_table_values[ROW_WHL_U2][COL_CTRL];
	s.MouseWheelUp2.shift     = m_table_values[ROW_WHL_U2][COL_SHIFT];
	s.MouseWheelUp2.rbtn      = m_table_values[ROW_WHL_U2][COL_RBTN];
	s.MouseWheelDown2.normal  = m_table_values[ROW_WHL_D2][COL_CMD];
	s.MouseWheelDown2.ctrl    = m_table_values[ROW_WHL_D2][COL_CTRL];
	s.MouseWheelDown2.shift   = m_table_values[ROW_WHL_D2][COL_SHIFT];
	s.MouseWheelDown2.rbtn    = m_table_values[ROW_WHL_D2][COL_RBTN];
	s.MouseWheelUp3.normal    = m_table_values[ROW_WHL_U3][COL_CMD];
	s.MouseWheelUp3.ctrl      = m_table_values[ROW_WHL_U3][COL_CTRL];
	s.MouseWheelUp3.shift     = m_table_values[ROW_WHL_U3][COL_SHIFT];
	s.MouseWheelUp3.rbtn      = m_table_values[ROW_WHL_U3][COL_RBTN];
	s.MouseWheelDown3.normal  = m_table_values[ROW_WHL_D3][COL_CMD];
	s.MouseWheelDown3.ctrl    = m_table_values[ROW_WHL_D3][COL_CTRL];
	s.MouseWheelDown3.shift   = m_table_values[ROW_WHL_D3][COL_SHIFT];
	s.MouseWheelDown3.rbtn    = m_table_values[ROW_WHL_D3][COL_RBTN];
	s.MouseWheelUp4.normal    = m_table_values[ROW_WHL_U4][COL_CMD];
	s.MouseWheelUp4.ctrl      = m_table_values[ROW_WHL_U4][COL_CTRL];
	s.MouseWheelUp4.shift     = m_table_values[ROW_WHL_U4][COL_SHIFT];
	s.MouseWheelUp4.rbtn      = m_table_values[ROW_WHL_U4][COL_RBTN];
	s.MouseWheelDown4.normal  = m_table_values[ROW_WHL_D4][COL_CMD];
	s.MouseWheelDown4.ctrl    = m_table_values[ROW_WHL_D4][COL_CTRL];
	s.MouseWheelDown4.shift   = m_table_values[ROW_WHL_D4][COL_SHIFT];
	s.MouseWheelDown4.rbtn    = m_table_values[ROW_WHL_D4][COL_RBTN];
	s.MouseGestureLeft.normal = m_table_values[ROW_GST_L][COL_CMD];
	s.MouseGestureLeft.ctrl   = m_table_values[ROW_GST_L][COL_CTRL];
	s.MouseGestureLeft.shift  = m_table_values[ROW_GST_L][COL_SHIFT];
	s.MouseGestureLeft.rbtn   = m_table_values[ROW_GST_L][COL_RBTN];
	s.MouseGestureRight.normal = m_table_values[ROW_GST_R][COL_CMD];
	s.MouseGestureRight.ctrl  = m_table_values[ROW_GST_R][COL_CTRL];
	s.MouseGestureRight.shift = m_table_values[ROW_GST_R][COL_SHIFT];
	s.MouseGestureRight.rbtn  = m_table_values[ROW_GST_R][COL_RBTN];

	memcpy(m_table_saved, m_table_values, sizeof(m_table_saved));

	return __super::OnApply();
}

void CPPageMouse::SetMode(const bool bPicture)
{
	m_picture.ShowWindow(bPicture ? SW_SHOW : SW_HIDE);
	m_list.ShowWindow(bPicture ? SW_HIDE : SW_SHOW);
}

std::vector<int> CPPageMouse::GetExtraValues()
{
	std::vector<int> values;
	for (int i = 0; i < ROW_COUNT; i++) {
		for (int j = COL_CMD; j < COL_COUNT; j++) {
			values.emplace_back((int)m_table_values[i][j]);
		}
	}
	return values;
}

void CPPageMouse::SetExtraValue(const size_t index, const int value)
{
	constexpr int columns = COL_COUNT - COL_CMD;
	const int row = (int)index / columns;
	const int col = COL_CMD + (int)index % columns;

	MOUSE_COMMANDS* mc = m_table_comands[row][col];
	if (mc && !Contains(mc->ids, (WORD)value)) {
		mc->Add((WORD)value);
	}
	m_table_values[row][col] = value;
	SyncList();
	if (m_picture.m_hWnd) {
		m_picture.Invalidate();
	}
	SetModified();
}

// An index behind the last command opens the list of all commands.
void CPPageMouse::SetCommand(const int row, const int col, size_t index)
{
	MOUSE_COMMANDS* mc = m_table_comands[row][col];
	if (!mc) {
		return;
	}

	if (index >= mc->ids.size()) {
		CAddCommandDlg dlg(this);
		if (dlg.DoModal() == IDOK) {
			const WORD id = dlg.GetSelectedCommandID();

			for (index = 0; index < mc->ids.size(); index++) {
				if (id == mc->ids[index]) {
					break;
				}
			}
			if (index == mc->ids.size()) {
				mc->Add(id);
			}
		}
	}

	if (index < mc->ids.size()) {
		m_table_values[row][col] = mc->ids[index];
		m_list.SetItemText(row, col, GetCmdString(mc, mc->ids[index]));
		m_list.SetColumnWidth(col, LVSCW_AUTOSIZE);
		m_picture.Invalidate();
		SetModified();
	}
}

void CPPageMouse::SelectCommand(const int row, const int col, const CPoint& point)
{
	MOUSE_COMMANDS* mc = m_table_comands[row][col];
	if (!mc) {
		return;
	}

	CMenu menu;
	menu.CreatePopupMenu();
	size_t index = 0;
	for (CString str : mc->str_list) {
		if (str.IsEmpty()) {
			str = ResStr(IDS_MOUSE_NONE);
		}
		str.Replace(L"&", L"&&");
		const bool bSelected = index < mc->ids.size() && mc->ids[index] == m_table_values[row][col];
		menu.AppendMenuW(MF_STRING | (bSelected ? MF_CHECKED : 0), index + 1, str);
		index++;
	}

	const int id = menu.TrackPopupMenu(TPM_LEFTALIGN | TPM_RETURNCMD | TPM_NONOTIFY, point.x, point.y, this);
	if (id > 0) {
		SetCommand(row, col, id - 1);
	}
}

void CPPageMouse::SelectClick(CComboBox& combo, const CPoint& point)
{
	CMenu menu;
	menu.CreatePopupMenu();
	for (int i = 0; i < combo.GetCount(); i++) {
		CString str;
		combo.GetLBText(i, str);
		if (str.IsEmpty()) {
			str = ResStr(IDS_MOUSE_NONE);
		}
		str.Replace(L"&", L"&&");
		menu.AppendMenuW(MF_STRING | (i == combo.GetCurSel() ? MF_CHECKED : 0), i + 1, str);
	}

	const int id = menu.TrackPopupMenu(TPM_LEFTALIGN | TPM_RETURNCMD | TPM_NONOTIFY, point.x, point.y, this);
	if (id > 0) {
		SetPageCombo(this, combo.GetDlgCtrlID(), id - 1);
		m_picture.Invalidate();
	}
}

CStringW CPPageMouse::GetFunctionName(const int item, bool& bChanged)
{
	CString str;
	if (item == FUNCTION_LEFT || item == FUNCTION_RIGHT) {
		CComboBox& combo = item == FUNCTION_LEFT ? m_cmbLeftButtonClick : m_cmbRightButtonClick;
		if (combo.GetCurSel() >= 0) {
			combo.GetLBText(combo.GetCurSel(), str);
		}
		const CAppSettings& s = AfxGetAppSettings();
		bChanged = (UINT)GetCurItemData(combo) != (UINT)(item == FUNCTION_LEFT ? s.nMouseLeftClick : s.nMouseRightClick);
	} else {
		str = GetCmdString(m_table_comands[item][COL_CMD], (WORD)m_table_values[item][COL_CMD]);
		bChanged = m_table_values[item][COL_CMD] != m_table_saved[item][COL_CMD];
	}
	return str.IsEmpty() ? CStringW(ResStr(IDS_MOUSE_NONE)) : CStringW(str);
}

// The numbers of the items are the functions + 101 (texts) and + 1001 (parts of the mouse).
void CPPageMouse::CPicture::Build(CSvgDraw& svg)
{
	using namespace OptionsColor;

	struct label_t {
		int          function;
		mouse_part_t part;
		UINT         name;
	};
	// the rows of the wheel sets follow each other
	const int wheelUp   = m_wheelSet ? ROW_WHL_U2 + (m_wheelSet - 1) * 2 : ROW_WHL_U;
	const int wheelDown = wheelUp + 1;
	const label_t labels[] = {
		// left side
		{ FUNCTION_LEFT,  MOUSE_PART_LEFT,          IDS_MOUSE_LEFT_CLICK },
		{ ROW_WHL_L,      MOUSE_PART_WHEEL_LEFT,    IDS_MOUSE_WHEEL_LEFT },
		{ wheelUp,        MOUSE_PART_WHEEL_UP,      IDS_MOUSE_WHEEL_UP },
		{ ROW_BTN_X2,     MOUSE_PART_X2,            IDS_MOUSE_CLICK_X2 },
		{ ROW_BTN_X1,     MOUSE_PART_X1,            IDS_MOUSE_CLICK_X1 },
		{ ROW_GST_L,      MOUSE_PART_GESTURE_LEFT,  IDS_MOUSE_GESTURE_LEFT },
		// right side
		{ FUNCTION_RIGHT, MOUSE_PART_RIGHT,         IDS_MOUSE_RIGHT_CLICK },
		{ ROW_WHL_R,      MOUSE_PART_WHEEL_RIGHT,   IDS_MOUSE_WHEEL_RIGHT },
		{ ROW_BTN_M,      MOUSE_PART_MIDDLE,        IDS_MOUSE_CLICK_MIDDLE },
		{ wheelDown,      MOUSE_PART_WHEEL_DOWN,    IDS_MOUSE_WHEEL_DOWN },
		{ ROW_GST_R,      MOUSE_PART_GESTURE_RIGHT, IDS_MOUSE_GESTURE_RIGHT },
	};
	constexpr int leftCount = 6;
	const int count = (int)std::size(labels);

	const int height = m_height / (leftCount + 1);
	const int left   = (m_width - MOUSE_PICTURE_WIDTH) / 2;
	const int top    = std::max((height * leftCount - MOUSE_PICTURE_HEIGHT) / 2, 0);

	mouse_part_t hot = MOUSE_PART_NONE;
	for (const auto& label : labels) {
		if (GetHotItem() == label.function + 101 || GetHotItem() == label.function + 1001) {
			hot = label.part;
		}
	}
	DrawMouse(svg, left, top, hot, Card(), DimText(), AccentInk());

	for (int i = 0; i < count; i++) {
		const auto& label = labels[i];
		const bool bLeft  = i < leftCount;
		const int  y      = height * (bLeft ? i : i - leftCount);
		const CRect rc(bLeft ? 0 : left + MOUSE_PICTURE_WIDTH + 90, y, bLeft ? left - 90 : m_width, y + height - 15);
		const bool bHot = hot == label.part;

		// line to the part of the mouse
		const CPoint pt = GetMousePartPoint(label.part) + CPoint(left, top);
		CStringA line;
		line.Format("M%d %dL%d %d", (int)(bLeft ? rc.right : rc.left), (int)rc.CenterPoint().y, (int)pt.x, (int)pt.y);
		if (bHot) {
			svg.Line(line, AccentInk(), 14);
		}
		svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 40, bHot ? CardHot() : Card());

		bool bChanged = false;
		const CStringW function = m_pPage->GetFunctionName(label.function, bChanged);
		if (bChanged) {
			svg.Circle(rc.right - 60, rc.top + 60, 30, AccentInk());
		}
		const int middle = rc.top + height * 42 / 100;
		AddText(CRect(rc.left + 60, rc.top + 5, rc.right - 100, middle), ResStr(label.name), 88, DimText());
		AddText(CRect(rc.left + 60, middle - 5, rc.right - 30, rc.bottom - 5), function, 112, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, true);
		AddItem(label.function + 101, rc);

		// small areas on top of the mouse
		const int size = label.part == MOUSE_PART_LEFT || label.part == MOUSE_PART_RIGHT ? 130 : 65;
		AddItem(label.function + 1001, CRect(pt.x - size, pt.y - size, pt.x + size, pt.y + size));
	}

	// the wheel has several sets of functions, the picture shows one of them
	const int y = height * leftCount;
	AddText(CRect(60, y, 2600, y + height - 15), ResStr(IDS_MOUSE_WHEEL_SETS), 112, Text());
	// a long name gets more space
	CStringW names[CAppSettings::MOUSE_WHEEL_SETS];
	int widths[CAppSettings::MOUSE_WHEEL_SETS] = {};
	int rest = m_width - 2700;
	for (int i = 0; i < CAppSettings::MOUSE_WHEEL_SETS; i++) {
		bool bChanged = false;
		const int row = i ? ROW_WHL_U2 + (i - 1) * 2 : ROW_WHL_U;
		names[i].Format(L"%d: %s", i + 1, m_pPage->GetFunctionName(row, bChanged).GetString());
		widths[i] = GetTextWidth(names[i], 100, true);
		rest -= widths[i];
	}
	int x = 2700;
	for (int i = 0; i < CAppSettings::MOUSE_WHEEL_SETS; i++) {
		const int width = std::max(widths[i] + rest / CAppSettings::MOUSE_WHEEL_SETS, 200);
		const CRect rc(x, y + 10, x + width - 40, y + height - 15);
		x += width;
		const bool bSelected = i == m_wheelSet;
		const bool bSetHot   = GetHotItem() == ITEM_WHEEL_SET + i;
		svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 40, bSelected ? Accent() : bSetHot ? CardHot() : Card());
		AddText(CRect(rc.left + 20, rc.top, rc.right - 20, rc.bottom), names[i], 100, bSelected ? AccentText() : Text(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, bSelected);
		AddItem(ITEM_WHEEL_SET + i, rc);
	}
}

void CPPageMouse::CPicture::OnItem(const int id, const CPoint& point)
{
	if (id >= ITEM_WHEEL_SET && id < ITEM_WHEEL_SET + CAppSettings::MOUSE_WHEEL_SETS) {
		m_wheelSet = id - ITEM_WHEEL_SET;
		Invalidate();
		return;
	}
	const int function = id > 1000 ? id - 1001 : id - 101;

	CPoint pt(MulDiv(point.x, m_scale, 10000), MulDiv(point.y, m_scale, 10000));
	ClientToScreen(&pt);

	if (function == FUNCTION_LEFT) {
		m_pPage->SelectClick(m_pPage->m_cmbLeftButtonClick, pt);
	} else if (function == FUNCTION_RIGHT) {
		m_pPage->SelectClick(m_pPage->m_cmbRightButtonClick, pt);
	} else if (function >= 0 && function < ROW_COUNT) {
		m_pPage->SelectCommand(function, COL_CMD, pt);
	}
}

BEGIN_MESSAGE_MAP(CPPageMouse, CPPageBase)
	ON_CBN_SELCHANGE(IDC_COMBO1, OnLeftClickChange)
	ON_BN_CLICKED(IDC_CHECK3, OnLongPressLeftSpeedChange)
	ON_NOTIFY(LVN_BEGINLABELEDITW, IDC_LIST1, OnBeginlabeleditList)
	ON_NOTIFY(LVN_DOLABELEDIT, IDC_LIST1, OnDolabeleditList)
	ON_NOTIFY(LVN_ENDLABELEDITW, IDC_LIST1, OnEndlabeleditList)
	ON_BN_CLICKED(IDC_BUTTON2, OnBnClickedReset)
END_MESSAGE_MAP()

// CPPageMouse message handlers

void CPPageMouse::OnLeftClickChange()
{
	if (m_cmbLeftButtonClick.GetCurSel() == 1) {
		m_chkMouseLeftClickOpenRecent.EnableWindow(TRUE);
	} else {
		m_chkMouseLeftClickOpenRecent.EnableWindow(FALSE);
	}

	SetModified();
}

void CPPageMouse::OnLongPressLeftSpeedChange()
{
	m_cmbMouseLongPressLeftSpeedRate.EnableWindow(m_chkMouseLongPressLeftSpeed.GetCheck() ? TRUE : FALSE);
	m_cmbMouseLongPressLeftSpeedDelay.EnableWindow(m_chkMouseLongPressLeftSpeed.GetCheck() ? TRUE : FALSE);
	SetModified();
}

void CPPageMouse::OnBeginlabeleditList(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLVDISPINFOW* pDispInfo = (NMLVDISPINFOW*)pNMHDR;
	LVITEMW* pItem = &pDispInfo->item;

	if (pItem->iItem >= 0 && pItem->iSubItem >= COL_CMD) {
		*pResult = TRUE;
	} else {
		*pResult = FALSE;
	}
}

void CPPageMouse::OnDolabeleditList(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLVDISPINFOW* pDispInfo = (NMLVDISPINFOW*)pNMHDR;
	LVITEMW* pItem = &pDispInfo->item;

	if (pItem->iItem >= 0) {
		MOUSE_COMMANDS* mouse_cmds = m_table_comands[pItem->iItem][pItem->iSubItem];

		if (mouse_cmds) {
			const auto id = m_table_values[pItem->iItem][pItem->iSubItem];
			const auto& ids = mouse_cmds->ids;
			int nSel = -1;

			for (size_t i = 0; i < ids.size(); i++) {
				if (id == ids[i]) {
					nSel = (int)i;
					break;
				}
			}

			m_list.ShowInPlaceComboBox(pItem->iItem, pItem->iSubItem, mouse_cmds->str_list, nSel);

			*pResult = TRUE;

			return;
		}
	}

	*pResult = FALSE;
}

void CPPageMouse::OnEndlabeleditList(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLVDISPINFOW* pDispInfo = (NMLVDISPINFOW*)pNMHDR;
	LVITEMW* pItem = &pDispInfo->item;

	*pResult = FALSE;

	if (m_list.m_fInPlaceDirty && pItem->iItem >= 0 && pItem->iSubItem >= COL_CMD && pItem->pszText) {
		MOUSE_COMMANDS* mc = m_table_comands[pItem->iItem][pItem->iSubItem];

		if (mc) {
			SetCommand(pItem->iItem, pItem->iSubItem, pItem->lParam);

			*pResult = TRUE;
			return;
		}
	}

	*pResult = FALSE;
}

void CPPageMouse::OnBnClickedReset()
{
	CAppSettings& s = AfxGetAppSettings();

	SelectByItemData(m_cmbLeftButtonClick, ID_PLAY_PLAYPAUSE);
	SelectByItemData(m_cmbLeftButtonDblClick, ID_VIEW_FULLSCREEN);
	SelectByItemData(m_cmbRightButtonClick, 0);

	m_chkMouseLeftClickOpenRecent.SetCheck(BST_UNCHECKED);
	m_chkMouseEasyMove.SetCheck(BST_CHECKED);
	m_chkMouseLongPressLeftSpeed.SetCheck(BST_UNCHECKED);
	SelectByItemData(m_cmbMouseLongPressLeftSpeedRate, 2);
	SelectByItemData(m_cmbMouseLongPressLeftSpeedDelay, 300);
	m_cmbMouseLongPressLeftSpeedRate.EnableWindow(TRUE);
	m_cmbMouseLongPressLeftSpeedDelay.EnableWindow(TRUE);

	m_table_values[ROW_BTN_M][COL_CMD]    = ID_MOUSE_WHEEL_SWITCH;
	m_table_values[ROW_BTN_M][COL_CTRL]   = 0;
	m_table_values[ROW_BTN_M][COL_SHIFT]  = 0;
	m_table_values[ROW_BTN_M][COL_RBTN]   = 0;
	m_table_values[ROW_BTN_X1][COL_CMD]   = ID_NAVIGATE_SKIPBACK;
	m_table_values[ROW_BTN_X1][COL_CTRL]  = 0;
	m_table_values[ROW_BTN_X1][COL_SHIFT] = 0;
	m_table_values[ROW_BTN_X1][COL_RBTN]  = 0;
	m_table_values[ROW_BTN_X2][COL_CMD]   = ID_NAVIGATE_SKIPFORWARD;
	m_table_values[ROW_BTN_X2][COL_CTRL]  = 0;
	m_table_values[ROW_BTN_X2][COL_SHIFT] = 0;
	m_table_values[ROW_BTN_X2][COL_RBTN]  = 0;
	m_table_values[ROW_WHL_U][COL_CMD]    = ID_JUMP_FORWARD_20S;
	m_table_values[ROW_WHL_U][COL_CTRL]   = 0;
	m_table_values[ROW_WHL_U][COL_SHIFT]  = 0;
	m_table_values[ROW_WHL_U][COL_RBTN]   = 0;
	m_table_values[ROW_WHL_D][COL_CMD]    = ID_JUMP_BACKWARD_20S;
	m_table_values[ROW_WHL_D][COL_CTRL]   = 0;
	m_table_values[ROW_WHL_D][COL_SHIFT]  = 0;
	m_table_values[ROW_WHL_D][COL_RBTN]   = 0;
	m_table_values[ROW_WHL_L][COL_CMD]    = ID_NAVIGATE_SKIPBACKFILE;
	m_table_values[ROW_WHL_L][COL_CTRL]   = 0;
	m_table_values[ROW_WHL_L][COL_SHIFT]  = 0;
	m_table_values[ROW_WHL_L][COL_RBTN]   = 0;
	m_table_values[ROW_WHL_R][COL_CMD]    = ID_NAVIGATE_SKIPFORWARDFILE;
	m_table_values[ROW_WHL_R][COL_CTRL]   = 0;
	m_table_values[ROW_WHL_R][COL_SHIFT]  = 0;
	m_table_values[ROW_WHL_R][COL_RBTN]   = 0;
	m_table_values[ROW_WHL_U2][COL_CMD]   = ID_JUMP_FORWARD_50S;
	m_table_values[ROW_WHL_U2][COL_CTRL]  = 0;
	m_table_values[ROW_WHL_U2][COL_SHIFT] = 0;
	m_table_values[ROW_WHL_U2][COL_RBTN]  = 0;
	m_table_values[ROW_WHL_D2][COL_CMD]   = ID_JUMP_BACKWARD_50S;
	m_table_values[ROW_WHL_D2][COL_CTRL]  = 0;
	m_table_values[ROW_WHL_D2][COL_SHIFT] = 0;
	m_table_values[ROW_WHL_D2][COL_RBTN]  = 0;
	m_table_values[ROW_WHL_U3][COL_CMD]   = ID_JUMP_FORWARD_120S;
	m_table_values[ROW_WHL_U3][COL_CTRL]  = 0;
	m_table_values[ROW_WHL_U3][COL_SHIFT] = 0;
	m_table_values[ROW_WHL_U3][COL_RBTN]  = 0;
	m_table_values[ROW_WHL_D3][COL_CMD]   = ID_JUMP_BACKWARD_120S;
	m_table_values[ROW_WHL_D3][COL_CTRL]  = 0;
	m_table_values[ROW_WHL_D3][COL_SHIFT] = 0;
	m_table_values[ROW_WHL_D3][COL_RBTN]  = 0;
	m_table_values[ROW_WHL_U4][COL_CMD]   = ID_VOLUME_UP;
	m_table_values[ROW_WHL_U4][COL_CTRL]  = 0;
	m_table_values[ROW_WHL_U4][COL_SHIFT] = 0;
	m_table_values[ROW_WHL_U4][COL_RBTN]  = 0;
	m_table_values[ROW_WHL_D4][COL_CMD]   = ID_VOLUME_DOWN;
	m_table_values[ROW_WHL_D4][COL_CTRL]  = 0;
	m_table_values[ROW_WHL_D4][COL_SHIFT] = 0;
	m_table_values[ROW_WHL_D4][COL_RBTN]  = 0;
	m_table_values[ROW_GST_L][COL_CMD]    = ID_NAVIGATE_SKIPBACKFILE;
	m_table_values[ROW_GST_L][COL_CTRL]   = 0;
	m_table_values[ROW_GST_L][COL_SHIFT]  = 0;
	m_table_values[ROW_GST_L][COL_RBTN]   = 0;
	m_table_values[ROW_GST_R][COL_CMD]    = ID_NAVIGATE_SKIPFORWARDFILE;
	m_table_values[ROW_GST_R][COL_CTRL]   = 0;
	m_table_values[ROW_GST_R][COL_SHIFT]  = 0;
	m_table_values[ROW_GST_R][COL_RBTN]   = 0;

	SyncList();
	m_picture.Invalidate();
	OnLeftClickChange();
	OnLongPressLeftSpeedChange();

	SetModified();
}
