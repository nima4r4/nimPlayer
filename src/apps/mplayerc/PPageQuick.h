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

// CPPageQuick - the most important switches of other pages

class CPPageQuick : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageQuick)

	class CCanvas : public COptionsCanvas
	{
		CPPageQuick* m_pPage;

	public:
		CCanvas(CPPageQuick* pPage) : m_pPage(pPage) {}

	protected:
		void Build(CSvgDraw& svg) override;
		void OnItem(const int id, const CPoint& point) override;
	} m_canvas{ this };

	bool m_bSubtitles = true;

	bool GetSwitch(const int index, bool& bOn, bool& bChanged);
	void Toggle(const int index);

public:
	CPPageQuick();
	enum { IDD = IDD_PPAGEQUICK };

	std::vector<int> GetExtraValues() override { return { m_bSubtitles }; }
	void SetExtraValue(const size_t index, const int value) override;
	reset_t GetResetType() override { return RESET_NONE; }

protected:
	BOOL OnInitDialog() override;
	BOOL OnApply() override;
};
