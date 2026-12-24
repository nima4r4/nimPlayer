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

#pragma once

// Icons of the options, drawn for 24x24
enum option_icon_t : int {
	OPTION_ICON_CLOCK,
	OPTION_ICON_EYE,
	OPTION_ICON_BOOKMARK,
	OPTION_ICON_LIST,
	OPTION_ICON_FULLSCREEN,
	OPTION_ICON_SUBTITLES,
	OPTION_ICON_MOUSE,
	OPTION_ICON_DROP,
	OPTION_ICON_FILM,
	OPTION_ICON_MUSIC,
	OPTION_ICON_HOME,
	OPTION_ICON_PROFILE,
	OPTION_ICON_COUNT
};

// Builds an image for CSvgImage. All coordinates are integers in 1/10 of a unit
// because the decimal separator of the format functions depends on the locale.
class CSvgDraw
{
	CStringA m_svg;

public:
	// width and height of the image in pixels, size of the drawing in 1/10 units
	CSvgDraw(const int width, const int height, const int viewWidth, const int viewHeight);

	void Rect(const int left, const int top, const int right, const int bottom, const int radius, const COLORREF color, const int opacity = 100);
	void Frame(const int left, const int top, const int right, const int bottom, const int radius, const COLORREF color, const int width);
	void Circle(const int x, const int y, const int radius, const COLORREF color, const int opacity = 100);
	void Ring(const int x, const int y, const int radius, const COLORREF color, const int width);
	void Fill(const CStringA& path, const COLORREF color, const int opacity = 100);
	void Line(const CStringA& path, const COLORREF color, const int width);
	void Icon(const int left, const int top, const int size, const option_icon_t icon, const COLORREF color);

	CStringA Get() const { return m_svg + "</svg>"; }
};

enum switch_state_t : int {
	SWITCH_OFF = 0,
	SWITCH_ON,
	SWITCH_MIXED,
};

struct switch_colors_t {
	COLORREF on      = 0;
	COLORREF knobOn  = 0;
	COLORREF off     = 0;
	COLORREF knobOff = 0;
};

void DrawSwitch(CSvgDraw& svg, const int left, const int top, const int width, const int height, const switch_state_t state, const switch_colors_t& colors);

// Small picture of the player
struct mini_player_t {
	COLORREF back    = 0;     // control bar
	COLORREF tile    = 0;
	COLORREF accent  = 0;
	int      barStyle = 0;    // bar_style_t
	int      barSize  = 1;    // bar_size_t
	bool     bMessage = false; // show a message on the video
	bool     bThemeMessage = false;
	int      messageOpacity = 90; // percent
	bool     bTopBar   = false; // bar with the icons in fullscreen mode
	bool     bSubtitle = false;
	bool     bPlaylist = false;
};
void DrawMiniPlayer(CSvgDraw& svg, const int left, const int top, const int width, const int height, const mini_player_t& player);

// Mouse with the parts that can be selected
enum mouse_part_t : int {
	MOUSE_PART_NONE = 0,
	MOUSE_PART_LEFT,
	MOUSE_PART_RIGHT,
	MOUSE_PART_MIDDLE,
	MOUSE_PART_WHEEL_UP,
	MOUSE_PART_WHEEL_DOWN,
	MOUSE_PART_WHEEL_LEFT,
	MOUSE_PART_WHEEL_RIGHT,
	MOUSE_PART_X1,
	MOUSE_PART_X2,
	MOUSE_PART_GESTURE_LEFT,
	MOUSE_PART_GESTURE_RIGHT,
};
constexpr int MOUSE_PICTURE_WIDTH  = 1100;
constexpr int MOUSE_PICTURE_HEIGHT = 1700;
void DrawMouse(CSvgDraw& svg, const int left, const int top, const mouse_part_t part, const COLORREF body, const COLORREF line, const COLORREF accent);
// position relative to the picture
mouse_part_t GetMousePart(const int x, const int y);
CPoint GetMousePartPoint(const mouse_part_t part);
