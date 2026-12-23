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
#include "PPageSheet.h"
#include "controls/DarkTheme.h"
#include <ExtLib/ui/TreePropSheet/PropPageFrameDefault.h>
#include <HighDPI.h>
#include "SvgHelper.h"

static const int PAGE_ICON_COUNT = 26; // in the order of the AddPage() calls

// CPPageSheet

IMPLEMENT_DYNAMIC(CPPageSheet, CTreePropSheet)

CPPageSheet::CPPageSheet(LPCWSTR pszCaption, CWnd* pParentWnd, UINT idPage)
	: CTreePropSheet(pszCaption, pParentWnd, 0)
{
	int nWidth = 250;

	if (CDPI* pDpi = dynamic_cast<CDPI*>(AfxGetMainWnd())) {
		nWidth = pDpi->ScaleX(nWidth);
		m_nIconSize = pDpi->ScaleX(m_nIconSize);
	} else {
		// this panel can be created without the main window.
		pDpi = DNew CDPI();
		nWidth = pDpi->ScaleX(nWidth);
		m_nIconSize = pDpi->ScaleX(m_nIconSize);
		delete pDpi;
	}

	SetTreeWidth(nWidth);

	AddPage(&m_player);
	AddPage(&m_formats);
	AddPage(&m_acceltbl);
	AddPage(&m_mouse);
	AddPage(&m_logo);
	AddPage(&m_interface);
	AddPage(&m_osd);
	AddPage(&m_windowsize);
	AddPage(&m_webserver);
	AddPage(&m_playback);
	AddPage(&m_dvd);
	AddPage(&m_tuner);
	AddPage(&m_youtube);
	AddPage(&m_video);
	AddPage(&m_color);
	AddPage(&m_sync);
	AddPage(&m_fullscreen);
	AddPage(&m_audio);
	AddPage(&m_soundprocessing);
	AddPage(&m_subtitles);
	AddPage(&m_subMisc);
	AddPage(&m_substyle);
	AddPage(&m_internalfilters);
	AddPage(&m_externalfilters);
	AddPage(&m_filterspriority);
	AddPage(&m_misc);

	EnableStackedTabs(FALSE);

	SetTreeViewMode(TRUE, TRUE, FALSE);

	if (!idPage) {
		idPage = AfxGetAppSettings().nLastUsedPage;
	}

	if (idPage) {
		for (int i = 0; i < GetPageCount(); i++) {
			if (GetPage(i)->m_pPSP->pszTemplate == MAKEINTRESOURCEW(idPage)) {
				SetActivePage(i);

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
	return DNew COptionsPageFrame(this);
}

// Calls func(LPCWSTR text) for the title of each control and returns the position of the font size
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
		p += (bEx ? 24 : 18) / sizeof(WORD);
		SkipSzOrOrd(p); // window class
		if (*p != 0xFFFF) {
			func(reinterpret_cast<LPCWSTR>(p));
		}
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
		if (WORD* pFontSize = ParseDialogTemplate(reinterpret_cast<BYTE*>(lParam), [](LPCWSTR) {})) {
			*pFontSize = (WORD)MulDiv(*pFontSize, s_nFontPercent, 100);
		}
	}

	return s_pfnCallback ? s_pfnCallback(hWnd, uMsg, lParam) : 0;
}

void CPPageSheet::BuildPropPageArray()
{
	__super::BuildPropPageArray();

	// The standard font is small. Use a larger one if the sheet still fits on the monitor.
	s_nFontPercent = 100;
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
			if (WORD* pFontSize = ParseDialogTemplate(data.data(), [](LPCWSTR) {})) {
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

	if (!m_pageImages.Create(m_nIconSize, m_nIconSize, ILC_COLOR32 | ILC_MASK, PAGE_ICON_COUNT * 2, 0)) {
		return;
	}

	for (const auto color : { clrText, clrAccent }) {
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

	if (m_pageImages.GetImageCount() != PAGE_ICON_COUNT * 2) {
		m_pageImages.DeleteImageList();
	}
}

void CPPageSheet::SetTreeImages(HTREEITEM hItem, const bool bTopLevel)
{
	CTreeCtrl* pTree = GetPageTreeControl();
	for (; hItem; hItem = pTree->GetNextSiblingItem(hItem)) {
		const int page = (int)pTree->GetItemData(hItem);
		if (page >= 0 && page < PAGE_ICON_COUNT) {
			const int image = page + (bTopLevel ? PAGE_ICON_COUNT : 0);
			pTree->SetItemImage(hItem, image, image);
		}
		SetTreeImages(pTree->GetChildItem(hItem), false);
	}
}

bool CPPageSheet::DrawPageIcon(CDC* pDC, const CPoint& pt)
{
	CTreeCtrl* pTree = GetPageTreeControl();
	HTREEITEM hItem = pTree && pTree->GetSafeHwnd() ? pTree->GetSelectedItem() : nullptr;
	const int page = hItem ? (int)pTree->GetItemData(hItem) : -1;

	return page >= 0 && page < PAGE_ICON_COUNT && m_pageImages.GetSafeHandle()
		&& m_pageImages.Draw(pDC, page + PAGE_ICON_COUNT, pt, ILD_TRANSPARENT);
}

void CPPageSheet::LoadPageTexts()
{
	m_pageTexts.resize(GetPageCount());

	for (int i = 0; i < GetPageCount(); i++) {
		const LPCWSTR lpszTemplate = GetPage(i)->m_pPSP->pszTemplate;

		CStringW text = ResStr((UINT)(UINT_PTR)lpszTemplate);
		std::vector<BYTE> data;
		if (LoadDialogTemplate(lpszTemplate, data)) {
			ParseDialogTemplate(data.data(), [&](LPCWSTR title) {
				text.AppendChar(L'\n');
				text.Append(title);
			});
		}
		text.Remove(L'&');
		text.MakeLower();
		m_pageTexts[i] = text;
	}
}

void CPPageSheet::Search()
{
	CTreeCtrl* pTree = GetPageTreeControl();

	for (const auto& hItem : m_foundItems) {
		pTree->SetItemState(hItem, 0, TVIS_BOLD);
	}
	m_foundItems.clear();

	CStringW text;
	m_edSearch.GetWindowTextW(text);
	text.Trim();
	text.MakeLower();
	if (text.IsEmpty()) {
		return;
	}

	if (m_pageTexts.empty()) {
		LoadPageTexts();
	}

	for (int i = 0; i < (int)m_pageTexts.size(); i++) {
		if (m_pageTexts[i].Find(text) >= 0) {
			if (HTREEITEM hItem = GetPageTreeItem(i)) {
				pTree->SetItemState(hItem, TVIS_BOLD, TVIS_BOLD);
				m_foundItems.emplace_back(hItem);
			}
		}
	}

	SelectFoundItem(false);
}

void CPPageSheet::SelectFoundItem(const bool bNext)
{
	if (m_foundItems.empty()) {
		return;
	}

	CTreeCtrl* pTree = GetPageTreeControl();
	auto it = std::find(m_foundItems.cbegin(), m_foundItems.cend(), pTree->GetSelectedItem());
	if (it == m_foundItems.cend()) {
		it = m_foundItems.cbegin();
	} else if (bNext && ++it == m_foundItems.cend()) {
		it = m_foundItems.cbegin();
	}

	if (*it != pTree->GetSelectedItem()) {
		pTree->SelectItem(*it);
		m_edSearch.SetFocus(); // changing the page moves the focus to the tree
	}
	pTree->EnsureVisible(*it);
}

void CPPageSheet::OnSearchChange()
{
	Search();
}

BOOL CPPageSheet::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message == WM_KEYDOWN && m_edSearch.GetSafeHwnd() && pMsg->hwnd == m_edSearch.GetSafeHwnd()) {
		if (pMsg->wParam == VK_RETURN) {
			SelectFoundItem(true);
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
	ON_EN_CHANGE(IDC_OPTIONS_SEARCH, OnSearchChange)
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
			SetTreeImages(pTree->GetRootItem(), true);
		}

		// use the height of the tree, but keep the items visible without scrolling if possible
		const int minHeight = m_nIconSize + 2;
		pTree->SetItemHeight((SHORT)std::clamp((rcTree.Height() - 4) / PAGE_ICON_COUNT, minHeight, std::max(minHeight, m_nIconSize * 14 / 10)));

		for (HTREEITEM node = pTree->GetRootItem(); node; node = pTree->GetNextSiblingItem(node)) {
			pTree->Expand(node, TVE_EXPAND);
		}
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

	return bResult;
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
		return TRUE;
	}

	return __super::OnEraseBkgnd(pDC);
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
END_MESSAGE_MAP()

// CTreePropSheetTreeCtrl message handlers

BOOL CTreePropSheetTreeCtrl::PreCreateWindow(CREATESTRUCT& cs)
{
	cs.dwExStyle |= WS_EX_CLIENTEDGE;
	//cs.style &= ~TVS_LINESATROOT;

	return __super::PreCreateWindow(cs);
}
