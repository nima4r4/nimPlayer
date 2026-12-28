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
#include <numeric>
#include "Misc.h"
#include "mplayerc.h"
#include "DSUtil/FileHandle.h"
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

	// size -1: unknown. The index is higher for smaller files.
	int GetSizeIndex(const int mode, const LONGLONG size)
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

	CString GetSizeName(const int mode, const int index)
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

	struct length_group_t {
		int     seconds; // the videos have at least this length
		LPCWSTR range;
	};

	const length_group_t s_lengthGroups[] = {
		{ 3 * 3600, L"> 3 h" },
		{ 2 * 3600, L"2 - 3 h" },
		{ 1 * 3600, L"1 - 2 h" },
		{ 30 * 60,  L"30 - 60 min" },
		{ 20 * 60,  L"20 - 30 min" },
		{ 10 * 60,  L"10 - 20 min" },
		{ 5 * 60,   L"5 - 10 min" },
		{ 1 * 60,   L"1 - 5 min" },
		{ 0,        L"< 1 min" },
	};

	CString GetLengthName(const int index)
	{
		return index < (int)std::size(s_lengthGroups) ? CString(s_lengthGroups[index].range) : CString(ResStr(IDS_PLAYLIST_SIZE_UNSPECIFIED));
	}

	// 0: symbols, 1: digits, otherwise the letter without accents
	int GetNameIndex(const CString& label)
	{
		if (label.IsEmpty()) {
			return 0;
		}
		const wchar_t first = label[0];
		wchar_t base[8] = {};
		const int length = ::FoldStringW(MAP_COMPOSITE, &first, 1, base, (int)std::size(base));
		wchar_t c = length > 0 ? base[0] : first;
		if (::IsCharAlphaW(c)) {
			::CharUpperBuffW(&c, 1);
			return c;
		}
		return iswdigit(c) ? 1 : 0;
	}

	constexpr int GROUP_UNKNOWN = 0x3FFFFFFF;

	CString GetTypeName(const CString& path)
	{
		if (path.IsEmpty() || ::PathIsURLW(path)) {
			return {};
		}
		const CString name = GetFileName(path);
		if (!name.CompareNoCase(L"video_ts.ifo")) {
			return L"DVD";
		}
		if (!name.CompareNoCase(L"index.bdmv")) {
			return L"BLU-RAY";
		}
		CString ext = GetFileExt(path);
		ext.TrimLeft(L'.');
		return ext.MakeUpper();
	}

	int GetTypeIndex(const CString& type)
	{
		if (type.IsEmpty()) {
			return GROUP_UNKNOWN;
		}
		unsigned hash = 2166136261u;
		for (int i = 0; i < type.GetLength(); i++) {
			hash = (hash ^ type[i]) * 16777619u;
		}
		return (int)((hash ^ (hash >> 30)) & 0x1FFFFFFF);
	}

	constexpr LONGLONG DAY = 24LL * 60 * 60 * 10000000;

	bool GetLocalTime(const LONGLONG time, SYSTEMTIME& st)
	{
		const FILETIME ft = { (DWORD)time, (DWORD)(time >> 32) };
		SYSTEMTIME utc;
		return time > 0 && ::FileTimeToSystemTime(&ft, &utc) && ::SystemTimeToTzSpecificLocalTime(nullptr, &utc, &st);
	}

	// number of days since 1601-01-01, which was a Monday
	int GetDay(const SYSTEMTIME& st)
	{
		SYSTEMTIME date = {};
		date.wYear  = st.wYear;
		date.wMonth = st.wMonth;
		date.wDay   = st.wDay;
		FILETIME ft;
		return ::SystemTimeToFileTime(&date, &ft) ? (int)((((LONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime) / DAY) : 0;
	}

	CString FormatDay(const int day, const DWORD flags, LPCWSTR format = nullptr)
	{
		const LONGLONG time = day * DAY;
		const FILETIME ft = { (DWORD)time, (DWORD)(time >> 32) };
		SYSTEMTIME st;
		wchar_t text[100] = {};
		// the names of the months in the language of the interface, but numbers as in the rest of Windows
		const bool bNumbers = !format && flags == DATE_SHORTDATE;
		const LCID lcid = bNumbers ? LOCALE_USER_DEFAULT : CMPlayerCApp::languageResources[AfxGetAppSettings().iLanguage].localeID;
		if (::FileTimeToSystemTime(&ft, &st)) {
			::GetDateFormatW(lcid, format ? 0 : flags, &st, format, text, (int)std::size(text));
		}
		return text;
	}

	enum date_unit_t { UNIT_DAY, UNIT_WEEK, UNIT_MONTH, UNIT_YEAR };

	// The farther the files are apart, the larger are the groups. A few very old or very new files do not matter.
	date_unit_t GetDateUnit(const std::vector<PlaylistGroups::item_t>& items)
	{
		std::vector<LONGLONG> times;
		for (const auto& item : items) {
			if (item.info.time > 0) {
				times.emplace_back(item.info.time);
			}
		}
		if (times.empty()) {
			return UNIT_DAY;
		}
		std::sort(times.begin(), times.end());
		const size_t skip   = times.size() / 20;
		const LONGLONG days = (times[times.size() - 1 - skip] - times[skip]) / DAY;
		return days <= 14 ? UNIT_DAY : days <= 100 ? UNIT_WEEK : days <= 3 * 366 ? UNIT_MONTH : UNIT_YEAR;
	}

	int GetDateIndex(const LONGLONG time, const date_unit_t unit)
	{
		SYSTEMTIME st;
		if (!GetLocalTime(time, st)) {
			return GROUP_UNKNOWN;
		}
		const int day = GetDay(st);
		const int value = unit == UNIT_DAY ? day : unit == UNIT_WEEK ? day / 7 : unit == UNIT_MONTH ? st.wYear * 12 + st.wMonth - 1 : st.wYear;
		return value * 4 + unit;
	}

	CString GetDateName(const LONGLONG time, const date_unit_t unit)
	{
		SYSTEMTIME st;
		if (!GetLocalTime(time, st)) {
			return ResStr(IDS_PLAYLIST_SIZE_UNSPECIFIED);
		}
		const int day = GetDay(st);
		switch (unit) {
		case UNIT_DAY:
			return FormatDay(day, DATE_LONGDATE);
		case UNIT_WEEK:
			return FormatDay(day / 7 * 7, DATE_SHORTDATE) + L" - " + FormatDay(day / 7 * 7 + 6, DATE_SHORTDATE);
		case UNIT_MONTH:
			return FormatDay(day, 0, L"MMMM yyyy");
		default:
			return FormatDay(day, 0, L"yyyy");
		}
	}

	using files_t = std::map<CString, PlaylistGroups::file_info_t>;

	// folder has a slash at the end, the names are in lower case
	files_t ListFolder(const CString& folder)
	{
		files_t files;
		WIN32_FIND_DATAW fd;
		const HANDLE hFind = ::FindFirstFileExW(folder + L"*", FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
		if (hFind != INVALID_HANDLE_VALUE) {
			do {
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
					auto& info = files[CString(fd.cFileName).MakeLower()];
					info.size = ((LONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
					info.time = ((LONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
				}
			} while (::FindNextFileW(hFind, &fd));
			::FindClose(hFind);
		}
		return files;
	}
}

int PlaylistGroups::GetLengthIndex(const REFERENCE_TIME length)
{
	int index = 0;
	if (length > 0) {
		while (length < s_lengthGroups[index].seconds * 10000000LL) {
			index++;
		}
		return index;
	}
	return (int)std::size(s_lengthGroups);
}

std::vector<size_t> PlaylistGroups::Sort(const int mode, std::vector<item_t>& items, std::map<int, CString>& names)
{
	names.clear();

	std::vector<CString> types;
	const date_unit_t unit = mode == PLAYLIST_GROUP_DATE ? GetDateUnit(items) : UNIT_DAY;

	for (auto& item : items) {
		CString type;
		switch (mode) {
		case PLAYLIST_GROUP_NAME:
			item.group = GetNameIndex(item.label);
			break;
		case PLAYLIST_GROUP_TYPE:
			type = GetTypeName(item.path);
			item.group = GetTypeIndex(type);
			types.emplace_back(type);
			break;
		case PLAYLIST_GROUP_DATE:
			item.group = GetDateIndex(item.info.time, unit);
			break;
		case PLAYLIST_GROUP_LENGTH:
			item.group = GetLengthIndex(item.length);
			break;
		default:
			item.group = GetSizeIndex(mode, item.info.size);
		}

		if (names.find(item.group) == names.end()) {
			CString name;
			switch (mode) {
			case PLAYLIST_GROUP_NAME:
				name = item.group == 0 ? CString(L"#") : item.group == 1 ? CString(L"0 - 9") : CString((wchar_t)item.group);
				break;
			case PLAYLIST_GROUP_TYPE:
				name = type.IsEmpty() ? CString(ResStr(IDS_PLAYLIST_SIZE_UNSPECIFIED)) : type;
				break;
			case PLAYLIST_GROUP_DATE:
				name = GetDateName(item.info.time, unit);
				break;
			case PLAYLIST_GROUP_LENGTH:
				name = GetLengthName(item.group);
				break;
			default:
				name = GetSizeName(mode, item.group);
			}
			names[item.group] = name;
		}
	}

	std::vector<size_t> order(items.size());
	std::iota(order.begin(), order.end(), size_t(0));
	std::stable_sort(order.begin(), order.end(), [&](const size_t a, const size_t b) {
		const item_t& first  = items[a];
		const item_t& second = items[b];
		switch (mode) {
		case PLAYLIST_GROUP_NAME:
			if (first.group != second.group) {
				return first.group < second.group;
			}
			return ::StrCmpLogicalW(first.label, second.label) < 0;
		case PLAYLIST_GROUP_TYPE:
			if (first.group != second.group) {
				const bool bUnknown = first.group == GROUP_UNKNOWN;
				if (bUnknown || second.group == GROUP_UNKNOWN) {
					return !bUnknown;
				}
				const int compare = types[a].Compare(types[b]);
				return compare ? compare < 0 : first.group < second.group;
			}
			return ::StrCmpLogicalW(first.label, second.label) < 0;
		case PLAYLIST_GROUP_DATE:
			return first.info.time > second.info.time;
		case PLAYLIST_GROUP_LENGTH:
			return first.length > second.length;
		default:
			return first.info.size > second.info.size;
		}
	});
	return order;
}

CString PlaylistGroups::FormatSize(const LONGLONG size)
{
	wchar_t text[32] = {};
	::StrFormatByteSizeW(size, text, (UINT)std::size(text));
	return text;
}

CString PlaylistGroups::FormatDate(const LONGLONG time)
{
	SYSTEMTIME st;
	return GetLocalTime(time, st) ? FormatDay(GetDay(st), DATE_SHORTDATE) : CString();
}

std::vector<PlaylistGroups::file_info_t> PlaylistGroups::GetFileInfos(const std::vector<CString>& paths)
{
	std::vector<file_info_t> result;
	result.reserve(paths.size());

	std::map<CString, files_t> folders;
	auto GetFolder = [&](CString folder) -> const files_t& {
		folder.MakeLower();
		const auto it = folders.find(folder);
		return it != folders.end() ? it->second : folders.emplace(folder, ListFolder(folder)).first->second;
	};

	for (const auto& path : paths) {
		file_info_t info;
		const int slash = path.ReverseFind(L'\\');
		if (slash > 0 && !::PathIsURLW(path)) {
			const CString folder = path.Left(slash + 1);
			const CString name   = path.Mid(slash + 1).MakeLower();
			const files_t& files = GetFolder(folder);
			const auto it = files.find(name);
			if (it != files.end()) {
				info = it->second;
			}
			const bool bBluray = name == L"index.bdmv";
			if (bBluray || name == L"video_ts.ifo") {
				info.size = 0;
				for (const auto& item : bBluray ? GetFolder(folder + L"STREAM\\") : files) {
					info.size += item.second.size;
				}
			}
		}
		result.push_back(info);
	}

	return result;
}
