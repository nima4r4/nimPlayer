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
#include "AppSettings.h"
#include "Misc.h"
#include "BarStyle.h"

// Only integers are written to the images because the decimal separator depends on the locale.
// The unit of the coordinates is 1/10 pixel.

namespace
{
	const char* const TileIcons[TILE_ICON_COUNT] = {
		"M19 5v14L8 12zM5 5v14",
		"M7 5v14l12-7z",
		"M8 5v14M16 5v14",
		"M5 5v14l11-7zM19 5v14",
		"M6 6h12v12H6z",
		"M3 6h7l2 2h9v11H3z",
		"M4 6h16M4 12h16M4 18h10",
		"M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5"
	};

	CStringA HexColor(const COLORREF color)
	{
		CStringA str;
		str.Format("#%02x%02x%02x", GetRValue(color), GetGValue(color), GetBValue(color));
		return str;
	}

	CStringA BeginSvg(const CSize& size, const COLORREF background)
	{
		CStringA svg;
		svg.Format("<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">"
			"<rect x=\"-10\" y=\"-10\" width=\"%d\" height=\"%d\" fill=\"%s\"/>",
			size.cx, size.cy, size.cx * 10, size.cy * 10,
			size.cx * 10 + 20, size.cy * 10 + 20, HexColor(background).GetString());
		return svg;
	}

	// The rounded corners are made with the outline.
	CStringA SlantedPath(const int left, const int top, const int right, const int bottom, const int radius)
	{
		const int slant = GetTileSlant(bottom - top - radius * 2);
		CStringA path;
		path.Format("M%d %dL%d %dL%d %dL%d %dz",
			left + radius + slant, top + radius,
			right - radius + slant, top + radius,
			right - radius - slant, bottom - radius,
			left + radius - slant, bottom - radius);
		return path;
	}

	// Blur is not available in the images, several transparent lines on top of each other look similar.
	void AppendGlow(CStringA& svg, const CStringA& path, const COLORREF color, const int width, const int spread)
	{
		constexpr int layers = 6;
		for (int i = layers; i > 0; i--) {
			svg.AppendFormat("<path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-opacity=\"0.09\" stroke-width=\"%d\" stroke-linejoin=\"round\" stroke-linecap=\"round\"/>",
				path.GetString(), HexColor(color).GetString(), width + spread * 2 * i / layers);
		}
	}
}

bool UseTileBar()
{
	const auto& s = AfxGetAppSettings();
	return s.bUseDarkTheme && s.nBarStyle != BAR_STYLE_CONSOLE;
}

COLORREF BlendColor(const COLORREF color1, const COLORREF color2, const int percent2)
{
	auto Blend = [&](const int c1, const int c2) {
		return (c1 * (100 - percent2) + c2 * percent2) / 100;
	};
	return RGB(
		Blend(GetRValue(color1), GetRValue(color2)),
		Blend(GetGValue(color1), GetGValue(color2)),
		Blend(GetBValue(color1), GetBValue(color2)));
}

int GetTileSlant(const int height)
{
	return height * 125 / 1000; // 14 degrees
}

CStringA MakeTileBarSvg(const CSize& size, const int scale, const COLORREF background,
	const std::vector<tile_t>& tiles, const bool bLabels, const volume_steps_t& volume)
{
	CStringA svg = BeginSvg(size, background);

	const int radius = 5 * scale / 10;

	// below all tiles
	for (const auto& tile : tiles) {
		if (tile.bGlow) {
			AppendGlow(svg, SlantedPath(tile.rect.left * 10, tile.rect.top * 10, tile.rect.right * 10, tile.rect.bottom * 10, radius),
				tile.fill, radius * 2, 9 * scale / 10);
		}
	}

	for (const auto& tile : tiles) {
		const int top    = tile.rect.top * 10;
		const int bottom = tile.rect.bottom * 10;
		const CStringA path  = SlantedPath(tile.rect.left * 10, top, tile.rect.right * 10, bottom, radius);
		const CStringA color = HexColor(tile.fill);

		svg.AppendFormat("<path d=\"%s\" fill=\"%s\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/>",
			path.GetString(), color.GetString(), color.GetString(), radius * 2);

		// the icons are drawn for 24x24
		const int iconSize = (bLabels ? 18 : 24) * scale / 10;
		const int iconX = (tile.rect.left + tile.rect.right) * 5 - iconSize / 2;
		const int iconY = bLabels ? top + 7 * scale / 10 : (top + bottom - iconSize) / 2;
		const int iconScale = iconSize * 1000 / 24;
		svg.AppendFormat("<g transform=\"translate(%d %d) scale(%d.%03d)\"><path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/></g>",
			iconX, iconY, iconScale / 1000, iconScale % 1000, TileIcons[tile.icon], HexColor(tile.ink).GetString());

		if (tile.bMarked) {
			const int half = (tile.rect.right - tile.rect.left) * 10 / 5;
			const int x = (tile.rect.left + tile.rect.right) * 5 - GetTileSlant(bottom - top);
			const int y = bottom - 3 * scale / 10;
			svg.AppendFormat("<path d=\"M%d %dH%d\" stroke=\"%s\" stroke-width=\"%d\" stroke-linecap=\"round\"/>",
				x - half, y, x + half, HexColor(tile.mark).GetString(), 3 * scale / 10);
		}
	}

	// volume
	const CRect& rc = volume.rect;
	if (rc.right > rc.left) {
		const int filled = volume.bMuted ? 0 : (volume.volume * VOLUME_STEP_COUNT + 99) / 100;
		const int pitch  = (rc.right - rc.left) * 10 / VOLUME_STEP_COUNT;
		const int width  = pitch * 5 / 8;
		const int full   = (rc.bottom - rc.top) * 10;
		for (int i = 0; i < VOLUME_STEP_COUNT; i++) {
			const int height = full * (22 + 78 * i / (VOLUME_STEP_COUNT - 1)) / 100;
			const int x = rc.left * 10 + pitch * i + pitch / 5;
			const CStringA path = SlantedPath(x, rc.bottom * 10 - height, x + width, rc.bottom * 10, 0);
			svg.AppendFormat("<path d=\"%s\" fill=\"%s\"/>", path.GetString(), HexColor(i < filled ? volume.on : volume.off).GetString());
		}
		if (volume.bMuted) {
			svg.AppendFormat("<path d=\"M%d %dL%d %d\" stroke=\"%s\" stroke-width=\"%d\" stroke-linecap=\"round\"/>",
				rc.left * 10 + pitch, rc.top * 10 + pitch / 2, rc.right * 10 - pitch, rc.bottom * 10 - pitch / 2,
				HexColor(volume.on).GetString(), 25 * scale / 100);
		}
	}

	svg.Append("</svg>");
	return svg;
}

int GetHeartbeatWidth(const int scale)
{
	return 41 * scale / 100;
}

CStringA MakeHeartbeatSvg(const CSize& size, const int scale, const heartbeat_t& bar)
{
	CStringA svg = BeginSvg(size, bar.background);

	const int radius = 3 * scale / 10;
	const int top    = bar.rect.top * 10;
	const int bottom = bar.rect.bottom * 10;
	const int left   = bar.rect.left * 10;
	const int right  = bar.rect.right * 10;
	const int y      = (top + bottom) / 2;

	auto AppendBar = [&](const int x, const COLORREF color) {
		if (x - left > radius * 2) {
			svg.AppendFormat("<path d=\"%s\" fill=\"%s\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/>",
				SlantedPath(left, top, x, bottom, radius).GetString(), HexColor(color).GetString(), HexColor(color).GetString(), radius * 2);
		}
	};

	AppendBar(right, bar.channel);
	if (bar.buffered >= 0) {
		AppendBar(std::min(bar.buffered * 10, right), BlendColor(bar.channel, bar.accent, 20));
	}

	if (bar.position >= 0) {
		const int x = bar.position * 10;

		// remaining part
		const int lineLeft  = std::max(bar.lineStart * 10, x + GetHeartbeatWidth(scale) * 10);
		const int lineRight = right - 8 * scale / 10;
		if (lineLeft < lineRight) {
			svg.AppendFormat("<path d=\"M%d %dH%d\" stroke=\"%s\" stroke-width=\"%d\"/>",
				lineLeft, y, lineRight, HexColor(BlendColor(bar.channel, bar.accent, 35)).GetString(), 2 * scale / 10);
		}

		// the heartbeat starts at the end of the played part
		static const CPoint beat[] = {
			{40, -30}, {80, 0}, {120, 0}, {180, -95}, {260, 95}, {320, -35}, {350, 0}, {410, 0}
		}; // distance to the position and height in 1/10 pixel
		CStringA path;
		path.Format("M%d %d", x, y);
		for (const auto& pt : beat) {
			const int px = x + pt.x * scale / 100;
			if (px <= lineRight) {
				path.AppendFormat("L%d %d", px, y + pt.y * scale / 100);
			}
		}
		AppendGlow(svg, path, bar.accent, 3 * scale / 10, 5 * scale / 10);
		svg.AppendFormat("<path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\" stroke-linecap=\"round\"/>",
			path.GetString(), HexColor(bar.accent).GetString(), 3 * scale / 10);

		AppendBar(x, bar.accent);
	}

	svg.Append("</svg>");
	return svg;
}
