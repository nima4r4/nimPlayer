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
#include "BarStyle.h"
#include "OptionsDraw.h"

namespace
{
	const char* const OptionIcons[OPTION_ICON_COUNT] = {
		"M3 12a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M12 7v5l3.5 2",
		"M2 12c5-8 15-8 20 0c-5 8-15 8-20 0zM9 12a3 3 0 1 0 6 0a3 3 0 1 0 -6 0",
		"M6 3h12v18l-6-5l-6 5z",
		"M4 6h16M4 12h16M4 18h9",
		"M3 8V3h5M16 3h5v5M21 16v5h-5M8 21H3v-5",
		"M3 5h18v14H3zM6 15h5M14 15h4M6 11h2M11 11h7",
		"M12 3a6 6 0 0 1 6 6v6a6 6 0 0 1 -12 0V9a6 6 0 0 1 6-6zM12 7v4",
		"M12 3c4 5 6 8 6 11a6 6 0 0 1 -12 0c0-3 2-6 6-11z",
		"M3 5h18v14H3zM8 5v14M16 5v14M3 12h5M16 12h5",
		"M9 18V5l11-2v13M3 18a3 3 0 1 0 6 0a3 3 0 1 0 -6 0M14 16a3 3 0 1 0 6 0a3 3 0 1 0 -6 0",
		"M3 11l9-8l9 8M6 9v11h12V9",
		"M4 6h10M18 6h2M4 12h2M10 12h10M4 18h8M16 18h4M14 6a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M6 12a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M12 18a2 2 0 1 0 4 0a2 2 0 1 0 -4 0"
	};

	CStringA SvgColor(const COLORREF color)
	{
		CStringA str;
		str.Format("#%02x%02x%02x", GetRValue(color), GetGValue(color), GetBValue(color));
		return str;
	}

	CStringA SvgOpacity(const int opacity)
	{
		CStringA str;
		if (opacity < 100) {
			str.Format(" fill-opacity=\"0.%02d\"", opacity);
		}
		return str;
	}

	CStringA Slanted(const int left, const int top, const int right, const int bottom)
	{
		const int slant = (bottom - top) / 4;
		CStringA path;
		path.Format("M%d %dL%d %dL%d %dL%d %dz", left + slant, top, right, top, right - slant, bottom, left, bottom);
		return path;
	}
}

// CSvgDraw

CSvgDraw::CSvgDraw(const int width, const int height, const int viewWidth, const int viewHeight)
{
	m_svg.Format("<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">", width, height, viewWidth, viewHeight);
}

void CSvgDraw::Rect(const int left, const int top, const int right, const int bottom, const int radius, const COLORREF color, const int opacity)
{
	if (right > left && bottom > top) {
		m_svg.AppendFormat("<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\" fill=\"%s\"%s/>",
			left, top, right - left, bottom - top, radius, SvgColor(color).GetString(), SvgOpacity(opacity).GetString());
	}
}

void CSvgDraw::Frame(const int left, const int top, const int right, const int bottom, const int radius, const COLORREF color, const int width)
{
	m_svg.AppendFormat("<rect x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\" rx=\"%d\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\"/>",
		left, top, right - left, bottom - top, radius, SvgColor(color).GetString(), width);
}

void CSvgDraw::Circle(const int x, const int y, const int radius, const COLORREF color, const int opacity)
{
	m_svg.AppendFormat("<circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"%s\"%s/>", x, y, radius, SvgColor(color).GetString(), SvgOpacity(opacity).GetString());
}

void CSvgDraw::Ring(const int x, const int y, const int radius, const COLORREF color, const int width)
{
	m_svg.AppendFormat("<circle cx=\"%d\" cy=\"%d\" r=\"%d\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\"/>", x, y, radius, SvgColor(color).GetString(), width);
}

void CSvgDraw::Fill(const CStringA& path, const COLORREF color, const int opacity)
{
	m_svg.AppendFormat("<path d=\"%s\" fill=\"%s\"%s/>", path.GetString(), SvgColor(color).GetString(), SvgOpacity(opacity).GetString());
}

void CSvgDraw::Line(const CStringA& path, const COLORREF color, const int width)
{
	m_svg.AppendFormat("<path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>",
		path.GetString(), SvgColor(color).GetString(), width);
}

void CSvgDraw::Icon(const int left, const int top, const int size, const option_icon_t icon, const COLORREF color)
{
	const int scale = size * 1000 / 24;
	m_svg.AppendFormat("<g transform=\"translate(%d %d) scale(%d.%03d)\"><path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/></g>",
		left, top, scale / 1000, scale % 1000, OptionIcons[icon], SvgColor(color).GetString());
}

//

void DrawSwitch(CSvgDraw& svg, const int left, const int top, const int width, const int height, const switch_state_t state, const switch_colors_t& colors)
{
	const int radius = height / 2;
	const int knob   = height * 36 / 100;
	const int x = state == SWITCH_ON ? left + width - radius : state == SWITCH_OFF ? left + radius : left + width / 2;

	svg.Rect(left, top, left + width, top + height, radius, state == SWITCH_OFF ? colors.off : colors.on);
	svg.Circle(x, top + radius, knob, state == SWITCH_OFF ? colors.knobOff : colors.knobOn);
}

void DrawMiniPlayer(CSvgDraw& svg, const int left, const int top, const int width, const int height, const mini_player_t& player)
{
	const bool bTiles = player.barStyle != BAR_STYLE_CONSOLE;
	const int right  = left + width;
	const int bottom = top + height;
	const int unit   = height / 20;

	const int tileHeight = unit * (player.barSize == BAR_SIZE_SMALL ? 2 : player.barSize == BAR_SIZE_LARGE ? 5 : 3);
	const int seekHeight = bTiles ? unit * 2 : unit;
	const int barTop     = bottom - tileHeight - seekHeight - unit * 5 / 2;

	auto X = [&](const int percent) { return left + width * percent / 100; };
	auto Y = [&](const int percent) { return top + (barTop - top) * percent / 100; };

	// video
	svg.Rect(left, top, right, Y(24), 0, RGB(0x3F, 0x63, 0x7C));
	svg.Rect(left, Y(22), right, Y(42), 0, RGB(0x86, 0x8E, 0x92));
	svg.Rect(left, Y(41), right, Y(60), 0, RGB(0xD8, 0x9A, 0x62));
	svg.Rect(left, Y(59), right, barTop, 0, RGB(0x1D, 0x45, 0x5C));
	svg.Circle(X(30), Y(60), unit * 2, RGB(0xF7, 0xD3, 0x94));
	svg.Rect(left, Y(66), right, barTop, 0, RGB(0x1D, 0x45, 0x5C));
	CStringA hill;
	hill.Format("M%d %dL%d %dL%d %dL%d %dL%d %dL%d %dz", X(48), barTop, X(60), Y(70), X(70), Y(62), X(84), Y(64), right, Y(82), right, barTop);
	svg.Fill(hill, RGB(0x12, 0x1E, 0x2A));
	svg.Rect(X(72), Y(18), X(77), Y(64), 0, RGB(0xF4, 0xEE, 0xE6));
	svg.Rect(X(72), Y(28), X(77), Y(38), 0, RGB(0xC2, 0x4B, 0x45));
	svg.Rect(X(72), Y(48), X(77), Y(58), 0, RGB(0xC2, 0x4B, 0x45));
	svg.Rect(X(71), Y(12), X(78), Y(19), 0, RGB(0x2A, 0x2F, 0x38));

	if (player.bMessage) {
		if (player.bThemeMessage) {
			const int t = Y(12);
			const int b = t + unit * 4;
			svg.Fill(Slanted(X(5), t, X(33), b), player.back, player.messageOpacity);
			svg.Fill(Slanted(X(5), t, X(5) + unit * 3 / 2, b), player.accent);
			svg.Rect(X(14), t + unit * 3 / 2, X(27), b - unit * 3 / 2, unit / 3, RGB(255, 255, 255));
		} else {
			svg.Rect(X(4), Y(10), X(30), Y(10) + unit * 5 / 2, 0, RGB(0x20, 0x28, 0x30));
			svg.Rect(X(6), Y(10) + unit, X(26), Y(10) + unit * 3 / 2, 0, RGB(0xE0, 0xE0, 0xE0));
		}
	}

	if (player.bTopBar) {
		svg.Rect(left, top, right, top + unit * 2, 0, player.back);
		svg.Rect(X(3), top + unit * 3 / 4, X(34), top + unit * 5 / 4, 0, RGB(0xE0, 0xE0, 0xE0));
		for (int i = 0; i < 5; i++) {
			const int x = X(97) - unit * (i * 2 + 1);
			svg.Rect(x, top + unit / 2, x + unit, top + unit * 3 / 2, unit / 5, i ? BlendColor(player.back, RGB(255, 255, 255), 55) : player.accent);
		}
	}
	if (player.bSubtitle) {
		svg.Rect(X(24), barTop - unit * 4, X(76), barTop - unit * 3, unit / 3, RGB(255, 255, 255));
		svg.Rect(X(32), barTop - unit * 5 / 2, X(68), barTop - unit * 3 / 2, unit / 3, RGB(255, 255, 255));
	}
	if (player.bPlaylist) {
		svg.Rect(X(66), top, right, barTop, 0, player.back);
		for (int i = 0; i < 5; i++) {
			const int y = top + unit + i * unit * 2;
			svg.Rect(X(68), y, X(98), y + unit * 3 / 2, unit / 5, i == 1 ? player.accent : player.tile);
		}
	}

	// control bar
	svg.Rect(left, barTop, right, bottom, 0, player.back);
	const int seekTop = barTop + unit / 2;
	const int played  = X(46);
	if (bTiles) {
		svg.Rect(X(3), seekTop, X(97), seekTop + seekHeight, unit / 5, player.tile);
		svg.Rect(X(3), seekTop, played, seekTop + seekHeight, unit / 5, player.accent);
		CStringA beat;
		const int y = seekTop + seekHeight / 2;
		beat.Format("M%d %dL%d %dL%d %dL%d %dL%d %dL%d %d", X(22), y, X(31), y, X(33), y - unit * 3 / 4, X(36), y + unit * 3 / 4, X(38), y, X(42), y);
		svg.Line(beat, RGB(0x20, 0x10, 0x20), std::max(unit / 4, 6));
	} else {
		svg.Rect(X(3), seekTop, X(97), seekTop + seekHeight, 0, player.tile);
		svg.Rect(X(3), seekTop, played, seekTop + seekHeight, 0, player.accent);
	}

	const int tileTop = seekTop + seekHeight + unit;
	if (bTiles) {
		static const COLORREF colorful[] = { RGB(0x3D, 0xF0, 0xA2), RGB(0xFF, 0x9A, 0x3D), RGB(0x35, 0xC9, 0xF0), RGB(0x6F, 0x9B, 0xFF), RGB(0xDD, 0x80, 0xE4) };
		int x = X(3);
		for (int i = 0; i < 5; i++) {
			const int w = width * (i == 1 ? 26 : 15) / 100;
			const COLORREF color = player.barStyle == BAR_STYLE_TILES_COLORFUL ? colorful[i] : i == 1 ? player.accent : player.tile;
			svg.Fill(Slanted(x, tileTop, x + w, tileTop + tileHeight), color);
			x += w + width * 2 / 100;
		}
	} else {
		for (int i = 0; i < 5; i++) {
			const int x = X(4 + i * 11);
			svg.Rect(x, tileTop, x + width * 8 / 100, tileTop + tileHeight, unit / 2, i == 1 ? player.accent : player.tile);
		}
		svg.Rect(X(76), tileTop + tileHeight / 3, X(96), tileTop + tileHeight * 2 / 3, 0, player.tile);
		svg.Rect(X(76), tileTop + tileHeight / 3, X(89), tileTop + tileHeight * 2 / 3, 0, player.accent);
	}
}

// The mouse stands in the middle, the arrows of the gestures are below it.

static const CRect s_mouseBody(200, 50, 900, 1250);
static const CRect s_mouseWheel(480, 225, 620, 435);
constexpr int MOUSE_BUTTON_BOTTOM = 580;
constexpr int MOUSE_CENTER_X      = 550;

void DrawMouse(CSvgDraw& svg, const int left, const int top, const mouse_part_t part, const COLORREF body, const COLORREF line, const COLORREF accent)
{
	auto P = [&](const char* format, auto... args) {
		CStringA path;
		path.Format(format, args...);
		return path;
	};
	auto Color = [&](const mouse_part_t p) { return part == p ? accent : line; };

	const int l = left + s_mouseBody.left, r = left + s_mouseBody.right, t = top + s_mouseBody.top, b = top + s_mouseBody.bottom;
	const int cx = left + MOUSE_CENTER_X, by = top + MOUSE_BUTTON_BOTTOM;
	const int radius = 350;

	svg.Rect(l, t, r, b, radius, body);
	if (part == MOUSE_PART_LEFT) {
		svg.Fill(P("M%d %dV%dA%d %d 0 0 1 %d %dV%dz", l, by, t + radius, radius, radius, cx, t, by), accent);
	} else if (part == MOUSE_PART_RIGHT) {
		svg.Fill(P("M%d %dV%dA%d %d 0 0 0 %d %dV%dz", r, by, t + radius, radius, radius, cx, t, by), accent);
	}
	svg.Frame(l, t, r, b, radius, line, 26);
	svg.Line(P("M%d %dH%dM%d %dV%d", l, by, r, cx, t, by), line, 20);

	// wheel with arrows
	const int wl = left + s_mouseWheel.left, wr = left + s_mouseWheel.right, wt = top + s_mouseWheel.top, wb = top + s_mouseWheel.bottom;
	svg.Rect(wl, wt, wr, wb, 70, part == MOUSE_PART_MIDDLE ? accent : body);
	svg.Frame(wl, wt, wr, wb, 70, line, 20);
	svg.Line(P("M%d %dl-50 60M%d %dl50 60", cx, wt - 95, cx, wt - 95), Color(MOUSE_PART_WHEEL_UP), 32);
	svg.Line(P("M%d %dl-50 -60M%d %dl50 -60", cx, wb + 95, cx, wb + 95), Color(MOUSE_PART_WHEEL_DOWN), 32);
	svg.Line(P("M%d %dl55 -50M%d %dl55 50", wl - 100, (wt + wb) / 2, wl - 100, (wt + wb) / 2), Color(MOUSE_PART_WHEEL_LEFT), 32);
	svg.Line(P("M%d %dl-55 -50M%d %dl-55 50", wr + 100, (wt + wb) / 2, wr + 100, (wt + wb) / 2), Color(MOUSE_PART_WHEEL_RIGHT), 32);

	// side buttons, the front one is X2
	svg.Rect(l - 60, top + 640, l + 20, top + 790, 30, Color(MOUSE_PART_X2));
	svg.Rect(l - 60, top + 830, l + 20, top + 980, 30, Color(MOUSE_PART_X1));

	const int gy = top + 1450;
	svg.Line(P("M%d %dH%dM%d %dl80 -80M%d %dl80 80", cx - 60, gy, cx - 360, cx - 360, gy, cx - 360, gy), Color(MOUSE_PART_GESTURE_LEFT), 40);
	svg.Line(P("M%d %dH%dM%d %dl-80 -80M%d %dl-80 80", cx + 60, gy, cx + 360, cx + 360, gy, cx + 360, gy), Color(MOUSE_PART_GESTURE_RIGHT), 40);
}

mouse_part_t GetMousePart(const int x, const int y)
{
	if (y >= 1330) {
		return y < 1600 ? (x < MOUSE_CENTER_X ? MOUSE_PART_GESTURE_LEFT : MOUSE_PART_GESTURE_RIGHT) : MOUSE_PART_NONE;
	}
	if (x < s_mouseBody.left + 30 && x > 80 && y >= 620 && y < 1000) {
		return y < 810 ? MOUSE_PART_X2 : MOUSE_PART_X1;
	}
	if (x < s_mouseBody.left || x > s_mouseBody.right || y < s_mouseBody.top || y > MOUSE_BUTTON_BOTTOM) {
		return MOUSE_PART_NONE;
	}

	if (y >= s_mouseWheel.top && y < s_mouseWheel.bottom) {
		if (x >= s_mouseWheel.left && x < s_mouseWheel.right) {
			return MOUSE_PART_MIDDLE;
		}
		if (x >= s_mouseWheel.left - 110 && x < s_mouseWheel.left) {
			return MOUSE_PART_WHEEL_LEFT;
		}
		if (x >= s_mouseWheel.right && x < s_mouseWheel.right + 110) {
			return MOUSE_PART_WHEEL_RIGHT;
		}
	} else if (abs(x - MOUSE_CENTER_X) < 80) {
		return y < s_mouseWheel.top ? MOUSE_PART_WHEEL_UP : MOUSE_PART_WHEEL_DOWN;
	}

	return x < MOUSE_CENTER_X ? MOUSE_PART_LEFT : MOUSE_PART_RIGHT;
}

CPoint GetMousePartPoint(const mouse_part_t part)
{
	switch (part) {
		case MOUSE_PART_LEFT:          return { 290, 430 };
		case MOUSE_PART_RIGHT:         return { 810, 430 };
		case MOUSE_PART_MIDDLE:        return { 620, 330 };
		case MOUSE_PART_WHEEL_UP:      return { 550, 170 };
		case MOUSE_PART_WHEEL_DOWN:    return { 550, 525 };
		case MOUSE_PART_WHEEL_LEFT:    return { 390, 330 };
		case MOUSE_PART_WHEEL_RIGHT:   return { 710, 330 };
		case MOUSE_PART_X1:            return { 140, 905 };
		case MOUSE_PART_X2:            return { 140, 715 };
		case MOUSE_PART_GESTURE_LEFT:  return { 190, 1450 };
		case MOUSE_PART_GESTURE_RIGHT: return { 910, 1450 };
	}
	return { 550, 700 };
}
