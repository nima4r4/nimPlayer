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
#include "controls/DarkTheme.h"
#include "PPageSheet.h"
#include "PPageProfiles.h"

namespace
{
	enum : int {
		ITEM_TEMPLATE = 1,   // and the next ones
		ITEM_SAVE     = 10,
		ITEM_EXPORT   = 11,
		ITEM_IMPORT   = 12,
		ITEM_PROFILE  = 100, // and the next ones
		ITEM_DELETE   = 200, // and the next ones
	};
	constexpr int MAX_PROFILES = 9;

	struct template_value_t {
		UINT page;
		UINT control;
		bool bCheck;
	};
	struct profile_template_t {
		option_icon_t icon;
		UINT          title;
		UINT          text;
		std::vector<template_value_t> values;
	};
	const profile_template_t Templates[] = {
		{ OPTION_ICON_FILM, IDS_PROFILE_CINEMA, IDS_PROFILE_CINEMA_TEXT, {
			{ IDD_PPAGEFULLSCREEN, IDC_CHECK1, true  }, // open files in fullscreen
			{ IDD_PPAGEFULLSCREEN, IDC_CHECK5, true  }, // leave fullscreen at the end
			{ IDD_PPAGEPLAYER,  IDC_FILE_POS, true  },
		} },
		{ OPTION_ICON_MUSIC, IDS_PROFILE_MUSIC, IDS_PROFILE_MUSIC_TEXT, {
			{ IDD_PPAGEFULLSCREEN, IDC_CHECK1, false },
			{ IDD_PPAGEPLAYER,  IDC_FILE_POS, false },
			{ IDD_PPAGEPLAYER,  IDC_CHECK2,   true  }, // keep the playlist
			{ IDD_PPAGEINTERFACE, IDC_CHECK_PRV, false },
		} },
		{ OPTION_ICON_HOME, IDS_PROFILE_EVERYDAY, IDS_PROFILE_EVERYDAY_TEXT, {
			{ IDD_PPAGEFULLSCREEN, IDC_CHECK1, false },
			{ IDD_PPAGEPLAYER,  IDC_FILE_POS, true  },
			{ IDD_PPAGEPLAYER,  IDC_CHECK2,   true  },
			{ IDD_PPAGEINTERFACE, IDC_CHECK_PRV, true },
			{ IDD_PPAGEINTERFACE, IDC_CHECK_CHM, true },
		} },
	};
}

IMPLEMENT_DYNAMIC(CPPageProfiles, CPPageBase)
CPPageProfiles::CPPageProfiles()
	: CPPageBase(CPPageProfiles::IDD, CPPageProfiles::IDD)
{
}

BOOL CPPageProfiles::OnInitDialog()
{
	__super::OnInitDialog();

	CRect rc;
	GetClientRect(&rc);
	m_canvas.SetZoom(true);
	m_canvas.Create(this, rc, 570, 500, IDC_OPTIONS_CANVAS);

	// the position is the same as in Build()
	const int scale = std::max(std::min(rc.Width() * 1000 / 570, rc.Height() * 1000 / 500), 100);
	CRect rcEdit(MulDiv(60, scale, 10000), MulDiv(3710, scale, 10000), MulDiv(2560, scale, 10000), MulDiv(3960, scale, 10000));
	if (m_edName.CreateEx(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_CLIPSIBLINGS | ES_AUTOHSCROLL, rcEdit, this, IDC_OPTIONS_PROFILENAME)) {
		m_edName.SetFont(GetFont());
		m_edName.SetLimitText(60);
		m_edName.SetCueBanner(ResStr(IDS_PROFILE_NAME), TRUE);
		m_edName.SetWindowPos(&wndTop, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
	}

	return TRUE;
}

BOOL CPPageProfiles::OnSetActive()
{
	ReadProfiles();

	return __super::OnSetActive();
}

CStringW CPPageProfiles::GetExtension()
{
	return AfxGetProfile().GetSettingsLocation() == SETS_REGISTRY ? L"reg" : L"ini";
}

CStringW CPPageProfiles::GetFolder()
{
	CString path;
	if (!AfxGetMyApp()->GetAppSavePath(path)) {
		return {};
	}
	path.TrimRight(L'\\');
	return path + L"\\Profiles\\";
}

void CPPageProfiles::ReadProfiles()
{
	m_profiles.clear();

	const CStringW folder = GetFolder();
	WIN32_FIND_DATAW data;
	const HANDLE hFind = folder.IsEmpty() ? INVALID_HANDLE_VALUE : ::FindFirstFileW(folder + L"*." + GetExtension(), &data);
	if (hFind != INVALID_HANDLE_VALUE) {
		do {
			profile_t profile;
			profile.path = folder + data.cFileName;
			profile.name = data.cFileName;
			profile.name = profile.name.Left(profile.name.ReverseFind(L'.'));

			SYSTEMTIME utc, local;
			wchar_t date[64] = {};
			if (::FileTimeToSystemTime(&data.ftLastWriteTime, &utc) && ::SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) {
				::GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &local, nullptr, date, (int)std::size(date), nullptr);
			}
			profile.date = date;
			m_profiles.emplace_back(profile);
		} while (m_profiles.size() < MAX_PROFILES && ::FindNextFileW(hFind, &data));
		::FindClose(hFind);
	}

	if (m_canvas.m_hWnd) {
		m_canvas.Invalidate();
	}
}

bool CPPageProfiles::ApplyChanges()
{
	return GetParent()->SendMessageW(PSM_APPLY) != 0;
}

void CPPageProfiles::SaveProfile()
{
	CString name;
	m_edName.GetWindowTextW(name);
	name.Trim(L" .");
	for (const wchar_t c : { L'\\', L'/', L':', L'*', L'?', L'"', L'<', L'>', L'|', L'%' }) {
		name.Replace(c, L'_');
	}
	if (name.IsEmpty()) {
		m_edName.SetFocus();
		::MessageBeep(MB_ICONWARNING);
		return;
	}

	const CStringW folder = GetFolder();
	const CStringW path = folder + name + L"." + GetExtension();
	if (folder.IsEmpty() || !ApplyChanges()) {
		return;
	}
	if (::PathFileExistsW(path)) {
		CStringW text;
		text.Format(ResStr(IDS_PROFILE_OVERWRITE), name.GetString());
		if (MessageBoxW(text, ResStr(IDS_PROFILE_TITLE), MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) != IDYES) {
			return;
		}
	} else if (m_profiles.size() >= MAX_PROFILES) {
		MessageBoxW(ResStr(IDS_PROFILE_FULL), ResStr(IDS_PROFILE_TITLE), MB_ICONINFORMATION | MB_OK);
		return;
	}

	::SHCreateDirectoryExW(nullptr, folder, nullptr);
	auto& s = AfxGetAppSettings();
	const CStringW oldName = s.strProfileName;
	s.strProfileName = name;
	if (AfxGetMyApp()->SaveSettingsToFile(path)) {
		m_edName.SetWindowTextW(L"");
	} else {
		s.strProfileName = oldName;
		MessageBoxW(ResStr(IDS_EXPORT_SETTINGS_FAILED), ResStr(IDS_PROFILE_TITLE), MB_ICONERROR | MB_OK);
	}
	ReadProfiles();
}

void CPPageProfiles::DeleteProfile(const int index)
{
	const profile_t profile = m_profiles[index];
	CStringW text;
	text.Format(ResStr(IDS_PROFILE_DELETE), profile.name.GetString());
	if (MessageBoxW(text, ResStr(IDS_PROFILE_TITLE), MB_ICONQUESTION | MB_YESNO) == IDYES) {
		::DeleteFileW(profile.path);
		ReadProfiles();
	}
}

void CPPageProfiles::Load(const CStringW& path, const CStringW& name)
{
	auto pApp = AfxGetMyApp();
	if (!pApp->CheckSettingsFile(path)) {
		MessageBoxW(ResStr(IDS_PROFILE_WRONGFILE), ResStr(IDS_PROFILE_TITLE), MB_ICONERROR | MB_OK);
		return;
	}

	CStringW text;
	text.Format(ResStr(IDS_PROFILE_LOAD), name.GetString());
	if (MessageBoxW(text, ResStr(IDS_PROFILE_TITLE), MB_ICONQUESTION | MB_YESNO) == IDYES) {
		// the same way as "Reset settings", the file is loaded when the player is closed
		pApp->m_strSettingsToLoad = path;
		AfxGetAppSettings().bResetSettings = true;
		GetParent()->PostMessageW(WM_CLOSE);
	}
}

void CPPageProfiles::SaveToFile()
{
	if (ApplyChanges()) {
		AfxGetMyApp()->ExportSettings();
	}
}

void CPPageProfiles::LoadFromFile()
{
	const CStringW ext = GetExtension();
	CStringW filter;
	filter.Format(L"*.%s|*.%s||", ext.GetString(), ext.GetString());
	CFileDialog dlg(TRUE, ext, nullptr, OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR, filter, this);
	if (dlg.DoModal() == IDOK) {
		Load(dlg.GetPathName(), dlg.GetFileName());
	}
}

void CPPageProfiles::UseTemplate(const int index)
{
	for (const auto& value : Templates[index].values) {
		CPPageBase* pPage = CPPageSheet::FindPage(this, value.page);
		if (pPage && pPage->m_hWnd && (pPage->IsDlgButtonChecked(value.control) == BST_CHECKED) != value.bCheck) {
			SetPageCheck(pPage, value.control, value.bCheck);
		}
	}
}

void CPPageProfiles::CCanvas::Build(CSvgDraw& svg)
{
	using namespace OptionsColor;

	auto Title = [&](const int top, const UINT id) {
		AddText(CRect(60, top, m_width - 60, top + 230), ResStr(id), 150, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, true);
	};
	constexpr int columns = 3;
	constexpr int gap     = 110;
	const int width = (m_width - 120 - gap * (columns - 1)) / columns;

	// quick start
	Title(20, IDS_PROFILE_TEMPLATES);
	for (int i = 0; i < (int)std::size(Templates); i++) {
		const auto& item = Templates[i];
		const int left = 60 + (width + gap) * i;
		const CRect rc(left, 300, left + width, 1230);
		svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 100, GetHotItem() == ITEM_TEMPLATE + i ? CardHot() : Card());
		svg.Icon(left + 110, rc.top + 110, 230, item.icon, AccentInk());
		AddText(CRect(left + 430, rc.top + 110, rc.right - 40, rc.top + 340), ResStr(item.title), 135, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, true);
		AddText(CRect(left + 110, rc.top + 410, rc.right - 60, rc.bottom - 30), ResStr(item.text), 112, DimText(), DT_LEFT | DT_WORDBREAK);
		AddItem(ITEM_TEMPLATE + i, rc);
	}

	// own profiles
	Title(1370, IDS_PROFILE_OWN);
	const CStringW active = AfxGetAppSettings().strProfileName;
	if (m_pPage->m_profiles.empty()) {
		AddText(CRect(60, 1650, m_width - 60, 2100), ResStr(IDS_PROFILE_NONE), 125, DimText(), DT_LEFT | DT_WORDBREAK);
	}
	for (int i = 0; i < (int)m_pPage->m_profiles.size(); i++) {
		const auto& profile = m_pPage->m_profiles[i];
		const int left = 60 + (width + gap) * (i % columns);
		const int top  = 1650 + 620 * (i / columns);
		const CRect rc(left, top, left + width, top + 520);
		const bool bActive = profile.name.CompareNoCase(active) == 0;
		svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 80, GetHotItem() == ITEM_PROFILE + i ? CardHot() : Card());
		if (bActive) {
			svg.Frame(rc.left, rc.top, rc.right, rc.bottom, 80, AccentInk(), 24);
		}
		svg.Icon(left + 90, top + 145, 230, OPTION_ICON_PROFILE, bActive ? AccentInk() : DimText());
		AddText(CRect(left + 400, top + 60, rc.right - 260, top + 280), profile.name, 135, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, true);
		AddText(CRect(left + 400, top + 270, rc.right - 60, top + 460), profile.date, 112, DimText());
		AddItem(ITEM_PROFILE + i, rc);

		const CPoint pt(rc.right - 140, top + 150);
		CStringA cross;
		cross.Format("M%d %dl80 80M%d %dl-80 80", (int)pt.x - 40, (int)pt.y - 40, (int)pt.x + 40, (int)pt.y - 40);
		svg.Line(cross, GetHotItem() == ITEM_DELETE + i ? AccentInk() : DimText(), 18);
		AddItem(ITEM_DELETE + i, CRect(pt.x - 110, pt.y - 110, pt.x + 110, pt.y + 110));
	}

	AddButton(svg, ITEM_SAVE, CRect(2660, 3710, m_width - 60, 3960), ResStr(IDS_PROFILE_SAVE), true);
	const int half = (m_width - 120 - gap) / 2;
	AddButton(svg, ITEM_EXPORT, CRect(60, 4120, 60 + half, 4380), ResStr(IDS_PROFILE_EXPORT));
	AddButton(svg, ITEM_IMPORT, CRect(60 + half + gap, 4120, m_width - 60, 4380), ResStr(IDS_PROFILE_IMPORT));
}

void CPPageProfiles::CCanvas::OnItem(const int id, const CPoint& point)
{
	const int count = (int)m_pPage->m_profiles.size();

	if (id >= ITEM_TEMPLATE && id < ITEM_TEMPLATE + (int)std::size(Templates)) {
		m_pPage->UseTemplate(id - ITEM_TEMPLATE);
	} else if (id == ITEM_SAVE) {
		m_pPage->SaveProfile();
	} else if (id == ITEM_EXPORT) {
		m_pPage->SaveToFile();
	} else if (id == ITEM_IMPORT) {
		m_pPage->LoadFromFile();
	} else if (id >= ITEM_DELETE && id < ITEM_DELETE + count) {
		m_pPage->DeleteProfile(id - ITEM_DELETE);
	} else if (id >= ITEM_PROFILE && id < ITEM_PROFILE + count) {
		const auto profile = m_pPage->m_profiles[id - ITEM_PROFILE];
		m_pPage->Load(profile.path, profile.name);
	}
}
