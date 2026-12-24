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
#include "MainFrm.h"
#include "DSUtil/DXVAState.h"
#include "DSUtil/FileHandle.h"
#include "WicUtils.h"
#include "PlayerToolBar.h"

constexpr auto ID_GPU = 99999999;

// CPlayerToolBar

typedef HRESULT (__stdcall * SetWindowThemeFunct)(HWND hwnd, LPCWSTR pszSubAppName, LPCWSTR pszSubIdList);

IMPLEMENT_DYNAMIC(CPlayerToolBar, CToolBar)

CPlayerToolBar::CPlayerToolBar(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
	, m_tileBar(pMainFrame)
{
	bool ok = m_svgToolbar.Load(::GetProgramDir() + L"toolbar.svg");
	if (ok) {
		int w, h;
		ok = m_svgToolbar.GetOriginalSize(w, h);
		if (!ok || (w != h * 15 && w != h * 16)) {
			DLog(L"CPlayerToolBar::CPlayerToolBar() Incorrect toolbar.svg");
			m_svgToolbar.Clear();
		}
	}
	m_bUserIcons = m_svgToolbar.IsLoad();
}

CPlayerToolBar::~CPlayerToolBar()
{
	if (m_hGPUIcon) {
		DestroyIcon(m_hGPUIcon);
	}
}

struct HLS {
	double H, L, S;

	HLS(const RGBQUAD& rgb) {
		double R = rgb.rgbRed / 255.0;
		double G = rgb.rgbGreen / 255.0;
		double B = rgb.rgbBlue / 255.0;
		double max = std::max({ R, G, B });
		double min = std::min({ R, G, B });

		L = (max + min) / 2.0;

		if (max == min) {
			S = H = 0.0;
		} else {
			double d = max - min;

			S = (L < 0.5) ? (d / (max + min)) : (d / (2.0 - max - min));

			if (R == max) {
				H = (G - B) / d;
			} else if (G == max) {
				H = 2.0 + (B - R) / d;
			} else { // if (B == max)
				H = 4.0 + (R - G) / d;
			}
			H /= 6.0;
			if (H < 0.0) {
				H += 1.0;
			}
		}
	}

	RGBQUAD toRGBQUAD() {
		RGBQUAD rgb;
		rgb.rgbReserved = 255;

		if (S == 0.0) {
			rgb.rgbRed = rgb.rgbGreen = rgb.rgbBlue = BYTE(L * 255);
		} else {
			auto hue2rgb = [](double p, double q, double h) {
				if (h < 0.0) {
					h += 1.0;
				} else if (h > 1.0) {
					h -= 1.0;
				}

				if (h < 1.0 / 6.0) {
					return p + (q - p) * 6.0 * h;
				} else if (h < 0.5) {
					return q;
				} else if (h < 2.0 / 3.0) {
					return p + (q - p) * (2.0 / 3.0 - h) * 6.0;
				}
				return p;
			};

			double q = (L < 0.5) ? (L * (1 + S)) : (L + S - L * S);
			double p = 2 * L - q;

			rgb.rgbRed = BYTE(hue2rgb(p, q, H + 1.0 / 3.0) * 255);
			rgb.rgbGreen = BYTE(hue2rgb(p, q, H) * 255);
			rgb.rgbBlue = BYTE(hue2rgb(p, q, H - 1.0 / 3.0) * 255);
		}

		return rgb;
	}
};

void CPlayerToolBar::SwitchTheme()
{
	CAppSettings& s = AfxGetAppSettings();

	CToolBarCtrl& tb = GetToolBarCtrl();
	m_nButtonHeight = 16;

	if (m_imgListActive.GetSafeHandle()) {
		m_imgListActive.DeleteImageList();
	}

	if (m_imgListDisabled.GetSafeHandle()) {
		m_imgListDisabled.DeleteImageList();
	}

	if (m_nUseDarkTheme != (int)s.bUseDarkTheme) {
		VERIFY(LoadToolBar(IDB_PLAYERTOOLBAR));

		ModifyStyleEx(WS_EX_LAYOUTRTL, WS_EX_NOINHERITLAYOUT);

		tb.SetExtendedStyle(TBSTYLE_EX_DRAWDDARROWS);
		tb.DeleteButton(1);
		tb.DeleteButton(tb.GetButtonCount() - 1);
		tb.DeleteButton(tb.GetButtonCount() - 1);

		SetMute(s.fMute);

		UINT styles[] = {
			TBBS_CHECKGROUP, TBBS_CHECKGROUP,
			TBBS_SEPARATOR,
			TBBS_BUTTON, TBBS_BUTTON, TBBS_BUTTON, TBBS_BUTTON,
			TBBS_SEPARATOR,
			TBBS_BUTTON,
			TBBS_BUTTON,
			TBBS_SEPARATOR,
			TBBS_SEPARATOR,
			TBBS_CHECKBOX,
		};

		for (unsigned i = 0; i < std::size(styles); i++) {
			SetButtonStyle(i, styles[i] | TBBS_DISABLED);
		}

		// The audio language button is replaced by the playlist button.
		UINT nID, nStyle;
		int iImage;
		GetButtonInfo(8, nID, nStyle, iImage);
		SetButtonInfo(8, ID_VIEW_PLAYLIST, TBBS_CHECKBOX, iImage);

		m_nUseDarkTheme = (int)s.bUseDarkTheme;
	}

	if (HMODULE h = LoadLibraryW(L"uxtheme.dll")) {
		SetWindowThemeFunct pfSetWindowTheme = (SetWindowThemeFunct)GetProcAddress(h, "SetWindowTheme");

		if (pfSetWindowTheme) {
			if (s.bUseDarkTheme) {
				pfSetWindowTheme(m_hWnd, L" ", L" ");
			} else {
				pfSetWindowTheme(m_hWnd, L"Explorer", nullptr);
			}
		}

		FreeLibrary(h);
	}

	if (s.bUseDarkTheme) {
		COLORSCHEME cs = { sizeof(COLORSCHEME) };
		cs.clrBtnHighlight = 0x0046413c;
		cs.clrBtnShadow    = 0x0037322d;

		tb.SetColorScheme(&cs);
		tb.SetIndent(5);
	} else {
		COLORSCHEME cs = { sizeof(COLORSCHEME) };
		cs.clrBtnHighlight = GetSysColor(COLOR_BTNFACE);
		cs.clrBtnShadow    = GetSysColor(COLOR_BTNSHADOW);

		tb.SetColorScheme(&cs);
		tb.SetIndent(0);
	}

	HRESULT hr = E_FAIL;
	HBITMAP hBitmap = nullptr;
	UINT width, height;

	// load toolbar image
	if (s.bUseDarkTheme && m_svgToolbar.IsLoad()) {
		int w = 0;
		int h = m_pMainFrame->ScaleY(s.iToolbarSize);
		hBitmap = m_svgToolbar.Rasterize(w, h);
		if (hBitmap) {
			hr = S_OK;
			width = w;
			height = h;

			if (!m_bUserIcons) {
				TintPlayIcons(hBitmap, w, h, s.clrAccent);
			}
		}
	}

	if (!hBitmap) {
		CComPtr<IWICBitmap> pBitmap;
		// don't use premultiplied alpha here
		hr = WicLoadImage(&pBitmap, false, (::GetProgramDir() + L"toolbar.png").GetString());
		if (SUCCEEDED(hr)) {
			hr = pBitmap->GetSize(&width, &height);
			if (width != height * 15 && width != height * 16) {
				hr = E_INVALIDARG;
			}
		}
		if (SUCCEEDED(hr)) {
			hr = WicCreateHBitmap(hBitmap, pBitmap);
		}
		pBitmap.Release();

		if (FAILED(hr) && s.bUseDarkTheme) {
			bool ok = m_svgToolbar.Load(IDF_SVG_TOOLBAR);
			if (ok) {
				int w = 0;
				int h = m_pMainFrame->ScaleY(s.iToolbarSize);
				hBitmap = m_svgToolbar.Rasterize(w, h);
				if (hBitmap) {
					hr = S_OK;
					width = w;
					height = h;

					TintPlayIcons(hBitmap, w, h, s.clrAccent);
				}
			}
		}
	}

	if (SUCCEEDED(hr)) {
		CBitmap bmp;
		bmp.Attach(hBitmap);

		SetSizes({ (LONG)height + 7, (LONG)height + 6 }, SIZE{ (LONG)height, (LONG)height });
		VERIFY(m_imgListActive.Create(height, height, ILC_COLOR32 | ILC_MASK, 1, 0));
		VERIFY(m_imgListActive.Add(&bmp, nullptr) != -1);

		m_nButtonHeight = height;

		const UINT bitmapsize = width * height * 4;

		BYTE* bmpBuffer = (BYTE*)GlobalAlloc(GMEM_FIXED, bitmapsize);
		if (bmpBuffer) {
			DWORD dwValue = bmp.GetBitmapBits(bitmapsize, bmpBuffer);
			if (dwValue) {
				auto adjustBrightness = [](BYTE c, double p) {
					int cAdjusted;
					if (c == 0 && p > 1.0) {
						cAdjusted = std::lround((p - 1.0) * 255);
					} else {
						cAdjusted = std::lround(c * p);
					}

					return BYTE(std::min(cAdjusted, 255));
				};

				BYTE* bits = bmpBuffer;
				for (UINT y = 0; y < height; y++, bits += width*4) {
					RGBQUAD* p = reinterpret_cast<RGBQUAD*>(bits);
					for (UINT x = 0; x < width; x++) {
						HLS hls(p[x]);
						hls.S = 0.0; // Make the color gray

						RGBQUAD rgb = hls.toRGBQUAD();
						p[x].rgbRed = BYTE(adjustBrightness(rgb.rgbRed, 0.55) * p[x].rgbReserved / 255);
						p[x].rgbGreen = BYTE(adjustBrightness(rgb.rgbGreen, 0.55) * p[x].rgbReserved / 255);
						p[x].rgbBlue = BYTE(adjustBrightness(rgb.rgbBlue, 0.55) * p[x].rgbReserved / 255);
					}
				}

				CBitmap bmpDisabled;
				bmpDisabled.CreateBitmap(width, height, 1, 32, bmpBuffer);

				VERIFY(m_imgListDisabled.Create(height, height, ILC_COLOR32 | ILC_MASK, 1, 0));
				VERIFY(m_imgListDisabled.Add(&bmpDisabled, nullptr) != 1);
			}

			GlobalFree((HGLOBAL)bmpBuffer);
		}

		DeleteObject(hBitmap);
		hBitmap = nullptr;
	}

	// load GPU/DXVA indicator
	if (s.bUseDarkTheme) {
		if (m_hGPUIcon) {
			DestroyIcon(m_hGPUIcon);
			m_hGPUIcon = nullptr;
		}
		m_nGPUIconWidth = m_nGPUIconHeight = 0;

		if (m_imgListActive.GetImageCount() == 16) {
			m_hGPUIcon = m_imgListActive.ExtractIconW(15);
			m_nGPUIconWidth = height;
			m_nGPUIconHeight = height;
		}
		else {
			CSvgImage svgImage;
			if (svgImage.Load(IDF_SVG_GPU_INDICATOR)) {
				int w = 0;
				int h = height;
				hBitmap = svgImage.Rasterize(w, h);
				if (hBitmap) {
					CImageList imgListDXVAIcon;
					imgListDXVAIcon.Create(w, h, ILC_COLOR32 | ILC_MASK, 1, 0);
					ImageList_Add(imgListDXVAIcon.GetSafeHandle(), hBitmap, nullptr);

					m_hGPUIcon = imgListDXVAIcon.ExtractIconW(0);
					m_nGPUIconWidth = w;
					m_nGPUIconHeight = h;

					DeleteObject(hBitmap);
				}
			}
		}
	}

	if (!s.bUseDarkTheme && !m_imgListActive.GetSafeHandle()) {
		static COLORMAP cmActive[] = {
			0x00c0c0c0, 0x00ff00ff //background = transparency mask
		};

		static COLORMAP cmDisabled[] = {
			0x00000000, 0x00A0A0A0, //button_face -> black to gray
			0x00c0c0c0, 0x00ff00ff  //background = transparency mask
		};

		auto CreateImageList = [](CImageList& imageList, LPCOLORMAP colorMap, const int mapSize) {
			CBitmap bm;
			VERIFY(bm.LoadMappedBitmap(IDB_PLAYERTOOLBAR, CMB_MASKED, colorMap, mapSize));
			BITMAP bmInfo;
			VERIFY(bm.GetBitmap(&bmInfo));
			VERIFY(imageList.Create(bmInfo.bmHeight, bmInfo.bmHeight, bmInfo.bmBitsPixel | ILC_MASK, 1, 0));
			VERIFY(imageList.Add(&bm, RGB(255, 0, 255)) != -1);
		};

		CreateImageList(m_imgListActive, cmActive, std::size(cmActive));
		CreateImageList(m_imgListDisabled, cmDisabled, std::size(cmDisabled));
	}

	m_clrIconAccent = s.clrAccent;

	tb.SetImageList(&m_imgListActive);
	tb.SetDisabledImageList(&m_imgListDisabled);

	if (::IsWindow(m_volctrl.GetSafeHwnd())) {
		m_volctrl.Invalidate();
	}

	OAFilterState fs = m_pMainFrame->GetMediaState();

	TBBUTTONINFOW bi;
	bi.cbSize = sizeof(bi);
	bi.dwMask = TBIF_IMAGE;

	if (fs == State_Running) {
		bi.iImage = 1;
	} else {
		bi.iImage = 0;
	}

	tb.SetButtonInfo(ID_PLAY_PLAY, &bi);
}

BOOL CPlayerToolBar::Create(CWnd* pParentWnd)
{
	VERIFY(__super::CreateEx(pParentWnd,
		   TBSTYLE_FLAT | TBSTYLE_TRANSPARENT | TBSTYLE_AUTOSIZE | TBSTYLE_CUSTOMERASE,
		   WS_CHILD | WS_VISIBLE | CBRS_ALIGN_BOTTOM | CBRS_TOOLTIPS));

	m_volctrl.Create(this);
	m_volctrl.SetRange(0, 100);

	m_nUseDarkTheme = 2; // needed for the first call SwitchTheme()
	m_bMute = false;

	SwitchTheme();
	SetColor();
	UpdateBarStyle();

	return TRUE;
}

BOOL CPlayerToolBar::PreCreateWindow(CREATESTRUCT& cs)
{
	VERIFY(__super::PreCreateWindow(cs));

	m_dwStyle &= ~CBRS_BORDER_TOP;
	m_dwStyle &= ~CBRS_BORDER_BOTTOM;

	return TRUE;
}

void CPlayerToolBar::SetMute(bool fMute)
{
	TBBUTTONINFOW bi;
	bi.cbSize = sizeof(bi);
	bi.dwMask = TBIF_IMAGE;
	bi.iImage = fMute ? 13 : 12;

	GetToolBarCtrl().SetButtonInfo(ID_VOLUME_MUTE, &bi);

	AfxGetAppSettings().fMute = fMute;
}

bool CPlayerToolBar::IsMuted()
{
	TBBUTTONINFOW bi;
	bi.cbSize = sizeof(bi);
	bi.dwMask = TBIF_IMAGE;

	GetToolBarCtrl().GetButtonInfo(ID_VOLUME_MUTE, &bi);

	return (bi.iImage == 13);
}

int CPlayerToolBar::GetVolume()
{
	int volume = m_volctrl.GetPos(), type = 0;

	if (volume < 1 && !m_bMute) {
		if (!IsMuted()) {
			type++;
		}
		m_bMute = true;
	} else if (IsMuted() && volume > 0 && m_bMute) {
		type++;
		m_bMute = false;
	}

	/*
	if (type) {
		OnVolumeMute(0);
		SendMessageW(WM_COMMAND, ID_VOLUME_MUTE);
	}
	*/

	if (IsMuted() || volume < 1) {
		volume = -10000;
	} else {
		volume = std::min((int)(4000 * log10(volume / 100.0f)), 0);
	}

	return volume;
}

int CPlayerToolBar::GetMinWidth()
{
	if (m_bTileBar) {
		return m_tileBar.GetMinWidth();
	}
	return m_nButtonHeight * 12 + 155 + m_nWidthIncrease;
}

void CPlayerToolBar::SetVolume(int volume)
{
	m_volctrl.SetPosInternal(volume);
}

void CPlayerToolBar::ScaleToolbar()
{
	if (AfxGetAppSettings().bUseDarkTheme) {
		m_volctrl.m_nUseDarkTheme = 1;

		m_nUseDarkTheme = 2;
		SwitchTheme();

		OnInitialUpdate();
	}
}

void CPlayerToolBar::SetColor()
{
	const auto& s = AfxGetAppSettings();
	if (s.bUseDarkTheme) {
		int R, G, B;

		if (m_pMainFrame->m_BackGroundGradient.Size()) {
			ThemeRGB(s.nThemeRed, s.nThemeGreen, s.nThemeBlue, m_crBackground.R, m_crBackground.G, m_crBackground.B);
		} else {
			ThemeRGB(50, 55, 60, R, G, B);
			tvBackground[0] = { 0, 0, COLOR16(R * 256), COLOR16(G * 256), COLOR16(B * 256), 255 * 256 };
			ThemeRGB(20, 25, 30, R, G, B);
			tvBackground[1] = { 0, 0, COLOR16(R * 256), COLOR16(G * 256), COLOR16(B * 256), 255 * 256 };
		}

		m_penFrHot.DeleteObject();
		m_penFrHot.CreatePen(PS_SOLID, 0, 0x00E9E9E9);

		if (::IsWindow(m_hWnd)) {
			if (m_clrIconAccent != s.clrAccent) {
				SwitchTheme(); // recreate the icons with the new accent color
			}
			Invalidate();
		}
	}
}

bool CPlayerToolBar::UpdateBarStyle()
{
	if (!::IsWindow(m_hWnd)) {
		return false;
	}

	const bool bTileBar = UseTileBar() && m_tileBar.CreateBar(this);
	const int nBarSize = AfxGetAppSettings().nBarSize;
	if (m_bTileBar == bTileBar && (!bTileBar || m_nBarSize == nBarSize)) {
		return false;
	}
	m_bTileBar = bTileBar;
	m_nBarSize = nBarSize;

	// the toolbar must not draw over the tile bar
	ModifyStyle(bTileBar ? 0 : WS_CLIPCHILDREN, bTileBar ? WS_CLIPCHILDREN : 0);
	m_volctrl.ShowWindow(bTileBar ? SW_HIDE : SW_SHOWNA);
	if (m_tileBar.m_hWnd) {
		m_tileBar.SetTime(m_strDisplayTime);
		m_tileBar.ShowWindow(bTileBar ? SW_SHOWNA : SW_HIDE);
	}
	OnInitialUpdate();
	Invalidate();

	return true;
}

CSize CPlayerToolBar::CalcFixedLayout(BOOL bStretch, BOOL bHorz)
{
	CSize size = __super::CalcFixedLayout(bStretch, bHorz);
	if (m_bTileBar) {
		size.cy = CPlayerTileBar::GetHeight(m_pMainFrame);
	}
	return size;
}

void CPlayerToolBar::TintPlayIcons(HBITMAP hBitmap, const int width, const int height, const COLORREF color)
{
	// "Play" and "Pause" are the first two icons
	const size_t size = (size_t)width * height;
	std::unique_ptr<RGBQUAD[]> pixels(new(std::nothrow) RGBQUAD[size]);
	const LONG bytes = (LONG)(size * sizeof(RGBQUAD));

	if (!pixels || ::GetBitmapBits(hBitmap, bytes, pixels.get()) != bytes) {
		return;
	}

	for (int y = 0; y < height; y++) {
		RGBQUAD* line = pixels.get() + (size_t)y * width;
		for (int x = 0; x < std::min(height * 2, width); x++) {
			line[x].rgbRed   = GetRValue(color);
			line[x].rgbGreen = GetGValue(color);
			line[x].rgbBlue  = GetBValue(color);
		}
	}

	::SetBitmapBits(hBitmap, bytes, pixels.get());
}

void CPlayerToolBar::DrawButtonFace(CDC& dc, CRect r, const UINT itemState)
{
	// flat buttons, only the hovered or pressed one is filled
	if (itemState & CDIS_DISABLED) {
		return;
	}

	r.DeflateRect(1, 1);
	if (itemState & CDIS_SELECTED) {
		dc.FillSolidRect(r, ThemeRGB(70, 78, 86));
	} else if (itemState & CDIS_HOT) {
		dc.FillSolidRect(r, ThemeRGB(45, 52, 59));
	}
}

CRect CPlayerToolBar::GetDisplayRect()
{
	CRect r;
	GetItemRect(7, &r);
	r.DeflateRect(8, 1);

	return r;
}

void CPlayerToolBar::DrawDisplay(CDC& dc)
{
	const CRect r = GetDisplayRect();
	if (r.Width() < r.Height() * 2 || r.Height() < 8) {
		return; // not enough space
	}

	const int cx = r.Width();
	const int cy = r.Height();

	if (m_nDisplayFontHeight != cy) {
		m_nDisplayFontHeight = cy;
		m_fontDisplayTime.DeleteObject();
		m_fontDisplayInfo.DeleteObject();
		m_fontDisplayTime.CreateFontW(-cy * 58 / 100, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
		m_fontDisplayInfo.CreateFontW(-std::max(cy * 36 / 100, 11), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
	}

	CDC memdc;
	memdc.CreateCompatibleDC(&dc);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&dc, cx, cy);
	CBitmap* pOldBitmap = memdc.SelectObject(&bitmap);

	memdc.FillSolidRect(0, 0, cx, cy, RGB(12, 15, 17));
	memdc.SetBkMode(TRANSPARENT);
	memdc.SetTextColor(AfxGetAppSettings().clrAccent);

	const int margin = std::max(cy / 4, 4);
	CRect rcText(margin, 0, cx - margin, cy);

	CFont* pOldFont = memdc.SelectObject(&m_fontDisplayTime);
	int timeWidth = memdc.GetTextExtent(m_strDisplayTime).cx;
	if (timeWidth > rcText.Width()) {
		// show only the position when the duration does not fit
		const int pos = m_strDisplayTime.Find(L" / ");
		const CString strShort = pos > 0 ? m_strDisplayTime.Left(pos) : m_strDisplayTime;
		memdc.DrawTextW(strShort, rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
	} else {
		memdc.DrawTextW(m_strDisplayTime, rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

		memdc.SelectObject(&m_fontDisplayInfo);
		if (timeWidth + margin * 2 + memdc.GetTextExtent(m_strDisplayInfo).cx <= rcText.Width()) {
			memdc.DrawTextW(m_strDisplayInfo, rcText, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		}
	}

	dc.BitBlt(r.left, r.top, cx, cy, &memdc, 0, 0, SRCCOPY);

	memdc.SelectObject(pOldFont);
	memdc.SelectObject(pOldBitmap);
}

void CPlayerToolBar::UpdateDisplay(const CString& strTime)
{
	CString strInfo;
	if (!strTime.IsEmpty()) {
		strInfo = m_strDisplayInfo;
		if (strInfo.IsEmpty()) {
			const CSize size = m_pMainFrame->GetVideoSize();
			if (size.cx > 0 && size.cy > 0) {
				strInfo.Format(L"%d\u00D7%d", size.cx, size.cy);
			}
		}
	}

	if (strTime == m_strDisplayTime && strInfo == m_strDisplayInfo) {
		return;
	}

	m_strDisplayTime = strTime;
	m_strDisplayInfo = strInfo;

	if (m_bTileBar) {
		m_tileBar.SetTime(strTime);
	} else if (::IsWindow(m_hWnd) && IsWindowVisible() && AfxGetAppSettings().bUseDarkTheme) {
		// draw directly, invalidating the toolbar would flicker
		CClientDC dc(this);
		DrawDisplay(dc);
	}
}

BEGIN_MESSAGE_MAP(CPlayerToolBar, CToolBar)
	ON_NOTIFY_REFLECT(NM_CUSTOMDRAW, OnCustomDraw)
	ON_WM_SIZE()
	ON_MESSAGE_VOID(WM_INITIALUPDATE, OnInitialUpdate)
	ON_COMMAND_EX(ID_VOLUME_MUTE, OnVolumeMute)
	ON_UPDATE_COMMAND_UI(ID_VOLUME_MUTE, OnUpdateVolumeMute)

	ON_COMMAND_EX(ID_PLAY_PAUSE, OnPause)
	ON_COMMAND_EX(ID_PLAY_PLAY, OnPlay)
	ON_COMMAND_EX(ID_PLAY_STOP, OnStop)
	ON_COMMAND_EX(ID_FILE_CLOSEMEDIA, OnStop)

	ON_COMMAND_EX(ID_VOLUME_UP, OnVolumeUp)
	ON_COMMAND_EX(ID_VOLUME_DOWN, OnVolumeDown)

	ON_WM_NCPAINT()
	ON_WM_LBUTTONDOWN()
	ON_WM_RBUTTONDOWN()
	ON_NOTIFY_EX_RANGE(TTN_NEEDTEXTW, 0, 0xFFFF, OnToolTipNotify)
	ON_WM_MOUSEMOVE()

	ON_UPDATE_COMMAND_UI(ID_NAVIGATE_SUBTITLES, OnUpdateSubtitle)
END_MESSAGE_MAP()

// CPlayerToolBar message handlers

void CPlayerToolBar::OnUpdateSubtitle(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(m_bSubtitleEnable);
}

void CPlayerToolBar::OnCustomDraw(NMHDR *pNMHDR, LRESULT *pResult)
{
	LPNMTBCUSTOMDRAW pTBCD = reinterpret_cast<LPNMTBCUSTOMDRAW>(pNMHDR);
	LRESULT lr = CDRF_DODEFAULT;

	const auto& s = AfxGetAppSettings();
	const auto bGPUIconShow = (m_pMainFrame->GetMediaState() != -1) && DXVAState::GetState() && m_hGPUIcon;
	if (!bGPUIconShow) {
		m_bGPUIconShow = false;
	}

	static const int sep[] = {2, 7, 10, 11};

	if (s.bUseDarkTheme) {
		GRADIENT_RECT gr = { 0, 1 };

		switch(pTBCD->nmcd.dwDrawStage)
		{
		case CDDS_PREERASE:
			m_volctrl.Invalidate();
			lr = CDRF_SKIPDEFAULT;
			break;
		case CDDS_PREPAINT: {
				CDC dc;
				dc.Attach(pTBCD->nmcd.hdc);

				CRect r;
				GetClientRect(&r);

				if (m_pMainFrame->m_BackGroundGradient.Size()) {
					m_pMainFrame->m_BackGroundGradient.Paint(&dc, r, 21, s.nThemeBrightness, m_crBackground.R, m_crBackground.G, m_crBackground.B);
				} else {
					tvBackground[0].x = r.left; tvBackground[0].y = r.top;
					tvBackground[1].x = r.right; tvBackground[1].y = r.bottom;
					dc.GradientFill(tvBackground, 2, &gr, 1, GRADIENT_FILL_RECT_V);
				}

				dc.Detach();
			}
			lr |= CDRF_NOTIFYITEMDRAW;
			lr |= CDRF_NOTIFYPOSTPAINT;
			break;
		case CDDS_POSTPAINT: {
				CDC dc;
				dc.Attach(pTBCD->nmcd.hdc);
				DrawDisplay(dc);
				dc.Detach();
			}
			break;
		case CDDS_ITEMPREPAINT:
			if (pTBCD->nmcd.dwItemSpec) { // not a separator
				CDC dc;
				dc.Attach(pTBCD->nmcd.hdc);
				DrawButtonFace(dc, pTBCD->nmcd.rc, pTBCD->nmcd.uItemState);
				if (pTBCD->nmcd.dwItemSpec == ID_VIEW_PLAYLIST && (pTBCD->nmcd.uItemState & CDIS_CHECKED)) {
					// the playlist is switched on
					CRect r(pTBCD->nmcd.rc);
					r.DeflateRect(r.Width() / 4, 0);
					r.top = r.bottom - std::max(2, r.Height() / 14);
					dc.FillSolidRect(r, s.clrAccent);
				}
				dc.Detach();
			}

			lr |= TBCDRF_NOETCHEDEFFECT;
			lr |= TBCDRF_NOBACKGROUND;
			lr |= TBCDRF_NOEDGES;
			lr |= TBCDRF_NOOFFSET;

			lr |= CDRF_NOTIFYPOSTPAINT;
			lr |= CDRF_NOTIFYITEMDRAW;
			break;
		case CDDS_ITEMPOSTPAINT:
			CDC dc;
			dc.Attach(pTBCD->nmcd.hdc);

			CRect r(pTBCD->nmcd.rc);

			for (size_t j = 0; j < std::size(sep); j++) {
				GetItemRect(sep[j], &r);

				if (m_pMainFrame->m_BackGroundGradient.Size()) {
					m_pMainFrame->m_BackGroundGradient.Paint(&dc, r, 21, s.nThemeBrightness, m_crBackground.R, m_crBackground.G, m_crBackground.B);
				} else {
					tvBackground[0].x = r.left; tvBackground[0].y = r.top;
					tvBackground[1].x = r.right; tvBackground[1].y = r.bottom;
					dc.GradientFill(tvBackground, 2, &gr, 1, GRADIENT_FILL_RECT_V);
				}
			}

			if (bGPUIconShow) {
				CRect rSub;
				GetItemRect(10, &rSub);

				CRect rVolume;
				GetItemRect(12, &rVolume);

				m_bGPUIconShow = false;
				m_GPUIconRect.SetRectEmpty();

				if (rSub.right < rVolume.left - m_nGPUIconWidth) {
					m_bGPUIconShow = true;

					const int xLeft = rVolume.left - 8 - m_nGPUIconWidth;
					const int yTop  = r.CenterPoint().y - (m_nGPUIconHeight / 2);
					m_GPUIconRect.SetRect(xLeft, yTop, xLeft + m_nGPUIconWidth, yTop + m_nGPUIconHeight);

					DrawIconEx(dc.m_hDC, xLeft, yTop, m_hGPUIcon, 0, 0, 0, nullptr, DI_NORMAL);
				}
			}

			dc.Detach();

			lr |= CDRF_SKIPDEFAULT;
			break;
		}
	} else {
		switch(pTBCD->nmcd.dwDrawStage)
		{
		case CDDS_PREERASE:
			m_volctrl.Invalidate();
			lr = CDRF_SKIPDEFAULT;
			break;
		case CDDS_PREPAINT: {
				CDC dc;
				dc.Attach(pTBCD->nmcd.hdc);
				CRect r;
				GetClientRect(&r);
				dc.FillSolidRect(r, GetSysColor(COLOR_BTNFACE));
				dc.Detach();
			}
			lr |= CDRF_NOTIFYITEMDRAW;
			break;
		case CDDS_ITEMPREPAINT:
			lr |= CDRF_NOTIFYPOSTPAINT;
			lr |= CDRF_NOTIFYITEMDRAW;
			break;
		case CDDS_ITEMPOSTPAINT:
			CDC dc;
			dc.Attach(pTBCD->nmcd.hdc);
			CRect r;

			for (size_t j = 0; j < std::size(sep); j++) {
				GetItemRect(sep[j], &r);
				dc.FillSolidRect(r, GetSysColor(COLOR_BTNFACE));
			}

			dc.Detach();

			lr |= CDRF_SKIPDEFAULT;
			break;
		}
	}

	*pResult = lr;
}

void CPlayerToolBar::OnSize(UINT nType, int cx, int cy)
{
	__super::OnSize(nType, cx, cy);

	OnInitialUpdate();
}

void CPlayerToolBar::OnInitialUpdate()
{
	if (!::IsWindow(m_volctrl.m_hWnd)) {
		return;
	}

	if (m_bTileBar) {
		if (m_nUseDarkTheme != (int)AfxGetAppSettings().bUseDarkTheme) {
			SwitchTheme();
		}
		CRect rcClient;
		GetClientRect(&rcClient);
		m_tileBar.MoveWindow(rcClient);
		return;
	}

	m_nWidthIncrease = 0;

	CRect r, br, vr2;

	GetClientRect(&r);
	br = GetBorders();

	const int offset_right = 6;
	int offset = 60;
	if (AfxGetAppSettings().bUseDarkTheme) {
		if (r.Height() > 30) {
			offset = (60 + offset_right) * r.Height() / 30 - offset_right;
			m_nWidthIncrease = offset - 60;
		}
		vr2.SetRect(r.right + br.right - offset, r.top, r.right + br.right + offset_right, r.bottom);
	} else {
		vr2.SetRect(r.right + br.right - offset, r.bottom - 25, r.right + br.right + offset_right, r.bottom);
	}

	if (m_nUseDarkTheme != (int)AfxGetAppSettings().bUseDarkTheme) {
		SwitchTheme();
	}

	m_volctrl.MoveWindow(vr2);

	SetButtonInfo(7, GetItemID(7), TBBS_SEPARATOR | TBBS_DISABLED, 48);
	CRect r10, r12;
	GetItemRect(10, &r10);
	GetItemRect(12, &r12);
	int width11 = vr2.left - r10.right - r12.Width();

	if (AfxGetAppSettings().bUseDarkTheme) {
		// Give the free space to the time display, keep only the space for the GPU indicator.
		const int gpuSpace = m_nGPUIconWidth + 16;
		if (width11 > gpuSpace) {
			SetButtonInfo(7, GetItemID(7), TBBS_SEPARATOR | TBBS_DISABLED, 48 + width11 - gpuSpace);
			width11 = gpuSpace;
		}
	}
	SetButtonInfo(11, GetItemID(11), TBBS_SEPARATOR | TBBS_DISABLED, width11);
}

BOOL CPlayerToolBar::OnVolumeMute(UINT nID)
{
	SetMute(!IsMuted());

	if (::IsWindow(m_volctrl.GetSafeHwnd())) {
		m_volctrl.Invalidate();
	}

	return FALSE;
}

void CPlayerToolBar::OnUpdateVolumeMute(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(true);
	pCmdUI->SetCheck(IsMuted());
}

BOOL CPlayerToolBar::OnVolumeUp(UINT nID)
{
	m_volctrl.IncreaseVolume();

	return FALSE;
}

BOOL CPlayerToolBar::OnVolumeDown(UINT nID)
{
	m_volctrl.DecreaseVolume();

	return FALSE;
}

void CPlayerToolBar::OnNcPaint()
{
	CRect	wr, cr;
	CDC*	pDC = CDC::FromHandle(::GetWindowDC(m_hWnd));

	GetClientRect(&cr);
	ClientToScreen(&cr);
	GetWindowRect(&wr);

	cr.OffsetRect(-wr.left, -wr.top);
	wr.OffsetRect(-wr.left, -wr.top);

	pDC->ExcludeClipRect(&cr);

	if (!AfxGetAppSettings().bUseDarkTheme) {
		pDC->FillSolidRect(wr, GetSysColor(COLOR_BTNFACE));
	}

	::ReleaseDC(m_hWnd, pDC->m_hDC);
}

void CPlayerToolBar::OnMouseMove(UINT nFlags, CPoint point)
{
	int i = getHitButtonIdx(point);

	if (i == -1 || (GetButtonStyle(i) & (TBBS_SEPARATOR | TBBS_DISABLED))) {
	} else {
		if (i > 10 || i < 2 || i == 6 || i == 8 || (i < 10 && (m_pMainFrame->IsSomethingLoaded() || m_pMainFrame->IsD3DFullScreenMode()))) {
			::SetCursor(AfxGetApp()->LoadStandardCursor(IDC_HAND));
		}
	}

	__super::OnMouseMove(nFlags, point);
}

BOOL CPlayerToolBar::OnPlay(UINT nID)
{
	OAFilterState fs	= m_pMainFrame->GetMediaState();
	CToolBarCtrl& tb	= GetToolBarCtrl();

	TBBUTTONINFOW bi;
	bi.cbSize = sizeof(bi);
	bi.dwMask = TBIF_IMAGE;

	tb.GetButtonInfo(ID_PLAY_PLAY, &bi);

	if (!bi.iImage) {
		bi.iImage = 1;
	} else {
		bi.iImage = (fs == State_Paused || fs == State_Stopped) ? 1 : 0;
	}

	tb.SetButtonInfo(ID_PLAY_PLAY, &bi);

	return FALSE;
}

BOOL CPlayerToolBar::OnStop(UINT nID)
{
	TBBUTTONINFOW bi;
	bi.cbSize = sizeof(bi);
	bi.dwMask = TBIF_IMAGE;
	bi.iImage = 0;

	GetToolBarCtrl().SetButtonInfo(ID_PLAY_PLAY, &bi);

	return FALSE;
}

BOOL CPlayerToolBar::OnPause(UINT nID)
{
	OAFilterState fs = m_pMainFrame->GetMediaState();

	TBBUTTONINFOW bi;
	bi.cbSize = sizeof(bi);
	bi.dwMask = TBIF_IMAGE;
	bi.iImage = (fs == State_Paused) ? 1 : 0;

	GetToolBarCtrl().SetButtonInfo(ID_PLAY_PLAY, &bi);

	return FALSE;
}

void CPlayerToolBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	OAFilterState fs = m_pMainFrame->GetMediaState();
	int i = getHitButtonIdx(point);

	if (i == 0 && fs != -1) {
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_PLAY_PLAYPAUSE);
	} else if (i == -1 || (GetButtonStyle(i) & (TBBS_SEPARATOR | TBBS_DISABLED))) {
		if (!m_pMainFrame->m_bFullScreen && !m_pMainFrame->IsZoomed()) {
			MapWindowPoints(m_pMainFrame, &point, 1);
			m_pMainFrame->PostMessageW(WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(point.x, point.y));
		}
	} else {
		if (i > 10 || (i < 10 && (m_pMainFrame->IsSomethingLoaded() || m_pMainFrame->IsD3DFullScreenMode()))) {
			::SetCursor(AfxGetApp()->LoadStandardCursor(IDC_HAND));
		}

		__super::OnLButtonDown(nFlags, point);
	}
}

int CPlayerToolBar::getHitButtonIdx(CPoint point)
{
	int hit = -1;
	CRect r;

	for (int i = 0, j = GetToolBarCtrl().GetButtonCount(); i < j; i++) {
		GetItemRect(i, r);

		if (r.PtInRect(point)) {
			hit = i;
			break;
		}
	}

	return hit;
}

BOOL CPlayerToolBar::OnToolTipNotify(UINT id, NMHDR* pNMHDR, LRESULT* pResult)
{
	TOOLTIPTEXTW* pTTT = (TOOLTIPTEXTW*)pNMHDR;
	static CString s_strTipText;

	switch (pNMHDR->idFrom) {
	case ID_PLAY_PLAY:
		s_strTipText = (m_pMainFrame->GetMediaState() == State_Running) ? ResStr(IDS_AG_PAUSE) : ResStr(IDS_AG_PLAY);
		break;
	case ID_PLAY_STOP:
		s_strTipText = ResStr(IDS_AG_STOP) + L" | " + ResStr(IDS_AG_CLOSE);
		break;
	case ID_PLAY_FRAMESTEP:
		s_strTipText = ResStr(IDS_AG_STEP) + L" | " + ResStr(IDS_AG_JUMP_TO);
		break;
	case ID_VOLUME_MUTE:
		{
			TBBUTTONINFOW bi = { sizeof(bi), TBIF_IMAGE };
			GetToolBarCtrl().GetButtonInfo(ID_VOLUME_MUTE, &bi);

			if (bi.iImage == 12) {
				s_strTipText = ResStr(ID_VOLUME_MUTE);
			}
			else if (bi.iImage == 13) {
				s_strTipText = ResStr(ID_VOLUME_MUTE_OFF);
			}
			else if (bi.iImage == 14) {
				s_strTipText = ResStr(ID_VOLUME_MUTE_DISABLED);
			}

			int i = s_strTipText.Find('\n'); // TODO: remove it
			if (i > 0) {
				s_strTipText = s_strTipText.Left(i);
			}
		}
		break;
	case ID_FILE_OPENFILE:
		s_strTipText = ResStr(IDS_AG_OPEN_FILE) + L" | " + ResStr(IDS_RECENT_FILES);
		break;
	case ID_NAVIGATE_SKIPBACK:
		s_strTipText = ResStr(IDS_AG_PREVIOUS) + L" | " + ResStr(IDS_AG_PREVIOUS_FILE);
		break;
	case ID_NAVIGATE_SKIPFORWARD:
		s_strTipText = ResStr(IDS_AG_NEXT) + L" | " + ResStr(IDS_AG_NEXT_FILE);
		break;
	case ID_NAVIGATE_SUBTITLES:
		s_strTipText = ResStr(IDS_AG_SUBTITLELANG) + L" | " + ResStr(IDS_AG_OPTIONS);
		break;
	case ID_VIEW_PLAYLIST:
		s_strTipText = ResStr(IDS_FULLSCREENBAR_PLAYLIST);
		break;
	case ID_GPU:
		s_strTipText = DXVAState::GetDescription();
		break;
	default:
		return FALSE;
	}

	pTTT->lpszText = s_strTipText.GetBuffer();
	*pResult = 0;

	return TRUE;
}

void CPlayerToolBar::OnRButtonDown(UINT nFlags, CPoint point)
{
	int Idx = getHitButtonIdx(point);

	if (Idx == 1) {
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_FILE_CLOSEPLAYLIST);
	} else if (Idx == 3) {
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_NAVIGATE_SKIPBACKFILE);
	} else if (Idx == 4) {
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_NAVIGATE_SKIPFORWARDFILE);
	} else if (Idx == 5) {
		m_pMainFrame->OnMenuNavJumpTo();
	} else if (Idx == 6) {
		m_pMainFrame->OnMenuRecentFiles();
	} else if (Idx == 9) {
		m_pMainFrame->OnMenuNavSubtitleOptions();
	}

	__super::OnRButtonDown(nFlags, point);
}

INT_PTR CPlayerToolBar::OnToolHitTest(CPoint point, TOOLINFO* pTI) const
{
	if (m_bTileBar) {
		return -1; // the tile bar has its own tooltips
	}

	auto id = __super::OnToolHitTest(point, pTI);
	if (id == -1 && pTI) {
		if (m_bGPUIconShow && m_GPUIconRect.PtInRect(point)) {
			id = ID_GPU;

			pTI->hwnd     = m_hWnd;
			pTI->uId      = id;
			pTI->rect     = m_GPUIconRect;
			pTI->lpszText = LPSTR_TEXTCALLBACKW;
		}
	}

	return id;
}
