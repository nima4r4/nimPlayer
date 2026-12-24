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
#include "PlayerFullscreenBar.h"

#define TIMER_UPDATE 1

namespace
{
	constexpr COLORREF clrText = RGB(230, 233, 235);

	COLORREF BarColor()     { return ThemeRGB( 9, 12, 15); }
	COLORREF ChannelColor() { return ThemeRGB(-9, -7, -6); }
	COLORREF HoverColor()   { return ThemeRGB(33, 39, 45); }

	enum icon_t : int {
		ICON_VOLUME,
		ICON_MUTE,
		ICON_START,
		ICON_PREVIOUS,
		ICON_NEXT,
		ICON_OPEN,
		ICON_PLAYLIST,
		ICON_FULLSCREEN,
		ICON_CLOSE
	};

	CStringA MakePill(const int w, const int h, const COLORREF color)
	{
		CStringA svg;
		svg.Format("<svg width=\"%d\" height=\"%d\" xmlns=\"http://www.w3.org/2000/svg\">"
			"<rect x=\"0\" y=\"0\" width=\"%d\" height=\"%d\" rx=\"%d\" ry=\"%d\" fill=\"#%02x%02x%02x\"/></svg>",
			w, h, w, h, h / 2, h / 2, GetRValue(color), GetGValue(color), GetBValue(color));
		return svg;
	}
}

// CFullscreenBar

IMPLEMENT_DYNAMIC(CFullscreenBar, CWnd)

CFullscreenBar::CFullscreenBar(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
	, m_tileBar(pMainFrame)
{
}

BEGIN_MESSAGE_MAP(CFullscreenBar, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_TIMER()
	ON_WM_MOUSEACTIVATE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_MOUSEWHEEL()
	ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

bool CFullscreenBar::CreateBar()
{
	if (m_hWnd) {
		return true;
	}

	const LPCWSTR className = AfxRegisterWndClass(0, ::LoadCursorW(nullptr, IDC_ARROW));
	if (!CreateEx(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, className, L"FullscreenBar", WS_POPUP | WS_CLIPCHILDREN, CRect(0, 0, 0, 0), m_pMainFrame, 0)) {
		DLog(L"Failed to create the fullscreen bar");
		return false;
	}
	ModifyStyleEx(WS_EX_LAYOUTRTL, 0);

	m_tooltip.Create(this, TTS_ALWAYSTIP);
	const CRect rcEmpty(0, 0, 0, 0);
	for (int i = 0; i < PART_COUNT; i++) {
		if (i != PART_SEEK) {
			m_tooltip.AddTool(this, L"", rcEmpty, i + 1);
		}
	}
	m_tooltip.Activate(TRUE);

	// force the layout
	m_rcBar.SetRectEmpty();
	m_clrAccent = CLR_INVALID;
	m_opacity = 0;

	return true;
}

bool CFullscreenBar::IsAllowed() const
{
	return AfxGetAppSettings().bFullscreenBar
		&& m_pMainFrame->m_bFullScreen
		&& !m_pMainFrame->IsIconic()
		&& !m_pMainFrame->IsD3DFullScreenMode()
		&& !m_pMainFrame->m_bIsMadVRExclusiveMode
		&& !m_pMainFrame->m_bIsMPCVRExclusiveMode
		&& m_pMainFrame->m_wndView.IsWindowVisible();
}

int CFullscreenBar::GetBarHeight() const
{
	const int height = m_pMainFrame->ScaleY(AfxGetAppSettings().iFullscreenBarSize);
	return UseTileBar() ? height + CPlayerTileBar::GetHeight(m_pMainFrame) : height;
}

bool CFullscreenBar::OnFrameClick(const CPoint& screenPoint)
{
	if (IsShown() || !IsAllowed()) {
		return false;
	}

	CRect rcView;
	m_pMainFrame->m_wndView.GetWindowRect(&rcView);

	int zone = GetBarHeight() + m_pMainFrame->ScaleY(12);
	if (m_pMainFrame->GetLoadState() == MLS_LOADED && !m_pMainFrame->m_bAudioOnly) {
		const CRect rcVideo = m_pMainFrame->m_wndView.GetVideoRect();
		if (!rcVideo.IsRectEmpty()) {
			zone = std::max(zone, rcView.Height() - (int)rcVideo.bottom);
		}
	}

	CRect rcZone = rcView;
	rcZone.top = std::max(rcView.top, rcView.bottom - (LONG)zone);
	return rcZone.PtInRect(screenPoint) && Show();
}

bool CFullscreenBar::Show()
{
	if (!AfxGetAppSettings().bFullscreenBar || !CreateBar()) {
		return false;
	}

	m_hot = m_pressed = PART_NONE;
	m_lastActivity = GetTickCount64();
	// the timer shows the bar later if this is not possible yet
	SetTimer(TIMER_UPDATE, 200, nullptr);

	return UpdateVisibility();
}

bool CFullscreenBar::UpdateVisibility()
{
	const bool bShow = IsAllowed() && UpdateLayout();
	if (bShow != !!IsWindowVisible()) {
		ShowWindow(bShow ? SW_SHOWNOACTIVATE : SW_HIDE);
	}
	return bShow;
}

void CFullscreenBar::Hide()
{
	if (m_hWnd) {
		KillTimer(TIMER_UPDATE);
		if (GetCapture() == this) {
			ReleaseCapture();
		}
		m_pressed = PART_NONE;
		ShowWindow(SW_HIDE);
	}
}

// returns false if there is not enough space
bool CFullscreenBar::UpdateLayout()
{
	const auto& s = AfxGetAppSettings();

	const bool bTiles = UseTileBar();
	const int margin = bTiles ? 0 : m_pMainFrame->ScaleY(6);
	const int h = GetBarHeight();

	CRect rcBar;
	m_pMainFrame->m_wndView.GetWindowRect(&rcBar);
	rcBar.DeflateRect(margin, 0, margin, margin);
	rcBar.top = rcBar.bottom - h;

	if (rcBar.Width() < (bTiles ? m_pMainFrame->ScaleY(360) : h * 12)) {
		return false;
	}

	if (m_opacity != s.iFullscreenBarOpacity) {
		m_opacity = s.iFullscreenBarOpacity;
		SetLayeredWindowAttributes(0, (BYTE)(m_opacity * 255 / 100), LWA_ALPHA);
	}

	const COLORREF clrBar = BarColor();
	if (m_bTiles == bTiles && m_rcBar == rcBar && m_clrAccent == s.clrAccent && m_clrBar == clrBar) {
		return true;
	}

	m_rcBar = rcBar;
	m_bTiles = bTiles;
	m_clrAccent = s.clrAccent;
	m_clrBar = clrBar;

	const int w = rcBar.Width();

	SetWindowPos(&wndTopMost, rcBar.left, rcBar.top, w, h, SWP_NOACTIVATE);

	if (bTiles) {
		::SetWindowRgn(m_hWnd, nullptr, TRUE);
		for (int i = 0; i < PART_COUNT; i++) {
			m_rects[i].SetRectEmpty();
			if (i != PART_SEEK) {
				m_tooltip.SetToolRect(this, i + 1, m_rects[i]);
			}
		}
		const int seekHeight = h - CPlayerTileBar::GetHeight(m_pMainFrame);
		const int space = m_pMainFrame->ScaleY(14);
		m_rects[PART_SEEK].SetRect(space, m_pMainFrame->ScaleY(5), w - space, seekHeight - m_pMainFrame->ScaleY(3));

		if (m_tileBar.CreateBar(this)) {
			m_tileBar.MoveWindow(0, seekHeight, w, h - seekHeight);
			m_tileBar.ShowWindow(SW_SHOWNA);
		}

		LOGFONTW lf = {};
		lf.lfHeight  = -m_pMainFrame->ScaleY(14);
		lf.lfWeight  = FW_SEMIBOLD;
		lf.lfItalic  = TRUE;
		lf.lfCharSet = DEFAULT_CHARSET;
		lf.lfQuality = ANTIALIASED_QUALITY;
		wcscpy_s(lf.lfFaceName, L"Segoe UI");
		m_font.DeleteObject();
		m_font.CreateFontIndirectW(&lf);

		Invalidate();
		return true;
	}
	if (m_tileBar.m_hWnd) {
		m_tileBar.ShowWindow(SW_HIDE);
	}

	CRgn rgn;
	rgn.CreateRoundRectRgn(0, 0, w + 1, h + 1, h, h);
	if (::SetWindowRgn(m_hWnd, rgn, TRUE)) {
		rgn.Detach(); // the system owns the region now
	}

	// the buttons are placed from right to left
	int x = w - h / 4;
	for (int i = PART_CLOSE; i >= PART_START; i--) {
		m_rects[i].SetRect(x - h, 0, x, h);
		x -= h;
	}
	m_rects[PART_VOLUME].SetRect(h / 4, 0, h / 4 + h, h);
	m_rects[PART_SEEK].SetRect(h / 4 + h, h / 8, x - h / 8, h - h / 8);

	const CString tips[PART_COUNT] = {
		ResStr(IDS_AG_VOLUME_MUTE),
		L"",
		ResStr(IDS_FULLSCREENBAR_START),
		ResStr(IDS_AG_PREVIOUS_FILE),
		ResStr(IDS_AG_PLAYPAUSE),
		ResStr(IDS_AG_NEXT_FILE),
		ResStr(IDS_AG_OPEN_FILE),
		ResStr(IDS_FULLSCREENBAR_PLAYLIST),
		ResStr(IDS_TOOLTIP_WINDOW),
		ResStr(IDS_AG_CLOSE)
	};
	for (int i = 0; i < PART_COUNT; i++) {
		if (i != PART_SEEK) {
			m_tooltip.SetToolRect(this, i + 1, m_rects[i]);
			m_tooltip.UpdateTipText(tips[i], this, i + 1);
		}
	}

	NONCLIENTMETRICSW ncm = { sizeof(NONCLIENTMETRICSW) };
	VERIFY(SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0));
	LOGFONTW lf = ncm.lfMessageFont;
	lf.lfHeight = -(h * 2 / 5);
	lf.lfWeight = FW_SEMIBOLD;
	m_font.DeleteObject();
	m_font.CreateFontIndirectW(&lf);

	UpdateImages();
	Invalidate();

	return true;
}

void CFullscreenBar::UpdateImages()
{
	auto SetImage = [](image_t& image, CSvgImage& svgImage, const int h) {
		image.bitmap.DeleteObject();
		image.w = 0;
		image.h = h;
		if (HBITMAP hBitmap = svgImage.RasterizePremultiplied(image.w, image.h)) {
			image.bitmap.Attach(hBitmap);
		}
	};

	const int h = m_rcBar.Height();
	CSvgImage svgImage;

	if (svgImage.Load(IDF_SVG_FULLSCREENBAR, clrText, m_clrAccent)) {
		SetImage(m_icons, svgImage, h * 5 / 8);
	}
	if (svgImage.Load(IDF_SVG_FULLSCREENBAR_PLAY, ContrastTextColor(m_clrAccent), m_clrAccent)) {
		SetImage(m_playIcons, svgImage, h * 7 / 8);
	}

	const CSize size = m_rects[PART_SEEK].Size();
	CStringA svg = MakePill(size.cx, size.cy, ChannelColor());
	if (svgImage.Load(svg.GetBuffer())) {
		SetImage(m_channel, svgImage, size.cy);
	}
	svg = MakePill(size.cx, size.cy, m_clrAccent);
	if (svgImage.Load(svg.GetBuffer())) {
		SetImage(m_channelFill, svgImage, size.cy);
	}
}

CFullscreenBar::part_t CFullscreenBar::HitTest(const CPoint& point) const
{
	for (int i = 0; i < PART_COUNT; i++) {
		if (m_rects[i].PtInRect(point)) {
			return (part_t)i;
		}
	}
	return PART_NONE;
}

REFERENCE_TIME CFullscreenBar::GetDuration() const
{
	return m_pMainFrame->GetLoadState() == MLS_LOADED ? m_pMainFrame->m_wndSeekBar.GetRange() : 0;
}

REFERENCE_TIME CFullscreenBar::PositionFromPoint(const CPoint& point) const
{
	const CRect& r = m_rects[PART_SEEK];
	const LONG x = std::clamp(point.x - r.left, 0L, (LONG)r.Width());
	return r.Width() > 0 ? GetDuration() * x / r.Width() : 0;
}

void CFullscreenBar::Execute(const part_t part)
{
	UINT cmd = 0;
	switch (part) {
	case PART_VOLUME:     cmd = ID_VOLUME_MUTE;             break;
	case PART_PREVIOUS:   cmd = ID_NAVIGATE_SKIPBACKFILE;    break;
	case PART_PLAY:       cmd = ID_PLAY_PLAYPAUSE;           break;
	case PART_NEXT:       cmd = ID_NAVIGATE_SKIPFORWARDFILE; break;
	case PART_OPEN:       cmd = ID_FILE_OPENFILE;            break;
	case PART_PLAYLIST:   cmd = ID_VIEW_PLAYLIST;            break;
	case PART_FULLSCREEN: cmd = ID_VIEW_FULLSCREEN;          break;
	case PART_START:
		if (GetDuration() > 0) {
			m_pMainFrame->SeekTo(0);
		}
		return;
	case PART_CLOSE:
		Hide();
		return;
	default:
		return;
	}
	m_pMainFrame->PostMessageW(WM_COMMAND, cmd);
}

void CFullscreenBar::DrawImage(CDC& dc, image_t& image, const int index, const CRect& rect)
{
	if (!image.bitmap.GetSafeHandle()) {
		return;
	}
	const int size = image.h; // the cells are square
	const CPoint pt(rect.left + (rect.Width() - size) / 2, rect.top + (rect.Height() - size) / 2);

	CDC memdc;
	memdc.CreateCompatibleDC(&dc);
	CBitmap* pOldBitmap = memdc.SelectObject(&image.bitmap);
	const BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
	dc.AlphaBlend(pt.x, pt.y, size, size, &memdc, index * size, 0, size, size, bf);
	memdc.SelectObject(pOldBitmap);
}

void CFullscreenBar::UpdateBeat()
{
	if (m_bTiles && IsShown()) {
		InvalidateRect(m_rects[PART_SEEK], FALSE);
	}
}

void CFullscreenBar::PaintSeekBar(CDC& dc)
{
	const auto& s = AfxGetAppSettings();
	const CRect& rcSeek = m_rects[PART_SEEK];
	const int scale = m_pMainFrame->ScaleY(100);

	const REFERENCE_TIME rtDur = GetDuration();
	const REFERENCE_TIME rtPos = rtDur <= 0 ? 0 : std::clamp(m_pressed == PART_SEEK ? m_rtSeek : m_pMainFrame->m_wndSeekBar.GetPosReal(), 0LL, rtDur);

	heartbeat_t bar;
	bar.rect       = rcSeek;
	bar.position   = rtDur > 0 ? rcSeek.left + (int)(rtPos * rcSeek.Width() / rtDur) : -1;
	bar.background = ThemeRGB(10, 10, 14);
	bar.channel    = ThemeRGB(36, 28, 42);
	bar.accent     = s.clrAccent;

	const CSize size(m_rcBar.Width(), rcSeek.bottom + m_pMainFrame->ScaleY(3));
	const std::array<int, 5> state = { (int)size.cx, (int)size.cy, bar.position, (int)bar.background, (int)bar.accent };
	if (state != m_seekState || !m_seekBitmap.GetSafeHandle()) {
		m_seekState = state;
		m_seekBitmap.DeleteObject();
		CStringA svg = MakeHeartbeatSvg(size, scale, bar);
		CSvgImage svgImage;
		if (svgImage.Load(svg.GetBuffer())) {
			int w = size.cx;
			int h = size.cy;
			if (HBITMAP hBitmap = svgImage.Rasterize(w, h)) {
				m_seekBitmap.Attach(hBitmap);
			}
		}
	}
	if (m_seekBitmap.GetSafeHandle()) {
		CDC memdc;
		memdc.CreateCompatibleDC(&dc);
		CBitmap* pOld = memdc.SelectObject(&m_seekBitmap);
		dc.BitBlt(0, 0, size.cx, size.cy, &memdc, 0, 0, SRCCOPY);
		memdc.SelectObject(pOld);
	}
	if (bar.position < 0) {
		return;
	}

	// The name is in the played part as soon as it fits there.
	const CString text = m_pMainFrame->GetFileNameOrTitleOrPath();
	const int margin    = m_pMainFrame->ScaleY(14);
	const int textWidth = dc.GetTextExtent(text).cx + m_pMainFrame->ScaleY(4);
	CRect rcText(rcSeek);
	rcText.DeflateRect(margin, 0);
	const int playedRight = bar.position - GetHeartbeatWidth(scale) - margin / 2;
	const bool bPlayed = playedRight - rcText.left >= textWidth || playedRight - rcText.left >= rcText.right - bar.position - margin;
	int lineStart = rcSeek.left + m_pMainFrame->ScaleY(4);
	if (bPlayed) {
		rcText.right = std::min(playedRight, (int)rcText.left + textWidth);
		lineStart = rcText.right + margin / 2;
	} else {
		rcText.left = bar.position + margin;
	}

	CBeatLine::line_t line;
	line.rect.SetRect(lineStart, rcSeek.top, bar.position - m_pMainFrame->ScaleY(2), rcSeek.bottom);
	line.color = ContrastTextColor(s.clrAccent);
	m_pMainFrame->m_beatLine.Draw(dc, scale, line);

	if (rcText.Width() > m_pMainFrame->ScaleY(20)) {
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(bPlayed ? ContrastTextColor(s.clrAccent) : RGB(240, 235, 255));
		dc.DrawTextW(text, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	}
}

BOOL CFullscreenBar::PreTranslateMessage(MSG* pMsg)
{
	if (m_tooltip.m_hWnd) {
		m_tooltip.RelayEvent(pMsg);
	}

	return __super::PreTranslateMessage(pMsg);
}

void CFullscreenBar::OnPaint()
{
	CPaintDC paintDC(this);

	CRect rc;
	GetClientRect(&rc);

	CDC dc;
	dc.CreateCompatibleDC(&paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&paintDC, rc.Width(), rc.Height());
	CBitmap* pOldBitmap = dc.SelectObject(&bitmap);
	CFont* pOldFont = dc.SelectObject(&m_font);
	dc.FillSolidRect(rc, m_bTiles ? ThemeRGB(10, 10, 14) : BarColor());

	if (m_bTiles) {
		PaintSeekBar(dc);
		paintDC.BitBlt(0, 0, rc.Width(), rc.Height(), &dc, 0, 0, SRCCOPY);
		dc.SelectObject(pOldFont);
		dc.SelectObject(pOldBitmap);
		return;
	}

	// buttons
	for (int i = 0; i < PART_COUNT; i++) {
		if (i == m_hot && i != PART_SEEK && i != PART_PLAY) {
			dc.FillSolidRect(m_rects[i], HoverColor());
		}
	}
	DrawImage(dc, m_icons, m_pMainFrame->IsMuted() ? ICON_MUTE : ICON_VOLUME, m_rects[PART_VOLUME]);
	DrawImage(dc, m_icons, ICON_START, m_rects[PART_START]);
	DrawImage(dc, m_icons, ICON_PREVIOUS, m_rects[PART_PREVIOUS]);
	DrawImage(dc, m_playIcons, m_pMainFrame->GetMediaState() == State_Running ? 1 : 0, m_rects[PART_PLAY]);
	DrawImage(dc, m_icons, ICON_NEXT, m_rects[PART_NEXT]);
	DrawImage(dc, m_icons, ICON_OPEN, m_rects[PART_OPEN]);
	DrawImage(dc, m_icons, ICON_PLAYLIST, m_rects[PART_PLAYLIST]);
	DrawImage(dc, m_icons, ICON_FULLSCREEN, m_rects[PART_FULLSCREEN]);
	DrawImage(dc, m_icons, ICON_CLOSE, m_rects[PART_CLOSE]);

	if (m_pMainFrame->m_wndPlaylistBar.IsWindowVisible()) {
		// the playlist is switched on
		CRect r = m_rects[PART_PLAYLIST];
		r.DeflateRect(r.Width() / 4, 0);
		r.top = r.bottom - std::max(2, r.Height() / 14);
		dc.FillSolidRect(r, m_clrAccent);
	}

	// seek bar
	const CRect& rcSeek = m_rects[PART_SEEK];
	const REFERENCE_TIME rtDur = GetDuration();
	const REFERENCE_TIME rtPos = rtDur <= 0 ? 0 : std::clamp(m_pressed == PART_SEEK ? m_rtSeek : m_pMainFrame->m_wndSeekBar.GetPosReal(), 0LL, rtDur);
	const int fill = rtDur > 0 ? (int)(rtPos * rcSeek.Width() / rtDur) : 0;

	auto DrawChannel = [&](image_t& image, const int width) {
		if (width > 0 && image.bitmap.GetSafeHandle()) {
			CDC memdc;
			memdc.CreateCompatibleDC(&dc);
			CBitmap* pOld = memdc.SelectObject(&image.bitmap);
			const BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
			dc.AlphaBlend(rcSeek.left, rcSeek.top, width, image.h, &memdc, 0, 0, width, image.h, bf);
			memdc.SelectObject(pOld);
		}
	};
	DrawChannel(m_channel, m_channel.w);
	DrawChannel(m_channelFill, std::min(fill, m_channelFill.w));

	CString text;
	if (m_pMainFrame->GetLoadState() == MLS_LOADED) {
		if (rtDur > 0) {
			const bool bHours = rtDur >= 3600 * UNITS;
			text = ReftimeToString2(rtPos, bHours) + L" / " + ReftimeToString2(rtDur, bHours) + L" - ";
		}
		text += m_pMainFrame->GetFileNameOrTitleOrPath();
	}
	if (!text.IsEmpty()) {
		CRect rcText = rcSeek;
		rcText.DeflateRect(rcSeek.Height() / 2, 0);
		dc.SetBkMode(TRANSPARENT);

		// the text has another color on the filled part
		auto DrawPart = [&](const CRect& rcClip, const COLORREF color) {
			const int saved = dc.SaveDC();
			dc.IntersectClipRect(rcClip);
			dc.SetTextColor(color);
			dc.DrawText(text, rcText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
			dc.RestoreDC(saved);
		};
		DrawPart(CRect(rcSeek.left, rcSeek.top, rcSeek.left + fill, rcSeek.bottom), ContrastTextColor(m_clrAccent));
		DrawPart(CRect(rcSeek.left + fill, rcSeek.top, rcSeek.right, rcSeek.bottom), clrText);
	}

	paintDC.BitBlt(0, 0, rc.Width(), rc.Height(), &dc, 0, 0, SRCCOPY);
	dc.SelectObject(pOldFont);
	dc.SelectObject(pOldBitmap);
}

void CFullscreenBar::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent != TIMER_UPDATE) {
		__super::OnTimer(nIDEvent);
		return;
	}

	const ULONGLONG now = GetTickCount64();
	CPoint point;
	GetCursorPos(&point);
	if (m_pressed != PART_NONE || m_rcBar.PtInRect(point)) {
		m_lastActivity = now;
	}

	const int hideSec = AfxGetAppSettings().iFullscreenBarHideSec;
	if (!m_pMainFrame->m_bFullScreen || !AfxGetAppSettings().bFullscreenBar
			|| (hideSec > 0 && now - m_lastActivity >= hideSec * 1000ULL)) {
		Hide();
		return;
	}
	if (UpdateVisibility()) {
		if (m_bTiles) {
			auto& toolBar = m_pMainFrame->m_wndToolBar;
			if (!toolBar.IsWindowVisible()) {
				toolBar.OnUpdateCmdUI(m_pMainFrame, TRUE); // the tiles use the states of its buttons
			}
			m_tileBar.SetTime(toolBar.GetDisplayTime());
		}
		Invalidate(FALSE);
	}
}

int CFullscreenBar::OnMouseActivate(CWnd* pDesktopWnd, UINT nHitTest, UINT message)
{
	// the keyboard focus stays in the main window
	return MA_NOACTIVATE;
}

void CFullscreenBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (!m_pMainFrame->IsWindowEnabled()) {
		return; // a dialog is open
	}

	m_pressed = HitTest(point);
	if (m_pressed == PART_SEEK && GetDuration() <= 0) {
		m_pressed = PART_NONE;
	}
	if (m_pressed != PART_NONE) {
		SetCapture();
		if (m_pressed == PART_SEEK) {
			m_rtSeek = PositionFromPoint(point);
		}
		Invalidate(FALSE);
	}
}

void CFullscreenBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	const part_t pressed = m_pressed;
	if (pressed == PART_NONE) {
		return;
	}
	m_pressed = PART_NONE;
	ReleaseCapture();

	if (pressed == PART_SEEK) {
		if (GetDuration() > 0) {
			m_pMainFrame->SeekTo(PositionFromPoint(point));
		}
	} else if (pressed == HitTest(point)) {
		Execute(pressed);
	}
	Invalidate(FALSE);
}

void CFullscreenBar::OnMouseMove(UINT nFlags, CPoint point)
{
	if (!m_bTrackingMouseLeave) {
		TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hWnd };
		m_bTrackingMouseLeave = !!TrackMouseEvent(&tme);
	}

	const part_t hot = HitTest(point);
	if (m_pressed == PART_SEEK) {
		m_rtSeek = PositionFromPoint(point);
		Invalidate(FALSE);
	} else if (hot != m_hot) {
		Invalidate(FALSE);
	}
	m_hot = hot;
}

void CFullscreenBar::OnMouseLeave()
{
	m_bTrackingMouseLeave = false;
	m_hot = PART_NONE;
	Invalidate(FALSE);
}

BOOL CFullscreenBar::OnMouseWheel(UINT nFlags, short zDelta, CPoint point)
{
	CPoint pt(point);
	ScreenToClient(&pt);

	if (HitTest(pt) == PART_VOLUME) {
		m_pMainFrame->PostMessageW(WM_COMMAND, zDelta > 0 ? ID_VOLUME_UP : ID_VOLUME_DOWN);
	} else {
		m_pMainFrame->PostMessageW(WM_MOUSEWHEEL, MAKEWPARAM(nFlags, zDelta), MAKELPARAM(point.x, point.y));
	}
	return TRUE;
}

void CFullscreenBar::OnCaptureChanged(CWnd* pWnd)
{
	if (pWnd != this) {
		m_pressed = PART_NONE;
	}
	__super::OnCaptureChanged(pWnd);
}
