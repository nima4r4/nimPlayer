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

// Groups of the playlist. The largest and the newest files come first.
enum playlist_group_t : int {
	PLAYLIST_GROUP_NONE = 0,
	PLAYLIST_GROUP_WINDOWS, // the groups and limits of the Windows Explorer
	PLAYLIST_GROUP_STEPS,   // fixed limits: 10 GB, 5 GB, 1 GB, 900 MB, 800 MB ...
	PLAYLIST_GROUP_NAME,    // first letter
	PLAYLIST_GROUP_TYPE,    // extension
	PLAYLIST_GROUP_DATE,    // days, weeks, months or years, this depends on the files
	PLAYLIST_GROUP_LENGTH,  // playing time
	PLAYLIST_GROUP_COUNT
};

namespace PlaylistGroups
{
	struct file_info_t {
		LONGLONG size = -1; // -1: unknown, for example an address on the internet
		LONGLONG time = -1; // last change as FILETIME
	};

	struct item_t {
		CString     label;
		CString     path; // empty if it is not a file
		file_info_t info;
		REFERENCE_TIME length = 0; // 0: unknown
		int         group = 0; // the same group always has the same number
	};

	// Sets the groups of the items and returns the new order as positions in items.
	std::vector<size_t> Sort(const int mode, std::vector<item_t>& items, std::map<int, CString>& names);

	// Group of a playing time in the mode PLAYLIST_GROUP_LENGTH.
	int GetLengthIndex(const REFERENCE_TIME length);

	CString FormatSize(const LONGLONG size);
	CString FormatDate(const LONGLONG time);

	// Each folder is only listed once, this is faster than a query for each file.
	// Discs get the size of all their files.
	std::vector<file_info_t> GetFileInfos(const std::vector<CString>& paths);
}
