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

COLORREF BlendColor(const COLORREF color1, const COLORREF color2, const int percent2);

// The top of a tile is shifted to the right and the bottom to the left by this value, relative to its center.
int GetTileSlant(const int height);

// The images are opaque and have the given size in pixels. The scale is 100 for 96 dpi.
CStringA MakeTileBarSvg(const CSize& size, const int scale, const COLORREF background,
	const std::vector<tile_t>& tiles, const volume_steps_t& volume);

// Heartbeat that runs through the "Pause" tile. The phase is 0..999, -1 gives a flat line.
CStringA MakeBeatSvg(const CSize& size, const COLORREF background, const COLORREF ink, const int phase);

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

// Seek bar: a slanted bar, the played part has the accent color and contains a line that ends with a heartbeat.
struct heartbeat_t {
	CRect    rect;           // position without the slant
	int      position  = -1; // end of the played part, -1: nothing is loaded
	int      buffered  = -1; // end of the available part, -1: everything is available
	int      lineStart = -1; // the line starts here, after the text in the played part, -1: only the heartbeat
	COLORREF background = 0;
	COLORREF channel    = 0;
	COLORREF accent     = 0;
	COLORREF ink        = 0; // color of the line
};

// Space that the heartbeat needs at the end of the played part.
int GetHeartbeatWidth(const int scale);
CStringA MakeHeartbeatSvg(const CSize& size, const int scale, const heartbeat_t& bar);
