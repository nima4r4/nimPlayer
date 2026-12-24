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
	TILE_ICON_COUNT
};

struct tile_t {
	CRect       rect;            // position without the slant
	CRect       rcIcon;          // square
	tile_icon_t icon     = TILE_ICON_PLAY;
	COLORREF    fill     = 0;
	COLORREF    ink      = 0;    // icon and text
	COLORREF    mark     = 0;    // color of the line that shows that something is switched on
	bool        bMarked  = false;
	bool        bGlow    = false;
};

struct volume_steps_t {
	CRect    rect;
	int      volume = 0; // 0..100
	bool     bMuted = false;
	COLORREF on     = 0;
	COLORREF off    = 0;
};

constexpr int VOLUME_STEP_COUNT = 8;

COLORREF BlendColor(const COLORREF color1, const COLORREF color2, const int percent2);

// The top of a tile is shifted to the right and the bottom to the left by this value, relative to its center.
int GetTileSlant(const int height);

// The images are opaque and have the given size in pixels. The scale is 100 for 96 dpi.
CStringA MakeTileBarSvg(const CSize& size, const int scale, const COLORREF background,
	const std::vector<tile_t>& tiles, const volume_steps_t& volume);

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
