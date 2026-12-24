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

#include "PPageBase.h"
#include "OptionsCanvas.h"

class CPPageInterface;

// CPPageDesign - themes as pictures, colors and sizes with a live preview.
// The values of the theme are kept by the page "Interface".

class CPPageDesign : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageDesign)

	class CCanvas : public COptionsCanvas
	{
		CPPageDesign* m_pPage;

	public:
		CCanvas(CPPageDesign* pPage) : m_pPage(pPage) {}

	protected:
		void Build(CSvgDraw& svg) override;
		void OnItem(const int id, const CPoint& point) override;
		void OnItemKey(const int id, const int direction) override;
		bool IsSlider(const int id) const override;
		void OnSliderEnd(const int id) override;
	} m_canvas{ this };

	int  m_nBarSize_Old = 0;
	bool m_bOSDThemeStyle_Old = true;
	bool m_bMenuInCaption_Old = true;
	int  m_nPlaylistRowStyle_Old = 0;

	CPPageInterface* GetInterfacePage();
	void SetBarSize(const int size);
	void SetMessageStyle(const bool bThemeStyle);
	void SetMenuInCaption(const bool bMenuInCaption);
	void SetPlaylistRowStyle(const int style);
	CPPageBase* GetOSDPage();

public:
	CPPageDesign();
	enum { IDD = IDD_PPAGEDESIGN };

	std::vector<int> GetExtraValues() override;
	void SetExtraValue(const size_t index, const int value) override;
	reset_t GetResetType() override { return RESET_OWN; }
	void ResetPage() override;

protected:
	BOOL OnInitDialog() override;
	BOOL OnApply() override;
	void OnCancel() override;
};
