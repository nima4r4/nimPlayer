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
		"M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5",
		"M11 6v12L3 12zM20 6v12l-8-6z",
		"M4 6v12l8-6zM13 6v12l8-6z",
		"M6 9l6 6 6-6",
		"M3 9.5v5h4l5 4v-13l-5 4zM15.5 9a4.5 4.5 0 0 1 0 6M18.5 6a9 9 0 0 1 0 12",
		"M3 9.5v5h4l5 4v-13l-5 4zM16 9.5l5 5M21 9.5l-5 5"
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
	CStringA SlantedPath(const int left, const int top, const int right, const int bottom, const int radius, int slant = -1)
	{
		if (slant < 0) {
			slant = GetTileSlant(bottom - top - radius * 2);
		}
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

	// the icons are drawn for 24x24
	void AppendIcon(CStringA& svg, const CRect& rect, const tile_icon_t icon, const COLORREF color)
	{
		const int iconScale = rect.Width() * 10 * 1000 / 24;
		svg.AppendFormat("<g transform=\"translate(%d %d) scale(%d.%03d)\"><path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/></g>",
			rect.left * 10, rect.top * 10, iconScale / 1000, iconScale % 1000, TileIcons[icon], HexColor(color).GetString());
	}

	void AppendVolume(CStringA& svg, const int scale, const volume_steps_t& volume)
	{
		const CRect& rc = volume.rect;
		if (rc.right <= rc.left) {
			return;
		}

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
	}

	// One beat per period. The unit is 1/1000 of the period and of the height.
	const CPoint BeatPoints[] = {
		{100, 0}, {150, -150}, {200, 0}, {260, 0}, {330, -480}, {430, 480}, {500, -170}, {540, 0}, {1000, 0}
	};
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
	const std::vector<tile_t>& tiles, const volume_steps_t& volume)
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

		if (tile.bMarked) {
			svg.AppendFormat("<path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/>",
				path.GetString(), HexColor(tile.mark).GetString(), radius * 2);
			const int line = 15 * scale / 100;
			svg.AppendFormat("<path d=\"%s\" fill=\"%s\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/>",
				path.GetString(), color.GetString(), color.GetString(), (radius - line) * 2);
		}

		AppendIcon(svg, tile.rcIcon, tile.icon, tile.ink);
	}

	AppendVolume(svg, scale, volume);

	svg.Append("</svg>");
	return svg;
}

CStringA MakeBeatSvg(const CSize& size, const COLORREF background, const COLORREF ink, const int phase)
{
	CStringA svg = BeginSvg(size, background);

	const int period = size.cx * 10;
	const int height = size.cy * 10;
	const int y      = height / 2;

	CStringA path;
	if (phase < 0) {
		path.Format("M0 %dH%d", y, period);
	} else {
		int x = -period * phase / 1000;
		path.Format("M%d %d", x, y);
		for (int i = 0; i < 2; i++) {
			for (const auto& pt : BeatPoints) {
				path.AppendFormat("L%d %d", x + (int)pt.x * period / 1000, y + (int)pt.y * height / 1100);
			}
			x += period;
		}
	}
	svg.AppendFormat("<path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\" stroke-linecap=\"round\"/>",
		path.GetString(), HexColor(ink).GetString(), std::max(height / 8, 14));

	svg.Append("</svg>");
	return svg;
}

CStringA MakeOsdSvg(const CSize& size, const int scale, const osd_image_t& image)
{
	CStringA svg;
	svg.Format("<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">",
		size.cx, size.cy, size.cx * 10, size.cy * 10);

	const int opacity = std::clamp(image.opacity, 0, 100);
	CStringA strOpacity;
	strOpacity.Format("%d.%02d", opacity / 100, opacity % 100);
	const CStringA fill = HexColor(image.fill);

	if (image.shade) {
		const int width = size.cx * 10;
		const int x1 = image.shade == -1 ? width : 0;
		const int x2 = image.shade == 1 ? width : 0;
		svg.AppendFormat("<defs><linearGradient id=\"g\" gradientUnits=\"userSpaceOnUse\" x1=\"%d\" y1=\"0\" x2=\"%d\" y2=\"0\">"
			"<stop offset=\"0\" stop-color=\"%s\" stop-opacity=\"0\"/><stop offset=\"1\" stop-color=\"%s\" stop-opacity=\"%s\"/></linearGradient></defs>"
			"<rect x=\"0\" y=\"0\" width=\"%d\" height=\"%d\" fill=\"url(#g)\"/>",
			x1, x2,
			fill.GetString(), fill.GetString(), strOpacity.GetString(), width, size.cy * 10);
	}

	const CRect& rc = image.plate;
	if (rc.right > rc.left) {
		const int slant  = image.slant * 10;
		const int left   = rc.left * 10;
		const int top    = rc.top * 10;
		const int right  = rc.right * 10;
		const int bottom = rc.bottom * 10;
		// a plain polygon, because an outline would be visible in a transparent plate
		const CStringA path = SlantedPath(left, top, right, bottom, 0, slant);

		if (image.bGlow) {
			AppendGlow(svg, path, image.accent, 2 * scale / 10, 12 * scale / 10);
		}
		svg.AppendFormat("<path d=\"%s\" fill=\"%s\" fill-opacity=\"%s\"/>", path.GetString(), fill.GetString(), strOpacity.GetString());
		if (image.bEdge) {
			svg.AppendFormat("<path d=\"%s\" fill=\"%s\"/>",
				SlantedPath(left, top, left + 4 * scale / 10, bottom, 0, slant).GetString(), HexColor(image.accent).GetString());
		}
	}

	if (image.icon < TILE_ICON_COUNT) {
		AppendIcon(svg, image.rcIcon, image.icon, image.iconColor);
	}
	AppendVolume(svg, scale, image.volume);

	svg.Append("</svg>");
	return svg;
}

int GetHeartbeatWidth(const int scale)
{
	return 59 * scale / 100; // including the distance to the edges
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
		AppendBar(x, bar.accent);

		// a dark line in the played part that ends with a heartbeat, distance to the start and height in 1/10 pixel
		static const CPoint beat[] = {
			{40, -30}, {80, 0}, {120, 0}, {180, -95}, {260, 95}, {320, -35}, {350, 0}, {410, 0}
		};
		const int beatLeft = x - 51 * scale / 10;
		if (beatLeft >= left + 8 * scale / 10) {
			CStringA path;
			path.Format("M%d %d", bar.lineStart >= 0 ? std::min(bar.lineStart * 10, beatLeft) : beatLeft, y);
			path.AppendFormat("L%d %d", beatLeft, y);
			for (const auto& pt : beat) {
				path.AppendFormat("L%d %d", beatLeft + pt.x * scale / 100, y + pt.y * scale / 100);
			}
			svg.AppendFormat("<path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\" stroke-linecap=\"round\"/>",
				path.GetString(), HexColor(bar.ink).GetString(), 24 * scale / 100);
		}
	}

	svg.Append("</svg>");
	return svg;
}
