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
#include "MainFrm.h"
#include "Misc.h"
#include "BarStyle.h"
#include "PPageSheet.h"
#include "PPageDesign.h"

namespace
{
	enum : int {
		ITEM_THEME      = 1,  // and the next ones
		ITEM_ACCENT     = 50, // and the next ones
		ITEM_CUSTOM     = 70,
		ITEM_BRIGHTNESS = 71,
		ITEM_SIZE       = 80, // and the next ones
		ITEM_MESSAGE    = 90,
		ITEM_MORE       = 91,
		ITEM_MENU       = 92,
		ITEM_TRANSPARENCY = 93,
		ITEM_ROW        = 95, // and the next one
	};

	const COLORREF AccentColors[] = {
		ACCENT_COLOR_GREEN,
		RGB(0x35, 0xE0, 0xE6),
		ACCENT_COLOR_BLUE,
		RGB(0xB4, 0x8C, 0xFF),
		RGB(0xFF, 0x7F, 0xB0),
		RGB(0xFF, 0x5F, 0x6D),
		RGB(0xFF, 0x9A, 0x3D),
	};

	constexpr int SLIDER_LEFT  = 1200;
	constexpr int SLIDER_RIGHT = 2550;

	COLORREF PresetColor(const theme_preset_t& preset, const int r, const int g, const int b)
	{
		return RGB(
			std::clamp((preset.brightness + r) * preset.red   / 256, 0, 255),
			std::clamp((preset.brightness + g) * preset.green / 256, 0, 255),
			std::clamp((preset.brightness + b) * preset.blue  / 256, 0, 255));
	}
}

IMPLEMENT_DYNAMIC(CPPageDesign, CPPageBase)
CPPageDesign::CPPageDesign()
	: CPPageBase(CPPageDesign::IDD, CPPageDesign::IDD)
{
}

CPPageInterface* CPPageDesign::GetInterfacePage()
{
	auto pPage = static_cast<CPPageInterface*>(CPPageSheet::FindPage(this, IDD_PPAGEINTERFACE));
	return pPage && pPage->m_hWnd ? pPage : nullptr;
}

BOOL CPPageDesign::OnInitDialog()
{
	__super::OnInitDialog();

	const auto& s = AfxGetAppSettings();
	m_nBarSize_Old       = s.nBarSize;
	m_bOSDThemeStyle_Old = s.bOSDThemeStyle;
	m_bMenuInCaption_Old = s.bMenuInCaption;
	m_nPlaylistRowStyle_Old = s.nPlaylistRowStyle;

	CRect rc;
	GetClientRect(&rc);
	m_canvas.SetZoom(true);
	m_canvas.Create(this, rc, 570, 500, IDC_OPTIONS_CANVAS);

	return TRUE;
}

BOOL CPPageDesign::OnApply()
{
	const auto& s = AfxGetAppSettings();
	m_nBarSize_Old       = s.nBarSize;
	m_bOSDThemeStyle_Old = s.bOSDThemeStyle;
	m_bMenuInCaption_Old = s.bMenuInCaption;
	m_nPlaylistRowStyle_Old = s.nPlaylistRowStyle;

	return __super::OnApply();
}

void CPPageDesign::OnCancel()
{
	SetBarSize(m_nBarSize_Old);
	SetMessageStyle(m_bOSDThemeStyle_Old);
	SetMenuInCaption(m_bMenuInCaption_Old);
	SetPlaylistRowStyle(m_nPlaylistRowStyle_Old);

	__super::OnCancel();
}

void CPPageDesign::SetBarSize(const int size)
{
	if (AfxGetAppSettings().nBarSize != size) {
		AfxGetMainFrame()->SendMessageW(WM_COMMAND, ID_BARSIZE_START + size);
	}
}

void CPPageDesign::SetMessageStyle(const bool bThemeStyle)
{
	if (AfxGetAppSettings().bOSDThemeStyle != bThemeStyle) {
		AfxGetMainFrame()->SendMessageW(WM_COMMAND, ID_OSD_THEMESTYLE);
	}
}

void CPPageDesign::SetMenuInCaption(const bool bMenuInCaption)
{
	if (AfxGetAppSettings().bMenuInCaption != bMenuInCaption) {
		AfxGetMainFrame()->SendMessageW(WM_COMMAND, ID_MENU_IN_CAPTION);
	}
}

void CPPageDesign::SetPlaylistRowStyle(const int style)
{
	auto& s = AfxGetAppSettings();
	if (s.nPlaylistRowStyle != style) {
		s.nPlaylistRowStyle = std::clamp(style, 0, PLAYLIST_ROW_COUNT - 1);
		AfxGetMainFrame()->m_wndPlaylistBar.RefreshList();
	}
}

CPPageBase* CPPageDesign::GetOSDPage()
{
	CPPageBase* pPage = CPPageSheet::FindPage(this, IDD_PPAGEOSD);
	return pPage && pPage->m_hWnd ? pPage : nullptr;
}

std::vector<int> CPPageDesign::GetExtraValues()
{
	const auto& s = AfxGetAppSettings();
	return { s.nBarSize, s.bOSDThemeStyle, s.bMenuInCaption, s.nPlaylistRowStyle };
}

void CPPageDesign::SetExtraValue(const size_t index, const int value)
{
	if (index == 0) {
		SetBarSize(value);
	} else if (index == 1) {
		SetMessageStyle(!!value);
	} else if (index == 2) {
		SetMenuInCaption(!!value);
	} else {
		SetPlaylistRowStyle(value);
	}
	m_canvas.Invalidate();
}

void CPPageDesign::ResetPage()
{
	if (auto pPage = GetInterfacePage()) {
		SetPageCombo(pPage, IDC_THEME_COMBO, 0);
	}
	SetBarSize(BAR_SIZE_MEDIUM);
	SetMessageStyle(true);
	SetMenuInCaption(true);
	SetPlaylistRowStyle(PLAYLIST_ROW_FILLED);
	if (auto pPage = GetOSDPage()) {
		SetPageSlider(pPage, IDC_SLIDER_OSDTRANS, 140);
	}
	SetModified();
	m_canvas.Invalidate();
}

bool CPPageDesign::CCanvas::IsSlider(const int id) const
{
	return id == ITEM_BRIGHTNESS || id == ITEM_TRANSPARENCY;
}

void CPPageDesign::CCanvas::OnSliderEnd(const int id)
{
	if (id == ITEM_TRANSPARENCY) {
		if (auto pPage = m_pPage->GetOSDPage()) {
			SetPageSlider(pPage, IDC_SLIDER_OSDTRANS, AfxGetAppSettings().nOSDTransparent);
		}
	} else if (auto pInterface = m_pPage->GetInterfacePage()) {
		SetPageSlider(pInterface, IDC_SLIDER1, AfxGetAppSettings().nThemeBrightness);
		CPPageSheet::RefreshColors(m_pPage);
	}
}

void CPPageDesign::CCanvas::Build(CSvgDraw& svg)
{
	using namespace OptionsColor;

	const auto& s = AfxGetAppSettings();
	CPPageInterface* pInterface = m_pPage->GetInterfacePage();
	const int theme = pInterface ? pInterface->m_cbTheme.GetCurSel() : GetThemePreset();
	const bool bTiles = s.nBarStyle != BAR_STYLE_CONSOLE;

	auto Title = [&](const int left, const int top, const UINT id) {
		AddText(CRect(left, top, left + 2700, top + 230), ResStr(id), 150, Text(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, true);
	};
	auto Label = [&](const int top, const UINT id) {
		AddText(CRect(60, top, 1180, top + 240), ResStr(id), 125, Text());
	};

	// themes
	Title(60, 20, IDS_DESIGN_THEMES);
	constexpr int columns = 5;
	constexpr int gap     = 90;
	const int width = (m_width - 120 - gap * (columns - 1)) / columns;
	for (int i = 0; i < THEME_PRESET_COUNT; i++) {
		const auto& preset = g_ThemePresets[i];
		const int left = 60 + (width + gap) * (i % columns);
		const int top  = 290 + 900 * (i / columns);
		const CRect rc(left, top, left + width, top + 640);

		mini_player_t player;
		player.back     = PresetColor(preset, 10, 10, 14);
		player.tile     = preset.barStyle == BAR_STYLE_CONSOLE ? PresetColor(preset, 45, 50, 55) : PresetColor(preset, 55, 40, 74);
		player.accent   = preset.accent;
		player.barStyle = preset.barStyle;
		DrawMiniPlayer(svg, rc.left, rc.top, rc.Width(), rc.Height(), player);

		const bool bSelected = i == theme;
		if (bSelected || GetHotItem() == ITEM_THEME + i) {
			svg.Frame(rc.left - 15, rc.top - 15, rc.right + 15, rc.bottom + 15, 40, bSelected ? AccentInk() : DimText(), bSelected ? 32 : 16);
		}
		AddText(CRect(left - 30, rc.bottom + 25, rc.right + 30, rc.bottom + 215), ResStr(preset.nameID), 112, bSelected ? AccentInk() : Text(),
			DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, bSelected);
		AddItem(ITEM_THEME + i, CRect(rc.left, rc.top, rc.right, rc.bottom + 215));
	}

	// colors and sizes
	int top = 2130;
	Title(60, top, IDS_DESIGN_COLORS);

	top += 290;
	AddText(CRect(60, top, 2700, top + 200), ResStr(IDS_DESIGN_ACCENT), 125, Text());
	top += 320;
	for (int i = 0; i < (int)std::size(AccentColors); i++) {
		const int x = 180 + i * 315;
		if (AccentColors[i] == s.clrAccent) {
			svg.Ring(x, top, 125, Text(), 22);
		} else if (GetHotItem() == ITEM_ACCENT + i) {
			svg.Ring(x, top, 125, DimText(), 14);
		}
		svg.Circle(x, top, 95, AccentColors[i]);
		AddItem(ITEM_ACCENT + i, CRect(x - 140, top - 140, x + 140, top + 140));
	}
	{
		const int x = 180 + (int)std::size(AccentColors) * 315;
		CStringA plus;
		plus.Format("M%d %dH%dM%d %dV%d", x - 50, top, x + 50, x, top - 50, top + 50);
		svg.Ring(x, top, 95, GetHotItem() == ITEM_CUSTOM ? Text() : DimText(), 14);
		svg.Line(plus, GetHotItem() == ITEM_CUSTOM ? Text() : DimText(), 18);
		AddItem(ITEM_CUSTOM, CRect(x - 140, top - 140, x + 140, top + 140));
	}

	auto Slider = [&](const int id, const int value, const int max) {
		const int y = top + 120;
		const int x = SLIDER_LEFT + (SLIDER_RIGHT - SLIDER_LEFT) * std::clamp(value, 0, max) / max;
		svg.Rect(SLIDER_LEFT, y - 18, SLIDER_RIGHT, y + 18, 18, CardHot());
		svg.Rect(SLIDER_LEFT, y - 18, x, y + 18, 18, Accent());
		svg.Circle(x, y, 75, Accent());
		AddItem(id, CRect(SLIDER_LEFT - 80, y - 120, SLIDER_RIGHT + 80, y + 120));
	};

	top += 230;
	Label(top, IDS_DESIGN_BRIGHTNESS);
	Slider(ITEM_BRIGHTNESS, s.nThemeBrightness, 100);

	top += 310;
	Label(top, IDS_DESIGN_SIZE);
	const UINT sizes[] = { IDS_BARSIZE_SMALL, IDS_BARSIZE_MEDIUM, IDS_BARSIZE_LARGE };
	for (int i = 0; i < BAR_SIZE_COUNT; i++) {
		const int w = (SLIDER_RIGHT - SLIDER_LEFT) / BAR_SIZE_COUNT;
		const CRect rc(SLIDER_LEFT + w * i, top, SLIDER_LEFT + w * (i + 1) - 40, top + 240);
		const bool bSelected = bTiles && s.nBarSize == i;
		svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 50, bSelected ? Accent() : GetHotItem() == ITEM_SIZE + i ? CardHot() : Card());
		// the menu has the texts "Buttons: small", the label is already on the left
		CStringW size = ResStr(sizes[i]);
		size = size.Mid(size.Find(L':') + 1).Trim();
		AddText(rc, size, 112, bSelected ? AccentText() : bTiles ? Text() : DimText(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, bSelected);
		if (bTiles) {
			AddItem(ITEM_SIZE + i, rc);
		}
	}

	top += 320;
	AddText(CRect(60, top, 2150, top + 240), ResStr(IDS_DESIGN_MESSAGES), 125, Text());
	DrawSwitch(svg, SLIDER_RIGHT - 360, top + 22, 360, 195, s.bOSDThemeStyle ? SWITCH_ON : SWITCH_OFF, Switch());
	AddItem(ITEM_MESSAGE, CRect(60, top, SLIDER_RIGHT, top + 240));

	top += 300;
	AddText(CRect(60, top, 2150, top + 240), ResStr(IDS_MENU_IN_CAPTION), 125, Text());
	DrawSwitch(svg, SLIDER_RIGHT - 360, top + 22, 360, 195, s.bMenuInCaption ? SWITCH_ON : SWITCH_OFF, Switch());
	AddItem(ITEM_MENU, CRect(60, top, SLIDER_RIGHT, top + 240));

	top += 300;
	Label(top, IDS_DESIGN_TRANSPARENCY);
	Slider(ITEM_TRANSPARENCY, s.nOSDTransparent, 255);

	top += 310;
	Label(top, IDS_DESIGN_PLAYLIST_ROW);
	const UINT rows[] = { IDS_DESIGN_ROW_LINE, IDS_DESIGN_ROW_FILLED };
	for (int i = 0; i < PLAYLIST_ROW_COUNT; i++) {
		const int w = (SLIDER_RIGHT - SLIDER_LEFT) / PLAYLIST_ROW_COUNT;
		const CRect rc(SLIDER_LEFT + w * i, top, SLIDER_LEFT + w * (i + 1) - 40, top + 240);
		const bool bSelected = s.nPlaylistRowStyle == i;
		svg.Rect(rc.left, rc.top, rc.right, rc.bottom, 50, bSelected ? Accent() : GetHotItem() == ITEM_ROW + i ? CardHot() : Card());
		AddText(rc, ResStr(rows[i]), 112, bSelected ? AccentText() : Text(), DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, bSelected);
		AddItem(ITEM_ROW + i, rc);
	}

	// preview
	const int previewLeft = 2900;
	Title(previewLeft, 2130, IDS_DESIGN_PREVIEW);
	mini_player_t player;
	player.back     = ThemeRGB(10, 10, 14);
	player.tile     = bTiles ? ThemeRGB(55, 40, 74) : ThemeRGB(45, 50, 55);
	player.accent   = s.clrAccent;
	player.barStyle = s.nBarStyle;
	player.barSize  = s.nBarSize;
	player.bMessage = true;
	player.bThemeMessage = s.bOSDThemeStyle;
	player.messageOpacity = std::max(100 - s.nOSDTransparent * 100 / 255, 12);
	const int previewWidth = std::min(m_width - 60 - previewLeft, 2800);
	DrawMiniPlayer(svg, previewLeft, 2480, previewWidth, 1620, player);

	AddButton(svg, ITEM_MORE, CRect(previewLeft, 4240, previewLeft + previewWidth, 4490), ResStr(IDS_DESIGN_MORE));
}

void CPPageDesign::CCanvas::OnItem(const int id, const CPoint& point)
{
	CPPageInterface* pInterface = m_pPage->GetInterfacePage();

	if (id == ITEM_MORE) {
		CPPageSheet::JumpTo(m_pPage, IDD_PPAGEINTERFACE, 0);
	} else if (id == ITEM_MESSAGE) {
		m_pPage->SetMessageStyle(!AfxGetAppSettings().bOSDThemeStyle);
		m_pPage->SetModified();
	} else if (id == ITEM_MENU) {
		m_pPage->SetMenuInCaption(!AfxGetAppSettings().bMenuInCaption);
		m_pPage->SetModified();
	} else if (id == ITEM_TRANSPARENCY) {
		if (auto pPage = m_pPage->GetOSDPage()) {
			SetPageSlider(pPage, IDC_SLIDER_OSDTRANS, std::clamp((point.x - SLIDER_LEFT) * 255 / (SLIDER_RIGHT - SLIDER_LEFT), 0L, 255L), false);
			Invalidate();
		}
		return;
	} else if (id >= ITEM_ROW && id < ITEM_ROW + PLAYLIST_ROW_COUNT) {
		m_pPage->SetPlaylistRowStyle(id - ITEM_ROW);
		m_pPage->SetModified();
	} else if (id >= ITEM_SIZE && id < ITEM_SIZE + BAR_SIZE_COUNT) {
		m_pPage->SetBarSize(id - ITEM_SIZE);
		m_pPage->SetModified();
	} else if (!pInterface) {
		return;
	} else if (id == ITEM_BRIGHTNESS) {
		SetPageSlider(pInterface, IDC_SLIDER1, std::clamp((point.x - SLIDER_LEFT) * 100 / (SLIDER_RIGHT - SLIDER_LEFT), 0L, 100L), false);
		return;
	} else if (id == ITEM_CUSTOM) {
		pInterface->OnClickClrAccent();
	} else if (id >= ITEM_ACCENT && id < ITEM_ACCENT + (int)std::size(AccentColors)) {
		pInterface->SetAccentColor(AccentColors[id - ITEM_ACCENT]);
	} else if (id >= ITEM_THEME && id < ITEM_THEME + THEME_PRESET_COUNT) {
		SetPageCombo(pInterface, IDC_THEME_COMBO, id - ITEM_THEME);
	}

	// the colors of the whole window can be different now
	CPPageSheet::RefreshColors(m_pPage);
}

void CPPageDesign::CCanvas::OnItemKey(const int id, const int direction)
{
	if (id == ITEM_TRANSPARENCY) {
		if (auto pPage = m_pPage->GetOSDPage()) {
			SetPageSlider(pPage, IDC_SLIDER_OSDTRANS, std::clamp(AfxGetAppSettings().nOSDTransparent + direction * 5, 0, 255));
			Invalidate();
		}
	} else if (auto pInterface = m_pPage->GetInterfacePage()) {
		SetPageSlider(pInterface, IDC_SLIDER1, std::clamp(AfxGetAppSettings().nThemeBrightness + direction * 2, 0, 100));
		CPPageSheet::RefreshColors(m_pPage);
	}
}
