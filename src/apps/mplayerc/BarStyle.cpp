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
#include "SvgHelper.h"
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
		"M3 9.5v5h4l5 4v-13l-5 4zM16 9.5l5 5M21 9.5l-5 5",
		"M10.5 4a6.5 6.5 0 1 0 0 13a6.5 6.5 0 1 0 0 -13M15.5 15.5L20 20",
		"M3 6h7l2 2h9v11H3zM12 10.5v6M9 13.5h6",
		"M4 6h16M4 12h10M4 18h7M15 14l5 5M20 14l-5 5",
		"M4.5 12h1M11.5 12h1M18.5 12h1",
		"M6 11h12v9H6zM8 11V8a4 4 0 0 1 8 0v3",
		"M6 11h12v9H6zM8 11V7a4 4 0 0 1 7.5 -2",
		"M12 6a6 6 0 1 0 0 12a6 6 0 1 0 0 -12M12 10a2 2 0 1 0 0 4a2 2 0 1 0 0 -4M12 3v3M12 18v3M3 12h3M18 12h3M5.6 5.6l2.1 2.1M16.3 16.3l2.1 2.1M18.4 5.6l-2.1 2.1M7.7 16.3l-2.1 2.1",
		"M12 3a9 9 0 1 0 0 18a9 9 0 1 0 0 -18M12 11v5M12 7v1",
		"M9 4v5H4M15 4v5h5M9 20v-5H4M15 20v-5h5",
		"M5 18h14",
		"M4 5h16v14H4zM4 8h16",
		"M4 9h11v10H4zM8 9V5h12v10h-5",
		"M6 6l12 12M18 6L6 18",
		"M6 6l6 6 6-6M5 18h14"
	};

	CStringA BeginSvg(const CSize& size, const COLORREF background)
	{
		CStringA svg;
		svg.Format("<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">"
			"<rect x=\"-10\" y=\"-10\" width=\"%d\" height=\"%d\" fill=\"%s\"/>",
			size.cx, size.cy, size.cx * 10, size.cy * 10,
			size.cx * 10 + 20, size.cy * 10 + 20, SvgColor(background).GetString());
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
				path.GetString(), SvgColor(color).GetString(), width + spread * 2 * i / layers);
		}
	}

	void AppendIcon(CStringA& svg, const CRect& rect, const tile_icon_t icon, const COLORREF color)
	{
		svg.Append(SvgIcon(rect.left * 10, rect.top * 10, rect.Width() * 10, TileIcons[icon], color));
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
			svg.AppendFormat("<path d=\"%s\" fill=\"%s\"/>", path.GetString(), SvgColor(i < filled ? volume.on : volume.off).GetString());
		}
	}
}

bool UseTileBar()
{
	const auto& s = AfxGetAppSettings();
	return s.bUseDarkTheme && s.nBarStyle != BAR_STYLE_CONSOLE;
}

COLORREF TileBarColor()
{
	return ThemeRGB(10, 10, 14);
}

void CreateBarFont(CFont& font, const int height, const int weight)
{
	LOGFONTW lf = {};
	lf.lfHeight  = -height;
	lf.lfWeight  = weight;
	lf.lfItalic  = TRUE;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = ANTIALIASED_QUALITY;
	wcscpy_s(lf.lfFaceName, L"Segoe UI");
	font.DeleteObject();
	font.CreateFontIndirectW(&lf);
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
		const CStringA color = SvgColor(tile.fill);

		svg.AppendFormat("<path d=\"%s\" fill=\"%s\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/>",
			path.GetString(), color.GetString(), color.GetString(), radius * 2);

		if (tile.bMarked) {
			svg.AppendFormat("<path d=\"%s\" fill=\"none\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/>",
				path.GetString(), SvgColor(tile.mark).GetString(), radius * 2);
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

void DrawTileIcon(CDC& dc, const CRect& rect, const tile_icon_t icon, const COLORREF color)
{
	CStringA svg;
	svg.Format("<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">",
		rect.Width(), rect.Height(), rect.Width() * 10, rect.Height() * 10);
	AppendIcon(svg, CRect(CPoint(0, 0), rect.Size()), icon, color);
	svg.Append("</svg>");
	DrawSvg(&dc, rect.left, rect.top, svg);
}

void DrawTile(CDC& dc, const CRect& rect, const int scale, const COLORREF color)
{
	const int radius = 4 * scale / 10;
	const int slant  = GetTileSlant(rect.Height()) * 10;
	const CStringA path = SlantedPath(slant, 0, rect.Width() * 10 - slant, rect.Height() * 10, radius);

	CStringA svg;
	svg.Format("<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">",
		rect.Width(), rect.Height(), rect.Width() * 10, rect.Height() * 10);
	svg.AppendFormat("<path d=\"%s\" fill=\"%s\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/></svg>",
		path.GetString(), SvgColor(color).GetString(), SvgColor(color).GetString(), radius * 2);
	DrawSvg(&dc, rect.left, rect.top, svg);
}

COLORREF GetVariedColor(const int index)
{
	static const COLORREF colors[] = {
		RGB(255, 155, 61), RGB(255, 111, 156), RGB(176, 131, 255), RGB(79, 180, 255),
		RGB(53, 219, 160), RGB(240, 208, 70), RGB(255, 125, 105), RGB(70, 214, 224),
	};
	return colors[index % std::size(colors)];
}

CStringA MakeOsdSvg(const CSize& size, const int scale, const osd_image_t& image)
{
	CStringA svg;
	svg.Format("<svg width=\"%d\" height=\"%d\" viewBox=\"0 0 %d %d\" xmlns=\"http://www.w3.org/2000/svg\">",
		size.cx, size.cy, size.cx * 10, size.cy * 10);

	const int opacity = std::clamp(image.opacity, 0, 100);
	CStringA strOpacity;
	strOpacity.Format("%d.%02d", opacity / 100, opacity % 100);
	const CStringA fill = SvgColor(image.fill);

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
				SlantedPath(left, top, left + 4 * scale / 10, bottom, 0, slant).GetString(), SvgColor(image.accent).GetString());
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

	auto AppendBar = [&](const int x, const COLORREF color) {
		if (x - left > radius * 2) {
			svg.AppendFormat("<path d=\"%s\" fill=\"%s\" stroke=\"%s\" stroke-width=\"%d\" stroke-linejoin=\"round\"/>",
				SlantedPath(left, top, x, bottom, radius, 0).GetString(), SvgColor(color).GetString(), SvgColor(color).GetString(), radius * 2);
		}
	};

	AppendBar(right, bar.channel);
	if (bar.buffered >= 0) {
		AppendBar(std::min(bar.buffered * 10, right), BlendColor(bar.channel, bar.accent, 20));
	}

	if (bar.position >= 0) {
		const int x = bar.position * 10;
		AppendBar(x, bar.accent);
	}

	svg.Append("</svg>");
	return svg;
}

// CBeatLine

namespace
{
	constexpr int BEAT_SPEED = 110; // pixels per second for 96 dpi
	constexpr int BEAT_POINTS = 60 * 1000 / CBeatLine::INTERVAL; // enough for a wide window
}

void CBeatLine::AddPoint(const int level)
{
	const double sound = level > 0 ? pow(10.0, (level / 1000.0 - 1.0) * LEVEL_RANGE / 20.0) : 0.0;

	// A beat is the part of the sound that is louder than just before, compared with the loudest sound of the last seconds.
	m_loudest = std::max({ sound, m_loudest * exp(-INTERVAL / 6000.0), 0.012 });
	const double rise     = std::max(sound - m_average * 1.15, 0.0) / m_loudest;
	const double loudness = std::clamp((level - 150) / 550.0, 0.0, 1.0); // quiet scenes stay calm
	const double height   = std::min(0.1 * sound / m_loudest + 1.15 * rise, 1.0) * loudness;
	m_average += (sound - m_average) * (1.0 - exp(-INTERVAL / 350.0));

	// a beat begins with a peak to the top
	m_bUp = height > m_previous * 1.4 + 0.12 || !m_bUp;
	m_previous = height;

	m_points.push_back((float)(m_bUp ? height : height * -0.75));
	if (m_points.size() > BEAT_POINTS) {
		m_points.pop_front();
	}
}

void CBeatLine::Advance(const double ms, const std::function<int(double, double)>& GetLevel)
{
	m_offset += ms;
	while (m_offset >= INTERVAL) {
		m_offset -= INTERVAL;
		AddPoint(GetLevel(m_offset + INTERVAL, m_offset));
	}
}

void CBeatLine::Draw(CDC& dc, const int scale, const line_t& line) const
{
	const int width  = line.rect.Width();
	const int height = line.rect.Height();
	if (width < 4 || height < 4) {
		return;
	}

	const double unit  = scale / 100.0;
	const double half  = line.width * unit / 20.0; // half of the thickness
	const double base  = height * line.baseline / 100.0;
	const bool   bUp   = line.baseline > 60;
	const double space = (bUp ? base : height / 2.0) - half - 2.5 * unit;

	struct point_t {
		double x, y;
	};
	std::vector<point_t> points;
	points.push_back({ -2.0, base });
	const double step = INTERVAL * BEAT_SPEED * unit / 1000.0;
	const int    last = (int)m_points.size() - 1;
	const double front = width - m_offset * BEAT_SPEED * unit / 1000.0; // position of the newest point
	for (int i = std::max(last - (int)(front / step) - 1, 0); i <= last; i++) {
		const double x = front - (last - i) * step;
		if (x <= points.back().x) {
			continue;
		}
		double y = -space * m_points[i];
		if (bUp && y > 0) {
			y = 0;
		}
		if (line.space.right > line.space.left) {
			// flat below the texts
			const double left  = x - (line.space.left - line.rect.left);
			const double right = line.space.right - line.rect.left - x;
			const double inside = std::clamp(std::min(left, right) / (12 * unit), 0.0, 1.0);
			y *= 0.08 + 0.92 * inside;
		}
		points.push_back({ x, base + y });
	}
	points.push_back({ std::max(points.back().x, (double)width) + 2.0, base });

	BITMAPINFO bmi = {};
	bmi.bmiHeader.biSize     = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth    = width;
	bmi.bmiHeader.biHeight   = -height; // top-down
	bmi.bmiHeader.biPlanes   = 1;
	bmi.bmiHeader.biBitCount = 32;
	uint32_t* pixels = nullptr;
	HBITMAP hBitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, (void**)&pixels, nullptr, 0);
	if (!hBitmap) {
		return;
	}

	// the coverage of a pixel depends on the distance to the line
	std::vector<uint8_t> mask((size_t)width * height);
	for (size_t i = 1; i < points.size(); i++) {
		const point_t& p1 = points[i - 1];
		const point_t& p2 = points[i];
		const int left   = std::max((int)floor(p1.x - half - 1), 0);
		const int right  = std::min((int)ceil(p2.x + half + 1), width);
		const int top    = std::max((int)floor(std::min(p1.y, p2.y) - half - 1), 0);
		const int bottom = std::min((int)ceil(std::max(p1.y, p2.y) + half + 1), height);
		const double dx = p2.x - p1.x;
		const double dy = p2.y - p1.y;
		const double length2 = dx * dx + dy * dy;
		for (int y = top; y < bottom; y++) {
			for (int x = left; x < right; x++) {
				const double px = x + 0.5 - p1.x;
				const double py = y + 0.5 - p1.y;
				const double t  = std::clamp((px * dx + py * dy) / length2, 0.0, 1.0);
				const double distance = hypot(px - t * dx, py - t * dy);
				const double coverage = std::clamp(half + 0.5 - distance, 0.0, 1.0);
				uint8_t& value = mask[(size_t)y * width + x];
				value = std::max(value, (uint8_t)(coverage * 255));
			}
		}
	}

	const uint32_t r = GetRValue(line.color);
	const uint32_t g = GetGValue(line.color);
	const uint32_t b = GetBValue(line.color);
	for (int x = 0; x < width; x++) {
		const int pos = x * 100 / width;
		const int opacity = pos < 55 ?
			line.opacityLeft + (line.opacityMiddle - line.opacityLeft) * pos / 55 :
			line.opacityMiddle + (line.opacityRight - line.opacityMiddle) * (pos - 55) / 45;
		for (int y = 0; y < height; y++) {
			const size_t n = (size_t)y * width + x;
			const uint32_t a = mask[n] * opacity / 100;
			pixels[n] = (a << 24) | ((r * a / 255) << 16) | ((g * a / 255) << 8) | (b * a / 255);
		}
	}

	CDC memdc;
	memdc.CreateCompatibleDC(&dc);
	HGDIOBJ hOldBitmap = memdc.SelectObject(hBitmap);
	const BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
	dc.AlphaBlend(line.rect.left, line.rect.top, width, height, &memdc, 0, 0, width, height, bf);
	memdc.SelectObject(hOldBitmap);
	DeleteObject(hBitmap);
}

// CHeartbeatBar

bool CHeartbeatBar::Draw(CDC& dc, const CSize& size, const int scale, heartbeat_t bar, const CString& text, const CBeatLine& beats)
{
	auto Scale = [scale](const int value) {
		return MulDiv(value, scale, 100);
	};

	bar.background = TileBarColor();
	bar.channel    = ThemeRGB(36, 28, 42);
	bar.accent     = AfxGetAppSettings().clrAccent;

	if (m_fontScale != scale) {
		m_fontScale = scale;
		CreateBarFont(m_font, Scale(14), FW_SEMIBOLD);
	}

	// the image changes only with the position
	const std::array<int, 12> state = {
		(int)size.cx, (int)size.cy, (int)bar.rect.left, (int)bar.rect.top, (int)bar.rect.right, (int)bar.rect.bottom, scale, bar.position, bar.buffered,
		(int)bar.background, (int)bar.channel, (int)bar.accent
	};
	const bool bChanged = state != m_state;
	if (bChanged || !m_bitmap.GetSafeHandle()) {
		m_state = state;
		m_bitmap.DeleteObject();
		CStringA svg = MakeHeartbeatSvg(size, scale, bar);
		CSvgImage svgImage;
		if (svgImage.Load(svg.GetBuffer())) {
			int w = size.cx;
			int h = size.cy;
			if (HBITMAP hBitmap = svgImage.Rasterize(w, h)) {
				m_bitmap.Attach(hBitmap);
			}
		}
	}
	if (m_bitmap.GetSafeHandle()) {
		CDC memdc;
		memdc.CreateCompatibleDC(&dc);
		CBitmap* pOldBitmap = memdc.SelectObject(&m_bitmap);
		dc.BitBlt(0, 0, size.cx, size.cy, &memdc, 0, 0, SRCCOPY);
		memdc.SelectObject(pOldBitmap);
	} else {
		dc.FillSolidRect(0, 0, size.cx, size.cy, bar.background);
	}

	// The text is in the played part as soon as it fits there next to the heartbeat, before that it is in the remaining part.
	const int margin = Scale(14);
	int lineStart = bar.rect.left + Scale(4);
	m_text = text;
	m_bTextPlayed = false;
	m_rcText = bar.rect;
	m_rcText.DeflateRect(margin, 0);
	if (bar.position >= 0 && !text.IsEmpty()) {
		CFont* pOldFont = dc.SelectObject(&m_font);
		const int textWidth = dc.GetTextExtent(text).cx + Scale(4);
		dc.SelectObject(pOldFont);

		const int playedRight   = bar.position - GetHeartbeatWidth(scale) - margin / 2;
		const int remainingLeft = bar.position + margin;
		const int playedWidth   = playedRight - m_rcText.left;
		m_bTextPlayed = playedWidth >= textWidth || playedWidth >= m_rcText.right - remainingLeft;
		if (m_bTextPlayed) {
			m_rcText.right = std::min(playedRight, (int)m_rcText.left + textWidth);
			lineStart = m_rcText.right + margin / 2;
		} else {
			m_rcText.left = remainingLeft;
		}
	}
	m_minTextWidth = Scale(20);

	if (bar.position >= 0) {
		CBeatLine::line_t line;
		line.rect.SetRect(lineStart, bar.rect.top, bar.position - Scale(2), bar.rect.bottom);
		line.color = ContrastTextColor(bar.accent);
		beats.Draw(dc, scale, line);
	}

	return bChanged;
}

void CHeartbeatBar::DrawText(CDC& dc)
{
	if (m_text.IsEmpty() || m_rcText.Width() <= m_minTextWidth) {
		return;
	}
	CFont* pOldFont = dc.SelectObject(&m_font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(m_bTextPlayed ? ContrastTextColor(AfxGetAppSettings().clrAccent) : RGB(240, 235, 255));
	dc.DrawTextW(m_text, &m_rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
	dc.SelectObject(pOldFont);
}
