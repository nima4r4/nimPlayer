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

#pragma once

#include <deque>
#include <functional>

// Style of the seek bar and of the control bar, a part of the theme
enum bar_style_t : int {
	BAR_STYLE_CONSOLE = 0,    // toolbar with icons
	BAR_STYLE_TILES,          // slanted tiles and a heartbeat line as seek bar
	BAR_STYLE_TILES_COLORFUL, // the same, every tile has its own color
	BAR_STYLE_COUNT
};

// Returns true if the current theme uses the slanted tiles and the heartbeat line.
bool UseTileBar();

enum tile_icon_t : int {
	TILE_ICON_PREVIOUS,
	TILE_ICON_PLAY,
	TILE_ICON_PAUSE,
	TILE_ICON_NEXT,
	TILE_ICON_STOP,
	TILE_ICON_FOLDER,
	TILE_ICON_PLAYLIST,
	TILE_ICON_FULLSCREEN,
	TILE_ICON_BACKWARD,
	TILE_ICON_FORWARD,
	TILE_ICON_MORE,
	TILE_ICON_SPEAKER,
	TILE_ICON_MUTED,
	TILE_ICON_SEARCH,
	TILE_ICON_ADD_FOLDER,
	TILE_ICON_CLEAR_LIST,
	TILE_ICON_DOTS,
	TILE_ICON_LOCKED,
	TILE_ICON_UNLOCKED,
	TILE_ICON_OPTIONS,
	TILE_ICON_INFO,
	TILE_ICON_WINDOWED,
	TILE_ICON_MINIMIZE,
	TILE_ICON_MAXIMIZE,
	TILE_ICON_RESTORE,
	TILE_ICON_CLOSE,
	TILE_ICON_HIDE,
	TILE_ICON_COUNT
};

struct tile_t {
	CRect       rect;            // position without the slant
	CRect       rcIcon;          // square
	tile_icon_t icon     = TILE_ICON_PLAY;
	COLORREF    fill     = 0;
	COLORREF    ink      = 0;    // icon and text
	COLORREF    mark     = 0;    // color of the outline that shows that something is switched on
	bool        bMarked  = false;
	bool        bGlow    = false;
};

struct volume_steps_t {
	CRect    rect = { 0, 0, 0, 0 };
	int      volume = 0; // 0..100
	bool     bMuted = false;
	COLORREF on     = 0;
	COLORREF off    = 0;
};

constexpr int VOLUME_STEP_COUNT = 8;

// Size of the slanted tiles
enum bar_size_t : int {
	BAR_SIZE_SMALL = 0,
	BAR_SIZE_MEDIUM,
	BAR_SIZE_LARGE,
	BAR_SIZE_COUNT
};

// Background of the bars with the slanted tiles
COLORREF TileBarColor();
// Italic font of these bars, the height is given in pixels.
void CreateBarFont(CFont& font, const int height, const int weight);

COLORREF BlendColor(const COLORREF color1, const COLORREF color2, const int percent2);

// The top of a tile is shifted to the right and the bottom to the left by this value, relative to its center.
int GetTileSlant(const int height);

// The images are opaque and have the given size in pixels. The scale is 100 for 96 dpi.
CStringA MakeTileBarSvg(const CSize& size, const int scale, const COLORREF background,
	const std::vector<tile_t>& tiles, const volume_steps_t& volume);

// Draws a single icon, the background stays visible.
void DrawTileIcon(CDC& dc, const CRect& rect, const tile_icon_t icon, const COLORREF color);
// Draws a single tile, the background stays visible. The slant is inside of the rectangle.
void DrawTile(CDC& dc, const CRect& rect, const int scale, const COLORREF color);

// Clearly different colors for the groups and the tabs of the playlist.
COLORREF GetVariedColor(const int index);

// Message on the video, the background is transparent.
struct osd_image_t {
	CRect          plate = { 0, 0, 0, 0 }; // position without the slant, empty: no plate
	int            slant     = 0;     // shift of the top edge to the right and of the bottom edge to the left
	int            opacity   = 100;   // of the plate and of the shade, in percent
	COLORREF       fill      = 0;
	COLORREF       accent    = 0;
	bool           bEdge     = false; // accent line on the left side
	bool           bGlow     = false;
	int            shade     = 0;     // the whole image gets darker to this side: -1 left, 1 right
	tile_icon_t    icon      = TILE_ICON_COUNT;
	CRect          rcIcon;
	COLORREF       iconColor = 0;
	volume_steps_t volume;            // empty rect: not visible
};
CStringA MakeOsdSvg(const CSize& size, const int scale, const osd_image_t& image);

// Look of the item that is played in the playlist
enum playlist_row_t : int {
	PLAYLIST_ROW_LINE = 0, // line with a heartbeat at the lower edge
	PLAYLIST_ROW_FILLED,   // the played part is filled with the accent color
	PLAYLIST_ROW_COUNT
};

// CBeatLine - line that shows the sound and runs from the right to the left like the one of a heart monitor.
// Every point is measured. A sudden sound gives a high beat that fades like the sound, steady sound only
// a small ripple and silence a flat line. It is moved by the main window and drawn by the seek bars,
// by the "Pause" tile and by the playlist.
class CBeatLine
{
	std::deque<float> m_points; // -1..1, the last one is the newest
	double m_offset  = 0.0;     // ms since the newest point
	double m_average = 0.0;     // of the sound, it follows within some tenths of a second
	double m_loudest = 0.0;     // of the last seconds
	double m_previous = 0.0;
	bool   m_bUp = false;

	void AddPoint(const int level);

public:
	static constexpr int INTERVAL = 30; // ms between two points
	static constexpr int LEVEL_RANGE = 60; // dB

	struct line_t {
		CRect    rect;           // the front of the line is on the right side
		int      baseline = 50;  // percent of the height, the beats go only up if it is below the middle
		CRect    space = { 0, 0, 0, 0 }; // high beats are only allowed here, empty: everywhere
		COLORREF color = 0;
		int      width = 20;     // 1/10 pixel for 96 dpi
		int      opacityLeft   = 6; // percent
		int      opacityMiddle = 20;
		int      opacityRight  = 70;
	};

	void Reset() { *this = CBeatLine(); }
	// GetLevel(from, to) returns the loudest level of a part of the sound, its parameters are the time that has passed
	// since then in ms. The level is 0..1000 for -LEVEL_RANGE..0 dB, -1 if it is unknown.
	void Advance(const double ms, const std::function<int(double, double)>& GetLevel);
	void Draw(CDC& dc, const int scale, const line_t& line) const;
};

// Seek bar, the played part has the accent color. The line with the heartbeats is drawn on top of it.
struct heartbeat_t {
	CRect    rect;
	int      position  = -1; // end of the played part, -1: nothing is loaded
	int      buffered  = -1; // end of the available part, -1: everything is available
	COLORREF background = 0;
	COLORREF channel    = 0;
	COLORREF accent     = 0;
};

// Space that the heartbeat needs at the end of the played part.
int GetHeartbeatWidth(const int scale);
CStringA MakeHeartbeatSvg(const CSize& size, const int scale, const heartbeat_t& bar);

// CHeartbeatBar - draws the seek bar with the heartbeats and the name, in the window and in fullscreen mode
class CHeartbeatBar
{
	CBitmap m_bitmap; // without the line and the text
	std::array<int, 12> m_state = {};
	CFont   m_font;
	int     m_fontScale = 0;

	CString m_text;
	CRect   m_rcText;
	bool    m_bTextPlayed  = false;
	int     m_minTextWidth = 0;

public:
	// Only the rectangle and the positions of "bar" are used, the colors are those of the theme.
	// Returns true if the bar looks different than before, apart from the line and the text.
	bool Draw(CDC& dc, const CSize& size, const int scale, heartbeat_t bar, const CString& text, const CBeatLine& beats);
	// The text is above everything else.
	void DrawText(CDC& dc);
};
