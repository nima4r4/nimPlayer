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
#include "SvgHelper.h"
#include "LayerWindow.h"

// CLayerWindow

IMPLEMENT_DYNAMIC(CLayerWindow, CWnd)

BEGIN_MESSAGE_MAP(CLayerWindow, CWnd)
	ON_WM_MOUSEACTIVATE()
END_MESSAGE_MAP()

CLayerWindow::CLayerWindow(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
{
}

int CLayerWindow::Scale(const int value) const
{
	return m_pMainFrame->ScaleY(value);
}

void CLayerWindow::CreateTextFont(CFont& font, const int height, const int weight) const
{
	NONCLIENTMETRICSW ncm = { sizeof(ncm) };
	LOGFONTW lf = {};
	if (::SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) {
		lf = ncm.lfMenuFont;
	}
	lf.lfHeight  = -height;
	lf.lfWidth   = 0;
	lf.lfWeight  = weight;
	lf.lfQuality = ANTIALIASED_QUALITY;
	font.CreateFontIndirectW(&lf);
}

bool CLayerWindow::CreateLayer(const DWORD exStyle)
{
	return !!CreateEx(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | exStyle,
		AfxRegisterWndClass(0, ::LoadCursorW(nullptr, IDC_ARROW)), L"", WS_POPUP, CRect(0, 0, 0, 0), m_pMainFrame, 0);
}

bool CLayerWindow::SetImage(const CRect& rect, const CSvgDraw& svg, const std::vector<text_t>& texts, CFont& font)
{
	CThemeOSD::pixels_t pixels;
	pixels.size = rect.Size();

	CSvgImage svgImage;
	CStringA str = svg.Get();
	int w = rect.Width();
	int h = rect.Height();
	if (!svgImage.Load(str.GetBuffer())) {
		return false;
	}
	HBITMAP hBitmap = svgImage.RasterizePremultiplied(w, h);
	if (!hBitmap) {
		return false;
	}
	pixels.size.SetSize(w, h);
	pixels.data.resize((size_t)w * h);
	::GetBitmapBits(hBitmap, (LONG)(pixels.data.size() * sizeof(uint32_t)), pixels.data.data());
	::DeleteObject(hBitmap);

	for (const auto& text : texts) {
		CThemeOSD::DrawText(pixels, text.text, text.rect, font, text.color, text.format | DT_NOPREFIX);
	}

	CBitmap bitmap;
	if (!bitmap.CreateBitmap(w, h, 1, 32, pixels.data.data())) {
		return false;
	}
	CDC dc;
	dc.CreateCompatibleDC(nullptr);
	CBitmap* pOldBitmap = dc.SelectObject(&bitmap);
	CPoint pos = rect.TopLeft();
	CPoint ptSrc(0, 0);
	BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
	const BOOL ret = ::UpdateLayeredWindow(m_hWnd, nullptr, &pos, &pixels.size, dc, &ptSrc, 0, &blend, ULW_ALPHA);
	dc.SelectObject(pOldBitmap);

	return !!ret;
}
