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

// Groups of the playlist by the size of the files, the largest files come first.
enum playlist_group_t : int {
	PLAYLIST_GROUP_NONE = 0,
	PLAYLIST_GROUP_WINDOWS, // the groups and limits of the Windows Explorer
	PLAYLIST_GROUP_STEPS,   // fixed limits: 10 GB, 5 GB, 1 GB, 900 MB, 800 MB ...
	PLAYLIST_GROUP_COUNT
};

namespace PlaylistGroups
{
	// size -1: unknown, for example an address on the internet. The index is higher for smaller files.
	int GetIndex(const int mode, const LONGLONG size);
	CString GetName(const int mode, const int index);

	CString FormatSize(const LONGLONG size);

	// Reads the sizes of the files. Each folder is only listed once, this is faster than a query for each file.
	// Discs get the size of all their files.
	std::vector<LONGLONG> GetFileSizes(const std::vector<CString>& paths);
}
