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
#include "PPageAccelTbl.h"

#define TIMER_UPDATE 1
#define TIMER_BEAT   2

constexpr int BEAT_INTERVAL = 40; // ms

namespace
{
	// for 96 dpi
	struct tile_metrics_t {
		int height;
		int icon;      // with a text below
		int iconAlone;
		int label;     // font sizes
		int time;
		int duration;
		bool bLabels;
		bool bTwoLines; // of the clock
	};
	const tile_metrics_t TileMetrics[BAR_SIZE_COUNT] = {
		{ 22, 15, 15, 11, 13, 13, false, false },
		{ 34, 15, 22, 11, 16, 12, true,  true  },
		{ 52, 25, 30, 13, 20, 15, true,  true  },
	};

	const tile_metrics_t& Metrics()
	{
		return TileMetrics[std::clamp(AfxGetAppSettings().nBarSize, 0, BAR_SIZE_COUNT - 1)];
	}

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

	CString JumpText(const wchar_t sign)
	{
		CString str;
		str.Format(L"%c%d s", sign, AfxGetAppSettings().nJumpButton);
		return str;
	}
}

// CPlayerTileBar

IMPLEMENT_DYNAMIC(CPlayerTileBar, CWnd)

CPlayerTileBar::CPlayerTileBar(CMainFrame* pMainFrame, const bool bHideTile/* = false*/)
	: m_pMainFrame(pMainFrame)
	, m_bHideTile(bHideTile)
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
	SetTimer(TIMER_BEAT, BEAT_INTERVAL, nullptr);

	return true;
}

int CPlayerTileBar::GetHeight(CMainFrame* pMainFrame)
{
	return pMainFrame->ScaleY(Metrics().height + 17);
}

int CPlayerTileBar::GetMinWidth() const
{
	return Scale(540);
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

bool CPlayerTileBar::IsLoaded() const
{
	return IsPartEnabled(PART_STOP);
}

// something is switched on
bool CPlayerTileBar::IsPartOn(const part_t part) const
{
	switch (part) {
	case PART_PLAYLIST:   return !!m_pMainFrame->m_wndPlaylistBar.IsWindowVisible();
	case PART_FULLSCREEN: return m_pMainFrame->m_bFullScreen;
	case PART_MUTE:       return !!AfxGetAppSettings().fMute;
	}
	return false;
}

bool CPlayerTileBar::IsPartEnabled(const part_t part) const
{
	UINT nID = 0;
	switch (part) {
	case PART_PREVIOUS: nID = ID_NAVIGATE_SKIPBACK;    break;
	case PART_PLAY:     nID = ID_PLAY_PLAY;            break;
	case PART_NEXT:     nID = ID_NAVIGATE_SKIPFORWARD; break;
	case PART_BACKWARD:
	case PART_FORWARD:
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
		(int)TileBarColor(),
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
		m_pressed,
		m_layoutBarSize,
		m_layoutJump,
		(int)m_rcVolumeText.left,
		(int)m_rcBeat.left
	};
}

CString CPlayerTileBar::GetVolumeText() const
{
	if (AfxGetAppSettings().fMute) {
		return ResStr(IDS_TILE_MUTE);
	}
	CString str;
	str.Format(L"%d %%", m_pMainFrame->GetVolume());
	return str;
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

	const auto& s = AfxGetAppSettings();
	const tile_metrics_t& metrics = Metrics();
	const int scale = Scale(100);
	if (m_layoutScale != scale || m_layoutBarSize != s.nBarSize) {
		auto MakeFont = [&](CFont& font, const int height, const int weight) {
			CreateBarFont(font, Scale(height), weight);
		};
		MakeFont(m_fontTime, metrics.time, FW_BOLD);
		MakeFont(m_fontDuration, metrics.duration, FW_NORMAL);
		MakeFont(m_fontLabel, metrics.label, FW_SEMIBOLD);
		MakeFont(m_fontVolume, metrics.time - 1, FW_BOLD);
	}

	// the space is enough for hours, otherwise the tiles would move when the next video is longer or shorter
	const int positionWidth = std::max(GetTextWidth(dc, GetPosition(m_strTime), m_fontTime), GetTextWidth(dc, L"0:00:00", m_fontTime));
	const int durationWidth = std::max(GetTextWidth(dc, GetDuration(m_strTime), m_fontDuration), GetTextWidth(dc, L"/ 0:00:00", m_fontDuration));
	const int clockWidth = Scale(4) + (metrics.bTwoLines
		? std::max({ positionWidth, durationWidth, Scale(60) })
		: std::max(positionWidth + durationWidth + Scale(6), Scale(110)));
	const bool bRunning = IsRunning();
	if (m_layoutSize == rc.Size() && m_layoutScale == scale && m_layoutClock == clockWidth && m_bLayoutRunning == bRunning
			&& m_layoutBarSize == s.nBarSize && m_layoutJump == s.nJumpButton) {
		return;
	}
	m_layoutSize     = rc.Size();
	m_layoutScale    = scale;
	m_layoutClock    = clockWidth;
	m_bLayoutRunning = bRunning;
	m_layoutBarSize  = s.nBarSize;
	m_layoutJump     = s.nJumpButton;

	m_labels[PART_PREVIOUS]   = ResStr(IDS_TILE_PREVIOUS);
	m_labels[PART_BACKWARD]   = JumpText(L'\x2212');
	m_labels[PART_PLAY]       = ResStr(bRunning ? IDS_AG_PAUSE : IDS_AG_PLAY);
	m_labels[PART_FORWARD]    = JumpText(L'+');
	m_labels[PART_NEXT]       = ResStr(IDS_TILE_NEXT);
	m_labels[PART_STOP]       = ResStr(IDS_AG_STOP);
	m_labels[PART_FOLDER]     = ResStr(IDS_TILE_FOLDER);
	m_labels[PART_PLAYLIST]   = ResStr(IDS_TILE_PLAYLIST);
	m_labels[PART_FULLSCREEN] = ResStr(IDS_AG_FULLSCREEN);
	m_labels[PART_HIDE]       = ResStr(IDS_TILE_HIDE);

	const int height = Scale(metrics.height);
	const int margin = Scale(14);
	const int space  = Scale(14);
	const int gap    = Scale(8);
	const int top    = Scale(6);
	const int bottom = top + height;
	const int middle = (top + bottom) / 2;
	const int slant  = GetTileSlant(height);

	const int foldersWidth = Scale(18);
	const int foldersGap   = Scale(3);
	const int muteWidth   = Scale(30);
	const int stepsWidth  = Scale(64);
	const int stepsHeight = std::min(height - Scale(6), Scale(30));
	const int numberWidth = std::max(GetTextWidth(dc, L"100 %", m_fontVolume), GetTextWidth(dc, ResStr(IDS_TILE_MUTE), m_fontVolume)) + Scale(4);
	const int beatWidth   = Scale(metrics.icon * 5 / 2);
	const int iconSpace   = Scale(6);

	int textWidths[TILE_COUNT] = {};
	int textTotal = 0;
	int textTiles = 0; // tiles with a text
	for (int i = 0; i < TILE_COUNT; i++) {
		if (!HasText((part_t)i) || !IsPartUsed((part_t)i)) {
			continue;
		}
		textTiles++;
		textWidths[i] = GetTextWidth(dc, m_labels[i], m_fontLabel);
		if (i == PART_PLAY) {
			// the tiles must not move when the playback is paused
			textWidths[i] = std::max({
				GetTextWidth(dc, ResStr(IDS_AG_PLAY), m_fontLabel),
				GetTextWidth(dc, ResStr(IDS_AG_PAUSE), m_fontLabel),
				Scale(metrics.icon) + iconSpace + beatWidth
			});
		}
		textTotal += textWidths[i];
	}

	// The number of the volume and the clock are hidden if there is not enough space for the tiles.
	int left = 0;
	int available = 0;
	int muteLeft = 0;
	auto TryLayout = [&](const bool bClock, const bool bNumber) {
		int right = rc.right - margin;
		m_rcVolumeText.SetRectEmpty();
		if (bNumber) {
			m_rcVolumeText.SetRect(right - numberWidth, top, right, bottom);
			right -= numberWidth + Scale(8);
		}
		m_rects[PART_VOLUME].SetRect(right - stepsWidth, middle - stepsHeight / 2, right, middle + stepsHeight / 2);
		muteLeft = right - stepsWidth - Scale(8) - slant - muteWidth;

		left = margin + slant;
		m_rcClock.SetRectEmpty();
		if (bClock) {
			m_rcClock.SetRect(margin, top, margin + clockWidth, bottom);
			left += clockWidth + space;
		}

		const int gaps = (textTiles - 1) * gap + foldersGap + foldersWidth;
		available = std::max(muteLeft - gap - left - gaps, textTiles);

		return metrics.bLabels ? (available - textTotal) / (textTiles + 1) >= Scale(6) : available >= textTiles * Scale(32);
	};

	m_bLabels = metrics.bLabels;
	if (!TryLayout(true, true) && !TryLayout(true, false)) {
		m_bLabels = false;
		TryLayout(true, false);
		if (available < textTiles * Scale(28)) {
			TryLayout(false, false);
		}
	}

	// "Play" is wider than the other tiles
	const int tileWidth = std::min(available * 10 / (textTiles * 10 + 6), Scale(170));
	const int playWidth = std::min(available - tileWidth * (textTiles - 1), tileWidth * 16 / 10);

	int widths[TILE_COUNT] = {};
	bool bUniform = true;
	for (int i = 0; i < TILE_COUNT; i++) {
		if (HasText((part_t)i) && IsPartUsed((part_t)i)) {
			widths[i] = i == PART_PLAY ? playWidth : tileWidth;
			bUniform = bUniform && (!m_bLabels || textWidths[i] <= widths[i] - Scale(6));
		}
	}
	int x = left;
	if (bUniform) {
		x += (available - tileWidth * (textTiles - 1) - playWidth) / 2;
	} else {
		// In a small window the width of the tiles depends on the texts.
		const int padding = (available - textTotal) / (textTiles + 1);
		for (int i = 0; i < TILE_COUNT; i++) {
			if (HasText((part_t)i) && IsPartUsed((part_t)i)) {
				widths[i] = textWidths[i] + (i == PART_PLAY ? padding * 2 : padding);
			}
		}
	}
	widths[PART_FOLDERS] = foldersWidth;
	widths[PART_MUTE]   = muteWidth;

	const int iconSize = Scale(m_bLabels ? metrics.icon : metrics.iconAlone);
	const int iconTop  = m_bLabels ? top + Scale(3) : middle - iconSize / 2;

	m_rcBeat.SetRectEmpty();
	for (int i = 0; i < TILE_COUNT; i++) {
		if (!IsPartUsed((part_t)i)) {
			continue; // its rectangles stay empty
		}
		const int width = widths[i];
		if (i == PART_FOLDERS) {
			x -= gap - foldersGap;
		} else if (i == PART_MUTE) {
			x = muteLeft;
		}
		m_rects[i].SetRect(x, top, x + width, bottom);

		int size = iconSize;
		int y    = iconTop;
		if (!HasText((part_t)i)) {
			size = i == PART_FOLDERS ? Scale(12) : Scale(std::min(metrics.iconAlone, 20));
			y    = middle - size / 2;
		}
		int iconLeft = x + (width - size) / 2;
		if (i == PART_PLAY && width >= size + iconSpace + beatWidth + slant * 2 + Scale(4)) {
			iconLeft -= (iconSpace + beatWidth) / 2;
			m_rcBeat.SetRect(iconLeft + size + iconSpace, y, iconLeft + size + iconSpace + beatWidth, y + size);
		}
		m_rcIcons[i].SetRect(iconLeft, y, iconLeft + size, y + size);
		m_rcLabels[i].SetRect(x, iconTop + iconSize, x + width, bottom - Scale(2));

		x += width + gap;
	}

	UpdateTooltips();
}

UINT CPlayerTileBar::GetCommand(const part_t part)
{
	switch (part) {
	case PART_PREVIOUS:   return ID_NAVIGATE_SKIPBACK;
	case PART_BACKWARD:   return ID_PLAY_JUMPBACKWARD;
	case PART_PLAY:       return ID_PLAY_PLAYPAUSE;
	case PART_FORWARD:    return ID_PLAY_JUMPFORWARD;
	case PART_NEXT:       return ID_NAVIGATE_SKIPFORWARD;
	case PART_STOP:       return ID_PLAY_STOP;
	case PART_FOLDER:     return ID_FILE_OPENDIRECTORY;
	case PART_FOLDERS:    return ID_MENU_FOLDERS;
	case PART_PLAYLIST:   return ID_VIEW_PLAYLIST;
	case PART_FULLSCREEN: return ID_VIEW_FULLSCREEN;
	case PART_MUTE:       return ID_VOLUME_MUTE;
	}
	return 0;
}

void CPlayerTileBar::UpdateTooltips()
{
	CString jumpBackward, jumpForward;
	jumpBackward.Format(ResStr(IDS_TILE_JUMP_BACKWARD), AfxGetAppSettings().nJumpButton);
	jumpForward.Format(ResStr(IDS_TILE_JUMP_FORWARD), AfxGetAppSettings().nJumpButton);

	const CString tips[PART_COUNT] = {
		ResStr(IDS_AG_PREVIOUS),
		jumpBackward,
		ResStr(m_bLayoutRunning ? IDS_AG_PAUSE : IDS_AG_PLAY),
		jumpForward,
		ResStr(IDS_AG_NEXT),
		ResStr(IDS_AG_STOP) + L" | " + ResStr(IDS_AG_CLOSE),
		ResStr(IDS_AG_OPEN_DIR) + L" | " + ResStr(IDS_RECENT_FILES),
		ResStr(IDS_MENU_FOLDERS),
		ResStr(IDS_FULLSCREENBAR_PLAYLIST),
		ResStr(IDS_AG_FULLSCREEN),
		ResStr(IDS_TILE_HIDE_TIP),
		ResStr(IDS_AG_VOLUME_MUTE),
		ResStr(IDS_TILE_VOLUME)
	};
	for (int i = 0; i < PART_COUNT; i++) {
		CString tip = tips[i];
		if (const UINT cmd = GetCommand((part_t)i)) {
			const CString key = CPPageAccelTbl::MakeAccelShortcutLabel(cmd);
			if (!key.IsEmpty()) {
				tip.AppendFormat(L"   [%s]", key.GetString());
			}
		}
		m_tooltip.SetToolRect(this, i + 1, m_rects[i]);
		m_tooltip.UpdateTipText(tip, this, i + 1);
	}
}

COLORREF CPlayerTileBar::GetTileColor(const part_t part) const
{
	static const COLORREF colors[TILE_COUNT] = {
		RGB(0x3D, 0xF0, 0xA2),
		RGB(0x3B, 0xE4, 0xC0),
		CLR_INVALID, // accent color
		RGB(0x36, 0xD6, 0xDC),
		RGB(0x35, 0xC9, 0xF0),
		RGB(0x6F, 0x9B, 0xFF),
		RGB(0xA8, 0x86, 0xFF),
		RGB(0xA8, 0x86, 0xFF),
		RGB(0xDD, 0x80, 0xE4),
		RGB(0xFF, 0x7F, 0xB0),
		RGB(0xFF, 0x88, 0x9F),
		RGB(0xFF, 0x8F, 0x8F)
	};

	const auto& s = AfxGetAppSettings();
	COLORREF color = part == PART_PLAY ? s.clrAccent : s.nBarStyle == BAR_STYLE_TILES_COLORFUL ? colors[part] : TileColor();

	if (!IsPartEnabled(part)) {
		return BlendColor(color, TileBarColor(), 60);
	}
	if (part == PART_PLAY && !IsRunning() && IsLoaded()) {
		color = BlendColor(color, TileBarColor(), 35); // paused
	}
	if (IsPartOn(part)) {
		// the outline has the full color
		color = BlendColor(s.nBarStyle == BAR_STYLE_TILES_COLORFUL ? color : s.clrAccent, TileBarColor(), 72);
	}
	if (part == m_pressed) {
		color = BlendColor(color, RGB(0, 0, 0), 20);
	} else if (part == m_hot) {
		if (color == TileColor()) {
			color = ThemeRGB(110, 75, 150);
		} else {
			color = BlendColor(color, RGB(255, 255, 255), 22);
		}
	}
	return color;
}

COLORREF CPlayerTileBar::GetTileInk(const part_t part) const
{
	const auto& s = AfxGetAppSettings();
	if (part == PART_PLAY) {
		return ContrastTextColor(s.clrAccent);
	}
	if (IsPartOn(part)) {
		return s.nBarStyle == BAR_STYLE_TILES_COLORFUL ? TextColor() : BlendColor(s.clrAccent, RGB(255, 255, 255), 15);
	}
	if (s.nBarStyle == BAR_STYLE_TILES_COLORFUL) {
		return RGB(22, 10, 30);
	}
	return IsPartEnabled(part) ? TextColor() : BlendColor(TextColor(), TileBarColor(), 60);
}

void CPlayerTileBar::UpdateImage()
{
	const auto& s = AfxGetAppSettings();

	static const tile_icon_t icons[TILE_COUNT] = {
		TILE_ICON_PREVIOUS, TILE_ICON_BACKWARD, TILE_ICON_PLAY, TILE_ICON_FORWARD, TILE_ICON_NEXT, TILE_ICON_STOP,
		TILE_ICON_FOLDER, TILE_ICON_MORE, TILE_ICON_PLAYLIST, TILE_ICON_FULLSCREEN, TILE_ICON_HIDE, TILE_ICON_SPEAKER
	};

	std::vector<tile_t> tiles;
	for (int i = 0; i < TILE_COUNT; i++) {
		const part_t part = (part_t)i;
		if (!IsPartUsed(part)) {
			continue;
		}
		tile_t tile;
		tile.rect = m_rects[i];
		tile.rcIcon = m_rcIcons[i];
		tile.icon = (part == PART_PLAY && IsRunning()) ? TILE_ICON_PAUSE : (part == PART_MUTE && s.fMute) ? TILE_ICON_MUTED : icons[i];
		tile.fill = GetTileColor(part);
		tile.ink  = GetTileInk(part);
		const bool bHot = part == m_hot && m_pressed == PART_NONE && IsPartEnabled(part);
		if (bHot) {
			// the tile is lifted
			tile.rect.OffsetRect(0, -Scale(2));
			tile.rcIcon.OffsetRect(0, -Scale(2));
		}
		tile.bMarked = IsPartOn(part);
		tile.mark    = s.nBarStyle == BAR_STYLE_TILES_COLORFUL ? BlendColor(tile.fill, RGB(255, 255, 255), 55) : s.clrAccent;
		tile.bGlow   = bHot || (part == PART_PLAY && IsPartEnabled(part));
		tiles.emplace_back(tile);
	}

	volume_steps_t volume;
	volume.rect   = m_rects[PART_VOLUME];
	volume.volume = m_pMainFrame->GetVolume();
	volume.bMuted = s.fMute;
	volume.on     = s.clrAccent;
	volume.off    = TileColor();

	CStringA svg = MakeTileBarSvg(m_layoutSize, m_layoutScale, TileBarColor(), tiles, volume);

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

CRect CPlayerTileBar::GetFolderRect() const
{
	CRect rc(m_rects[PART_FOLDER]);
	ClientToScreen(&rc);
	return rc;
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

void CPlayerTileBar::DrawBeat(CDC& dc)
{
	if (m_rcBeat.IsRectEmpty() || !IsPartEnabled(PART_PLAY) || !IsLoaded()) {
		return;
	}

	CRect r = m_rcBeat;
	if (m_hot == PART_PLAY && m_pressed == PART_NONE) {
		r.OffsetRect(0, -Scale(2));
	}

	dc.FillSolidRect(&r, GetTileColor(PART_PLAY));
	CBeatLine::line_t line;
	line.rect  = r;
	line.color = GetTileInk(PART_PLAY);
	line.opacityLeft = line.opacityMiddle = line.opacityRight = 100;
	if (IsRunning()) {
		m_pMainFrame->m_beatLine.Draw(dc, Scale(100), line);
	} else {
		CBeatLine().Draw(dc, Scale(100), line); // flat
	}
}

void CPlayerTileBar::Execute(const part_t part)
{
	if (!IsPartEnabled(part)) {
		return;
	}

	if (part == PART_HIDE) {
		m_pMainFrame->HideFullscreenBars();
		return;
	}

	UINT cmd = GetCommand(part);
	if (part == PART_PLAY && m_pMainFrame->GetMediaState() == -1) {
		cmd = ID_PLAY_PLAY;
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
		dc.FillSolidRect(rc, TileBarColor());
	}

	dc.SetBkMode(TRANSPARENT);
	CFont* pOldFont = dc.SelectObject(&m_fontLabel);

	DrawBeat(dc);

	if (m_bLabels) {
		for (int i = 0; i < TILE_COUNT; i++) {
			if (!IsPartUsed((part_t)i)) {
				continue;
			}
			CRect r = m_rcLabels[i];
			if (i == m_hot && m_pressed == PART_NONE && IsPartEnabled(m_hot)) {
				r.OffsetRect(0, -Scale(2));
			}
			dc.SetTextColor(GetTileInk((part_t)i));
			dc.DrawText(m_labels[i], r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
		}
	}

	if (!m_rcVolumeText.IsRectEmpty()) {
		CRect r = m_rcVolumeText;
		dc.SelectObject(&m_fontVolume);
		dc.SetTextColor(AfxGetAppSettings().fMute ? AfxGetAppSettings().clrAccent : TextColor());
		dc.DrawText(GetVolumeText(), r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
	}

	if (!m_rcClock.IsRectEmpty() && !m_strTime.IsEmpty()) {
		const CString strDuration = GetDuration(m_strTime);
		CRect r = m_rcClock;
		const bool bTwoLines = Metrics().bTwoLines;
		if (!strDuration.IsEmpty() && bTwoLines) {
			r.bottom = r.top + r.Height() * 55 / 100;
		}
		dc.SelectObject(&m_fontTime);
		dc.SetTextColor(TextColor());
		dc.DrawText(GetPosition(m_strTime), r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);

		if (!strDuration.IsEmpty()) {
			if (bTwoLines) {
				r.top = r.bottom;
				r.bottom = m_rcClock.bottom;
			} else {
				r.left += GetTextWidth(dc, GetPosition(m_strTime), m_fontTime) + Scale(5);
			}
			dc.SelectObject(&m_fontDuration);
			dc.SetTextColor(BlendColor(TextColor(), TileBarColor(), 25));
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

	if (nIDEvent == TIMER_BEAT) {
		if (!m_rcBeat.IsRectEmpty() && IsWindowVisible() && m_bLayoutRunning) {
			CRect r = m_rcBeat;
			r.top -= Scale(2);
			InvalidateRect(r, FALSE);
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
	case PART_BACKWARD:
	case PART_FORWARD:  cmd = ID_MENU_JUMPBUTTON;          break;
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
		UpdateTooltips(); // the keys can be changed in the options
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
