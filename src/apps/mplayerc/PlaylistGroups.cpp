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
#include "Misc.h"
#include "PlaylistGroups.h"

namespace
{
	constexpr LONGLONG KB = 1024;
	constexpr LONGLONG MB = 1024 * KB;
	constexpr LONGLONG GB = 1024 * MB;

	struct size_group_t {
		LONGLONG above; // the files are larger
		UINT     nameId;
		LPCWSTR  range;
	};

	const size_group_t s_windowsGroups[] = {
		{ 4 * GB,   IDS_PLAYLIST_SIZE_GIGANTIC, L"> 4 GB" },
		{ 1 * GB,   IDS_PLAYLIST_SIZE_HUGE,     L"1 - 4 GB" },
		{ 128 * MB, IDS_PLAYLIST_SIZE_LARGE,    L"128 MB - 1 GB" },
		{ 1 * MB,   IDS_PLAYLIST_SIZE_MEDIUM,   L"1 - 128 MB" },
		{ 16 * KB,  IDS_PLAYLIST_SIZE_SMALL,    L"16 KB - 1 MB" },
		{ -1,       IDS_PLAYLIST_SIZE_TINY,     L"0 - 16 KB" },
	};

	const size_group_t s_stepGroups[] = {
		{ 10 * GB,  0, L"> 10 GB" },
		{ 5 * GB,   0, L"> 5 GB" },
		{ 1 * GB,   0, L"> 1 GB" },
		{ 900 * MB, 0, L"> 900 MB" },
		{ 800 * MB, 0, L"> 800 MB" },
		{ 700 * MB, 0, L"> 700 MB" },
		{ 600 * MB, 0, L"> 600 MB" },
		{ 500 * MB, 0, L"> 500 MB" },
		{ 400 * MB, 0, L"> 400 MB" },
		{ 300 * MB, 0, L"> 300 MB" },
		{ 200 * MB, 0, L"> 200 MB" },
		{ 100 * MB, 0, L"> 100 MB" },
		{ -1,       0, L"< 100 MB" },
	};

	const size_group_t* GetGroups(const int mode, int& count)
	{
		if (mode == PLAYLIST_GROUP_WINDOWS) {
			count = (int)std::size(s_windowsGroups);
			return s_windowsGroups;
		}
		count = (int)std::size(s_stepGroups);
		return s_stepGroups;
	}

	using sizes_t = std::map<CString, LONGLONG>;

	// folder has a slash at the end, the names are in lower case
	sizes_t ListFolder(const CString& folder)
	{
		sizes_t sizes;
		WIN32_FIND_DATAW fd;
		const HANDLE hFind = ::FindFirstFileExW(folder + L"*", FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
		if (hFind != INVALID_HANDLE_VALUE) {
			do {
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
					sizes[CString(fd.cFileName).MakeLower()] = ((LONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
				}
			} while (::FindNextFileW(hFind, &fd));
			::FindClose(hFind);
		}
		return sizes;
	}
}

int PlaylistGroups::GetIndex(const int mode, const LONGLONG size)
{
	int count;
	const size_group_t* groups = GetGroups(mode, count);
	if (size < 0) {
		return count;
	}
	int index = 0;
	while (index < count - 1 && size <= groups[index].above) {
		index++;
	}
	return index;
}

CString PlaylistGroups::GetName(const int mode, const int index)
{
	int count;
	const size_group_t* groups = GetGroups(mode, count);
	if (index < 0 || index >= count) {
		return ResStr(IDS_PLAYLIST_SIZE_UNSPECIFIED);
	}
	const size_group_t& group = groups[index];
	CString name(group.range);
	if (group.nameId) {
		name.Format(L"%s (%s)", ResStr(group.nameId).GetString(), group.range);
	}
	return name;
}

CString PlaylistGroups::FormatSize(const LONGLONG size)
{
	wchar_t text[32] = {};
	::StrFormatByteSizeW(size, text, (UINT)std::size(text));
	return text;
}

std::vector<LONGLONG> PlaylistGroups::GetFileSizes(const std::vector<CString>& paths)
{
	std::vector<LONGLONG> result;
	result.reserve(paths.size());

	std::map<CString, sizes_t> folders;
	auto GetFolder = [&](CString folder) -> const sizes_t& {
		folder.MakeLower();
		const auto it = folders.find(folder);
		return it != folders.end() ? it->second : folders.emplace(folder, ListFolder(folder)).first->second;
	};

	for (const auto& path : paths) {
		LONGLONG size = -1;
		const int slash = path.ReverseFind(L'\\');
		if (slash > 0 && !::PathIsURLW(path)) {
			CString folder = path.Left(slash + 1);
			const CString name = path.Mid(slash + 1).MakeLower();
			const bool bBluray = name == L"index.bdmv";
			if (bBluray) {
				folder += L"STREAM\\";
			}
			const sizes_t& sizes = GetFolder(folder);
			if (bBluray || name == L"video_ts.ifo") {
				size = 0;
				for (const auto& item : sizes) {
					size += item.second;
				}
			} else {
				const auto it = sizes.find(name);
				if (it != sizes.end()) {
					size = it->second;
				}
			}
		}
		result.push_back(size);
	}

	return result;
}
