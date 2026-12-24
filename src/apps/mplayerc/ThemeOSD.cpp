/*
 * (C) 2025 see Authors.txt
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
#include "SvgHelper.h"
#include "ThemeOSD.h"

#define WM_THEMEOSD_SHOW (WM_USER + 1)
#define WM_THEMEOSD_HIDE (WM_USER + 2)

#define TIMER_FADE 1
#define TIMER_HIDE 2

namespace
{
	COLORREF PlateColor() { return ThemeRGB(20, 15, 28); }
	COLORREF TextColor()  { return RGB(245, 240, 255); }
}

// CThemeOSD

IMPLEMENT_DYNAMIC(CThemeOSD, CWnd)

BEGIN_MESSAGE_MAP(CThemeOSD, CWnd)
	ON_MESSAGE(WM_THEMEOSD_SHOW, OnShowMessage)
	ON_MESSAGE(WM_THEMEOSD_HIDE, OnHideMessage)
	ON_WM_TIMER()
	ON_WM_NCHITTEST()
END_MESSAGE_MAP()

CThemeOSD::CThemeOSD(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
{
}

CThemeOSD::~CThemeOSD()
{
	DestroyWindow();
}

bool CThemeOSD::Create(CWnd* pParent)
{
	m_pParent = pParent;
	return !!CreateEx(WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_NOPARENTNOTIFY, AfxRegisterWndClass(0), L"ThemeOSD",
		WS_CHILD | WS_CLIPSIBLINGS, CRect(0, 0, 0, 0), pParent, 0);
}

int CThemeOSD::Scale(const int value) const
{
	return m_pMainFrame->ScaleY(value);
}

void CThemeOSD::Show(const content_t& content)
{
	{
		CAutoLock lock(&m_lock);
		m_next = content;
	}
	if (m_hWnd) {
		m_bActive = true;
		PostMessageW(WM_THEMEOSD_SHOW);
	}
}

void CThemeOSD::Hide(const bool bFade)
{
	if (m_hWnd) {
		m_bActive = false;
		PostMessageW(WM_THEMEOSD_HIDE, bFade);
	}
}

LRESULT CThemeOSD::OnShowMessage(WPARAM wParam, LPARAM lParam)
{
	if (!m_bActive) {
		return 0; // already hidden again
	}

	{
		CAutoLock lock(&m_lock);
		m_content = m_next;
	}

	if (!Render()) {
		OnHideMessage(FALSE, 0);
		return 0;
	}

	m_bFadeOut = false;
	if (!IsWindowVisible()) {
		m_alpha = 0;
	}
	SetPosition();
	UpdateLayer();
	if (!IsWindowVisible()) {
		ShowWindow(SW_SHOWNA);
	}

	if (m_alpha < 255) {
		SetTimer(TIMER_FADE, 15, nullptr);
	}
	if (m_content.duration >= 0) {
		SetTimer(TIMER_HIDE, std::max(m_content.duration, 100), nullptr);
	} else {
		KillTimer(TIMER_HIDE);
	}

	return 0;
}

LRESULT CThemeOSD::OnHideMessage(WPARAM wParam, LPARAM lParam)
{
	if (m_bActive && wParam) {
		return 0; // there is a new message
	}

	KillTimer(TIMER_HIDE);
	if (wParam && IsWindowVisible()) {
		m_bFadeOut = true;
		SetTimer(TIMER_FADE, 15, nullptr);
	} else {
		KillTimer(TIMER_FADE);
		m_alpha = 0;
		ShowWindow(SW_HIDE);
	}

	return 0;
}

void CThemeOSD::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == TIMER_HIDE) {
		m_bActive = false;
		OnHideMessage(TRUE, 0);
	}
	else if (nIDEvent == TIMER_FADE) {
		m_alpha = std::clamp(m_alpha + (m_bFadeOut ? -20 : 45), 0, 255);
		if (m_alpha == 0) {
			KillTimer(TIMER_FADE);
			ShowWindow(SW_HIDE);
			return;
		}
		if (m_alpha == 255) {
			KillTimer(TIMER_FADE);
		}
		UpdateLayer();
	}
}

void CThemeOSD::Reposition(const int rightSpace, const int topSpace)
{
	m_rightSpace = rightSpace;
	m_topSpace   = topSpace;

	if (m_hWnd && IsWindowVisible()) {
		if (m_content.kind == KIND_JUMP && Render()) { // depends on the height
			UpdateLayer();
		}
		SetPosition();
	}
}

void CThemeOSD::SetPosition()
{
	CRect rc;
	m_pParent->GetClientRect(&rc);

	CPoint pos;
	switch (m_content.kind) {
	case KIND_TEXT:
		pos.x = m_content.bRight ? rc.right - m_rightSpace - m_size.cx - Scale(8) : Scale(8);
		pos.y = m_topSpace + Scale(10);
		break;
	case KIND_VOLUME:
		pos.x = (rc.right - m_size.cx) / 2;
		pos.y = (rc.bottom - m_size.cy) / 3;
		break;
	case KIND_SIGN:
		pos.x = (rc.right - m_size.cx) / 2;
		pos.y = (rc.bottom - m_size.cy) / 2;
		break;
	case KIND_JUMP:
		pos.x = m_content.bRight ? rc.right - m_size.cx : 0;
		pos.y = 0;
		break;
	}
	SetWindowPos(&wndTop, pos.x, pos.y, m_size.cx, m_size.cy, SWP_NOACTIVATE | SWP_NOREDRAW);
}

bool CThemeOSD::DrawText(pixels_t& pixels, const CString& text, CRect rect, CFont& font, const COLORREF color, const UINT format)
{
	rect.IntersectRect(rect, CRect(CPoint(0, 0), pixels.size));
	if (rect.IsRectEmpty()) {
		return true;
	}

	// GDI does not write the alpha channel: draw white text on black and use the brightness as opacity
	BITMAPINFO bmi = {};
	bmi.bmiHeader.biSize     = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth    = rect.Width();
	bmi.bmiHeader.biHeight   = -rect.Height(); // top-down
	bmi.bmiHeader.biPlanes   = 1;
	bmi.bmiHeader.biBitCount = 32;

	CDC dc;
	dc.CreateCompatibleDC(nullptr);
	uint32_t* mask = nullptr;
	HBITMAP hBitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, (void**)&mask, nullptr, 0);
	if (!hBitmap) {
		return false;
	}
	HGDIOBJ hOldBitmap = dc.SelectObject(hBitmap);
	CFont* pOldFont = dc.SelectObject(&font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(RGB(255, 255, 255));
	CRect rcText(0, 0, rect.Width(), rect.Height());
	dc.DrawTextW(text, &rcText, format);
	GdiFlush();

	for (int y = 0; y < rect.Height(); y++) {
		uint32_t* dst = pixels.data.data() + (size_t)(rect.top + y) * pixels.size.cx + rect.left;
		const uint32_t* src = mask + (size_t)y * rect.Width();
		for (int x = 0; x < rect.Width(); x++) {
			const uint32_t a = (src[x] >> 8) & 0xff;
			if (a) {
				auto Blend = [&](const uint32_t c, const int shift) {
					return ((c * a + ((dst[x] >> shift) & 0xff) * (255 - a)) / 255) << shift;
				};
				dst[x] = Blend(255, 24) | Blend(GetRValue(color), 16) | Blend(GetGValue(color), 8) | Blend(GetBValue(color), 0);
			}
		}
	}

	dc.SelectObject(pOldFont);
	dc.SelectObject(hOldBitmap);
	DeleteObject(hBitmap);

	return true;
}

bool CThemeOSD::Render()
{
	const auto& s = AfxGetAppSettings();

	CRect rcParent;
	m_pParent->GetClientRect(&rcParent);
	const int maxWidth = rcParent.Width() - m_rightSpace - Scale(16);
	if (maxWidth < Scale(40) || rcParent.Height() < Scale(40)) {
		return false;
	}

	const bool bSlanted = s.nBarStyle != BAR_STYLE_CONSOLE;

	auto MakeFont = [&](CFont& font, const int height, const int weight) {
		LOGFONTW lf = {};
		lf.lfHeight  = -height;
		lf.lfWeight  = weight;
		lf.lfItalic  = bSlanted;
		lf.lfCharSet = DEFAULT_CHARSET;
		lf.lfQuality = ANTIALIASED_QUALITY;
		wcscpy_s(lf.lfFaceName, m_content.fontName);
		font.CreateFontIndirectW(&lf);
	};

	CDC dc;
	dc.CreateCompatibleDC(nullptr);
	auto Measure = [&](CFont& font, const CString& text) {
		CFont* pOldFont = dc.SelectObject(&font);
		CRect r;
		dc.DrawTextW(text, &r, DT_CALCRECT | DT_NOPREFIX);
		dc.SelectObject(pOldFont);
		r.right += Scale(4); // the last letter of an italic text is wider
		return r.Size();
	};

	osd_image_t image;
	image.fill      = PlateColor();
	image.accent    = s.clrAccent;
	image.iconColor = s.clrAccent;
	image.opacity   = std::max(100 - s.nOSDTransparent * 100 / 255, 12);

	struct line_t {
		CString  text;
		CRect    rect;
		CFont*   pFont;
		COLORREF color;
		UINT     format;
	};
	std::vector<line_t> lines;
	CFont font, font2;

	switch (m_content.kind) {
	case KIND_TEXT: {
		const int textHeight = Scale(MulDiv(m_content.fontSize, 96, 72));
		MakeFont(font, textHeight, FW_SEMIBOLD);

		CSize text = Measure(font, m_content.text);
		const int paddingX = Scale(14);
		const int paddingY = Scale(7);
		const int height = std::min((int)text.cy + paddingY * 2, rcParent.Height() - Scale(20));
		image.slant = bSlanted ? std::min(GetTileSlant(height), Scale(8)) : 0;

		const bool bIcon = m_content.icon < TILE_ICON_COUNT;
		const int iconSize  = std::min(textHeight * 5 / 4, height);
		const int iconSpace = bIcon ? iconSize + Scale(8) : 0;
		const int width = std::min((int)text.cx + iconSpace + paddingX * 2 + Scale(4) + image.slant * 2, maxWidth);

		m_size.SetSize(width, height);
		image.plate.SetRect(image.slant, 0, width - image.slant, height);
		image.bEdge = true;
		int left = image.plate.left + paddingX + Scale(4);
		if (bIcon) {
			image.icon = m_content.icon;
			const int top = (height - iconSize) / 2;
			image.rcIcon.SetRect(left, top, left + iconSize, top + iconSize);
			left += iconSpace;
		}
		lines.push_back({ m_content.text, CRect(left, paddingY, width - image.slant - Scale(4), height - paddingY / 2), &font, TextColor(), DT_LEFT | DT_TOP | DT_END_ELLIPSIS | DT_NOPREFIX });
		break;
	}
	case KIND_VOLUME: {
		MakeFont(font, Scale(26), FW_BOLD);
		const int textWidth = std::max(Measure(font, L"100 %").cx, Measure(font, m_content.text).cx);
		const int height = Scale(66);
		image.slant = bSlanted ? GetTileSlant(height) : 0;

		int x = image.slant + Scale(26);
		const int middle = height / 2;
		image.icon = m_content.bMuted ? TILE_ICON_MUTED : TILE_ICON_SPEAKER;
		image.iconColor = m_content.bMuted ? s.clrAccent : TextColor();
		image.rcIcon.SetRect(x, middle - Scale(14), x + Scale(28), middle + Scale(14));
		x += Scale(28 + 16);
		image.volume.rect.SetRect(x, middle - Scale(21), x + Scale(114), middle + Scale(21));
		image.volume.volume = m_content.volume;
		image.volume.bMuted = m_content.bMuted;
		image.volume.on  = s.clrAccent;
		image.volume.off = BlendColor(PlateColor(), RGB(150, 120, 230), 30);
		x += Scale(114 + 16);
		lines.push_back({ m_content.text, CRect(x, 0, x + textWidth, height), &font, m_content.bMuted ? s.clrAccent : TextColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX });
		x += textWidth + Scale(20) + image.slant;

		m_size.SetSize(x, height);
		image.plate.SetRect(image.slant, 0, x - image.slant, height);
		break;
	}
	case KIND_SIGN: {
		const int glow   = Scale(14);
		const int height = Scale(84);
		const int width  = Scale(120);
		image.slant = bSlanted ? GetTileSlant(height) : 0;
		m_size.SetSize(width + (image.slant + glow) * 2, height + glow * 2);
		image.plate.SetRect(CPoint(image.slant + glow, glow), CPoint(image.slant + glow + width, glow + height));
		image.fill    = s.clrAccent;
		image.opacity = std::min(image.opacity + 20, 100); // the sign must be visible on a bright video
		image.bGlow   = true;
		image.icon      = m_content.icon;
		image.iconColor = ContrastTextColor(s.clrAccent);
		const int iconSize = Scale(48);
		image.rcIcon.SetRect((m_size.cx - iconSize) / 2, (m_size.cy - iconSize) / 2, (m_size.cx + iconSize) / 2, (m_size.cy + iconSize) / 2);
		break;
	}
	case KIND_JUMP: {
		MakeFont(font, Scale(28), FW_BOLD);
		MakeFont(font2, Scale(16), FW_NORMAL);
		const int textWidth = std::max(Measure(font, m_content.text).cx, Measure(font2, m_content.text2).cx);
		m_size.SetSize(std::max(textWidth + Scale(70), Scale(200)), rcParent.Height());
		image.shade   = m_content.bRight ? 1 : -1;
		image.opacity = std::min(image.opacity + 5, 100);

		const int middle = m_size.cy / 2;
		const int left   = m_content.bRight ? m_size.cx - textWidth - Scale(24) : Scale(24);
		const int right  = left + textWidth;
		const int center = (left + right) / 2;
		image.icon = m_content.icon;
		image.rcIcon.SetRect(center - Scale(17), middle - Scale(54), center + Scale(17), middle - Scale(20));
		lines.push_back({ m_content.text,  CRect(left, middle - Scale(18), right, middle + Scale(18)), &font, TextColor(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX });
		lines.push_back({ m_content.text2, CRect(left, middle + Scale(18), right, middle + Scale(42)), &font2, TextColor(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX });
		break;
	}
	}

	CStringA svg = MakeOsdSvg(m_size, Scale(100), image);
	CSvgImage svgImage;
	if (!svgImage.Load(svg.GetBuffer())) {
		return false;
	}
	int w = m_size.cx;
	int h = m_size.cy;
	HBITMAP hBitmap = svgImage.RasterizePremultiplied(w, h);
	if (!hBitmap) {
		return false;
	}

	pixels_t pixels;
	pixels.size = m_size;
	pixels.data.resize((size_t)w * h);
	const LONG bytes = (LONG)(pixels.data.size() * sizeof(uint32_t));
	::GetBitmapBits(hBitmap, bytes, pixels.data.data());
	DeleteObject(hBitmap);

	for (const auto& line : lines) {
		DrawText(pixels, line.text, line.rect, *line.pFont, line.color, line.format);
	}

	m_bitmap.DeleteObject();
	return !!m_bitmap.CreateBitmap(w, h, 1, 32, pixels.data.data());
}

void CThemeOSD::UpdateLayer()
{
	CDC dc;
	dc.CreateCompatibleDC(nullptr);
	CBitmap* pOldBitmap = dc.SelectObject(&m_bitmap);

	CPoint ptSrc(0, 0);
	BLENDFUNCTION blend = { AC_SRC_OVER, 0, (BYTE)m_alpha, AC_SRC_ALPHA };
	if (!::UpdateLayeredWindow(m_hWnd, nullptr, nullptr, &m_size, dc, &ptSrc, 0, &blend, ULW_ALPHA)) {
		DLog(L"CThemeOSD: UpdateLayeredWindow() failed, error %u", GetLastError());
	}

	dc.SelectObject(pOldBitmap);
}
