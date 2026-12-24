/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2025 see Authors.txt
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
#include <set>
#include "PPageSheet.h"
#include "controls/DarkTheme.h"
#include <ExtLib/ui/TreePropSheet/PropPageFrameDefault.h>
#include <HighDPI.h>
#include "SvgHelper.h"
#include "MainFrm.h"
#include "Misc.h"
#include "OptionsHelp.h"
#include "DSUtil/HTTPAsync.h"

static const int PAGE_ICON_COUNT = 29; // in the order of the AddOptionsPage() calls

#define TIMER_UPDATE 101

// CPPageSheet

IMPLEMENT_DYNAMIC(CPPageSheet, CTreePropSheet)

CPPageSheet::CPPageSheet(LPCWSTR pszCaption, CWnd* pParentWnd, UINT idPage)
	: CTreePropSheet(pszCaption, pParentWnd, 0)
{
	int nWidth = 215;

	if (CDPI* pDpi = dynamic_cast<CDPI*>(AfxGetMainWnd())) {
		nWidth = pDpi->ScaleX(nWidth);
		m_nBaseIconSize = pDpi->ScaleX(m_nBaseIconSize);
	} else {
		// this panel can be created without the main window.
		pDpi = DNew CDPI();
		nWidth = pDpi->ScaleX(nWidth);
		m_nBaseIconSize = pDpi->ScaleX(m_nBaseIconSize);
		delete pDpi;
	}

	m_nIconSize = m_nBaseIconSize;
	SetTreeWidth(nWidth);

	AddOptionsPage(m_quick);
	AddOptionsPage(m_design);
	AddOptionsPage(m_player);
	AddOptionsPage(m_formats);
	AddOptionsPage(m_acceltbl);
	AddOptionsPage(m_mouse);
	AddOptionsPage(m_logo);
	AddOptionsPage(m_interface);
	AddOptionsPage(m_osd);
	AddOptionsPage(m_windowsize);
	AddOptionsPage(m_webserver, true);
	AddOptionsPage(m_playback);
	AddOptionsPage(m_dvd, true);
	AddOptionsPage(m_tuner, true);
	AddOptionsPage(m_youtube, true);
	AddOptionsPage(m_video);
	AddOptionsPage(m_color);
	AddOptionsPage(m_sync, true);
	AddOptionsPage(m_fullscreen);
	AddOptionsPage(m_audio);
	AddOptionsPage(m_soundprocessing);
	AddOptionsPage(m_subtitles);
	AddOptionsPage(m_subMisc, true);
	AddOptionsPage(m_substyle);
	AddOptionsPage(m_internalfilters, true);
	AddOptionsPage(m_externalfilters, true);
	AddOptionsPage(m_filterspriority, true);
	AddOptionsPage(m_misc, true);
	AddOptionsPage(m_profiles);

	EnableStackedTabs(FALSE);

	SetTreeViewMode(TRUE, TRUE, FALSE);

	if (!idPage) {
		idPage = AfxGetAppSettings().nLastUsedPage;
	}

	if (idPage) {
		for (int i = 0; i < GetPageCount(); i++) {
			if (GetPage(i)->m_pPSP->pszTemplate == MAKEINTRESOURCEW(idPage)) {
				SetActivePage(i);
				m_shownPage = i;

				break;
			}
		}
	}
}

CPPageSheet::~CPPageSheet()
{
}

CTreeCtrl* CPPageSheet::CreatePageTreeObject()
{
	return DNew CTreePropSheetTreeCtrl();
}

TreePropSheet::CPropPageFrame* CPPageSheet::CreatePageFrame()
{
	m_pPageFrame = DNew COptionsPageFrame(this);
	return m_pPageFrame;
}

// Calls func(LPCWSTR text, UINT id, bool bStatic) for each control and returns the position of the font size
// or nullptr if the template has no font.
template <typename F>
static WORD* ParseDialogTemplate(BYTE* pTemplate, F func)
{
	struct DLGTEMPLATEEXHEADER {
		WORD  dlgVer;
		WORD  signature;
		DWORD helpID;
		DWORD exStyle;
		DWORD style;
		WORD  cDlgItems;
		short x, y, cx, cy;
	};

	auto SkipSzOrOrd = [](const WORD*& p) {
		if (*p == 0xFFFF) {
			p += 2;
		} else {
			while (*p++) {}
		}
	};

	const auto pEx = reinterpret_cast<const DLGTEMPLATEEXHEADER*>(pTemplate);
	const auto pOld = reinterpret_cast<const DLGTEMPLATE*>(pTemplate);
	const bool bEx = (pEx->dlgVer == 1 && pEx->signature == 0xFFFF);

	const DWORD style = bEx ? pEx->style : pOld->style;
	const WORD count  = bEx ? pEx->cDlgItems : pOld->cdit;
	const WORD* p = reinterpret_cast<const WORD*>(pTemplate + (bEx ? 26 : 18));

	SkipSzOrOrd(p); // menu
	SkipSzOrOrd(p); // window class
	SkipSzOrOrd(p); // title

	WORD* pFontSize = nullptr;
	if (style & DS_SETFONT) {
		pFontSize = const_cast<WORD*>(p);
		p += bEx ? 3 : 1; // size, weight, italic and charset
		SkipSzOrOrd(p);   // face name
	}

	for (WORD i = 0; i < count; i++) {
		const size_t offset = reinterpret_cast<const BYTE*>(p) - pTemplate;
		p = reinterpret_cast<const WORD*>(pTemplate + ((offset + 3) & ~size_t(3)));
		const UINT id = bEx ? *reinterpret_cast<const DWORD*>(p + 10) : p[8];
		p += (bEx ? 24 : 18) / sizeof(WORD);
		const bool bStatic = p[0] == 0xFFFF ? p[1] == 0x0082 : _wcsicmp(reinterpret_cast<LPCWSTR>(p), L"Static") == 0;
		SkipSzOrOrd(p); // window class
		func(*p != 0xFFFF ? reinterpret_cast<LPCWSTR>(p) : L"", id, bStatic);
		SkipSzOrOrd(p); // title
		const WORD extra = *p++;
		p = reinterpret_cast<const WORD*>(reinterpret_cast<const BYTE*>(p) + (bEx ? extra : (extra ? extra - 2 : 0)));
	}

	return pFontSize;
}

static bool LoadDialogTemplate(LPCWSTR lpszTemplate, std::vector<BYTE>& data)
{
	HINSTANCE hInst = AfxFindResourceHandle(lpszTemplate, RT_DIALOG);
	HRSRC hRes = ::FindResourceW(hInst, lpszTemplate, RT_DIALOG);
	HGLOBAL hGlobal = hRes ? ::LoadResource(hInst, hRes) : nullptr;
	const void* pData = hGlobal ? ::LockResource(hGlobal) : nullptr;
	if (!pData) {
		return false;
	}

	const auto pBytes = static_cast<const BYTE*>(pData);
	data.assign(pBytes, pBytes + ::SizeofResource(hInst, hRes));

	return data.size() > sizeof(DLGTEMPLATE);
}

int CPPageSheet::s_nFontPercent = 100;
PFNPROPSHEETCALLBACK CPPageSheet::s_pfnCallback = nullptr;

int CALLBACK CPPageSheet::SheetCallback(HWND hWnd, UINT uMsg, LPARAM lParam)
{
	if (uMsg == PSCB_PRECREATE && lParam) {
		if (WORD* pFontSize = ParseDialogTemplate(reinterpret_cast<BYTE*>(lParam), [](LPCWSTR, UINT, bool) {})) {
			*pFontSize = (WORD)MulDiv(*pFontSize, s_nFontPercent, 100);
		}
	}

	return s_pfnCallback ? s_pfnCallback(hWnd, uMsg, lParam) : 0;
}

void CPPageSheet::BuildPropPageArray()
{
	__super::BuildPropPageArray();

	// Some switches of these pages are also visible on other pages, so they must exist from the beginning.
	if (!m_bLockPage) {
		auto pPage = (BYTE*)m_psh.ppsp;
		for (int i = 0; i < GetPageCount(); i++) {
			auto ppsp = reinterpret_cast<PROPSHEETPAGE*>(pPage);
			const UINT id = m_pageInfos[i].pPage->GetTemplateID();
			if (id == IDD_PPAGEPLAYER || id == IDD_PPAGEMOUSE || id == IDD_PPAGEINTERFACE || id == IDD_PPAGEFULLSCREEN || id == IDD_PPAGEOSD) {
				ppsp->dwFlags |= PSP_PREMATURE;
			}
			pPage += ppsp->dwSize;
		}
	}

	// The normal window enlarges its controls itself, see UpdateSheetLayout().
	s_nFontPercent = 100;
	if (!m_bLockPage) {
		return;
	}

	// The standard font is small. Use a larger one if the sheet still fits on the monitor.
	MONITORINFO mi = { sizeof(mi) };
	if (::GetMonitorInfoW(::MonitorFromWindow(AfxGetMainWnd()->GetSafeHwnd(), MONITOR_DEFAULTTOPRIMARY), &mi)) {
		const int height = MulDiv(mi.rcWork.bottom - mi.rcWork.top, 96, CDPI().GetDPIY());
		s_nFontPercent = height >= 700 ? 125 : height >= 620 ? 113 : 100;
	}
	if (s_nFontPercent == 100) {
		return;
	}

	m_pageTemplates.clear();
	m_pageTemplates.resize(GetPageCount());

	auto pPage = (BYTE*)m_psh.ppsp;
	for (int i = 0; i < GetPageCount(); i++) {
		auto ppsp = reinterpret_cast<PROPSHEETPAGE*>(pPage);
		auto& data = m_pageTemplates[i];

		if ((ppsp->dwFlags & PSP_DLGINDIRECT) && LoadDialogTemplate(GetPage(i)->m_pPSP->pszTemplate, data)) {
			if (WORD* pFontSize = ParseDialogTemplate(data.data(), [](LPCWSTR, UINT, bool) {})) {
				*pFontSize = (WORD)MulDiv(*pFontSize, s_nFontPercent, 100);
				ppsp->pResource = reinterpret_cast<const DLGTEMPLATE*>(data.data());
			}
		}

		pPage += ppsp->dwSize;
	}

	if (m_psh.pfnCallback != &SheetCallback) {
		s_pfnCallback = (m_psh.dwFlags & PSH_USECALLBACK) ? m_psh.pfnCallback : nullptr;
		m_psh.pfnCallback = &SheetCallback;
		m_psh.dwFlags |= PSH_USECALLBACK;
	}
}

void CPPageSheet::CreatePageImages()
{
	const COLORREF clrAccent = AfxGetAppSettings().clrAccent;
	const COLORREF clrText   = DarkTheme::IsActive() ? DarkTheme::TextColor() : GetSysColor(COLOR_WINDOWTEXT);

	if (!m_pageImages.Create(m_nIconSize, m_nIconSize, ILC_COLOR32 | ILC_MASK, PAGE_ICON_COUNT * PAGE_IMAGE_COUNT, 0)) {
		return;
	}

	for (const auto color : { clrText, clrAccent, ContrastTextColor(clrAccent) }) {
		CSvgImage svgImage;
		int w = m_nIconSize * PAGE_ICON_COUNT;
		int h = m_nIconSize;
		if (svgImage.Load(IDF_SVG_OPTIONS, color, color)) {
			if (HBITMAP hBitmap = svgImage.Rasterize(w, h)) {
				CBitmap bitmap;
				bitmap.Attach(hBitmap);
				m_pageImages.Add(&bitmap, (CBitmap*)nullptr);
			}
		}
	}

	if (m_pageImages.GetImageCount() != PAGE_ICON_COUNT * PAGE_IMAGE_COUNT) {
		m_pageImages.DeleteImageList();
	}
}

bool CPPageSheet::DrawPageIcon(CDC* pDC, const CPoint& pt, int page, const page_image_t image)
{
	if (page < 0) {
		CTreeCtrl* pTree = GetPageTreeControl();
		HTREEITEM hItem = pTree && pTree->GetSafeHwnd() ? pTree->GetSelectedItem() : nullptr;
		page = hItem ? (int)pTree->GetItemData(hItem) : -1;
	}

	return page >= 0 && page < PAGE_ICON_COUNT && m_pageImages.GetSafeHandle()
		&& m_pageImages.Draw(pDC, page + PAGE_ICON_COUNT * image, pt, ILD_TRANSPARENT);
}

BOOL CPPageSheet::IsPageInTree(int nPage)
{
	return m_bLockPage || AfxGetAppSettings().bOptionsExpert || nPage == m_shownPage || !m_pageInfos[nPage].bExpert;
}

void CPPageSheet::BuildTree()
{
	CTreeCtrl* pTree = GetPageTreeControl();

	pTree->SetRedraw(FALSE);
	RefillPageTree();

	std::function<void(HTREEITEM)> Prepare = [&](HTREEITEM hItem) {
		for (; hItem; hItem = pTree->GetNextSiblingItem(hItem)) {
			const int page = (int)pTree->GetItemData(hItem);
			if (page >= 0 && page < PAGE_ICON_COUNT) {
				pTree->SetItemImage(hItem, page, page);
			}
			Prepare(pTree->GetChildItem(hItem));
			pTree->Expand(hItem, TVE_EXPAND);
		}
	};
	Prepare(pTree->GetRootItem());

	UpdateTreeItemHeight();
	SelectCurrentPageTreeItem();
	pTree->SetRedraw(TRUE);
	pTree->Invalidate();
	if (HTREEITEM hItem = pTree->GetSelectedItem()) {
		pTree->EnsureVisible(pTree->GetRootItem());
		pTree->EnsureVisible(hItem);
	}
}

// Uses the height of the tree, but keeps the items visible without scrolling if possible.
void CPPageSheet::UpdateTreeItemHeight()
{
	CTreeCtrl* pTree = GetPageTreeControl();
	const int count = (int)pTree->GetCount();

	CRect rc;
	pTree->GetClientRect(&rc);
	const int minHeight = m_nIconSize + 2;
	const int height = std::clamp((int)rc.Height() / std::max(count, 1), minHeight, std::max(minHeight, m_nIconSize * 18 / 10));
	if (pTree->GetItemHeight() != height) {
		pTree->SetItemHeight((SHORT)height);
	}
}

void CPPageSheet::LoadPageTexts()
{
	auto Add = [&](CStringW text, const int page, const UINT control, const CStringW& filter = L"") {
		text.Remove(L'&');
		text.Replace(L"\r\n", L" ");
		text.Replace(L'\n', L' ');
		text.Trim(L" :");
		if (text.GetLength() < 2) {
			return;
		}
		CStringW pageName = ResStr(m_pageInfos[page].pPage->GetTemplateID());
		pageName.Replace(L"::", L" \u203A ");
		option_hit_t hit;
		hit.text     = text;
		hit.pageName = pageName;
		hit.page     = page;
		hit.control  = control;
		hit.filter   = filter;
		m_pageTexts.emplace_back(hit);
	};

	for (int i = 0; i < GetPageCount(); i++) {
		const UINT pageID = m_pageInfos[i].pPage->GetTemplateID();

		CStringW title = ResStr(pageID);
		const int pos = title.Find(L"::");
		Add(pos >= 0 ? title.Mid(pos + 2) : title, i, 0);

		std::vector<BYTE> data;
		if (LoadDialogTemplate(MAKEINTRESOURCEW(pageID), data)) {
			CStringW label; // belongs to the next control
			ParseDialogTemplate(data.data(), [&](LPCWSTR text, UINT id, bool bStatic) {
				if (bStatic || LOWORD(id) == 0xFFFF) {
					if (label.GetLength()) {
						Add(label, i, 0);
					}
					label = text;
				} else {
					if (label.GetLength()) {
						Add(label, i, id);
						label.Empty();
					}
					Add(text, i, id);
				}
			});
			Add(label, i, 0);
		}

		if (pageID == IDD_PPAGEDESIGN) {
			for (const UINT id : { IDS_DESIGN_THEMES, IDS_DESIGN_ACCENT, IDS_DESIGN_BRIGHTNESS, IDS_DESIGN_SIZE, IDS_OSD_THEMESTYLE, IDS_DESIGN_TRANSPARENCY, IDS_DESIGN_PLAYLIST_ROW, IDS_MENU_IN_CAPTION }) {
				Add(ResStr(id), i, 0);
			}
			for (const auto& preset : g_ThemePresets) {
				Add(ResStr(IDS_DESIGN_THEMES) + L": " + ResStr(preset.nameID), i, 0);
			}
		} else if (pageID == IDD_PPAGEPROFILES) {
			for (const UINT id : { IDS_PROFILE_SAVE, IDS_PROFILE_EXPORT, IDS_PROFILE_IMPORT }) {
				Add(ResStr(id), i, 0);
			}
		} else if (pageID == IDD_PPAGEMOUSE) {
			for (const UINT id : { IDS_MOUSE_CLICK_MIDDLE, IDS_MOUSE_CLICK_X1, IDS_MOUSE_CLICK_X2, IDS_MOUSE_WHEEL_UP, IDS_MOUSE_WHEEL_DOWN,
					IDS_MOUSE_WHEEL_LEFT, IDS_MOUSE_WHEEL_RIGHT, IDS_MOUSE_GESTURE_LEFT, IDS_MOUSE_GESTURE_RIGHT }) {
				Add(ResStr(id), i, 0);
			}
		} else if (pageID == IDD_PPAGEACCELTBL) {
			for (const auto& wc : AfxGetAppSettings().wmcmds) {
				const CStringW name = wc.GetName();
				Add(name, i, 0, name);
			}
		}
	}
}

void CPPageSheet::Search()
{
	CString str;
	m_edSearch.GetWindowTextW(str);
	str.Trim();
	if (str.IsEmpty()) {
		CloseSearch();
		return;
	}

	if (m_pageTexts.empty()) {
		LoadPageTexts();
	}

	CStringW text = str;
	text.MakeLower();
	std::vector<option_hit_t> hits;
	std::vector<option_hit_t> keyHits;
	std::set<CStringW> found;
	for (const auto& item : m_pageTexts) {
		CStringW lower = item.text;
		lower.MakeLower();
		const int pos = lower.Find(text);
		if (pos >= 0 && found.emplace(item.text + L"\n" + item.pageName).second) {
			auto& target = item.filter.IsEmpty() ? hits : keyHits;
			target.emplace_back(item);
			target.back().matchPos = pos;
			target.back().matchLen = text.GetLength();
		}
	}
	// the explanations contain other words for the same thing
	for (const auto& help : GetOptionHelps()) {
		CStringW lower = ResStr(help.text);
		lower.MakeLower();
		if (lower.Find(text) < 0) {
			continue;
		}
		for (const auto& item : m_pageTexts) {
			if (item.control == help.control && item.filter.IsEmpty() && m_pageInfos[item.page].pPage->GetTemplateID() == help.page
					&& (help.control || item.text.GetLength()) && found.emplace(item.text + L"\n" + item.pageName).second) {
				hits.emplace_back(item);
				break;
			}
		}
	}
	hits.insert(hits.end(), keyHits.begin(), keyHits.end());
	m_hitList.SetHits(std::move(hits));

	if (!m_hitList.IsWindowVisible()) {
		// the controls of the page must not be drawn over the list
		if (HWND hPage = PropSheet_GetCurrentPageHwnd(m_hWnd)) {
			::ShowWindow(hPage, SW_HIDE);
		}
		m_hitList.SetWindowPos(&wndTop, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
	}
}

void CPPageSheet::CloseSearch()
{
	if (m_hitList.GetSafeHwnd() && m_hitList.IsWindowVisible()) {
		m_hitList.ShowWindow(SW_HIDE);
		if (HWND hPage = PropSheet_GetCurrentPageHwnd(m_hWnd)) {
			::ShowWindow(hPage, SW_SHOWNA);
		}
		if (m_edSearch.GetWindowTextLengthW()) {
			m_edSearch.SetWindowTextW(L"");
		}
	}
}

void CPPageSheet::OpenHit(const option_hit_t& hit)
{
	const option_hit_t target = hit; // the list is changed
	CloseSearch();

	CPPageBase* pPage = m_pageInfos[target.page].pPage;
	if (!IsPageInTree(target.page)) {
		m_shownPage = target.page;
		BuildTree();
	}
	SetActivePage(target.page);

	if (!pPage->m_hWnd) {
		return;
	}
	if (target.filter.GetLength()) {
		pPage->SetDlgItemTextW(IDC_EDIT3, target.filter);
		return;
	}
	CWnd* pControl = target.control ? pPage->GetDlgItem(target.control) : nullptr;
	if (pControl && pControl->IsWindowVisible()) {
		if (pControl->IsWindowEnabled()) {
			pPage->GotoDlgCtrl(pControl);
		}
		CRect rc;
		pControl->GetWindowRect(&rc);
		pPage->ScreenToClient(&rc);
		rc.InflateRect(6, 5);
		m_ring.Show(pPage, rc);
	}
}

CPPageBase* CPPageSheet::FindPage(CWnd* pPage, const UINT id)
{
	if (auto pSheet = dynamic_cast<CPPageSheet*>(pPage->GetParent())) {
		for (const auto& info : pSheet->m_pageInfos) {
			if (info.pPage->GetTemplateID() == id) {
				return info.pPage;
			}
		}
	}
	return nullptr;
}

void CPPageSheet::JumpTo(CWnd* pPage, const UINT id, const UINT control)
{
	if (auto pSheet = dynamic_cast<CPPageSheet*>(pPage->GetParent())) {
		option_hit_t hit;
		for (int i = 0; i < (int)pSheet->m_pageInfos.size(); i++) {
			if (pSheet->m_pageInfos[i].pPage->GetTemplateID() == id) {
				hit.page    = i;
				hit.control = control;
				pSheet->OpenHit(hit);
				return;
			}
		}
	}
}

void CPPageSheet::RefreshColors(CWnd* pPage)
{
	if (auto pSheet = dynamic_cast<CPPageSheet*>(pPage->GetParent())) {
		pSheet->m_clrLastAccent = AfxGetAppSettings().clrAccent;
		pSheet->GetPageTreeControl()->SetImageList(nullptr, TVSIL_NORMAL);
		pSheet->m_pageImages.DeleteImageList();
		pSheet->CreatePageImages();
		if (pSheet->m_pageImages.GetSafeHandle()) {
			pSheet->GetPageTreeControl()->SetImageList(&pSheet->m_pageImages, TVSIL_NORMAL);
		}
		TreePropSheet::CPropPageFrameDefault::s_clrFace = DarkTheme::FaceColor();
		if (DarkTheme::IsActive()) {
			DarkTheme::CommitThemeColors();
			DarkTheme::RefreshColors(pSheet->m_hWnd);
		} else {
			pSheet->RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
		}
	}
}

void CPPageSheet::SetViewMode(const bool bExpert)
{
	AfxGetAppSettings().bOptionsExpert = bExpert;
	CloseSearch();
	m_shownPage = -1;

	const int page = GetActiveIndex();
	if (!IsPageInTree(page)) {
		// the main page of the group, it is always before the other pages
		int next = page;
		while (next > 0 && !IsPageInTree(next)) {
			next--;
		}
		m_shownPage = page;
		SetActivePage(next);
		m_shownPage = -1;
	}
	BuildTree();
}

void CPPageSheet::UpdateChanges()
{
	int changes = 0;
	bool bTree = false;
	const int active = GetActiveIndex();

	for (int i = 0; i < (int)m_pageInfos.size(); i++) {
		auto& info = m_pageInfos[i];
		CPPageBase* pPage = info.pPage;
		if (!pPage->m_hWnd) {
			continue;
		}
		if (!pPage->m_tracker.IsTaken()) {
			pPage->m_tracker.Take(pPage);
		}
		const int count = pPage->m_tracker.Update(pPage, i == active);
		if (count != info.changes) {
			info.changes = count;
			bTree = true;
		}
		changes += count;
	}

	if (bTree) {
		GetPageTreeControl()->Invalidate(FALSE);
		if (CWnd* pCanvas = GetActivePage() ? GetActivePage()->GetDlgItem(IDC_OPTIONS_CANVAS) : nullptr) {
			pCanvas->Invalidate();
		}
	}

	if (changes != m_changes) {
		m_changes = changes;
		CStringW text;
		text.Format(ResStr(IDS_OPTIONS_UNDO), changes);
		m_btnUndo.SetWindowTextW(text);
		m_btnUndo.EnableWindow(changes > 0);
		m_btnUndo.Invalidate();
	}
	if (active != m_resetPage && active >= 0) {
		m_resetPage = active;
		m_btnReset.EnableWindow(m_pageInfos[active].pPage->GetResetType() != CPPageBase::RESET_NONE);
		m_btnReset.Invalidate();
	}
}

void CPPageSheet::UpdateInfo()
{
	const int active = GetActiveIndex();
	const bool bSide = m_side.m_hWnd && m_side.IsWindowVisible();
	if (active < 0 || (!m_info.m_hWnd && !bSide)) {
		return;
	}
	CPPageBase* pPage = m_pageInfos[active].pPage;
	const UINT pageID = pPage->GetTemplateID();
	UINT control = 0;
	auto SetInfo = [&](const CStringW& text) {
		if (!bSide) {
			m_info.SetText(text);
			return;
		}
		// the last option stays visible while the mouse is somewhere else
		if (!control && pageID == m_sidePage && m_sideControl) {
			return;
		}
		m_sidePage    = pageID;
		m_sideControl = control;
		CStringW title = GetOptionTitle(active, control);
		if (title.IsEmpty()) {
			title = GetOptionTitle(active, 0);
		}
		m_side.SetOption(pageID, title, text);
	};

	if (m_hitList.IsWindowVisible()) {
		m_sideControl = 0;
		SetInfo(ResStr(IDS_OPTIONS_SEARCH_INFO));
		return;
	}

	UINT text = 0;

	CPoint point;
	::GetCursorPos(&point);
	CRect rc;
	pPage->GetWindowRect(&rc);
	if (rc.PtInRect(point)) {
		pPage->ScreenToClient(&point);
		// finds the disabled controls too
		HWND hChild = ::ChildWindowFromPointEx(pPage->m_hWnd, point, CWP_SKIPINVISIBLE);
		if (hChild && hChild != pPage->m_hWnd) {
			CWnd* pChild = CWnd::FromHandle(hChild);
			const UINT id = pChild->GetDlgCtrlID();
			if (id == IDC_OPTIONS_DOT) {
				text = IDS_OPTIONS_DOT;
			} else {
				const CStringW help = pPage->GetHelp(pChild);
				if (help.GetLength()) {
					control = id;
					SetInfo(help);
					return;
				}
				text = GetOptionHelp(pageID, id);
				if (text) {
					control = id;
				} else if (bSide && id && GetOptionTitle(active, id).GetLength()) {
					// some options have a text for the tooltip
					control = id;
					CStringW tip;
					if (tip.LoadStringW(id) && tip.GetLength()) {
						SetInfo(tip);
						return;
					}
				}
			}
		}
	}
	if (!text) {
		text = GetOptionHelp(pageID, 0);
	}
	SetInfo(text ? CStringW(ResStr(text)) : CStringW());
}

void CPPageSheet::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent != TIMER_UPDATE) {
		__super::OnTimer(nIDEvent);
		return;
	}

	// the property sheet has moved the page
	if (!m_rcPage.IsRectEmpty()) {
		if (const HWND hPage = PropSheet_GetCurrentPageHwnd(m_hWnd)) {
			CRect rc;
			::GetWindowRect(hPage, &rc);
			ScreenToClient(&rc);
			if (rc != m_rcPage) {
				::SetWindowPos(hPage, nullptr, m_rcPage.left, m_rcPage.top, m_rcPage.Width(), m_rcPage.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
			}
		}
	}
	// a page was selected while the list was visible
	if (m_hitList.IsWindowVisible()) {
		const HWND hPage = PropSheet_GetCurrentPageHwnd(m_hWnd);
		if (hPage && ::IsWindowVisible(hPage)) {
			CloseSearch();
		}
	}
	if (m_clrLastAccent != AfxGetAppSettings().clrAccent) {
		RefreshColors(m_pageInfos.front().pPage);
	}
	UpdateChanges();
	UpdateInfo();
}

void CPPageSheet::OnUndo()
{
	for (auto& info : m_pageInfos) {
		if (info.pPage->m_hWnd) {
			info.pPage->m_tracker.UndoAll(info.pPage);
		}
	}
	RefreshColors(m_pageInfos.front().pPage);
	UpdateChanges();
}

void CPPageSheet::OnReset()
{
	const int active = GetActiveIndex();
	if (active < 0) {
		return;
	}
	CPPageBase* pPage = m_pageInfos[active].pPage;
	if (pPage->GetResetType() == CPPageBase::RESET_OWN) {
		pPage->ResetPage();
	} else if (pPage->GetResetType() == CPPageBase::RESET_CONTROLS) {
		// Create the page again with the default settings and read its values.
		CWaitCursor wait;
		std::vector<COptionsTracker::state_t> states;
		{
			auto pApp = AfxGetMyApp();
			auto pDefaults = std::make_unique<CAppSettings>();
			pApp->m_tempSettingsThread = ::GetCurrentThreadId();
			pApp->m_pTempSettings = pDefaults.get();
			auto pDefaultPage = m_pageInfos[active].create();
			if (pDefaultPage->Create(MAKEINTRESOURCEW(pPage->GetTemplateID()), this)) {
				states = COptionsTracker::Read(pDefaultPage.get());
				pDefaultPage->DestroyWindow();
			}
			pDefaultPage.reset();
			pApp->m_pTempSettings = nullptr;

			// the constructor changes these global values
			const auto& s = AfxGetAppSettings();
			http::connectTimeout = s.iNetworkTimeout * 1000;
			http::readTimeout    = s.iNetworkReceiveTimeout * 1000;
			DarkTheme::CommitThemeColors();
		}
		COptionsTracker::SetValues(pPage, states);
	}
	RefreshColors(pPage);
	UpdateChanges();
}

void CPPageSheet::OnSearchChange()
{
	Search();
}

BOOL CPPageSheet::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message == WM_KEYDOWN && m_edSearch.GetSafeHwnd() && pMsg->hwnd == m_edSearch.GetSafeHwnd()) {
		if (pMsg->wParam == VK_RETURN) {
			m_hitList.OpenSelected();
			return TRUE;
		}
		if (pMsg->wParam == VK_DOWN || pMsg->wParam == VK_UP) {
			m_hitList.Move(pMsg->wParam == VK_DOWN ? 1 : -1);
			return TRUE;
		}
		if (pMsg->wParam == VK_ESCAPE && m_edSearch.GetWindowTextLengthW()) {
			m_edSearch.SetWindowTextW(L"");
			return TRUE;
		}
	}

	return __super::PreTranslateMessage(pMsg);
}

// COptionsPageFrame

void COptionsPageFrame::DrawCaption(CDC* pDc, CRect rect, LPCTSTR lpszCaption, HICON hIcon)
{
	const int size = m_pSheet->GetIconSize();
	const CPoint pt(rect.left + 6, rect.CenterPoint().y - size / 2);

	__super::DrawCaption(pDc, rect, L"", nullptr);
	if (m_pSheet->DrawPageIcon(pDc, pt)) {
		rect.left = pt.x + size + 4;
	}
	__super::DrawCaption(pDc, rect, lpszCaption, hIcon);
}

BEGIN_MESSAGE_MAP(CPPageSheet, CTreePropSheet)
	ON_WM_CONTEXTMENU()
	ON_WM_CTLCOLOR()
	ON_WM_ERASEBKGND()
	ON_WM_TIMER()
	ON_WM_SIZE()
	ON_WM_GETMINMAXINFO()
	ON_WM_NCHITTEST()
	ON_WM_DESTROY()
	ON_EN_CHANGE(IDC_OPTIONS_SEARCH, OnSearchChange)
	ON_BN_CLICKED(IDC_OPTIONS_UNDO, OnUndo)
	ON_BN_CLICKED(IDC_OPTIONS_RESET, OnReset)
END_MESSAGE_MAP()

BOOL CPPageSheet::OnInitDialog()
{
	// Tell the TreePropSheet page frame which palette to use before it paints.
	TreePropSheet::CPropPageFrameDefault::s_bDarkMode = DarkTheme::IsActive();
	TreePropSheet::CPropPageFrameDefault::s_clrFace   = DarkTheme::FaceColor();
	TreePropSheet::CPropPageFrameDefault::s_clrText   = DarkTheme::TextColor();

	// Enable per-process dark mode before the standard controls are created.
	DarkTheme::AllowDarkModeForApp();

	BOOL bResult = __super::OnInitDialog();

	if (!m_bLockPage) {
		CreateExtras();
	}

	if (CTreeCtrl* pTree = GetPageTreeControl()) {
		CRect rcTree;
		pTree->GetWindowRect(rcTree);
		ScreenToClient(rcTree);

		if (s_nFontPercent > 100) {
			CFont* pFont = pTree->GetFont();
			LOGFONTW lf;
			if (pFont && pFont->GetLogFont(&lf)) {
				lf.lfHeight = MulDiv(lf.lfHeight, 110, 100);
				if (m_fontTree.CreateFontIndirectW(&lf)) {
					pTree->SetFont(&m_fontTree);
				}
			}
		}

		// search field above the tree
		if (!m_bLockPage) {
			CRect rcEdit(rcTree);
			rcEdit.bottom = rcEdit.top + m_nIconSize * 13 / 10;
			if (m_edSearch.CreateEx(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, rcEdit, this, IDC_OPTIONS_SEARCH)) {
				m_edSearch.SetFont(m_fontTree.GetSafeHandle() ? &m_fontTree : GetFont());
				m_edSearch.SetCueBanner(ResStr(IDS_OPTIONS_SEARCH), TRUE);
				rcTree.top = rcEdit.bottom + m_nIconSize / 4;
				pTree->MoveWindow(rcTree);
			}
		}

		CreatePageImages();
		if (m_pageImages.GetSafeHandle()) {
			pTree->SetImageList(&m_pageImages, TVSIL_NORMAL);
		}
		BuildTree();
	}

	if (m_bLockPage) {
		GetPageTreeControl()->EnableWindow (FALSE);
	}

	if (DarkTheme::IsActive()) {
		DarkTheme::EnableForWindow(GetSafeHwnd());
		DarkTheme::ApplyThemeToChildren(GetSafeHwnd());

		if (CTreeCtrl* pTree = GetPageTreeControl()) {
			pTree->SetBkColor(DarkTheme::FaceColor());
			pTree->SetTextColor(DarkTheme::TextColor());
			// Double-buffer the nav tree so it doesn't flicker during the live slider re-tint.
			pTree->SendMessage(TVM_SETEXTENDEDSTYLE, TVS_EX_DOUBLEBUFFER, TVS_EX_DOUBLEBUFFER);
		}
	}

	if (!m_bLockPage) {
		InitResizing();
		UpdateChanges();
		UpdateInfo();
		m_clrLastAccent = AfxGetAppSettings().clrAccent;
		SetTimer(TIMER_UPDATE, 150, nullptr);
	}

	return bResult;
}

// Adds a row for the explanation, the buttons at the bottom and the list of the search.
void CPPageSheet::CreateExtras()
{
	CWnd* pOK = GetDlgItem(IDOK);
	CTreeCtrl* pTree = GetPageTreeControl();
	if (!pOK || !pTree || !m_pPageFrame) {
		return;
	}

	CClientDC dc(this);
	CFont* pOldFont = dc.SelectObject(GetFont());
	const int lineHeight = dc.GetTextExtent(L"Ag").cy;
	auto GetWidth = [&](const CStringW& text) { return (int)dc.GetTextExtent(text).cx + lineHeight; };

	CRect rcFrame;
	m_pPageFrame->GetWindowRect(&rcFrame);
	ScreenToClient(&rcFrame);
	const int gap = lineHeight / 3;

	CRect rcWindow;
	GetWindowRect(&rcWindow);
	MONITORINFO mi = { sizeof(mi) };
	::GetMonitorInfoW(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &mi);
	const int infoHeight = lineHeight * 5 / 2;
	if (rcWindow.Height() + infoHeight + gap <= mi.rcWork.bottom - mi.rcWork.top) {
		const int extra = infoHeight + gap;
		SetWindowPos(nullptr, 0, 0, rcWindow.Width(), rcWindow.Height() + extra, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
		for (const UINT id : { (UINT)IDOK, (UINT)IDCANCEL, (UINT)ID_APPLY_NOW, (UINT)IDHELP }) {
			if (CWnd* pButton = GetDlgItem(id)) {
				CRect rc;
				pButton->GetWindowRect(&rc);
				ScreenToClient(&rc);
				rc.OffsetRect(0, extra);
				pButton->MoveWindow(&rc);
			}
		}
		CRect rcTree;
		pTree->GetWindowRect(&rcTree);
		ScreenToClient(&rcTree);
		rcTree.bottom = rcFrame.bottom + extra;
		pTree->MoveWindow(&rcTree);
		CenterWindow();

		const CRect rcInfo(rcFrame.left, rcFrame.bottom + gap, rcFrame.right, rcFrame.bottom + extra);
		m_info.Create(this, rcInfo, 570, 570 * rcInfo.Height() / rcInfo.Width(), IDC_OPTIONS_INFO);
		m_info.ModifyStyle(WS_TABSTOP, 0);
	}

	CRect rcTree;
	pTree->GetWindowRect(&rcTree);
	ScreenToClient(&rcTree);
	CRect rcOK;
	pOK->GetWindowRect(&rcOK);
	ScreenToClient(&rcOK);

	const CRect rcMode(rcTree.left, rcOK.top, rcTree.right, rcOK.bottom);
	const int modeUnits = 240;
	int hidden = 0;
	for (const auto& info : m_pageInfos) {
		hidden += info.bExpert;
	}
	CStringW expert;
	expert.Format(ResStr(IDS_OPTIONS_EXPERT), hidden);
	m_viewMode.Init({ ResStr(IDS_OPTIONS_SIMPLE), expert }, AfxGetAppSettings().bOptionsExpert ? 1 : 0, [this](int selected) { SetViewMode(selected == 1); });
	m_viewMode.Create(this, rcMode, modeUnits, std::max(modeUnits * rcMode.Height() / rcMode.Width(), 1), IDC_OPTIONS_VIEWMODE);

	const CStringW reset = ResStr(IDS_OPTIONS_RESET);
	CStringW undo;
	undo.Format(ResStr(IDS_OPTIONS_UNDO), 88);
	const int available = rcOK.left - rcFrame.left - gap * 2;
	int resetWidth = GetWidth(reset);
	int undoWidth  = GetWidth(undo);
	if (resetWidth + undoWidth > available) {
		resetWidth = resetWidth * available / (resetWidth + undoWidth);
		undoWidth  = available - resetWidth;
	}
	const CRect rcReset(rcFrame.left, rcOK.top, rcFrame.left + resetWidth, rcOK.bottom);
	const CRect rcUndo(rcReset.right + gap, rcOK.top, rcReset.right + gap + undoWidth, rcOK.bottom);
	m_btnReset.Create(reset, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, rcReset, this, IDC_OPTIONS_RESET);
	m_btnUndo.Create(undo, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, rcUndo, this, IDC_OPTIONS_UNDO);
	m_btnReset.SetFont(GetFont());
	m_btnUndo.SetFont(GetFont());

	m_hitList.Create(this, rcFrame, 570, 520, IDC_OPTIONS_HITLIST);
	m_hitList.ShowWindow(SW_HIDE);

	dc.SelectObject(pOldFont);
}

HBRUSH CPPageSheet::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor)
{
	HBRUSH hbr = __super::OnCtlColor(pDC, pWnd, nCtlColor);

	if (HBRUSH hbrDark = DarkTheme::OnCtlColor(pDC, nCtlColor)) {
		return hbrDark;
	}

	return hbr;
}

BOOL CPPageSheet::OnEraseBkgnd(CDC* pDC)
{
	if (DarkTheme::IsActive()) {
		CRect rc;
		GetClientRect(rc);
		pDC->FillSolidRect(rc, DarkTheme::FaceColor());
	} else {
		__super::OnEraseBkgnd(pDC);
	}

	if (m_bResizable && !IsZoomed()) {
		const CRect rcGrip = GetGripRect();
		const int size = rcGrip.Width() * 10;
		CSvgDraw svg(rcGrip.Width(), rcGrip.Height(), size, size);
		CStringA path;
		path.Format("M%d %dL%d %dM%d %dL%d %d", size * 25 / 100, size * 80 / 100, size * 80 / 100, size * 25 / 100, size * 55 / 100, size * 80 / 100, size * 80 / 100, size * 55 / 100);
		svg.Line(path, OptionsColor::DimText(), std::max(size / 14, 10));
		DrawSvg(pDC, rcGrip.left, rcGrip.top, svg.Get());
	}

	return TRUE;
}

int CPPageSheet::ScaleUnits(const int value) const
{
	return MulDiv(value, m_nBaseIconSize, 18);
}

CRect CPPageSheet::GetGripRect() const
{
	CRect rc;
	GetClientRect(&rc);
	const int size = ScaleUnits(16);
	return CRect(rc.right - size, rc.bottom - size, rc.right, rc.bottom);
}

// Must be called when all controls have their final position.
void CPPageSheet::InitResizing()
{
	const HWND hPage = PropSheet_GetCurrentPageHwnd(m_hWnd);
	if (!hPage || !m_pPageFrame || !m_viewMode.m_hWnd || !m_edSearch.m_hWnd) {
		return;
	}
	auto GetRect = [&](const HWND hWnd) {
		CRect rc;
		if (hWnd) {
			::GetWindowRect(hWnd, &rc);
			ScreenToClient(&rc);
		}
		return rc;
	};
	CRect rcClient;
	GetClientRect(&rcClient);

	m_base.client = rcClient.Size();
	m_base.tree   = GetRect(GetPageTreeControl()->GetSafeHwnd());
	m_base.search = GetRect(m_edSearch);
	m_base.frame  = GetRect(m_pPageFrame->GetSafeHwnd());
	m_base.page   = GetRect(hPage);
	m_base.info   = GetRect(m_info.m_hWnd);
	m_base.mode   = GetRect(m_viewMode);
	m_base.reset  = GetRect(m_btnReset);
	m_base.undo   = GetRect(m_btnUndo);
	m_base.caption = m_pPageFrame->GetCaptionHeight();
	if (CFont* pFont = GetPageTreeControl()->GetFont()) {
		pFont->GetLogFont(&m_lfTree);
	}
	if (CFont* pFont = GetFont()) {
		pFont->GetLogFont(&m_lfSheet);
	}
	for (const UINT id : { (UINT)IDOK, (UINT)IDCANCEL, (UINT)ID_APPLY_NOW, (UINT)IDHELP }) {
		if (CWnd* pButton = GetDlgItem(id)) {
			m_base.buttons.emplace_back(id, GetRect(pButton->m_hWnd));
		}
	}

	// the texts have the same size as in the row for the explanation
	const CRect rcSide(0, 0, ScaleUnits(300), ScaleUnits(400));
	const int frameWidth = std::max((int)m_base.frame.Width(), 1);
	m_side.Create(this, rcSide, std::max(570 * rcSide.Width() / frameWidth, 1), std::max(570 * rcSide.Height() / frameWidth, 1), IDC_OPTIONS_SIDE);
	m_side.ModifyStyle(WS_TABSTOP | WS_VISIBLE, 0);

	ModifyStyle(0, WS_THICKFRAME | WS_MAXIMIZEBOX);
	GetSystemMenu(TRUE); // with the commands for the size
	SetWindowPos(nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
	CRect rcWindow;
	GetWindowRect(&rcWindow);
	GetClientRect(&rcClient);
	const CSize border(rcWindow.Width() - rcClient.Width(), rcWindow.Height() - rcClient.Height());
	m_base.window = m_base.client + border;
	m_bResizable = true;

	MONITORINFO mi = { sizeof(mi) };
	::GetMonitorInfoW(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &mi);
	const CRect rcWork(mi.rcWork);

	const auto& s = AfxGetAppSettings();
	// uses most of the monitor
	CSize size(std::clamp(rcWork.Width() * 84 / 100, ScaleUnits(1240), ScaleUnits(1800)), std::clamp(rcWork.Height() * 88 / 100, ScaleUnits(760), ScaleUnits(1100)));
	if (s.nOptionsWidth > 0 && s.nOptionsHeight > 0) {
		size = CSize(ScaleUnits(s.nOptionsWidth), ScaleUnits(s.nOptionsHeight));
	}
	size.cx = std::max(std::min((int)size.cx, rcWork.Width()), (int)m_base.window.cx);
	size.cy = std::max(std::min((int)size.cy, rcWork.Height()), (int)m_base.window.cy);
	const CPoint center = rcWindow.CenterPoint();
	const int left = std::max(std::min((int)(center.x - size.cx / 2), (int)(rcWork.right - size.cx)), (int)rcWork.left);
	const int top  = std::max(std::min((int)(center.y - size.cy / 2), (int)(rcWork.bottom - size.cy)), (int)rcWork.top);
	SetWindowPos(nullptr, left, top, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
	if (s.bOptionsMaximized) {
		ShowWindow(SW_SHOWMAXIMIZED);
	}
	UpdateSheetLayout();
}

// The controls grow with the window, so that all sizes look the same.
double CPPageSheet::CalcZoom(const CSize& client) const
{
	const double height = (double)client.cy / std::max((int)m_base.client.cy, 1);
	const double normal = std::min(height, (double)client.cx / std::max((int)m_base.client.cx + ScaleUnits(240), 1)); // with the third column
	const double narrow = std::min(height, (double)client.cx / std::max((int)m_base.client.cx, 1));
	const double zoom   = std::clamp(std::max(normal, std::min(narrow, 1.25)), 1.0, 2.4);

	return std::floor(zoom * 50.0) / 50.0; // not a new font for each pixel
}

void CPPageSheet::SetZoom(const double zoom)
{
	if (m_zoom == zoom) {
		return;
	}
	m_zoom = zoom;

	const double fontZoom = COptionsLayout::FontZoom(zoom);
	auto SetFonts = [&](LOGFONTW lf, CFont& font, const int percent, const std::vector<CWnd*>& windows) {
		COptionsLayout::UseTextFont(lf);
		lf.lfHeight = std::lround(lf.lfHeight * fontZoom * percent / 100);
		CFont newFont;
		if (lf.lfHeight && newFont.CreateFontIndirectW(&lf)) {
			for (CWnd* pWnd : windows) {
				if (pWnd && pWnd->m_hWnd) {
					pWnd->SetFont(&newFont);
				}
			}
			font.DeleteObject();
			font.Attach(newFont.Detach());
		}
	};
	CTreeCtrl* pTree = GetPageTreeControl();
	SetFonts(m_lfTree, m_fontTree, 100, { pTree, &m_edSearch });
	SetFonts(m_lfSheet, m_fontSheet, 100, { &m_btnReset, &m_btnUndo, GetDlgItem(IDOK), GetDlgItem(IDCANCEL), GetDlgItem(ID_APPLY_NOW), GetDlgItem(IDHELP) });

	for (COptionsCanvas* pCanvas : std::initializer_list<COptionsCanvas*>{ &m_viewMode, &m_info, &m_side, &m_hitList }) {
		pCanvas->SetContentZoom(zoom);
	}
	m_pPageFrame->SetCaptionHeight(std::lround(m_base.caption * zoom));

	const int iconSize = std::lround(m_nBaseIconSize * fontZoom);
	if (iconSize != m_nIconSize) {
		m_nIconSize = iconSize;
		pTree->SetImageList(nullptr, TVSIL_NORMAL);
		m_pageImages.DeleteImageList();
		CreatePageImages();
		if (m_pageImages.GetSafeHandle()) {
			pTree->SetImageList(&m_pageImages, TVSIL_NORMAL);
		}
	}
}

void CPPageSheet::UpdateSheetLayout()
{
	if (!m_bResizable || IsIconic()) {
		return;
	}

	CRect rcClient;
	GetClientRect(&rcClient);
	SetZoom(CalcZoom(rcClient.Size()));

	// the positions with the size of the controls
	auto Zoom = [&](const int value) { return (int)std::lround(value * m_zoom); };
	auto ZoomRect = [&](CRect& rc) { rc.SetRect(Zoom(rc.left), Zoom(rc.top), Zoom(rc.right), Zoom(rc.bottom)); };
	layout_t base = m_base;
	base.client = CSize(Zoom(base.client.cx), Zoom(base.client.cy));
	for (CRect* pRect : { &base.tree, &base.search, &base.frame, &base.page, &base.info, &base.mode, &base.reset, &base.undo }) {
		ZoomRect(*pRect);
	}
	for (auto& button : base.buttons) {
		ZoomRect(button.second);
	}
	const int dx = std::max((int)(rcClient.Width() - base.client.cx), 0);
	const int dy = std::max((int)(rcClient.Height() - base.client.cy), 0);

	// The page gets a part of the additional width, the third column the other part.
	const int gap       = Zoom(ScaleUnits(10));
	const int minSide   = Zoom(ScaleUnits(200));
	const int pageWidth = base.frame.Width();
	int side = 0;
	int tree = 0;
	int page = pageWidth + dx;
	if (dx >= minSide + gap) {
		side = std::clamp(dx * 45 / 100, std::min(Zoom(ScaleUnits(225)), dx - gap), Zoom(ScaleUnits(420)));
		page = pageWidth + dx - gap - side;
		const int maxPage = pageWidth * 18 / 10;
		if (page > maxPage) {
			tree = std::min(page - maxPage, base.tree.Width() * 4 / 10);
			side += page - maxPage - tree;
			page = maxPage;
		}
	}
	const bool bSide = side > 0;

	HDWP hDWP = ::BeginDeferWindowPos(16);
	auto Move = [&](const HWND hWnd, const CRect& rc, const UINT flags = 0) {
		if (hWnd && hDWP) {
			hDWP = ::DeferWindowPos(hDWP, hWnd, nullptr, rc.left, rc.top, rc.Width(), rc.Height(), SWP_NOZORDER | SWP_NOACTIVATE | flags);
		}
	};
	auto MoveBy = [](CRect rc, const int x, const int y) {
		rc.OffsetRect(x, y);
		return rc;
	};

	CRect rcFrame(base.frame);
	rcFrame.left  += tree;
	rcFrame.right  = rcFrame.left + page;
	rcFrame.bottom += dy;
	CRect rcInfo(base.info);
	if (m_info.m_hWnd) {
		if (bSide) {
			rcFrame.bottom += base.info.bottom - base.frame.bottom;
		}
		rcInfo.OffsetRect(tree, dy);
		rcInfo.right = rcFrame.right;
		Move(m_info, rcInfo, bSide ? SWP_HIDEWINDOW : SWP_SHOWWINDOW);
	}
	Move(m_pPageFrame->GetSafeHwnd(), rcFrame);
	Move(m_hitList, rcFrame);
	if (m_side.m_hWnd) {
		const CRect rcSide(rcFrame.right + gap, rcFrame.top, rcFrame.right + gap + side, rcFrame.bottom);
		Move(m_side, bSide ? rcSide : CRect(0, 0, 10, 10), bSide ? SWP_SHOWWINDOW : SWP_HIDEWINDOW);
	}

	CRect rcTree(base.tree);
	rcTree.right  += tree;
	rcTree.bottom += dy;
	Move(GetPageTreeControl()->GetSafeHwnd(), rcTree);
	CRect rcSearch(base.search);
	rcSearch.right += tree;
	Move(m_edSearch, rcSearch);

	CRect rcMode(base.mode);
	rcMode.OffsetRect(0, dy);
	rcMode.right += tree;
	Move(m_viewMode, rcMode);
	Move(m_btnReset, MoveBy(base.reset, tree, dy));
	Move(m_btnUndo, MoveBy(base.undo, tree, dy));
	for (const auto& [id, rc] : base.buttons) {
		if (CWnd* pButton = GetDlgItem(id)) {
			Move(pButton->m_hWnd, MoveBy(rc, dx, dy));
		}
	}
	if (hDWP) {
		::EndDeferWindowPos(hDWP);
	}

	m_rcPage.SetRect(rcFrame.left + base.page.left - base.frame.left, rcFrame.top + base.page.top - base.frame.top,
		rcFrame.right - (base.frame.right - base.page.right), rcFrame.bottom - (base.frame.bottom - base.page.bottom));
	if (const HWND hPage = PropSheet_GetCurrentPageHwnd(m_hWnd)) {
		::SetWindowPos(hPage, nullptr, m_rcPage.left, m_rcPage.top, m_rcPage.Width(), m_rcPage.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
	}

	UpdateTreeItemHeight();
	m_sidePage = 0;
	Invalidate();
}

void CPPageSheet::OnSize(UINT nType, int cx, int cy)
{
	__super::OnSize(nType, cx, cy);
	UpdateSheetLayout();
}

void CPPageSheet::OnGetMinMaxInfo(MINMAXINFO* lpMMI)
{
	__super::OnGetMinMaxInfo(lpMMI);
	if (m_bResizable) {
		lpMMI->ptMinTrackSize.x = m_base.window.cx;
		lpMMI->ptMinTrackSize.y = m_base.window.cy;
	}
}

LRESULT CPPageSheet::OnNcHitTest(CPoint point)
{
	if (m_bResizable && !IsZoomed()) {
		CPoint pt(point);
		ScreenToClient(&pt);
		if (GetGripRect().PtInRect(pt)) {
			return HTBOTTOMRIGHT;
		}
	}
	return __super::OnNcHitTest(point);
}

void CPPageSheet::OnDestroy()
{
	if (m_bResizable) {
		WINDOWPLACEMENT wp = { sizeof(wp) };
		if (GetWindowPlacement(&wp)) {
			auto& s = AfxGetAppSettings();
			const CRect rc(wp.rcNormalPosition);
			s.nOptionsWidth     = MulDiv(rc.Width(), 18, m_nBaseIconSize);
			s.nOptionsHeight    = MulDiv(rc.Height(), 18, m_nBaseIconSize);
			s.bOptionsMaximized = wp.showCmd == SW_SHOWMAXIMIZED;
		}
	}
	__super::OnDestroy();
}

// Text of an option, for a list or an edit control it is the text in front of it.
CStringW CPPageSheet::GetOptionTitle(const int page, const UINT control)
{
	if (m_pageTexts.empty()) {
		LoadPageTexts();
	}
	for (const auto& item : m_pageTexts) {
		if (item.page == page && item.filter.IsEmpty() && item.control == control) {
			return item.text; // the first text of the page is its name
		}
	}
	return {};
}

void CPPageSheet::OnContextMenu(CWnd* /*pWnd*/, CPoint /*point*/)
{
}

// CTreePropSheetTreeCtrl

IMPLEMENT_DYNAMIC(CTreePropSheetTreeCtrl, CTreeCtrl)
CTreePropSheetTreeCtrl::CTreePropSheetTreeCtrl()
{
}

CTreePropSheetTreeCtrl::~CTreePropSheetTreeCtrl()
{
}

BEGIN_MESSAGE_MAP(CTreePropSheetTreeCtrl, CTreeCtrl)
	ON_NOTIFY_REFLECT(NM_CUSTOMDRAW, OnCustomDraw)
	ON_WM_LBUTTONDOWN()
END_MESSAGE_MAP()

// CTreePropSheetTreeCtrl message handlers

BOOL CTreePropSheetTreeCtrl::PreCreateWindow(CREATESTRUCT& cs)
{
	cs.dwExStyle |= WS_EX_CLIENTEDGE;
	//cs.style &= ~TVS_LINESATROOT;
	cs.style |= TVS_NOHSCROLL; // long names end with "..."

	return __super::PreCreateWindow(cs);
}

void CTreePropSheetTreeCtrl::OnLButtonDown(UINT nFlags, CPoint point)
{
	__super::OnLButtonDown(nFlags, point);

	if (auto pSheet = dynamic_cast<CPPageSheet*>(GetParent())) {
		pSheet->CloseSearch();
	}
}

void CTreePropSheetTreeCtrl::OnCustomDraw(NMHDR* pNMHDR, LRESULT* pResult)
{
	const auto pDraw = reinterpret_cast<NMTVCUSTOMDRAW*>(pNMHDR);
	*pResult = CDRF_DODEFAULT;

	if (pDraw->nmcd.dwDrawStage == CDDS_PREPAINT) {
		*pResult = CDRF_NOTIFYITEMDRAW;
	} else if (pDraw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
		DrawItem(CDC::FromHandle(pDraw->nmcd.hdc), (HTREEITEM)pDraw->nmcd.dwItemSpec, (pDraw->nmcd.uItemState & CDIS_HOT) != 0);
		*pResult = CDRF_SKIPDEFAULT;
	}
}

void CTreePropSheetTreeCtrl::DrawItem(CDC* pDC, HTREEITEM hItem, const bool bHot)
{
	CRect rc, rcText;
	if (!GetItemRect(hItem, &rc, FALSE) || !GetItemRect(hItem, &rcText, TRUE) || rc.IsRectEmpty()) {
		return;
	}
	auto pSheet = dynamic_cast<CPPageSheet*>(GetParent());
	const int  page      = (int)GetItemData(hItem);
	const bool bSelected = GetSelectedItem() == hItem;
	const int  iconSize  = pSheet ? pSheet->GetIconSize() : 16;
	const bool bTopLevel = !GetParentItem(hItem);

	const COLORREF back = OptionsColor::Back();
	const COLORREF text = bSelected ? OptionsColor::AccentText() : OptionsColor::Text();
	pDC->FillSolidRect(&rc, back);

	CRect rcTile(rcText.left - iconSize * 3 / 2, rc.top + 1, rc.right - 3, rc.bottom - 1);
	if (bSelected || bHot || ItemHasChildren(hItem) || (pSheet && pSheet->IsPageChanged(page))) {
		const int w = rc.Width();
		const int h = rc.Height();
		CSvgDraw svg(w, h, w * 10, h * 10);
		if (bSelected || bHot) {
			svg.Rect((rcTile.left - rc.left) * 10, 10, (rcTile.right - rc.left) * 10, h * 10 - 10, 50, bSelected ? OptionsColor::Accent() : OptionsColor::Card());
		}
		if (ItemHasChildren(hItem)) {
			// opens and closes the group
			const int x = (rcTile.left - rc.left) * 10 - iconSize * 5;
			const int y = h * 5;
			const int size = iconSize * 2;
			CStringA path;
			if (GetItemState(hItem, TVIS_EXPANDED) & TVIS_EXPANDED) {
				path.Format("M%d %dL%d %dL%d %d", x - size, y - size / 2, x, y + size / 2, x + size, y - size / 2);
			} else {
				path.Format("M%d %dL%d %dL%d %d", x - size / 2, y - size, x + size / 2, y, x - size / 2, y + size);
			}
			svg.Line(path, OptionsColor::DimText(), 13);
		}
		if (pSheet && pSheet->IsPageChanged(page)) {
			svg.Circle((rcTile.right - rc.left) * 10 - iconSize * 6, h * 5, iconSize * 2, bSelected ? OptionsColor::AccentText() : OptionsColor::AccentInk());
		}
		DrawSvg(pDC, rc.left, rc.top, svg.Get());
	}

	if (pSheet) {
		pSheet->DrawPageIcon(pDC, CPoint(rcText.left - iconSize * 5 / 4, rc.top + (rc.Height() - iconSize) / 2), page,
			bSelected ? CPPageSheet::PAGE_IMAGE_SELECTED : bTopLevel ? CPPageSheet::PAGE_IMAGE_ACCENT : CPPageSheet::PAGE_IMAGE_TEXT);
	}

	CFont* pOldFont = pDC->SelectObject(GetFont());
	pDC->SetBkMode(TRANSPARENT);
	pDC->SetTextColor(text);
	CRect rcLabel(rcText.left + iconSize / 5, rc.top, rcTile.right - iconSize, rc.bottom);
	pDC->DrawTextW(GetItemText(hItem), rcLabel, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	pDC->SelectObject(pOldFont);
}

// COptionsInfo

void COptionsInfo::SetText(const CStringW& text)
{
	if (m_text != text) {
		m_text = text;
		Invalidate();
	}
}

void COptionsInfo::Build(CSvgDraw& svg)
{
	using namespace OptionsColor;

	svg.Rect(0, 0, m_width, m_height, 60, Card());
	if (m_text.IsEmpty()) {
		return;
	}
	const int y = m_height / 2;
	svg.Ring(200, y, 85, AccentInk(), 14);
	CStringA path;
	path.Format("M200 %dV%dM200 %dV%d", y - 8, y + 45, y - 45, y - 42);
	svg.Line(path, AccentInk(), 18);

	// one or two lines, centered
	const bool bOneLine = GetTextWidth(m_text, 120, false) <= m_width - 440;
	AddText(CRect(380, bOneLine ? 0 : std::max(y - 170, 0), m_width - 60, m_height), m_text, 120, Text(),
		bOneLine ? DT_LEFT | DT_VCENTER | DT_SINGLELINE : DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
}

// COptionsSide

void COptionsSide::SetOption(const UINT page, const CStringW& title, const CStringW& text)
{
	if (m_page != page || m_title != title || m_text != text) {
		m_page  = page;
		m_title = title;
		m_text  = text;
		Invalidate();
	}
}

void COptionsSide::Build(CSvgDraw& svg)
{
	using namespace OptionsColor;

	const int left  = 130;
	const int right = m_width - 130;
	svg.Rect(0, 0, m_width, m_height, 60, Card());
	AddText(CRect(left, 60, right, 300), ResStr(IDS_DESIGN_PREVIEW), 140, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, true);

	const auto& s = AfxGetAppSettings();
	const bool bTiles = s.nBarStyle != BAR_STYLE_CONSOLE;
	mini_player_t player;
	player.back           = TileBarColor();
	player.tile           = bTiles ? ThemeRGB(55, 40, 74) : ThemeRGB(45, 50, 55);
	player.accent         = s.clrAccent;
	player.barStyle       = s.nBarStyle;
	player.barSize        = s.nBarSize;
	player.bThemeMessage  = s.bOSDThemeStyle;
	player.messageOpacity = std::max(100 - s.nOSDTransparent * 100 / 255, 12);
	switch (m_page) {
		case IDD_PPAGEFULLSCREEN:
			player.bTopBar = true;
			break;
		case IDD_PPAGESUBTITLES:
		case IDD_PPAGESUBSTYLE:
		case IDD_PPAGESUBRENDERING:
			player.bSubtitle = true;
			break;
		case IDD_PPAGEPLAYER:
		case IDD_PPAGEPLAYBACK:
		case IDD_PPAGEFORMATS:
			player.bPlaylist = true;
			break;
		default:
			player.bMessage = true;
			break;
	}
	const int width  = right - left;
	const int height = std::min(width * 62 / 100, m_height * 45 / 100);
	DrawMiniPlayer(svg, left, 330, width, height, player);

	int top = 330 + height + 160;
	auto AddLines = [&](const CStringW& text, const int size, const COLORREF color, const bool bBold) {
		// words are not split, so a line has some free space
		const int lines = GetTextWidth(text, size, bBold) * 115 / 100 / std::max(width, 1) + 1;
		const int bottom = std::min(top + lines * size * 14 / 10, m_height - 60);
		if (bottom > top) {
			AddText(CRect(left, top, right, bottom), text, size, color, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS, bBold);
		}
		top = bottom + size / 2;
	};
	if (m_title.GetLength()) {
		AddLines(m_title, 130, AccentInk(), true);
	}
	AddLines(m_text.GetLength() ? m_text : CStringW(ResStr(IDS_OPTIONS_SIDE_HINT)), 120, Text(), false);
}

// COptionsHitList

constexpr int HIT_TOP    = 420;
constexpr int HIT_HEIGHT = 330;

void COptionsHitList::SetHits(std::vector<option_hit_t>&& hits)
{
	m_hits = std::move(hits);
	m_selected = 0;
	Invalidate();
}

int COptionsHitList::GetRowCount() const
{
	return std::min((int)m_hits.size(), std::max((m_height - HIT_TOP - 250) / HIT_HEIGHT, 1));
}

void COptionsHitList::Move(const int direction)
{
	m_selected = std::clamp(m_selected + direction, 0, std::max(GetRowCount() - 1, 0));
	Invalidate();
}

void COptionsHitList::OpenSelected()
{
	if (IsWindowVisible() && m_selected < (int)m_hits.size()) {
		m_pSheet->OpenHit(m_hits[m_selected]);
	}
}

void COptionsHitList::OnItem(const int id, const CPoint& point)
{
	m_selected = id - 1;
	OpenSelected();
}

void COptionsHitList::Build(CSvgDraw& svg)
{
	using namespace OptionsColor;

	CStringW title;
	title.Format(ResStr(m_hits.empty() ? IDS_OPTIONS_NOHITS : IDS_OPTIONS_HITS), (int)m_hits.size());
	AddText(CRect(120, 60, m_width - 120, 330), title, 160, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE, true);

	const int rows = GetRowCount();
	for (int i = 0; i < rows; i++) {
		const auto& hit = m_hits[i];
		const CRect rc(80, HIT_TOP + HIT_HEIGHT * i, m_width - 80, HIT_TOP + HIT_HEIGHT * (i + 1) - 30);
		if (i == m_selected || GetHotItem() == i + 1) {
			svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 50, i == m_selected ? CardHot() : Card());
		}
		if (i == m_selected) {
			svg.Rect(rc.left, rc.top + 60, rc.left + 28, rc.bottom - 60, 14, Accent());
		}
		AddItem(i + 1, rc);

		const int pageWidth = std::min(GetTextWidth(hit.pageName, 112, false) + 40, m_width / 2);
		AddText(CRect(rc.right - 60 - pageWidth, rc.top, rc.right - 60, rc.bottom), hit.pageName, 112, DimText(), DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

		const CRect rcText(rc.left + 100, rc.top, rc.right - 160 - pageWidth, rc.bottom);
		const int left  = hit.matchPos > 0 ? GetTextWidth(hit.text.Left(hit.matchPos), 128, false) : 0;
		const int match = hit.matchPos >= 0 ? GetTextWidth(hit.text.Mid(hit.matchPos, hit.matchLen), 128, false) : 0;
		if (match > 0 && rcText.left + left + match < rcText.right) {
			const CRect rcMatch(rcText.left + left, rc.top + 45, rcText.left + left + match, rc.bottom - 45);
			svg.Rect(rcMatch.left - 8, rcMatch.top, rcMatch.right + 8, rcMatch.bottom, 25, Accent());
			constexpr UINT format = DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP;
			AddText(CRect(rcText.left, rc.top, rcMatch.left, rc.bottom), hit.text.Left(hit.matchPos), 128, Text(), format);
			AddText(CRect(rcMatch.left, rc.top, rcMatch.right, rc.bottom), hit.text.Mid(hit.matchPos, hit.matchLen), 128, AccentText(), format);
			AddText(CRect(rcMatch.right, rc.top, rcText.right, rc.bottom), hit.text.Mid(hit.matchPos + hit.matchLen), 128, Text());
		} else {
			AddText(rcText, hit.text, 128, Text());
		}
	}

	if (rows < (int)m_hits.size()) {
		CStringW more;
		more.Format(ResStr(IDS_OPTIONS_MOREHITS), (int)m_hits.size() - rows);
		AddText(CRect(180, HIT_TOP + HIT_HEIGHT * rows, m_width - 80, HIT_TOP + HIT_HEIGHT * rows + 230), more, 112, DimText());
	}
}

// COptionsRing

BEGIN_MESSAGE_MAP(COptionsRing, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_TIMER()
END_MESSAGE_MAP()

void COptionsRing::Show(CWnd* pPage, const CRect& rect)
{
	if (m_hWnd) {
		DestroyWindow();
	}
	if (!Create(AfxRegisterWndClass(0), L"", WS_CHILD | WS_CLIPSIBLINGS, rect, pPage, 0)) {
		return;
	}

	CRgn frame, inner;
	frame.CreateRoundRectRgn(0, 0, rect.Width() + 1, rect.Height() + 1, 8, 8);
	inner.CreateRoundRectRgn(2, 2, rect.Width() - 1, rect.Height() - 1, 6, 6);
	frame.CombineRgn(&frame, &inner, RGN_DIFF);
	SetWindowRgn((HRGN)frame.Detach(), FALSE);

	m_count = 0;
	SetWindowPos(&wndTop, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
	SetTimer(1, 300, nullptr);
}

void COptionsRing::OnPaint()
{
	CPaintDC dc(this);
	CRect rc;
	GetClientRect(&rc);
	dc.FillSolidRect(&rc, OptionsColor::AccentInk());
}

void COptionsRing::OnTimer(UINT_PTR nIDEvent)
{
	// flashes and disappears
	if (++m_count >= 8) {
		KillTimer(nIDEvent);
		ShowWindow(SW_HIDE);
	} else {
		ShowWindow(m_count < 5 && m_count % 2 ? SW_HIDE : SW_SHOWNA);
	}
}
