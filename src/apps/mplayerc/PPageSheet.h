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

#pragma once

#include "PPagePlayer.h"
#include "PPageFormats.h"
#include "PPageAccelTbl.h"
#include "PPageMouse.h"
#include "PPageLogo.h"
#include "PPagePlayback.h"
#include "PPageDVD.h"
#include "PPageVideo.h"
#include "PPageColor.h"
#include "PPageYoutube.h"
#include "PPageFullscreen.h"
#include "PPageSync.h"
#include "PPageWebServer.h"
#include "PPageInternalFilters.h"
#include "PPageAudio.h"
#include "PPageSoundProcessing.h"
#include "PPageFiltersPriority.h"
#include "PPageExternalFilters.h"
#include "PPageSubtitles.h"
#include "PPageSubStyle.h"
#include "PPageSubRend.h"
#include "PPageInterface.h"
#include "PPageOSD.h"
#include "PPageWindowSize.h"
#include "PPageMisc.h"
#include "PPageCapture.h"
#include "PPageQuick.h"
#include "PPageDesign.h"
#include "PPageProfiles.h"
#include "OptionsCanvas.h"
#include <functional>
#include <ExtLib/ui/TreePropSheet/TreePropSheet.h>
#include <ExtLib/ui/TreePropSheet/PropPageFrameDefault.h>

// CTreePropSheetTreeCtrl

class CTreePropSheetTreeCtrl : public CTreeCtrl
{
	DECLARE_DYNAMIC(CTreePropSheetTreeCtrl)

public:
	CTreePropSheetTreeCtrl();
	virtual ~CTreePropSheetTreeCtrl();

protected:
	DECLARE_MESSAGE_MAP()
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	afx_msg void OnCustomDraw(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	void DrawItem(CDC* pDC, HTREEITEM hItem, const bool bHot);
};

class CPPageSheet;

// COptionsInfo - explains the setting below the mouse

class COptionsInfo : public COptionsCanvas
{
	CStringW m_text;

public:
	void SetText(const CStringW& text);

protected:
	void Build(CSvgDraw& svg) override;
	void OnItem(const int id, const CPoint& point) override {}
};

// COptionsSide - third column with a picture and the explanation of the option below the mouse

class COptionsSide : public COptionsCanvas
{
	UINT     m_page = 0;
	CStringW m_title;
	CStringW m_text;

public:
	void SetOption(const UINT page, const CStringW& title, const CStringW& text);

protected:
	void Build(CSvgDraw& svg) override;
	void OnItem(const int id, const CPoint& point) override {}
};

// COptionsHitList - found settings, covers the page

struct option_hit_t {
	CStringW text;
	CStringW pageName;
	int      page    = 0;
	UINT     control = 0;
	CStringW filter;      // text for the filter of the page "Keys"
	int      matchPos = -1;
	int      matchLen = 0;
};

class COptionsHitList : public COptionsCanvas
{
	CPPageSheet* m_pSheet;
	std::vector<option_hit_t> m_hits;
	int m_selected = 0;

public:
	COptionsHitList(CPPageSheet* pSheet) : m_pSheet(pSheet) {}
	void SetHits(std::vector<option_hit_t>&& hits);
	void Move(const int direction);
	void OpenSelected();

protected:
	int  GetRowCount() const;
	void Build(CSvgDraw& svg) override;
	void OnItem(const int id, const CPoint& point) override;
};

// COptionsRing - frame around a setting that was opened by the search

class COptionsRing : public CWnd
{
	int m_count = 0;

public:
	void Show(CWnd* pPage, const CRect& rect);

protected:
	DECLARE_MESSAGE_MAP()
	afx_msg void OnPaint();
	afx_msg BOOL OnEraseBkgnd(CDC* pDC) { return TRUE; }
	afx_msg void OnTimer(UINT_PTR nIDEvent);
};

// COptionsPageFrame - page header with the icon of the page

class COptionsPageFrame : public TreePropSheet::CPropPageFrameDefault
{
	CPPageSheet* m_pSheet;

public:
	COptionsPageFrame(CPPageSheet* pSheet) : m_pSheet(pSheet) {}

protected:
	virtual void DrawCaption(CDC* pDc, CRect rect, LPCTSTR lpszCaption, HICON hIcon);
};

// CPPageSheet

class CPPageSheet : public TreePropSheet::CTreePropSheet
{
	DECLARE_DYNAMIC(CPPageSheet)

private:
	bool m_bLockPage = false;

	CPPageQuick           m_quick;
	CPPageDesign          m_design;
	CPPagePlayer          m_player;
	CPPageFormats         m_formats;
	CPPageAccelTbl        m_acceltbl;
	CPPageMouse           m_mouse;
	CPPageLogo            m_logo;
	CPPageInterface       m_interface;
	CPPageOSD             m_osd;
	CPPageWindowSize      m_windowsize;
	CPPageWebServer       m_webserver;
	CPPagePlayback        m_playback;
	CPPageDVD             m_dvd;
	CPPageCapture         m_tuner;
	CPPageYoutube         m_youtube;
	CPPageVideo           m_video;
	CPPageColor           m_color;
	CPPageSync            m_sync;
	CPPageFullscreen      m_fullscreen;
	CPPageAudio           m_audio;
	CPPageSoundProcessing m_soundprocessing;
	CPPageSubtitles       m_subtitles;
	CPPageSubRend         m_subMisc;
	CPPageSubStyle        m_substyle;
	CPPageInternalFilters m_internalfilters;
	CPPageExternalFilters m_externalfilters;
	CPPageFiltersPriority m_filterspriority;
	CPPageMisc            m_misc;
	CPPageProfiles        m_profiles;

	struct page_info_t {
		CPPageBase* pPage;
		std::function<std::unique_ptr<CPPageBase>()> create; // another object of the same class
		bool bExpert; // hidden in the simple view
		int  changes;
	};
	std::vector<page_info_t> m_pageInfos;
	int m_shownPage = -1; // this page is visible in the tree of the simple view although it is hidden normally

	template <class T>
	void AddOptionsPage(T& page, const bool bExpert = false)
	{
		m_pageInfos.push_back({ &page, [] { return std::unique_ptr<CPPageBase>(DNew T); }, bExpert, 0 });
		AddPage(&page);
	}
	virtual BOOL IsPageInTree(int nPage) override;
	void BuildTree();

	CTreeCtrl* CreatePageTreeObject();
	TreePropSheet::CPropPageFrame* CreatePageFrame();

	// larger font for the sheet and its pages
	static int s_nFontPercent;
	static PFNPROPSHEETCALLBACK s_pfnCallback;
	static int CALLBACK SheetCallback(HWND hWnd, UINT uMsg, LPARAM lParam);
	std::vector<std::vector<BYTE>> m_pageTemplates;
	virtual void BuildPropPageArray();

	// one row of images for each page_image_t
	CImageList m_pageImages;
	int m_nBaseIconSize = 18; // 18/96 inch
	int m_nIconSize = 18;     // with the size of the window
	void CreatePageImages();

	CEdit m_edSearch;
	CFont m_fontTree;
	CFont m_fontSheet;
	LOGFONTW m_lfTree  = {}; // fonts of the smallest size
	LOGFONTW m_lfSheet = {};
	std::vector<option_hit_t> m_pageTexts; // all texts for the search
	COptionsHitList m_hitList{ this };
	COptionsRing m_ring;
	TreePropSheet::CPropPageFrameDefault* m_pPageFrame = nullptr;
	void LoadPageTexts();
	void Search();

	COptionsSegments m_viewMode; // simple or expert
	COptionsInfo m_info;
	CButton m_btnReset;
	CButton m_btnUndo;
	int m_changes = -1;
	int m_resetPage = -1;
	COLORREF m_clrLastAccent = 0;
	void CreateExtras();
	void SetViewMode(const bool bExpert);
	void UpdateChanges();
	void UpdateInfo();

	// The window can be enlarged. The positions are the ones of the smallest size.
	struct layout_t {
		CSize client;
		CSize window;
		CRect tree;
		CRect search;
		CRect frame;
		CRect page;
		CRect info;
		CRect mode;
		CRect reset;
		CRect undo;
		int   caption = 0;
		std::vector<std::pair<UINT, CRect>> buttons;
	} m_base;
	double m_zoom = 1.0; // size of the controls and texts, it depends on the size of the window
	double CalcZoom(const CSize& client) const;
	void   SetZoom(const double zoom);
	bool  m_bResizable = false;
	CRect m_rcPage;
	COptionsSide m_side;
	UINT m_sidePage    = 0;
	UINT m_sideControl = 0;
	int  ScaleUnits(const int value) const; // 1/96 inch
	void InitResizing();
	void UpdateSheetLayout();
	void UpdateTreeItemHeight();
	CRect GetGripRect() const;
	CStringW GetOptionTitle(const int page, const UINT control);

public:
	CPPageSheet(LPCWSTR pszCaption, CWnd* pParentWnd, UINT idPage = 0);
	virtual ~CPPageSheet();
	afx_msg void OnContextMenu(CWnd *pWnd, CPoint point);

	void LockPage() {m_bLockPage = true;};
	enum page_image_t {
		PAGE_IMAGE_TEXT,
		PAGE_IMAGE_ACCENT,
		PAGE_IMAGE_SELECTED,
		PAGE_IMAGE_COUNT
	};
	bool DrawPageIcon(CDC* pDC, const CPoint& pt, int page = -1, const page_image_t image = PAGE_IMAGE_ACCENT);
	bool IsPageChanged(const int page) const { return page >= 0 && page < (int)m_pageInfos.size() && m_pageInfos[page].changes > 0; }

	// for the pages, pPage is any page of the sheet
	static CPPageBase* FindPage(CWnd* pPage, const UINT id);
	static void JumpTo(CWnd* pPage, const UINT id, const UINT control);
	static void RefreshColors(CWnd* pPage);

	void OpenHit(const option_hit_t& hit);
	void CloseSearch();
	int GetIconSize() const { return m_nIconSize; }
	bool IsResizable() const { return !m_bLockPage; }
	const CRect& GetPageRect() const { return m_rcPage; }
	double GetZoom() const { return m_zoom; }
	CSize GetBasePageSize() const { return m_base.page.Size(); }
protected:
	DECLARE_MESSAGE_MAP()
public:
	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	afx_msg void OnSearchChange();
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg void OnUndo();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnGetMinMaxInfo(MINMAXINFO* lpMMI);
	afx_msg LRESULT OnNcHitTest(CPoint point);
	afx_msg void OnDestroy();
	afx_msg void OnReset();
	afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
	afx_msg BOOL OnEraseBkgnd(CDC* pDC);
};
