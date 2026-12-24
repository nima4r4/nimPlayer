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
#include "PlayerTileBar.h"

#define TIMER_UPDATE 1

constexpr int TILE_HEIGHT = 34; // for 96 dpi

namespace
{
	COLORREF BarColor()  { return ThemeRGB(10, 10, 14); }
	COLORREF TileColor() { return ThemeRGB(55, 40, 74); }
	COLORREF TextColor() { return BlendColor(RGB(255, 255, 255), TileColor(), 7); }

	CString GetPosition(const CString& strTime)
	{
		const int pos = strTime.Find(L" / ");
		return pos > 0 ? strTime.Left(pos) : strTime;
	}

	CString GetDuration(const CString& strTime)
	{
		const int pos = strTime.Find(L" / ");
		return pos > 0 ? strTime.Mid(pos + 1) : CString();
	}
}

// CPlayerTileBar

IMPLEMENT_DYNAMIC(CPlayerTileBar, CWnd)

CPlayerTileBar::CPlayerTileBar(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
{
}

BEGIN_MESSAGE_MAP(CPlayerTileBar, CWnd)
	ON_WM_PAINT()
	ON_WM_ERASEBKGND()
	ON_WM_SIZE()
	ON_WM_TIMER()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_LBUTTONUP()
	ON_WM_RBUTTONDOWN()
	ON_WM_RBUTTONUP()
	ON_WM_MOUSEMOVE()
	ON_WM_MOUSELEAVE()
	ON_WM_MOUSEWHEEL()
	ON_WM_SETCURSOR()
	ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()

bool CPlayerTileBar::CreateBar(CWnd* pToolBar)
{
	if (m_hWnd) {
		return true;
	}

	const LPCWSTR className = AfxRegisterWndClass(CS_DBLCLKS, ::LoadCursorW(nullptr, IDC_ARROW));
	if (!CreateEx(WS_EX_NOPARENTNOTIFY, className, L"TileBar", WS_CHILD | WS_CLIPSIBLINGS, CRect(0, 0, 0, 0), pToolBar, 1)) {
		DLog(L"Failed to create the tile bar");
		return false;
	}
	ModifyStyleEx(WS_EX_LAYOUTRTL, 0);

	m_tooltip.Create(this, TTS_ALWAYSTIP | TTS_NOPREFIX);
	const CRect rcEmpty(0, 0, 0, 0);
	for (int i = 0; i < PART_COUNT; i++) {
		m_tooltip.AddTool(this, L"", rcEmpty, i + 1);
	}
	m_tooltip.Activate(TRUE);

	// the media state, the volume and other things are changed in many places
	SetTimer(TIMER_UPDATE, 200, nullptr);

	return true;
}

int CPlayerTileBar::GetHeight(CMainFrame* pMainFrame)
{
	return pMainFrame->ScaleY(TILE_HEIGHT + 17);
}

int CPlayerTileBar::GetMinWidth() const
{
	return Scale(520);
}

int CPlayerTileBar::Scale(const int value) const
{
	return m_pMainFrame->ScaleY(value);
}

void CPlayerTileBar::SetTime(const CString& strTime)
{
	if (m_strTime != strTime) {
		m_strTime = strTime;
		if (m_hWnd) {
			Invalidate(FALSE);
		}
	}
}

bool CPlayerTileBar::IsRunning() const
{
	return m_pMainFrame->GetMediaState() == State_Running;
}

bool CPlayerTileBar::IsPartEnabled(const part_t part) const
{
	UINT nID = 0;
	switch (part) {
	case PART_PREVIOUS: nID = ID_NAVIGATE_SKIPBACK;    break;
	case PART_PLAY:     nID = ID_PLAY_PLAY;            break;
	case PART_NEXT:     nID = ID_NAVIGATE_SKIPFORWARD; break;
	case PART_STOP:     nID = ID_PLAY_STOP;            break;
	default:
		return part != PART_NONE;
	}

	// the hidden toolbar button has the state of the command
	return !!m_pMainFrame->m_wndToolBar.GetToolBarCtrl().IsButtonEnabled(nID);
}

CPlayerTileBar::state_t CPlayerTileBar::GetState() const
{
	const auto& s = AfxGetAppSettings();

	int enabled = 0;
	for (int i = 0; i < TILE_COUNT; i++) {
		if (IsPartEnabled((part_t)i)) {
			enabled |= 1 << i;
		}
	}

	return {
		(int)m_layoutSize.cx,
		(int)m_layoutSize.cy,
		m_layoutScale,
		m_layoutClock,
		m_bLabels,
		(int)BarColor(),
		(int)TileColor(),
		(int)s.clrAccent,
		s.nBarStyle,
		enabled,
		IsRunning(),
		!!m_pMainFrame->m_wndPlaylistBar.IsWindowVisible(),
		m_pMainFrame->m_bFullScreen,
		m_pMainFrame->GetVolume(),
		s.fMute,
		m_hot,
		m_pressed
	};
}

int CPlayerTileBar::GetTextWidth(CDC& dc, CString text, const CFont& font) const
{
	// The width of the digits differs, the layout must not depend on them.
	for (wchar_t c = L'1'; c <= L'9'; c++) {
		text.Replace(c, L'0');
	}
	CFont* pOldFont = dc.SelectObject(const_cast<CFont*>(&font));
	const int width = dc.GetTextExtent(text).cx;
	dc.SelectObject(pOldFont);
	return width;
}

void CPlayerTileBar::UpdateLayout(CDC& dc)
{
	CRect rc;
	GetClientRect(&rc);

	const int scale = Scale(100);
	if (m_layoutScale != scale) {
		auto MakeFont = [&](CFont& font, const int height, const int weight) {
			LOGFONTW lf = {};
			lf.lfHeight  = -Scale(height);
			lf.lfWeight  = weight;
			lf.lfItalic  = TRUE;
			lf.lfCharSet = DEFAULT_CHARSET;
			lf.lfQuality = ANTIALIASED_QUALITY;
			wcscpy_s(lf.lfFaceName, L"Segoe UI");
			font.DeleteObject();
			font.CreateFontIndirectW(&lf);
		};
		MakeFont(m_fontTime, 16, FW_BOLD);
		MakeFont(m_fontDuration, 12, FW_NORMAL);
		MakeFont(m_fontLabel, 11, FW_SEMIBOLD);
	}

	const int clockWidth = Scale(4) + std::max({
		GetTextWidth(dc, GetPosition(m_strTime), m_fontTime),
		GetTextWidth(dc, GetDuration(m_strTime), m_fontDuration),
		Scale(60)
	});
	const bool bRunning = IsRunning();
	if (m_layoutSize == rc.Size() && m_layoutScale == scale && m_layoutClock == clockWidth && m_bLayoutRunning == bRunning) {
		return;
	}
	m_layoutSize     = rc.Size();
	m_layoutScale    = scale;
	m_layoutClock    = clockWidth;
	m_bLayoutRunning = bRunning;

	m_labels[PART_PREVIOUS]   = ResStr(IDS_TILE_PREVIOUS);
	m_labels[PART_PLAY]       = ResStr(bRunning ? IDS_AG_PAUSE : IDS_AG_PLAY);
	m_labels[PART_NEXT]       = ResStr(IDS_TILE_NEXT);
	m_labels[PART_STOP]       = ResStr(IDS_AG_STOP);
	m_labels[PART_FOLDER]     = ResStr(IDS_TILE_FOLDER);
	m_labels[PART_PLAYLIST]   = ResStr(IDS_TILE_PLAYLIST);
	m_labels[PART_FULLSCREEN] = ResStr(IDS_AG_FULLSCREEN);

	const int margin = Scale(14);
	const int space  = Scale(14);
	const int gap    = Scale(8);
	const int top    = Scale(6);
	const int bottom = top + Scale(TILE_HEIGHT);
	const int middle = (top + bottom) / 2;
	const int slant  = GetTileSlant(bottom - top);

	CRect& rcVolume = m_rects[PART_VOLUME];
	rcVolume.SetRect(rc.right - margin - Scale(64), middle - Scale(TILE_HEIGHT / 2 - 4), rc.right - margin, middle + Scale(TILE_HEIGHT / 2 - 4));

	const int right = rcVolume.left - space - slant;
	const int gaps  = (TILE_COUNT - 1) * gap;

	// the clock is hidden if there is not enough space
	int left = margin + clockWidth + space + slant;
	if (right - left - gaps < TILE_COUNT * Scale(32)) {
		m_rcClock.SetRectEmpty();
		left = margin + slant;
	} else {
		m_rcClock.SetRect(margin, top, margin + clockWidth, bottom);
	}

	// "Play" is wider than the other tiles
	const int available = std::max(right - left - gaps, (int)TILE_COUNT);
	const int tileWidth = std::min(available * 10 / (TILE_COUNT * 10 + 6), Scale(170));
	const int playWidth = std::min(available - tileWidth * (TILE_COUNT - 1), tileWidth * 16 / 10);

	int widths[TILE_COUNT];
	int textWidths[TILE_COUNT];
	int textTotal = 0;
	bool bFits = true;
	for (int i = 0; i < TILE_COUNT; i++) {
		widths[i] = i == PART_PLAY ? playWidth : tileWidth;
		textWidths[i] = GetTextWidth(dc, m_labels[i], m_fontLabel);
		if (i == PART_PLAY) {
			// the tiles must not move when the playback is paused
			textWidths[i] = std::max(GetTextWidth(dc, ResStr(IDS_AG_PLAY), m_fontLabel), GetTextWidth(dc, ResStr(IDS_AG_PAUSE), m_fontLabel));
		}
		textTotal += textWidths[i];
		bFits = bFits && textWidths[i] <= widths[i] - Scale(6);
	}

	// All tiles have a text or none. In a small window the width of the tiles depends on the texts.
	const int padding = (available - textTotal) / (TILE_COUNT + 1);
	m_bLabels = bFits || padding >= Scale(6);
	if (!bFits && m_bLabels) {
		for (int i = 0; i < TILE_COUNT; i++) {
			widths[i] = textWidths[i] + (i == PART_PLAY ? padding * 2 : padding);
		}
	}

	const int iconSize = Scale(m_bLabels ? 15 : 22);
	const int iconTop  = m_bLabels ? top + Scale(3) : middle - iconSize / 2;

	int x = left;
	if (bFits) {
		x += (available - tileWidth * (TILE_COUNT - 1) - playWidth) / 2;
	}
	for (int i = 0; i < TILE_COUNT; i++) {
		const int width = widths[i];
		m_rects[i].SetRect(x, top, x + width, bottom);

		const int iconLeft = x + (width - iconSize) / 2;
		m_rcIcons[i].SetRect(iconLeft, iconTop, iconLeft + iconSize, iconTop + iconSize);
		m_rcLabels[i].SetRect(x, iconTop + iconSize, x + width, bottom - Scale(2));

		x += width + gap;
	}

	UpdateTooltips();
}

void CPlayerTileBar::UpdateTooltips()
{
	const CString tips[PART_COUNT] = {
		ResStr(IDS_AG_PREVIOUS),
		ResStr(m_bLayoutRunning ? IDS_AG_PAUSE : IDS_AG_PLAY),
		ResStr(IDS_AG_NEXT),
		ResStr(IDS_AG_STOP) + L" | " + ResStr(IDS_AG_CLOSE),
		ResStr(IDS_AG_OPEN_FILE),
		ResStr(IDS_FULLSCREENBAR_PLAYLIST),
		ResStr(IDS_AG_FULLSCREEN),
		ResStr(IDS_TILE_VOLUME)
	};
	for (int i = 0; i < PART_COUNT; i++) {
		m_tooltip.SetToolRect(this, i + 1, m_rects[i]);
		m_tooltip.UpdateTipText(tips[i], this, i + 1);
	}
}

COLORREF CPlayerTileBar::GetTileColor(const part_t part) const
{
	static const COLORREF colors[TILE_COUNT] = {
		RGB(0x3D, 0xF0, 0xA2),
		CLR_INVALID, // accent color
		RGB(0x35, 0xC9, 0xF0),
		RGB(0x6F, 0x9B, 0xFF),
		RGB(0xA8, 0x86, 0xFF),
		RGB(0xDD, 0x80, 0xE4),
		RGB(0xFF, 0x7F, 0xB0)
	};

	const auto& s = AfxGetAppSettings();
	COLORREF color = part == PART_PLAY ? s.clrAccent : s.nBarStyle == BAR_STYLE_TILES_COLORFUL ? colors[part] : TileColor();

	if (!IsPartEnabled(part)) {
		color = BlendColor(color, BarColor(), 60);
	} else if (part == m_pressed) {
		color = BlendColor(color, RGB(0, 0, 0), 20);
	} else if (part == m_hot) {
		color = BlendColor(color, RGB(255, 255, 255), 18);
	}
	return color;
}

COLORREF CPlayerTileBar::GetTileInk(const part_t part) const
{
	const auto& s = AfxGetAppSettings();
	if (part == PART_PLAY) {
		return ContrastTextColor(s.clrAccent);
	}
	if (s.nBarStyle == BAR_STYLE_TILES_COLORFUL) {
		return RGB(22, 10, 30);
	}
	return IsPartEnabled(part) ? TextColor() : BlendColor(TextColor(), BarColor(), 60);
}

void CPlayerTileBar::UpdateImage()
{
	const auto& s = AfxGetAppSettings();

	static const tile_icon_t icons[TILE_COUNT] = {
		TILE_ICON_PREVIOUS, TILE_ICON_PLAY, TILE_ICON_NEXT, TILE_ICON_STOP, TILE_ICON_FOLDER, TILE_ICON_PLAYLIST, TILE_ICON_FULLSCREEN
	};

	std::vector<tile_t> tiles;
	for (int i = 0; i < TILE_COUNT; i++) {
		const part_t part = (part_t)i;
		tile_t tile;
		tile.rect = m_rects[i];
		tile.rcIcon = m_rcIcons[i];
		tile.icon = (part == PART_PLAY && IsRunning()) ? TILE_ICON_PAUSE : icons[i];
		tile.fill = GetTileColor(part);
		tile.ink  = GetTileInk(part);
		tile.mark = s.nBarStyle == BAR_STYLE_TILES_COLORFUL ? tile.ink : s.clrAccent;
		tile.bMarked = part == PART_PLAYLIST && m_pMainFrame->m_wndPlaylistBar.IsWindowVisible();
		tile.bGlow   = part == PART_PLAY && IsPartEnabled(part);
		tiles.emplace_back(tile);
	}

	volume_steps_t volume;
	volume.rect   = m_rects[PART_VOLUME];
	volume.volume = m_pMainFrame->GetVolume();
	volume.bMuted = s.fMute;
	volume.on     = s.clrAccent;
	volume.off    = TileColor();

	CStringA svg = MakeTileBarSvg(m_layoutSize, m_layoutScale, BarColor(), tiles, volume);

	m_bitmap.DeleteObject();
	CSvgImage svgImage;
	if (svgImage.Load(svg.GetBuffer())) {
		int w = m_layoutSize.cx;
		int h = m_layoutSize.cy;
		if (HBITMAP hBitmap = svgImage.Rasterize(w, h)) {
			m_bitmap.Attach(hBitmap);
		}
	}
}

CPlayerTileBar::part_t CPlayerTileBar::HitTest(const CPoint& point) const
{
	if (m_rects[PART_VOLUME].PtInRect(point)) {
		return PART_VOLUME;
	}

	for (int i = 0; i < TILE_COUNT; i++) {
		const CRect& r = m_rects[i];
		if (point.y >= r.top && point.y < r.bottom) {
			const int x = point.x - GetTileSlant(r.top + r.bottom - point.y * 2);
			if (x >= r.left && x < r.right) {
				return (part_t)i;
			}
		}
	}
	return PART_NONE;
}

void CPlayerTileBar::Execute(const part_t part)
{
	if (!IsPartEnabled(part)) {
		return;
	}

	UINT cmd = 0;
	switch (part) {
	case PART_PREVIOUS:   cmd = ID_NAVIGATE_SKIPBACK;    break;
	case PART_PLAY:       cmd = m_pMainFrame->GetMediaState() != -1 ? ID_PLAY_PLAYPAUSE : ID_PLAY_PLAY; break;
	case PART_NEXT:       cmd = ID_NAVIGATE_SKIPFORWARD; break;
	case PART_STOP:       cmd = ID_PLAY_STOP;            break;
	case PART_FOLDER:     cmd = ID_FILE_OPENFILE;        break;
	case PART_PLAYLIST:   cmd = ID_VIEW_PLAYLIST;        break;
	case PART_FULLSCREEN: cmd = ID_VIEW_FULLSCREEN;      break;
	default:
		return;
	}
	m_pMainFrame->PostMessageW(WM_COMMAND, cmd);
}

void CPlayerTileBar::SetVolumeFromPoint(const CPoint& point)
{
	const CRect& r = m_rects[PART_VOLUME];
	const int volume = std::clamp((int)(point.x - r.left) * 100 / std::max(r.Width() - 1, 1), 0, 100);
	if (volume != m_pMainFrame->GetVolume()) {
		m_pMainFrame->m_wndToolBar.SetVolume(volume);
	}
	Invalidate(FALSE);
}

BOOL CPlayerTileBar::PreTranslateMessage(MSG* pMsg)
{
	if (m_tooltip.m_hWnd) {
		m_tooltip.RelayEvent(pMsg);
	}

	return __super::PreTranslateMessage(pMsg);
}

void CPlayerTileBar::OnPaint()
{
	CPaintDC paintDC(this);

	CRect rc;
	GetClientRect(&rc);
	if (rc.IsRectEmpty()) {
		return;
	}

	CDC dc;
	dc.CreateCompatibleDC(&paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&paintDC, rc.Width(), rc.Height());
	CBitmap* pOldBitmap = dc.SelectObject(&bitmap);

	UpdateLayout(dc);

	const state_t state = GetState();
	if (state != m_state || !m_bitmap.GetSafeHandle()) {
		m_state = state;
		if (rc != CRect(paintDC.m_ps.rcPaint)) {
			Invalidate(FALSE); // only a part of the bar is painted now
		}
		UpdateImage();
	}

	if (m_bitmap.GetSafeHandle()) {
		CDC memdc;
		memdc.CreateCompatibleDC(&paintDC);
		CBitmap* pOld = memdc.SelectObject(&m_bitmap);
		dc.BitBlt(0, 0, rc.Width(), rc.Height(), &memdc, 0, 0, SRCCOPY);
		memdc.SelectObject(pOld);
	} else {
		dc.FillSolidRect(rc, BarColor());
	}

	dc.SetBkMode(TRANSPARENT);
	CFont* pOldFont = dc.SelectObject(&m_fontLabel);

	if (m_bLabels) {
		for (int i = 0; i < TILE_COUNT; i++) {
			CRect r = m_rcLabels[i];
			dc.SetTextColor(GetTileInk((part_t)i));
			dc.DrawText(m_labels[i], r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
		}
	}

	if (!m_rcClock.IsRectEmpty() && !m_strTime.IsEmpty()) {
		const CString strDuration = GetDuration(m_strTime);
		CRect r = m_rcClock;
		if (!strDuration.IsEmpty()) {
			r.bottom = r.top + r.Height() * 55 / 100;
		}
		dc.SelectObject(&m_fontTime);
		dc.SetTextColor(TextColor());
		dc.DrawText(GetPosition(m_strTime), r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);

		if (!strDuration.IsEmpty()) {
			r.top = r.bottom;
			r.bottom = m_rcClock.bottom;
			dc.SelectObject(&m_fontDuration);
			dc.SetTextColor(BlendColor(TextColor(), BarColor(), 25));
			dc.DrawText(strDuration, r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
		}
	}

	paintDC.BitBlt(0, 0, rc.Width(), rc.Height(), &dc, 0, 0, SRCCOPY);
	dc.SelectObject(pOldFont);
	dc.SelectObject(pOldBitmap);
}

void CPlayerTileBar::OnSize(UINT nType, int cx, int cy)
{
	__super::OnSize(nType, cx, cy);

	Invalidate(FALSE);
}

void CPlayerTileBar::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == TIMER_UPDATE) {
		if (IsWindowVisible() && GetState() != m_state) {
			Invalidate(FALSE);
		}
		return;
	}

	__super::OnTimer(nIDEvent);
}

void CPlayerTileBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	m_pressed = HitTest(point);

	if (m_pressed == PART_NONE) {
		// move the window, like the free area of the toolbar
		if (!m_pMainFrame->m_bFullScreen && !m_pMainFrame->IsZoomed()) {
			MapWindowPoints(m_pMainFrame, &point, 1);
			m_pMainFrame->PostMessageW(WM_NCLBUTTONDOWN, HTCAPTION, MAKELPARAM(point.x, point.y));
		}
		return;
	}

	SetCapture();
	if (m_pressed == PART_VOLUME) {
		if (AfxGetAppSettings().fMute) {
			m_pMainFrame->PostMessageW(WM_COMMAND, ID_VOLUME_MUTE);
		}
		SetVolumeFromPoint(point);
	}
	Invalidate(FALSE);
}

void CPlayerTileBar::OnLButtonDblClk(UINT nFlags, CPoint point)
{
	// two fast clicks
	OnLButtonDown(nFlags, point);
}

void CPlayerTileBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	const part_t pressed = m_pressed;
	if (pressed == PART_NONE) {
		return;
	}
	m_pressed = PART_NONE;
	ReleaseCapture();

	if (pressed != PART_VOLUME && pressed == HitTest(point)) {
		Execute(pressed);
	}
	Invalidate(FALSE);
}

void CPlayerTileBar::OnRButtonDown(UINT nFlags, CPoint point)
{
	UINT cmd = 0;
	switch (HitTest(point)) {
	case PART_PREVIOUS: cmd = ID_NAVIGATE_SKIPBACKFILE;    break;
	case PART_NEXT:     cmd = ID_NAVIGATE_SKIPFORWARDFILE; break;
	case PART_STOP:     cmd = ID_FILE_CLOSEPLAYLIST;       break;
	case PART_FOLDER:   cmd = ID_MENU_RECENT_FILES;        break;
	case PART_VOLUME:   cmd = ID_VOLUME_MUTE;              break;
	}

	if (cmd) {
		m_pMainFrame->PostMessageW(WM_COMMAND, cmd);
	}
}

void CPlayerTileBar::OnRButtonUp(UINT nFlags, CPoint point)
{
	if (HitTest(point) == PART_NONE) {
		__super::OnRButtonUp(nFlags, point);
	}
}

void CPlayerTileBar::OnMouseMove(UINT nFlags, CPoint point)
{
	if (!m_bTrackingMouseLeave) {
		TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hWnd };
		m_bTrackingMouseLeave = !!TrackMouseEvent(&tme);
	}

	if (m_pressed == PART_VOLUME) {
		SetVolumeFromPoint(point);
	}

	const part_t hot = HitTest(point);
	if (hot != m_hot) {
		m_hot = hot;
		Invalidate(FALSE);
	}
}

void CPlayerTileBar::OnMouseLeave()
{
	m_bTrackingMouseLeave = false;
	m_hot = PART_NONE;
	Invalidate(FALSE);
}

BOOL CPlayerTileBar::OnMouseWheel(UINT nFlags, short zDelta, CPoint point)
{
	CPoint pt(point);
	ScreenToClient(&pt);

	if (HitTest(pt) == PART_VOLUME) {
		m_pMainFrame->PostMessageW(WM_COMMAND, zDelta > 0 ? ID_VOLUME_UP : ID_VOLUME_DOWN);
		return TRUE;
	}

	return __super::OnMouseWheel(nFlags, zDelta, point);
}

BOOL CPlayerTileBar::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	CPoint point;
	GetCursorPos(&point);
	ScreenToClient(&point);

	const bool bHand = nHitTest == HTCLIENT && IsPartEnabled(HitTest(point));
	::SetCursor(::LoadCursorW(nullptr, bHand ? IDC_HAND : IDC_ARROW));
	return TRUE;
}

void CPlayerTileBar::OnCaptureChanged(CWnd* pWnd)
{
	if (pWnd != this) {
		m_pressed = PART_NONE;
		Invalidate(FALSE);
	}
	__super::OnCaptureChanged(pWnd);
}
