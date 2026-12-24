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

// CPPageProfiles - sets of settings that are stored in files

class CPPageProfiles : public CPPageBase
{
	DECLARE_DYNAMIC(CPPageProfiles)

	class CCanvas : public COptionsCanvas
	{
		CPPageProfiles* m_pPage;

	public:
		CCanvas(CPPageProfiles* pPage) : m_pPage(pPage) {}
		CRect m_rcEdit;

	protected:
		void Build(CSvgDraw& svg) override;
		void OnItem(const int id, const CPoint& point) override;
	} m_canvas{ this };

	CEdit m_edName;

	struct profile_t {
		CStringW name;
		CStringW path;
		CStringW date;
	};
	std::vector<profile_t> m_profiles;

	CStringW GetFolder();
	static CStringW GetExtension();
	void ReadProfiles();
	bool ApplyChanges(); // the files contain only saved settings
	void SaveProfile();
	void DeleteProfile(const int index);
	void Load(const CStringW& path, const CStringW& name);
	void SaveToFile();
	void LoadFromFile();
	void UseTemplate(const int index);

public:
	CPPageProfiles();
	enum { IDD = IDD_PPAGEPROFILES };

	bool IsTracked(const UINT id) override { return false; }
	reset_t GetResetType() override { return RESET_NONE; }

protected:
	BOOL OnInitDialog() override;
	BOOL OnSetActive() override;
};
