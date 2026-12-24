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
#include "PPageSheet.h"
#include "PPageQuick.h"

namespace
{
	struct quick_switch_t {
		option_icon_t icon;
		UINT          title;
		UINT          text;
		UINT          page;
		UINT          control; // 0: the subtitles
	};
	const quick_switch_t QuickSwitches[] = {
		{ OPTION_ICON_CLOCK,      IDS_QUICK_POSITION,   IDS_QUICK_POSITION_TEXT,   IDD_PPAGEPLAYER,     IDC_FILE_POS },
		{ OPTION_ICON_EYE,        IDS_QUICK_PREVIEW,    IDS_QUICK_PREVIEW_TEXT,    IDD_PPAGEINTERFACE,  IDC_CHECK_PRV },
		{ OPTION_ICON_BOOKMARK,   IDS_QUICK_CHAPTERS,   IDS_QUICK_CHAPTERS_TEXT,   IDD_PPAGEINTERFACE,  IDC_CHECK_CHM },
		{ OPTION_ICON_LIST,       IDS_QUICK_PLAYLIST,   IDS_QUICK_PLAYLIST_TEXT,   IDD_PPAGEPLAYER,     IDC_CHECK2 },
		{ OPTION_ICON_FULLSCREEN, IDS_QUICK_FULLSCREEN, IDS_QUICK_FULLSCREEN_TEXT, IDD_PPAGEFULLSCREEN, IDC_CHECK1 },
		{ OPTION_ICON_SUBTITLES,  IDS_QUICK_SUBTITLES,  IDS_QUICK_SUBTITLES_TEXT,  0,                   0 },
		{ OPTION_ICON_MOUSE,      IDS_QUICK_CLICK,      IDS_QUICK_CLICK_TEXT,      IDD_PPAGEMOUSE,      IDC_COMBO1 },
		{ OPTION_ICON_DROP,       IDS_QUICK_DARK,       IDS_QUICK_DARK_TEXT,       IDD_PPAGEINTERFACE,  IDC_CHECK_DARKDIALOGS },
	};
}

IMPLEMENT_DYNAMIC(CPPageQuick, CPPageBase)
CPPageQuick::CPPageQuick()
	: CPPageBase(CPPageQuick::IDD, CPPageQuick::IDD)
{
}

BOOL CPPageQuick::OnInitDialog()
{
	__super::OnInitDialog();

	m_bSubtitles = AfxGetAppSettings().fEnableSubtitles;

	CRect rc;
	GetClientRect(&rc);
	m_canvas.SetZoom(true);
	m_canvas.Create(this, rc, 570, 500, IDC_OPTIONS_CANVAS);

	return TRUE;
}

BOOL CPPageQuick::OnApply()
{
	auto& s = AfxGetAppSettings();
	if (s.fEnableSubtitles != m_bSubtitles) {
		AfxGetMainFrame()->SendMessageW(WM_COMMAND, ID_SUBTITLES_ENABLE);
		s.fEnableSubtitles = m_bSubtitles;
	}

	return __super::OnApply();
}

void CPPageQuick::SetExtraValue(const size_t index, const int value)
{
	m_bSubtitles = !!value;
	m_canvas.Invalidate();
}

bool CPPageQuick::GetSwitch(const int index, bool& bOn, bool& bChanged)
{
	const auto& item = QuickSwitches[index];
	if (!item.control) {
		bOn = m_bSubtitles;
		bChanged = m_tracker.Update(this, false) > 0;
		return true;
	}

	CPPageBase* pPage = CPPageSheet::FindPage(this, item.page);
	CWnd* pControl = pPage && pPage->m_hWnd ? pPage->GetDlgItem(item.control) : nullptr;
	if (!pControl) {
		return false;
	}

	bChanged = pPage->m_tracker.IsChanged(pPage, pControl->m_hWnd);
	if (item.control == IDC_COMBO1) {
		bOn = pControl->SendMessageW(CB_GETCURSEL) == 1;
	} else {
		bOn = pControl->SendMessageW(BM_GETCHECK) == BST_CHECKED;
	}
	return true;
}

void CPPageQuick::Toggle(const int index)
{
	bool bOn = false;
	bool bChanged = false;
	if (!GetSwitch(index, bOn, bChanged)) {
		return;
	}

	const auto& item = QuickSwitches[index];
	if (!item.control) {
		m_bSubtitles = !m_bSubtitles;
		SetModified();
		return;
	}

	CPPageBase* pPage = CPPageSheet::FindPage(this, item.page);
	if (item.control == IDC_COMBO1) {
		SetPageCombo(pPage, item.control, bOn ? 0 : 1);
	} else {
		SetPageCheck(pPage, item.control, !bOn);
	}
}

void CPPageQuick::CCanvas::Build(CSvgDraw& svg)
{
	using namespace OptionsColor;

	AddText(CRect(60, 30, m_width - 60, 290), ResStr(IDS_QUICK_TITLE), 170, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, true);

	constexpr int columns = 4;
	constexpr int gap     = 110;
	constexpr int height  = 1900;
	const int width = (m_width - 120 - gap * (columns - 1)) / columns;

	for (int i = 0; i < (int)std::size(QuickSwitches); i++) {
		const auto& item = QuickSwitches[i];
		const int left = 60 + (width + gap) * (i % columns);
		const int top  = 360 + (height + gap) * (i / columns);
		const CRect rc(left, top, left + width, top + height);

		bool bOn = false;
		bool bChanged = false;
		const bool bAvailable = m_pPage->GetSwitch(i, bOn, bChanged);

		svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 100, GetHotItem() == i + 1 ? CardHot() : Card());
		if (bOn) {
			svg.Frame(rc.left + 6, rc.top + 6, rc.right - 6, rc.bottom - 6, 95, AccentInk(), 12);
		}
		svg.Icon(left + 120, top + 130, 250, item.icon, bOn ? AccentInk() : DimText());
		DrawSwitch(svg, rc.right - 480, top + 160, 360, 195, bOn ? SWITCH_ON : SWITCH_OFF, Switch());
		if (bChanged) {
			svg.Circle(rc.left + 60, rc.top + 60, 38, AccentInk());
		}
		AddText(CRect(left + 120, top + 480, rc.right - 60, top + 860), ResStr(item.title), 135, bAvailable ? Text() : DimText(), DT_LEFT | DT_WORDBREAK, true);
		AddText(CRect(left + 120, top + 880, rc.right - 60, rc.bottom - 60), ResStr(item.text), 112, DimText(), DT_LEFT | DT_WORDBREAK);
		if (bAvailable) {
			AddItem(i + 1, rc);
		}
	}
}

void CPPageQuick::CCanvas::OnItem(const int id, const CPoint& point)
{
	m_pPage->Toggle(id - 1);
}
