/*
 * (C) 2003-2006 Gabest
 * (C) 2006-2026 see Authors.txt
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
#include <IntShCut.h>
#include <random>
#include "MainFrm.h"
#include "DSUtil/SysVersion.h"
#include "DSUtil/Filehandle.h"
#include "DSUtil/std_helper.h"
#include "DSUtil/UrlParser.h"
#include "SaveTextFileDialog.h"
#include "PlayerPlaylistBar.h"
#include "FileDialogs.h"
#include "Content.h"
#include "PlaylistNameDlg.h"
#include <ExtLib/ui/coolsb/coolscroll.h>
#include "./Controls/MenuEx.h"
#include "TorrentInfo.h"
#include "PlayerYouTube.h"
#include "PlaylistGroups.h"
#include "BarStyle.h"

#define ID_PLSMENU_ADD_PLAYLIST    2001
#define ID_PLSMENU_ADD_EXPLORER    2002
#define ID_PLSMENU_RENAME_PLAYLIST 2003
#define ID_PLSMENU_DELETE_PLAYLIST 2004

#define ID_PLSMENU_POSITION_LEFT   2005
#define ID_PLSMENU_POSITION_TOP    2006
#define ID_PLSMENU_POSITION_RIGHT  2007
#define ID_PLSMENU_POSITION_BOTTOM 2008
#define ID_PLSMENU_POSITION_FLOAT  2009

#define ID_PLSMENU_GROUP           2020 // + playlist_group_t
#define ID_PLSMENU_GROUP_EXPAND    2030
#define ID_PLSMENU_GROUP_COLLAPSE  2031

#define TIMER_REGROUP              3 // 1 and 2 are used while dragging

static WCHAR LastChar(const CStringW& str)
{
	int len = str.GetLength();
	return len > 0 ? str.GetAt(len - 1) : 0;
}

static CStringW MakePath(CStringW path)
{
	if (ConvertFileUriToPath(path)) {
		return path;
	}

	if (::PathIsURLW(path) || YT_DLP::CheckVideoURL(path)) { // skip URLs
		return path;
	}

	path.Replace('/', '\\');

	CStringW c = GetFullCannonFilePath(path);

	return c;
}

static void GetLabelFromURL(CStringW url, CStringW& outputLabel)
{
	int k = url.Find('#');
	if (k >= 0) {
		url.Truncate(k); // remove #fragment
	}
	k = url.Find('/', url.Find(L"://") + 3);
	if (k < 0 || k + 1 == url.GetLength() || url[k + 1] == '?') {
		outputLabel = url;
	} else {
		k = url.Find('?');
		if (k >= 0) {
			url.Truncate(k); // remove ?query
		}
		url.TrimRight('/');
		k = url.ReverseFind('/');
		if (k >= 0) {
			url.Delete(0, k + 1);
		}
		if (url.GetLength()) {
			Unescape(url);
			outputLabel = url;
		}
	}
}

struct CUETrack {
	REFERENCE_TIME m_rt = _I64_MIN;
	UINT m_trackNum = 0;
	CString m_fn;
	CString m_Title;
	CString m_Performer;

	CUETrack(const CString& fn, const REFERENCE_TIME rt, const UINT trackNum, const CString& Title, const CString& Performer) {
		m_rt        = rt;
		m_trackNum  = trackNum;
		m_fn        = fn;
		m_Title     = Title;
		m_Performer = Performer;
	}
};

static bool ParseCUESheetFile(CString fn, std::list<CUETrack> &CUETrackList, CString& Title, CString& Performer)
{
	CTextFile f(CP_UTF8, CP_ACP);
	if (!f.Open(fn) || f.GetLength() > 32 * 1024) {
		return false;
	}

	Title.Empty();
	Performer.Empty();

	CString cueLine;

	std::vector<CString> sFilesArray;
	std::vector<CString> sTrackArray;
	while (f.ReadString(cueLine)) {
		CString cmd = GetCUECommand(cueLine);
		if (cmd == L"TRACK") {
			sTrackArray.emplace_back(cueLine);
		} else if (cmd == L"FILE") {
			int a = cueLine.Find('\"');
			int b = cueLine.Find('\"', a + 1);
			int len = b - 1 - a;
			if (len > 0) {
				CStringW fn = cueLine.Mid(a + 1, len);
				fn.Trim();
				sFilesArray.emplace_back(fn);
			}
		}
	};

	if (sTrackArray.empty() || sFilesArray.empty()) {
		return false;
	}

	BOOL bMultiple = (sTrackArray.size() == sFilesArray.size());

	CString sTitle, sPerformer, sFileName, sFileName2;
	REFERENCE_TIME rt = _I64_MIN;
	BOOL fAudioTrack = FALSE;
	UINT trackNum = 0;

	UINT idx = 0;
	f.Seek(0, CFile::SeekPosition::begin);
	while (f.ReadString(cueLine)) {
		const CString cmd = GetCUECommand(cueLine);

		if (cmd == L"TRACK") {
			if (rt != _I64_MIN) {
				const CString& fName = bMultiple ? sFilesArray[idx++] : sFilesArray.size() == 1 ? sFilesArray[0] : sFileName;
				CUETrackList.emplace_back(fName, rt, trackNum, sTitle, sPerformer);
			}
			rt = _I64_MIN;
			sFileName = sFileName2;
			if (!Performer.IsEmpty()) {
				sPerformer = Performer;
			}

			WCHAR type[256] = {};
			trackNum = 0;
			fAudioTrack = FALSE;
			if (2 == swscanf_s(cueLine, L"%u %s", &trackNum, type, (unsigned)std::size(type))) {
				fAudioTrack = (wcscmp(type, L"AUDIO") == 0);
			}
		} else if (cmd == L"TITLE") {
			cueLine.Trim(L" \"");
			sTitle = cueLine;

			if (sFileName2.IsEmpty()) {
				Title = sTitle;
			}
		} else if (cmd == L"PERFORMER") {
			cueLine.Trim(L" \"");
			sPerformer = cueLine;

			if (sFileName2.IsEmpty() && Performer.IsEmpty()) {
				Performer = sPerformer;
			}
		} else if (cmd == L"FILE") {
			int a = cueLine.Find('\"');
			int b = cueLine.Find('\"', a + 1);
			int len = b - 1 - a;
			if (len > 0) {
				CStringW fn = cueLine.Mid(a + 1, len);
				fn.Trim();
				sFileName2 = fn;
				if (sFileName.IsEmpty()) {
					sFileName = fn;
				}
			}
		} else if (cmd == L"INDEX") {
			unsigned mm, ss, ff;
			if (3 == swscanf_s(cueLine, L"01 %u:%u:%u", &mm, &ss, &ff) && fAudioTrack) {
				// "INDEX 01" is required and denotes the start of the track
				rt = UNITS * (mm * 60LL + ss) + UNITS * ff / 75;
			}
		}
	}

	if (rt != _I64_MIN) {
		const CString& fName = bMultiple ? sFilesArray[idx] : sFilesArray.size() == 1 ? sFilesArray[0] : sFileName2;
		CUETrackList.emplace_back(fName, rt, trackNum, sTitle, sPerformer);
	}

	return CUETrackList.size() > 0;
}

//
// CPlaylistItem
//

CPlaylistItem::CPlaylistItem()
{
	m_id = m_globalid++;
}

CPlaylistItem& CPlaylistItem::operator = (const CPlaylistItem& pli)
{
	if (this != &pli) {
		m_id         = pli.m_id;
		m_label      = pli.m_label;
		m_autolabel  = pli.m_autolabel;
		m_fi         = pli.m_fi;
		m_auds       = pli.m_auds;
		m_subs       = pli.m_subs;
		m_type       = pli.m_type;
		m_bInvalid   = pli.m_bInvalid;
		m_bDirectory = pli.m_bDirectory;
		m_duration   = pli.m_duration;
		m_position   = pli.m_position;
		m_vinput     = pli.m_vinput;
		m_vchannel   = pli.m_vchannel;
		m_ainput     = pli.m_ainput;
		m_country    = pli.m_country;
		m_size       = pli.m_size;
		m_time       = pli.m_time;
		m_group      = pli.m_group;
		m_order      = pli.m_order;
	}
	return(*this);
}

bool CPlaylistItem::FindFile(LPCWSTR path)
{
	if (m_fi.GetPath().CompareNoCase(path) == 0) {
		return true;
	}

	for (const auto& fi : m_auds) {
		if (fi.GetPath().CompareNoCase(path) == 0) {
			return true;
		}
	}

	return false;
}

bool CPlaylistItem::FindFolder(LPCWSTR path) const
{
	CString str = m_fi.GetPath();
	str.TrimRight(L'>');
	str.TrimRight(L'<');
	if (str.CompareNoCase(path) == 0) {
		return true;
	}

	for (const auto& fi : m_auds) {
		str = fi.GetPath();
		str.TrimRight(L'>');
		str.TrimRight(L'<');
		if (str.CompareNoCase(path) == 0) {
			return true;
		}
	}

	return false;
}

CString CPlaylistItem::GetLabel(int i) const
{
	if (i == 0) {
		if (m_label.GetLength()) {
			return m_label;
		}
		if (m_fi.Valid()) {
			if (::PathIsURLW(m_fi)) {
				CStringW label = m_fi.GetPath();
				GetLabelFromURL(m_fi, label);
				return label;
			} else {
				return GetFileName(m_fi);
			}
		}
	} else if (i == 1) {
		if (m_bInvalid) {
			return ResStr(IDS_PLAYLIST_INVALID);
		}

		if (m_type == file) {
			const REFERENCE_TIME rt = m_duration;
			if (rt > 0) {
				return ReftimeToString2(rt);
			}
		} else if (m_type == device) {
			// TODO
		}
	}

	return {};
}

template<class T>
static bool FindFileInList(std::list<T>& sl, const CString& fn)
{
	for (const auto& item : sl) {
		if (CString(item).CompareNoCase(fn) == 0) {
			return true;
		}
	}

	return false;
}

static void StringToExistDirPaths(const CStringW& curentdir, const CStringW& str, std::vector<CStringW>& existDirs)
{
	int pos = 0;
	do {
		CStringW s = str.Tokenize(L";", pos);
		if (s.IsEmpty()) {
			continue;
		}
		AddExistDirPaths(curentdir, s, existDirs);
	} while (pos > 0);
}

void CPlaylistItem::AutoLoadFiles()
{
	if (!m_fi.Valid()) {
		return;
	}

	auto& fpath = m_fi.GetPath();
	if (fpath.Find(L"://") >= 0) { // skip URLs
		return;
	}

	auto curdir = GetFolderPath(fpath);
	auto name   = GetRemoveFileExt(GetFileName(fpath));
	auto ext    = GetFileExt(fpath);

	CStringW BDLabel, empty;
	AfxGetMainFrame()->MakeBDLabel(fpath, empty, &BDLabel);
	if (BDLabel.GetLength()) {
		FixFilename(BDLabel);
	}

	CAppSettings& s = AfxGetAppSettings();

	if (s.fAutoloadAudio) {
		std::vector<CStringW> paths;
		StringToExistDirPaths(curdir, s.strAudioPaths, paths);

		for (const auto& apa : s.slAudioPathsAddons) {
			paths.emplace_back(apa);
		}

		CMediaFormats& mf = s.m_Formats;
		if (!mf.FindAudioExt(ext)) {
			for (const auto& path : paths) {
				std::vector<CStringW> searchPattern;
				searchPattern.emplace_back(path + name + L".*"); // more general filename mask, clarification will follow
				if (BDLabel.GetLength()) {
					searchPattern.emplace_back(path + BDLabel + L".*");
				}

				WIN32_FIND_DATAW fd = {};
				HANDLE hFind;

				for (const auto& pattern : searchPattern) {
					hFind = FindFirstFileW(pattern, &fd);

					if (hFind != INVALID_HANDLE_VALUE) {
						do {
							if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
								continue;
							}
							CStringW fn(fd.cFileName);
							if (fn[name.GetLength()] != L'.') {
								continue;
							}
							const CStringW ext2 = GetFileExt(fn);
							if (ext.CompareNoCase(ext2) == 0 || !mf.FindAudioExt(ext2)) {
								continue;
							}
							fn = path + fn;
							if (!FindFileInList(m_auds, fn)) {
								m_auds.emplace_back(fn);
							}
						} while (FindNextFileW(hFind, &fd));

						FindClose(hFind);
					}
				}
			}
		}
	}

	if (s.IsISRAutoLoadEnabled()) {
		std::vector<CStringW> paths;
		StringToExistDirPaths(curdir, s.strSubtitlePaths, paths);

		for (const auto& spa : s.slSubtitlePathsAddons) {
			paths.emplace_back(spa);
		}

		std::vector<CStringW> ret;
		Subtitle::GetSubFileNames(fpath, paths, ret);

		for (const auto& sub_fn : ret) {
			if (!FindFileInList(m_subs, sub_fn)) {
				m_subs.emplace_back(sub_fn);
			}
		}

		if (BDLabel.GetLength()) {
			ret.clear();
			Subtitle::GetSubFileNames(BDLabel, paths, ret);

			for (const auto& sub_fn : ret) {
				if (!FindFileInList(m_subs, sub_fn)) {
					m_subs.emplace_back(sub_fn);
				}
			}
		}
	}

	// cue-sheet file auto-load
	const CString cuefn = GetRenameFileExt(fpath, L".cue");
	if (::PathFileExistsW(cuefn)) {
		CStringW filter;
		std::vector<CStringW> mask;
		s.m_Formats.GetAudioFilter(filter, mask);
		std::list<CStringW> sl;
		Explode(mask[0], sl, L';');

		bool bExists = false;
		for (auto _mask : sl) {
			_mask.Delete(0, 2);
			_mask.MakeLower();
			if (_mask == ext) {
				bExists = true;
				break;
			}
		}

		if (bExists) {
			CFileItem* fi = &m_fi;
			if (!fi->GetChapterCount()) {

				CStringW Title, Performer;
				std::list<CUETrack> CUETrackList;
				if (ParseCUESheetFile(cuefn, CUETrackList, Title, Performer)) {
					std::list<CStringW> fileNames;

					for (const auto& cueTrack : CUETrackList) {
						if (std::find(fileNames.cbegin(), fileNames.cend(), cueTrack.m_fn) == fileNames.cend()) {
							fileNames.emplace_back(cueTrack.m_fn);
						}
					}

					if (fileNames.size() == 1) {
						// support opening cue-sheet file with only a single file inside, even if its name differs from the current
						MakeCUETitle(m_label, Title, Performer);

						for (const auto& cueTrack : CUETrackList) {
							CStringW cueTrackTitle;
							MakeCUETitle(cueTrackTitle, cueTrack.m_Title, cueTrack.m_Performer, cueTrack.m_trackNum);
							fi->AddChapter(cueTrackTitle, cueTrack.m_rt);
						}
						fi->SetTitle(m_label);

						ChaptersList chaplist;
						fi->GetChapters(chaplist);
						bool bTrustedChap = false;
						for (size_t i = 0; i < chaplist.size(); i++) {
							if (chaplist[i].rt > 0) {
								bTrustedChap = true;
								break;
							}
						}
						if (!bTrustedChap) {
							fi->ClearChapter();
						}
					}
				}
			}
		}
	}
}

//
// CPlaylist
//

POSITION CPlaylist::Append(CPlaylistItem& item)
{
	return AddTail(item);
}

bool CPlaylist::RemoveAll()
{
	__super::RemoveAll();
	bool bWasPlaying = (m_pos != nullptr);
	m_pos = nullptr;
	return bWasPlaying;
}

bool CPlaylist::RemoveAt(POSITION pos)
{
	if (pos) {
		__super::RemoveAt(pos);
		if (m_pos == pos) {
			m_pos = nullptr;
			return true;
		}
	}

	return false;
}

struct plsort_str_t {
	CString str;
	POSITION pos;
};

void CPlaylist::SortByName()
{
	std::vector<plsort_str_t> a;
	a.reserve(GetCount());

	POSITION pos = GetHeadPosition();
	while (pos) {
		const plsort_str_t item = { GetAt(pos).GetLabel(), pos };
		a.emplace_back(item);

		GetNext(pos);
	}

	std::sort(a.begin(), a.end(), [](const plsort_str_t& a, const plsort_str_t& b) {
		return (StrCmpLogicalW(a.str, b.str) < 0);
	});

	for (size_t i = 0; i < a.size(); i++) {
		AddTail(GetAt(a[i].pos));
		__super::RemoveAt(a[i].pos);
		if (m_pos == a[i].pos) {
			m_pos = GetTailPosition();
		}
	}
}

void CPlaylist::SortByPath()
{
	std::vector<plsort_str_t> a;
	a.reserve(GetCount());

	POSITION pos = GetHeadPosition();
	while (pos) {
		const plsort_str_t item = { GetAt(pos).m_fi, pos };
		a.emplace_back(item);

		GetNext(pos);
	}

	std::sort(a.begin(), a.end(), [](const plsort_str_t& a, const plsort_str_t& b) {
		return (StrCmpLogicalW(a.str, b.str) < 0);
	});

	for (size_t i = 0; i < a.size(); i++) {
		AddTail(GetAt(a[i].pos));
		__super::RemoveAt(a[i].pos);
		if (m_pos == a[i].pos) {
			m_pos = GetTailPosition();
		}
	}
}

struct plsort_t {
	UINT n;
	POSITION pos;
};

void CPlaylist::SortById()
{
	std::vector<plsort_t> a;
	a.reserve(GetCount());

	POSITION pos = GetHeadPosition();
	for (int i = 0; pos; i++, GetNext(pos)) {
		plsort_t item = { GetAt(pos).m_id, pos };
		a.emplace_back(item);
	}

	std::sort(a.begin(), a.end(), [](const plsort_t& a, const plsort_t& b) {
		return a.n < b.n;
	});

	for (size_t i = 0; i < a.size(); i++) {
		AddTail(GetAt(a[i].pos));
		__super::RemoveAt(a[i].pos);
		if (m_pos == a[i].pos) {
			m_pos = GetTailPosition();
		}
	}
}

void CPlaylist::Randomize()
{
	std::vector<plsort_t> a;
	a.reserve(GetCount());

	srand((unsigned int)time(nullptr));
	POSITION pos = GetHeadPosition();
	for (int i = 0; pos; i++, GetNext(pos)) {
		plsort_t item = { rand(), pos };
		a.emplace_back(item);
	}

	std::sort(a.begin(), a.end(), [](const plsort_t& a, const plsort_t& b) {
		return a.n < b.n;
	});

	for (size_t i = 0; i < a.size(); i++) {
		AddTail(GetAt(a[i].pos));
		__super::RemoveAt(a[i].pos);
		if (m_pos == a[i].pos) {
			m_pos = GetTailPosition();
		}
	}
}

void CPlaylist::ReverseSort()
{
	std::vector<plsort_str_t> a;
	a.reserve(GetCount());

	POSITION pos = GetHeadPosition();
	while (pos) {
		const plsort_str_t item = { GetAt(pos).m_fi, pos };
		a.emplace_back(item);

		GetNext(pos);
	}

	for (const auto& item : a) {
		AddHead(GetAt(item.pos));
		__super::RemoveAt(item.pos);
		if (m_pos == item.pos) {
			m_pos = GetHeadPosition();
		}
	}
}

void CPlaylist::Relink(const std::vector<POSITION>& order)
{
	ASSERT(order.size() == (size_t)GetCount());

	CNode* pPrev = nullptr;
	for (const auto& pos : order) {
		CNode* pNode = (CNode*)pos;
		pNode->pPrev = pPrev;
		pNode->pNext = nullptr;
		if (pPrev) {
			pPrev->pNext = pNode;
		} else {
			m_pNodeHead = pNode;
		}
		pPrev = pNode;
	}
	m_pNodeTail = pPrev;
}

std::vector<POSITION> CPlaylist::GetOriginalOrder() const
{
	std::vector<POSITION> order;
	order.reserve(GetCount());
	for (POSITION pos = GetHeadPosition(); pos; GetNext(pos)) {
		order.emplace_back(pos);
	}
	auto Order = [&](POSITION pos) {
		const int n = GetAt(pos).m_order;
		return n ? n : INT_MAX; // added later
	};
	std::stable_sort(order.begin(), order.end(), [&](POSITION a, POSITION b) {
		return Order(a) < Order(b);
	});
	return order;
}

void CPlaylist::SortIntoGroups(const int mode)
{
	std::vector<POSITION> order = GetOriginalOrder();

	std::vector<POSITION> unknown;
	std::vector<CString> paths;
	int n = 0;
	for (const auto& pos : order) {
		CPlaylistItem& pli = GetAt(pos);
		pli.m_order = ++n;
		if (pli.m_size == CPlaylistItem::SIZE_NOT_READ) {
			unknown.emplace_back(pos);
			paths.emplace_back(pli.m_type == CPlaylistItem::file && pli.m_fi.Valid() ? pli.m_fi.GetPath() : CString());
		}
	}
	const auto infos = PlaylistGroups::GetFileInfos(paths);
	for (size_t i = 0; i < unknown.size(); i++) {
		CPlaylistItem& pli = GetAt(unknown[i]);
		pli.m_size = infos[i].size;
		pli.m_time = infos[i].time;
	}

	std::vector<PlaylistGroups::item_t> items(order.size());
	for (size_t i = 0; i < order.size(); i++) {
		const CPlaylistItem& pli = GetAt(order[i]);
		items[i].label = pli.GetLabel(0);
		if (pli.m_type == CPlaylistItem::file && pli.m_fi.Valid()) {
			items[i].path = pli.m_fi.GetPath();
		}
		items[i].info = { pli.m_size, pli.m_time };
		items[i].length = pli.m_duration;
	}

	std::vector<POSITION> sorted;
	sorted.reserve(order.size());
	for (const size_t i : PlaylistGroups::Sort(mode, items, m_groupNames)) {
		GetAt(order[i]).m_group = items[i].group;
		sorted.emplace_back(order[i]);
	}
	Relink(sorted);
}

CString CPlaylist::GetGroupName(const int group) const
{
	const auto it = m_groupNames.find(group);
	return it != m_groupNames.end() ? it->second : CString();
}

void CPlaylist::RestoreOrder()
{
	const std::vector<POSITION> order = GetOriginalOrder();
	for (const auto& pos : order) {
		GetAt(pos).m_order = 0;
	}
	Relink(order);
}

POSITION CPlaylist::GetPos() const
{
	return m_pos;
}

void CPlaylist::SetPos(POSITION pos)
{
	m_pos = pos;
}

void CPlaylist::CalcCountFiles()
{
	m_nFilesCount = 0;
	POSITION pos = GetHeadPosition();
	while (pos) {
		const auto& playlist = GetNext(pos);
		if (!playlist.m_bDirectory) {
			m_nFilesCount++;
		}
	}
}

INT_PTR CPlaylist::GetCountInternal()
{
	return m_nFilesCount != -1 ? m_nFilesCount : GetCount();
}

POSITION CPlaylist::Shuffle()
{
	const auto CountInternal = GetCountInternal();
	ASSERT(CountInternal > 2);

	static INT_PTR idx = 0;
	static INT_PTR count = 0;
	static std::vector<POSITION> a;
	const auto Count = m_pos ? CountInternal - 1 : CountInternal;

	if (count != Count || idx >= Count) {
		// insert or remove items in playlist, or index out of bounds then recalculate
		a.clear();
		idx = 0;
		a.reserve(count = Count);

		for (POSITION pos = GetHeadPosition(); pos; GetNext(pos)) {
			if (pos != m_pos && !GetAt(pos).m_bDirectory) {
				a.emplace_back(pos);
			}
		}

		std::shuffle(a.begin(), a.end(), std::default_random_engine((unsigned)GetTickCount64()));
	}

	return a[idx++];
}

CPlaylistItem& CPlaylist::GetNextWrap(POSITION& pos)
{
	if (AfxGetAppSettings().bShufflePlaylistItems && GetCountInternal() > 2) {
		pos = Shuffle();
	} else {
		GetNext(pos);
		if (!pos) {
			pos = GetHeadPosition();
		}
	}

	return(GetAt(pos));
}

CPlaylistItem& CPlaylist::GetPrevWrap(POSITION& pos)
{
	GetPrev(pos);
	if (!pos) {
		pos = GetTailPosition();
	}
	return(GetAt(pos));
}

static unsigned GetNextId()
{
	static unsigned id = 1;
	return id++;
}

//
// CPlayerPlaylistBar
//

IMPLEMENT_DYNAMIC(CPlayerPlaylistBar, CPlayerBar)

CPlayerPlaylistBar::CPlayerPlaylistBar(CMainFrame* pMainFrame)
	: m_pMainFrame(pMainFrame)
	, m_list(0)
{
	CAppSettings& s = AfxGetAppSettings();
	m_bUseDarkTheme = s.bUseDarkTheme;

	SetColor();
	TGetSettings();
}

CPlayerPlaylistBar::~CPlayerPlaylistBar()
{
	if (m_durationThread.joinable()) {
		{
			std::lock_guard<std::mutex> lock(m_durationMutex);
			m_bStopDurations = true;
		}
		m_durationEvent.notify_all();
		m_durationThread.join();
	}

	TEnsureVisible(m_nCurPlayListIndex); // save selected tab visible
	TSaveSettings();

	for (auto& pl : m_pls) {
		SAFE_DELETE(pl);
	}
}

void CPlayerPlaylistBar::AppendItem(CPlaylist& playlist, CPlaylistItem& item, const bool bParseDuration)
{
	playlist.Append(item);

	if (bParseDuration) {
		QueueDuration(item);
	}
}

void CPlayerPlaylistBar::QueueDuration(const CPlaylistItem& item)
{
	if (item.m_duration || item.m_type != CPlaylistItem::file || !item.m_fi.Valid() || ::PathIsURLW(item.m_fi)) {
		return;
	}

	// Large folders take many seconds, so the files are examined in another thread.
	{
		const std::wstring path = item.m_fi.GetPath().GetString();
		std::lock_guard<std::mutex> lock(m_durationMutex);
		if (!m_durationRequested.emplace(path).second) {
			return;
		}
		m_durationQueue.emplace_back(path);
	}
	if (m_durationThread.joinable()) {
		m_durationEvent.notify_one();
	} else if (m_hWnd) {
		m_durationThread = std::thread([this, hWnd = m_hWnd] { DurationThread(hWnd); });
	}
}

void CPlayerPlaylistBar::DurationThread(const HWND hWnd)
{
	// also a low priority for the drive, the playback needs it more
	::SetThreadPriority(::GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);

	ULONGLONG lastMessage = 0;
	std::unique_lock<std::mutex> lock(m_durationMutex);
	for (;;) {
		m_durationEvent.wait(lock, [this] { return m_bStopDurations || !m_durationQueue.empty(); });
		if (m_bStopDurations) {
			return;
		}
		if (m_pMainFrame->GetLoadState() == MLS_LOADING) {
			// first the video
			m_durationEvent.wait_for(lock, std::chrono::milliseconds(200), [this] { return m_bStopDurations; });
			continue;
		}
		const std::wstring path = std::move(m_durationQueue.front());
		m_durationQueue.pop_front();
		lock.unlock();

		__int64 duration = 0;
		if (::PathFileExistsW(path.c_str())) {
			using namespace MediaInfoLib;

			MediaInfoLib::MediaInfo MI;
			MI.Option(L"ParseSpeed", L"0");
			if (MI.Open(path)) {
				const String str = MI.Get(Stream_General, 0, L"Duration", Info_Text, Info_Name);
				if (str.empty() || !StrToInt64(str.c_str(), duration)) {
					duration = 0;
				}
			}
		}

		lock.lock();
		if (duration > 0) {
			m_durations[path] = duration * 10000LL;
			m_durationRequested.erase(path);
		}
		// not a message for each file, the whole list is searched each time
		const ULONGLONG now = ::GetTickCount64();
		if (!m_durations.empty() && (m_durationQueue.empty() || now >= lastMessage + 500)) {
			lastMessage = now;
			::PostMessageW(hWnd, WM_PLAYLIST_DURATIONS, 0, 0);
		}
	}
}

LRESULT CPlayerPlaylistBar::OnDurations(WPARAM wParam, LPARAM lParam)
{
	std::map<std::wstring, REFERENCE_TIME> durations;
	{
		std::lock_guard<std::mutex> lock(m_durationMutex);
		durations.swap(m_durations);
	}
	if (durations.empty()) {
		return 0;
	}

	std::set<POSITION> changed;
	for (size_t i = 0; i < m_pls.size(); i++) {
		for (POSITION pos = m_pls[i]->GetHeadPosition(); pos;) {
			const POSITION current = pos;
			CPlaylistItem& pli = m_pls[i]->GetNext(pos);
			if (pli.m_duration || !pli.m_fi.Valid()) {
				continue;
			}
			if (const auto it = durations.find(pli.m_fi.GetPath().GetString()); it != durations.end()) {
				pli.m_duration = it->second;
				if (i == m_nCurPlayListIndex) {
					changed.emplace(current);
				}
			}
		}
	}

	if (!changed.empty()) {
		for (int i = 0, count = m_list.GetItemCount(); i < count; i++) {
			// the headers of the groups are not in the set
			const POSITION pos = (POSITION)m_list.GetItemData(i);
			if (changed.count(pos)) {
				m_list.SetItemText(i, COL_TIME, curPlayList.GetAt(pos).GetLabel(1));
			}
		}
		CWnd::Invalidate(FALSE); // the total time below the list
		if (IsGroupedByLength()) {
			ScheduleRegroup();
		}
	}

	return 0;
}

BOOL CPlayerPlaylistBar::Create(CWnd* pParentWnd, UINT defDockBarID)
{
	if (!__super::Create(ResStr(IDS_PLAYLIST_CAPTION), pParentWnd, ID_VIEW_PLAYLIST, defDockBarID, L"Playlist")) {
		return FALSE;
	}

	m_list.CreateEx(
		0, //less margins//WS_EX_DLGMODALFRAME | WS_EX_CLIENTEDGE,
		WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_TABSTOP
		| LVS_OWNERDRAWFIXED
		| LVS_NOCOLUMNHEADER
		| LVS_EDITLABELS
		| LVS_REPORT | LVS_AUTOARRANGE | LVS_NOSORTHEADER,
		CRect(0, 0, 100, 100), this, IDC_PLAYLIST);

	m_list.SetExtendedStyle(m_list.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
	m_list.InsertColumn(COL_NAME, L"Name", LVCFMT_LEFT);
	m_list.InsertColumn(COL_TIME, L"Time", LVCFMT_RIGHT);

	m_FilterEdit.Create(WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_TABSTOP, CRect(10, 10, 100, 10), this, IDC_FINDINPLAYLIST);
	if (AfxGetAppSettings().bUseDarkTheme) {
		m_FilterEdit.SetBkColor(m_crBND);
		m_FilterEdit.SetTextColor(m_crTH);
	} else {
		m_FilterEdit.SetBkColor(::GetSysColor(COLOR_WINDOW));
		m_FilterEdit.SetTextColor(::GetSysColor(COLOR_WINDOWTEXT));
	}
	m_FilterEdit.SetSel(0, 0);
	SHAutoComplete(m_FilterEdit, SHACF_AUTOAPPEND_FORCE_OFF | SHACF_AUTOSUGGEST_FORCE_OFF);

	ScaleFontInternal();

	if (AfxGetAppSettings().bUseDarkTheme) {
		InitializeCoolSB(m_list.m_hWnd, ThemeRGB);
		if (SysVersion::IsWin8orLater()) {
			CoolSB_SetSize(m_list.m_hWnd, SB_VERT, m_pMainFrame->GetSystemMetricsDPI(SM_CYVSCROLL), m_pMainFrame->GetSystemMetricsDPI(SM_CXVSCROLL));
		}
	}

	m_buttonToolTip.Create(this, TTS_ALWAYSTIP);
	for (const int i : { SEARCH, ADD_FOLDER, CLEAR, MENU, CLOSE, NEW_TAB }) {
		m_buttonToolTip.AddTool(this, L"", CRect(0, 0, 0, 0), i + 1);
	}
	m_buttonToolTip.Activate(TRUE);

	m_bFixedFloat = TRUE;
	TCalcLayout();
	TCalcREdit();

	return TRUE;
}

void CPlayerPlaylistBar::ReloadTranslatableResources()
{
	SetWindowTextW(ResStr(IDS_PLAYLIST_CAPTION));

	if (!m_tabs.empty()) {
		m_tabs[0].name = ResStr(IDS_PLAYLIST_MAIN_NAME);
		TCalcLayout();
		TDrawBar();
	}
}

void CPlayerPlaylistBar::ScaleFontInternal()
{
	NONCLIENTMETRICSW ncm = { sizeof(NONCLIENTMETRICSW) };
	VERIFY(SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, ncm.cbSize, &ncm, 0));

	auto& lf = ncm.lfMessageFont;
	lf.lfHeight = MulDiv(m_pMainFrame->ScaleSystemToMonitorY(lf.lfHeight), AfxGetAppSettings().iPlsFontPercent, 100);
	m_iTFontSize = abs(lf.lfHeight);

	m_font.DeleteObject();
	if (m_font.CreateFontIndirectW(&lf)) {
		m_list.SetFont(&m_font);
		m_FilterEdit.SetFont(&m_font);
	}
	LOGFONTW lfBold = lf;
	lfBold.lfWeight = FW_SEMIBOLD;
	m_titleFont.DeleteObject();
	m_titleFont.CreateFontIndirectW(&lfBold);
	lfBold.lfItalic = TRUE;
	m_playingFont.DeleteObject();
	m_playingFont.CreateFontIndirectW(&lfBold);

	CDC* pDC = m_list.GetDC();
	CFont* old = pDC->SelectObject(GetFont());
	m_nTimeColWidth = pDC->GetTextExtent(L"000:00:00").cx + m_pMainFrame->ScaleX(5);
	pDC->SelectObject(old);
	m_list.ReleaseDC(pDC);

	m_list.SetColumnWidth(COL_TIME, m_nTimeColWidth);

	m_fakeImageList.DeleteImageList();
	m_fakeImageList.Create(1, std::abs(lf.lfHeight) + m_pMainFrame->ScaleY(AfxGetAppSettings().bUseDarkTheme ? 12 : 4), ILC_COLOR4, 10, 10);
	m_list.SetImageList(&m_fakeImageList, LVSIL_SMALL);

	m_nSearchBarHeight = m_pMainFrame->ScaleY(MulDiv(20, AfxGetAppSettings().iPlsFontPercent, 100));
}

void CPlayerPlaylistBar::ScaleFont()
{
	ScaleFontInternal();
	ResizeListColumn();
	TCalcLayout();
	TCalcREdit();
}

bool CPlayerPlaylistBar::IsShuffle() const
{
	return AfxGetAppSettings().bShufflePlaylistItems && curPlayList.GetCountInternal() > 2;
}

void CPlayerPlaylistBar::SelectDefaultPlaylist()
{
	curPlayList.m_nFocused_idx = TGetFocusedElement();
	m_nCurPlayListIndex = 0;

	m_pMainFrame->m_bRememberSelectedTracks = false;
	curPlayList.m_nSelectedAudioTrack = curPlayList.m_nSelectedSubtitleTrack = -1;

	TEnsureVisible(m_nCurPlayListIndex);
	TSelectTab();
}

bool CPlayerPlaylistBar::CheckAudioInCurrent(const CString& fn)
{
	auto pli = GetCur();
	if (pli) {
		return FindFileInList(pli->m_auds, fn);
	}

	return false;
}

void CPlayerPlaylistBar::AddAudioToCurrent(const CString& fn)
{
	auto pli = GetCur();
	if (pli) {
		if (!FindFileInList(pli->m_auds, fn)) {
			pli->m_auds.emplace_back(fn);
		}
	}
}

void CPlayerPlaylistBar::AddSubtitleToCurrent(const CString& fn)
{
	auto pli = GetCur();
	if (pli) {
		if (!FindFileInList(pli->m_subs, fn)) {
			pli->m_subs.emplace_back(fn);
		}
	}
}

BOOL CPlayerPlaylistBar::PreCreateWindow(CREATESTRUCT& cs)
{
	if (!CSizingControlBarG::PreCreateWindow(cs)) {
		return FALSE;
	}

	cs.dwExStyle |= WS_EX_ACCEPTFILES;

	return TRUE;
}

BOOL CPlayerPlaylistBar::PreTranslateMessage(MSG* pMsg)
{
	if (m_buttonToolTip.m_hWnd && pMsg->hwnd == m_hWnd) {
		m_buttonToolTip.RelayEvent(pMsg);
	}

	if (pMsg->message == WM_MOUSEWHEEL) {
		const POINT point = { GET_X_LPARAM(pMsg->lParam), GET_Y_LPARAM(pMsg->lParam) };
		CRect rect;
		GetWindowRect(&rect);
		if (!rect.PtInRect(point)) {
			m_pMainFrame->GetWindowRect(&rect);
			if (rect.PtInRect(point)) {
				m_pMainFrame->SendMessageW(pMsg->message, pMsg->wParam, pMsg->lParam);
				SetFocus();
				return TRUE;
			}
		}
	}

	if ((pMsg->message == WM_LBUTTONDOWN || pMsg->message == WM_LBUTTONDBLCLK) && pMsg->hwnd == m_list.GetSafeHwnd() && IsGrouped()) {
		const int group = GetHeaderGroup(m_list.HitTest(CPoint(GET_X_LPARAM(pMsg->lParam), GET_Y_LPARAM(pMsg->lParam))));
		if (group >= 0) {
			m_list.SetFocus();
			ToggleGroup(group);
			return TRUE;
		}
	}

	if ((pMsg->message == WM_MBUTTONDOWN || pMsg->message == WM_MBUTTONDBLCLK) && pMsg->hwnd == m_hWnd) {
		TIndexHighighted();
		if (m_tab_idx >= 0) {
			m_bTabMiddleDown = true;
			TDeleteTab(m_tab_idx);
			return TRUE;
		}
	}
	if (pMsg->message == WM_MBUTTONUP && m_bTabMiddleDown) {
		m_bTabMiddleDown = false;
		return TRUE;
	}

	if (pMsg->message == WM_MBUTTONDOWN || pMsg->message == WM_MBUTTONUP || pMsg->message == WM_MBUTTONDBLCLK) {
		m_pMainFrame->PostMessageW(pMsg->message, pMsg->wParam, pMsg->lParam);
		return TRUE;
	}

	if (IsWindow(pMsg->hwnd) && IsVisible() && pMsg->message >= WM_KEYFIRST && pMsg->message <= WM_KEYLAST) {
		if (pMsg->hwnd == m_FilterEdit.GetSafeHwnd()) {
			IsDialogMessageW(pMsg);

			auto& playlist = GetCurPlayList();
			auto& curTab = GetCurTab();

			if (playlist.GetCount() > 1
					&& (pMsg->message == WM_CHAR
						|| (pMsg->message == WM_KEYDOWN && (pMsg->wParam == VK_RETURN || pMsg->wParam == VK_F3 || pMsg->wParam == VK_DELETE || pMsg->wParam == VK_BACK)))) {
				CString text; m_FilterEdit.GetWindowTextW(text);
				if (!text.IsEmpty()) {
					::CharLowerBuffW(text.GetBuffer(), text.GetLength());

					POSITION pos = playlist.GetHeadPosition();
					if (curTab.type == PL_EXPLORER) {
						playlist.GetNext(pos);
					}
					POSITION cur_pos = nullptr;
					if (pMsg->wParam == VK_RETURN || pMsg->wParam == VK_F3) {
						auto item = TGetFocusedElement();
						if (item == 0 && curTab.type == PL_EXPLORER) {
							item++;
						}
						cur_pos = FindPos(item);
						pos = FindPos(item + 1);
						if (!pos) {
							pos = playlist.GetHeadPosition();
							if (curTab.type == PL_EXPLORER) {
								playlist.GetNext(pos);
							}
						}
					}
					while (pos != cur_pos) {
						auto& pl = playlist.GetAt(pos);
						auto label = pl.GetLabel();
						::CharLowerBuffW(label.GetBuffer(), label.GetLength());
						if (label.Find(text) >= 0) {
							if (IsGrouped() && FindItem(pos) < 0) {
								ToggleGroup(GetGroupIndex(pl));
							}
							EnsureVisible(pos);
							break;
						}

						playlist.GetNext(pos);
						if (!pos && cur_pos) {
							pos = playlist.GetHeadPosition();
							if (curTab.type == PL_EXPLORER) {
								playlist.GetNext(pos);
							}
						}
					}
				}
			}

			if (pMsg->message == WM_KEYDOWN && pMsg->wParam == VK_ESCAPE) {
				m_FilterEdit.SetSel(0, -1);
				m_FilterEdit.Clear();
				m_FilterEdit.SetSel(0, 0);

				m_list.SetFocus();
			}

			return TRUE;
		}

		if (!m_bEdit) {
			if (pMsg->message == WM_SYSKEYDOWN
					&& (HIWORD(pMsg->lParam) & KF_ALTDOWN)) {
				m_pMainFrame->PostMessageW(pMsg->message, pMsg->wParam, pMsg->lParam);
				return TRUE;
			}

			if (pMsg->message == WM_KEYDOWN) {
				auto& curTab = GetCurTab();

				switch (pMsg->wParam) {
				case VK_RETURN:
					if (GetKeyState(VK_CONTROL) < 0) {
						m_pMainFrame->PostMessageW(pMsg->message, pMsg->wParam, pMsg->lParam);
						return TRUE;
					}
					if (m_list.GetSelectedCount() == 1) {
						if (TNavigate()) {
							break;// return FALSE;
						}
						const int item = m_list.GetNextItem(-1, LVNI_SELECTED);
						if (const int group = GetHeaderGroup(item); group >= 0) {
							ToggleGroup(group);
							return TRUE;
						}
						curPlayList.SetPos(FindPos(item));
						m_pMainFrame->OpenCurPlaylistItem();

						return TRUE;
					}
					break;
				case 'A':
					if (curTab.type == PL_EXPLORER) {
						break;
					}
					if (GetKeyState(VK_CONTROL) < 0) {
						m_list.SetItemState(-1, LVIS_SELECTED, LVIS_SELECTED);
					}
					break;
				case 'I':
					if (curTab.type == PL_EXPLORER) {
						break;
					}
					if (GetKeyState(VK_CONTROL) < 0) {
						for (int nItem = 0; nItem < m_list.GetItemCount(); nItem++) {
							m_list.SetItemState(nItem, ~m_list.GetItemState(nItem, LVIS_SELECTED), LVIS_SELECTED);
						}
					}
					break;
				case 'C':
					if (GetKeyState(VK_CONTROL) < 0) {
						CopyToClipboard();
					}
					break;
				case 'V':
					if (curTab.type == PL_EXPLORER) {
						break;
					}
					if (GetKeyState(VK_CONTROL) < 0) {
						PasteFromClipboard();
					}
					break;
				case VK_BACK:
					if (curTab.type == PL_EXPLORER) {
						auto path = curPlayList.GetHead().m_fi.GetPath();
						if (LastChar(path) == L'<') {
							auto oldPath = path;
							oldPath.TrimRight(L"\\<");

							path.TrimRight(L"\\<");
							RemoveFileSpec(path);
							if (LastChar(path) == L':') {
								path = L".";
							}
							AddSlash(path);

							curPlayList.RemoveAll();
							TParseFolder(path);
							Refresh();

							TSelectFolder(oldPath);
						}
					}
					break;
				case VK_UP:
				case VK_DOWN:
				case VK_HOME:
				case VK_END:
				case VK_PRIOR:
				case VK_NEXT:
					if (GetKeyState(VK_CONTROL) < 0 || m_list.GetItemCount() == 1) {
						m_pMainFrame->PostMessageW(pMsg->message, pMsg->wParam, pMsg->lParam);
						return TRUE;
					}
					break;
				case VK_DELETE:
				case VK_APPS: // "Menu key"
					break;
				case VK_F2:
					if (m_list.GetSelectedCount() == 1) {
						const auto nItem = m_list.GetNextItem(-1, LVNI_SELECTED);
						m_list.EditLabel(nItem);
					}
					break;
				default:
					m_pMainFrame->PostMessageW(pMsg->message, pMsg->wParam, pMsg->lParam);
					return TRUE;
				}
			}
		}

		if (IsDialogMessageW(pMsg)) {
			return TRUE;
		}
	}

	return CSizingControlBarG::PreTranslateMessage(pMsg);
}

COLORREF CPlayerPlaylistBar::ColorThemeRGB(const int iR, const int iG, const int iB) const
{
	return ThemeRGB(iR, iG,iB);
}

int CPlayerPlaylistBar::ScaleX(const int x) const
{
	return m_pMainFrame->ScaleX(x);
}

int CPlayerPlaylistBar::ScaleY(const int y) const
{
	return m_pMainFrame->ScaleY(y);
}

void CPlayerPlaylistBar::LoadState(CFrameWnd *pParent)
{
	CString section = L"ToolBars\\" + m_strSettingName;

	bool visible = false;
	AfxGetProfile().ReadBool(section, L"Visible", visible);
	if (visible) {
		ShowWindow(SW_SHOW);
		m_bVisible = true;
	}

	__super::LoadState(pParent);
}

void CPlayerPlaylistBar::SaveState()
{
	__super::SaveState();

	const CString section = L"ToolBars\\" + m_strSettingName;
	AfxGetProfile().WriteBool(section, L"Visible", IsWindowVisible() || m_bVisible || (AfxGetAppSettings().bHidePlaylistFullScreen && m_bHiddenDueToFullscreen));
}

bool CPlayerPlaylistBar::IsHiddenDueToFullscreen() const
{
	return m_bHiddenDueToFullscreen;
}

void CPlayerPlaylistBar::SetHiddenDueToFullscreen(bool bHiddenDueToFullscreen)
{
	m_bHiddenDueToFullscreen = bHiddenDueToFullscreen;
}

void CPlayerPlaylistBar::AddItem(std::list<CString>& fns, CSubtitleItemList* subs, const bool bInFolder/* = false*/)
{
	CPlaylistItem pli;

	auto it = fns.cbegin();
	pli.m_fi = *it++;
	while (it != fns.cend()) {
		pli.m_auds.emplace_back(*it++);
	}

	if (subs) {
		for (CString sub : *subs) {
			if (!sub.Trim().IsEmpty()) {
				pli.m_subs.emplace_back(sub);
			}
		}
	}

	const CAppSettings& s = AfxGetAppSettings();

	if (!bInFolder && (!m_bManyFiles || ::PathFileExistsW(GetRenameFileExt(pli.m_fi.GetPath(), L".cue")))) {
		pli.AutoLoadFiles(); // otherwise GetCurOMD does this
	}
	if (pli.m_auds.empty() && s.bPlaylistDetermineDuration) {
		// Get the title and duration of a YouTube video.
		// If you have network problems, the player may freeze for 10 seconds.
		Youtube::YoutubeFields y_fields;
		if (Youtube::ParseMetadata(pli.m_fi, y_fields)) {
			pli.m_label = y_fields.title;
			pli.m_duration = y_fields.duration;
		}
	}

	if (pli.m_label.IsEmpty()) {
		if (::PathIsURLW(pli.m_fi)) {
			GetLabelFromURL(pli.m_fi, pli.m_label);
		}
		else {
			pli.m_label = GetFileName(pli.m_fi);
		}

		pli.m_autolabel = true;
	}

	AppendItem(curPlayList, pli, s.bPlaylistDetermineDuration);
}

// cueNames: names of the cue sheets in the folder, lower case without extension
static bool SearchFiles(CString path, std::list<CString>& sl, bool bSingleElement, std::set<CString>& cueNames)
{
	if (path.Find(L"://") >= 0
			|| !::PathIsDirectoryW(path)) {
		return false;
	}

	sl.clear();

	CMediaFormats& mf = AfxGetAppSettings().m_Formats;

	path.Trim();
	AddSlash(path);
	const CString mask = path + L"*.*";

	{
		WIN32_FIND_DATAW fd;
		HANDLE h = FindFirstFileW(mask, &fd);
		if (h != INVALID_HANDLE_VALUE) {
			do {
				if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
					if (bSingleElement
							&& (_wcsicmp(fd.cFileName, L"VIDEO_TS") == 0 || _wcsicmp(fd.cFileName, L"BDMV") == 0)) {
						SearchFiles(path + fd.cFileName, sl, bSingleElement, cueNames);
					}
					continue;
				}

				const CString ext = GetFileExt(fd.cFileName).MakeLower();
				if (ext == L".cue") {
					cueNames.emplace(GetRemoveFileExt(fd.cFileName).MakeLower());
				}
				if (mf.FindExt(ext)) {
					for (auto& mfc : mf) {
						/* playlist files are skipped when playing the contents of an entire directory */
						if (mfc.FindExt(ext) && mfc.GetFileType() != TPlaylist) {
							sl.emplace_back(path + fd.cFileName);
							break;
						}
					}
				}

			} while (FindNextFileW(h, &fd));

			FindClose(h);

			if (sl.size() == 0 && StartsWith(mask, L":\\", 1)) {
				if (CDROM_VideoCD == GetCDROMType(mask[0], sl)) {
					sl.clear();
				}
			}
		}
	}

	sl.sort([](const CString& a, const CString& b) {
		return (StrCmpLogicalW(a, b) < 0);
	});

	return(sl.size() > 1
		   || sl.size() == 1 && sl.front().CompareNoCase(mask)
		   || sl.size() == 0 && mask.FindOneOf(L"?*") >= 0);
}

void CPlayerPlaylistBar::ParsePlayList(CString fn, CSubtitleItemList* subs, bool bCheck/* = true*/, const bool bInFolder/* = false*/)
{
	std::list<CString> sl;
	sl.emplace_back(fn);
	ParsePlayList(sl, subs, bCheck, bInFolder);
}

// Resolve .lnk and .url files.
void CPlayerPlaylistBar::ResolveLinkFiles(std::list<CString> &fns)
{
	for (auto& fn : fns) {
		const CString extension = GetFileExt(fn).MakeLower();

		// Regular shortcut file.
		if (extension == L".lnk") {
			CComPtr<IShellLinkW> pShellLink;
			if (SUCCEEDED(pShellLink.CoCreateInstance(CLSID_ShellLink))) {
				if (CComQIPtr<IPersistFile> pPersistFile = pShellLink.p) {
					WCHAR buffer[MAX_PATH] = {};
					if (SUCCEEDED(pPersistFile->Load(fn, STGM_READ))
							// Possible recontruction of path.
							&& SUCCEEDED(pShellLink->Resolve(nullptr, SLR_ANY_MATCH | SLR_NO_UI))
							// Retrieve path.
							&& SUCCEEDED(pShellLink->GetPath(buffer, std::size(buffer), nullptr, 0))
							// non-empty buffer
							&& wcslen(buffer)) {
						fn = buffer;
					}
				}
			}

		// Internet shortcut file.
		} else if (extension == L".url" || extension == L".website") {
			CComPtr<IUniformResourceLocatorW> pUniformResourceLocator;
			if (SUCCEEDED(pUniformResourceLocator.CoCreateInstance(CLSID_InternetShortcut))) {
				if (CComQIPtr<IPersistFile> pPersistFile = pUniformResourceLocator.p) {
					WCHAR* buffer;
					if (SUCCEEDED(pPersistFile->Load(fn, STGM_READ))
							// Retrieve URL (foreign-allocated).
							&& SUCCEEDED(pUniformResourceLocator->GetURL(&buffer))) {
						if (wcslen(buffer)) {
							fn = buffer;
						}

						// Free foreign-allocated memory.
						IMalloc* pMalloc;
						if (SUCCEEDED(SHGetMalloc(&pMalloc))) {
							pMalloc->Free(buffer);
							pMalloc->Release();
						}
					}
				}
			}
		}
		else {
			ConvertLongPath(fn);
		}
	}
}

void CPlayerPlaylistBar::ParsePlayList(std::list<CString>& fns, CSubtitleItemList* subs, bool bCheck/* = true*/, const bool bInFolder/* = false*/)
{
	if (fns.empty()) {
		return;
	}

	CAppSettings& s = AfxGetAppSettings();

	ResolveLinkFiles(fns);

	if (bCheck && !YT_DLP::CheckVideoURL(fns.front())) {
		std::list<CString> sl;
		std::set<CString> cueNames;
		if (!bInFolder && SearchFiles(fns.front(), sl, m_bSingleElement, cueNames)) {
			bool bDVD_BD = false;
			for (const auto& fn : sl) {
				if (m_pMainFrame->IsBDStartFile(fn) || m_pMainFrame->IsDVDStartFile(fn)) {
					fns.clear();
					fns.emplace_front(fn);
					bDVD_BD = true;
					break;
				}
			}

			if (!bDVD_BD) {
				if (sl.size() > 1) {
					subs = nullptr;
				}
				for (const auto& fn : sl) {
					// a cue sheet has the title of the file
					const bool bCue = !cueNames.empty() && cueNames.count(GetRemoveFileExt(GetFileName(fn)).MakeLower()) > 0;
					ParsePlayList(fn, subs, true, !bCue && (!subs || subs->empty()));
				}
				return;
			}
		}

		const CString fn = fns.front();
		Content::Online::Clear(fn);

		std::list<CString> redir;
		const CString ct = Content::GetType(fn, &redir);
		if (!redir.empty()) {
			Content::Online::Disconnect(fn);
			for (const auto& r : redir) {
				ParsePlayList(r, subs, !::PathIsURLW(r));
			}
			return;
		}

		if (m_pMainFrame->IsBDStartFile(fn) || m_pMainFrame->IsBDPlsFile(fn)) {
			AddItem(fns, subs);
			CString empty, label;
			m_pMainFrame->MakeBDLabel(fn, empty, &label);
			curPlayList.GetTail().m_label = label;
			return;
		} else if (m_pMainFrame->IsDVDStartFile(fn)) {
			AddItem(fns, subs);
			CString empty, label;
			m_pMainFrame->MakeDVDLabel(fn, empty, &label);
			curPlayList.GetTail().m_label = label;
			return;
		} else if (ct == Content::kMPCPlaylistType) {
			if (ParseMPCPlayList(fn)) {
				return;
			}
		} else if (ct == Content::kM3UPlaylistType || ct == Content::kM3ULivePlaylistType) {
			if (ParseM3UPlayList(fn)) {
				return;
			}
		} else if (ct == Content::kCUEPlaylistType) {
			if (ParseCUEPlayList(fn)) {
				return;
			}
		} else if (ct == Content::kASXPlaylistType) {
			if (ParseASXPlayList(fn)) {
				return;
			}
		} else if (ct == Content::kDPLPlaylistType) {
			if (ParseDplPlayList(fn)) {
				return;
			}
		}
	}

	AddItem(fns, subs, bInFolder);
}

static CString CombinePath(CStringW base, const CStringW& relative)
{
	if (StartsWith(relative, L":\\", 1) || StartsWith(relative, L"\\") || StartsWith(relative, L"file://")) {
		return relative;
	}

	CUrlParser urlParser(relative.GetString());
	if (urlParser.IsValid()) {
		return relative;
	}

	if (urlParser.Parse(base)) {
		return CUrlParser::CombineUrl(base, relative);
	}

	CombineFilePath(base, relative);
	return base;
}

bool CPlayerPlaylistBar::ParseMPCPlayList(const CString& fn)
{
	Content::Online::Disconnect(fn);

	CString str;
	std::map<int, CPlaylistItem> pli;
	std::vector<int> idx;
	int selected_idx = -1;

	auto& PlayList = GetCurPlayList();
	auto& curTab = GetCurTab();

	CWebTextFile f(CP_UTF8, CP_ACP);
	if (!f.Open(fn) || f.GetLength() > 10 * MEGABYTE || !f.ReadString(str) || str != L"MPCPLAYLIST") {
		if (curTab.type == PL_EXPLORER) {
			TParseFolder(L".\\");
		}
		return false;
	}

	CStringW base = GetFolderPath(fn);

	PlayList.m_nSelectedAudioTrack = PlayList.m_nSelectedSubtitleTrack = -1;

	while (f.ReadString(str)) {
		std::list<CString> sl;
		Explode(str, sl, L',', 3);
		if (sl.size() == 2) {
			auto it = sl.cbegin();
			const auto& key = (*it++);
			int value = -1;
			StrToInt32((*it), value);

			if (key == L"audio") {
				PlayList.m_nSelectedAudioTrack = value;
			} else if (key == L"subtitles") {
				PlayList.m_nSelectedSubtitleTrack = value;
			}

			continue;
		} else if (sl.size() != 3) {
			continue;
		}

		auto it = sl.cbegin();
		if (int i = _wtoi(*it++)) {
			const auto& key = (*it++);
			auto value = (*it);

			if (key == L"type") {
				pli[i].m_type = (CPlaylistItem::type_t)_wtol(value);
				idx.emplace_back(i);
			} else if (key == L"label") {
				pli[i].m_label = value;
			} else if (key == L"time") {
				pli[i].m_duration = StringToReftime2(value);
			} else if (key == L"position") {
				pli[i].m_position = StringToReftime2(value);
			} else if (key == L"selected") {
				if (value == L"1") {
					selected_idx = i - 1;
				}
			} else if (key == L"filename") {
				value = (curTab.type == PL_BASIC) ? MakePath(CombinePath(base, value)) : value;
				if (!pli[i].m_fi.Valid()) {
					pli[i].m_fi = value;
				} else {
					pli[i].m_auds.emplace_back(value);
				}
			} else if (key == L"subtitle") {
				value = CombinePath(base, value);
				pli[i].m_subs.emplace_back(value);
			/*
			} else if (key == L"video") {
				while (pli[i].m_fns.size() < 2) {
					pli[i].m_fns.emplace_back(L"");
				}
				pli[i].m_fns = value;
			} else if (key == L"audio") {
				while (pli[i].m_fns.size() < 2) {
					pli[i].m_fns.emplace_back(L"");
				}
				pli[i].m_fns.back() = value;
			*/
			} else if (key == L"vinput") {
				pli[i].m_vinput = _wtol(value);
			} else if (key == L"vchannel") {
				pli[i].m_vchannel = _wtol(value);
			} else if (key == L"ainput") {
				pli[i].m_ainput = _wtol(value);
			} else if (key == L"country") {
				pli[i].m_country = _wtol(value);
			}
		}
	}

	const BOOL bIsEmpty = PlayList.IsEmpty();

	std::sort(idx.begin(), idx.end());

	const bool bParseDuration = AfxGetAppSettings().bPlaylistDetermineDuration && curTab.type == PL_BASIC;
	for (size_t i = 0; i < idx.size(); i++) {
		AppendItem(PlayList, pli[idx[i]], bParseDuration);
	}

	if (curTab.type == PL_EXPLORER) {
		CString selected_path;
		if (bIsEmpty && selected_idx >= 0 && selected_idx < PlayList.GetCount()) {
			POSITION pos = PlayList.FindIndex(selected_idx);
			if (pos) {
				selected_path = PlayList.GetAt(pos).m_fi.GetPath();
			}
		}
		selected_idx = 0;

		if (PlayList.IsEmpty()) {
			TParseFolder(L".\\");
		}
		else {
			auto path = PlayList.GetHead().m_fi.GetPath();
			if (LastChar(path) == L'<') {
				path.TrimRight(L'<');
				PlayList.RemoveAll();
				if (::PathFileExistsW(path)) {
					TParseFolder(path);
				}
				else {
					TParseFolder(L".\\");
				}
			}
			else {
				PlayList.RemoveAll();
				TParseFolder(L".\\");
			}
		}

		if (!selected_path.IsEmpty()) {
			int idx = 0;
			POSITION pos = PlayList.GetHeadPosition();
			while (pos) {
				CPlaylistItem& pli = PlayList.GetAt(pos);
				if (pli.FindFile(selected_path)) {
					selected_idx = idx;
					break;
				}
				PlayList.GetNext(pos);
				idx++;
			}
		}
	}

	if (bIsEmpty && selected_idx >= 0 && selected_idx < PlayList.GetCount()) {
		PlayList.m_nSelected_idx = selected_idx - 1;
		PlayList.m_nFocused_idx = PlayList.m_nSelected_idx + 1;
	}

	return pli.size() > 0;
}

bool CPlayerPlaylistBar::SaveMPCPlayList(const CString& fn, const UINT e, const bool bRemovePath, const bool bSavePositions/* = false*/)
{
	CTextFile f;
	if (!f.Save(fn, e)) {
		return false;
	}

	f.WriteString(L"MPCPLAYLIST\n");

	CString fmt;
	fmt.Format(L"audio,%d\n", curPlayList.m_nSelectedAudioTrack);
	f.WriteString(fmt);
	fmt.Format(L"subtitles,%d\n", curPlayList.m_nSelectedSubtitleTrack);
	f.WriteString(fmt);

	POSITION cur_pos = curPlayList.GetPos();

	// the groups are made again after the next start
	int i = 0;
	for (const auto& pos : curPlayList.GetOriginalOrder()) {
		i++;
		bool selected = (cur_pos == pos) && (curPlayList.GetCount() > 1);
		CPlaylistItem& pli = curPlayList.GetAt(pos);

		CString idx;
		idx.Format(L"%d", i);

		CString str;
		str.Format(L"%d,type,%d", i, pli.m_type);
		f.WriteString(str + L"\n");

		if (pli.m_label.GetLength() && !pli.m_autolabel) {
			f.WriteString(idx + L",label," + pli.m_label + L"\n");
		}

		if (pli.m_duration > 0) {
			f.WriteString(idx + L",time," + pli.GetLabel(1) + L"\n");
		}

		if (bSavePositions && pli.m_position > 0) {
			f.WriteString(idx + L",position," + ReftimeToString2(pli.m_position) + L"\n");
		}

		if (selected) {
			f.WriteString(idx + L",selected,1\n");
		}

		if (pli.m_type == CPlaylistItem::file) {
			CString fn = pli.m_fi.GetPath();
			if (bRemovePath) {
				fn = GetFileName(fn);
			}
			f.WriteString(idx + L",filename," + fn + L"\n");

			for (const auto& ai : pli.m_auds) {
				fn = ai.GetPath();
				if (bRemovePath) {
					fn = GetFileName(fn);
				}
				f.WriteString(idx + L",filename," + fn + L"\n");
			}

			for (const auto& si : pli.m_subs) {
				fn = si.GetPath();
				if (bRemovePath) {
					fn = GetFileName(fn);
				}
				f.WriteString(idx + L",subtitle," + fn + L"\n");
			}
		} else if (pli.m_type == CPlaylistItem::device && pli.m_fi.Valid()) {
			f.WriteString(idx + L",video," + pli.m_fi.GetPath() + L"\n");
			if (pli.m_auds.size()) {
				f.WriteString(idx + L",audio," + pli.m_auds.front().GetPath() + L"\n");
			}
			str.Format(L"%d,vinput,%d", i, pli.m_vinput);
			f.WriteString(str + L"\n");
			str.Format(L"%d,vchannel,%d", i, pli.m_vchannel);
			f.WriteString(str + L"\n");
			str.Format(L"%d,ainput,%d", i, pli.m_ainput);
			f.WriteString(str + L"\n");
			str.Format(L"%d,country,%d", i, pli.m_country);
			f.WriteString(str + L"\n");
		}
	}

	return true;
}

bool CPlayerPlaylistBar::ParseM3UPlayList(CString fn)
{
	Content::Online::Disconnect(fn);

	CWebTextFile f(CP_UTF8, CP_ACP, false, 3 * MEGABYTE);
	if (!f.Open(fn)) {
		return false;
	}

	CStringW base;
	if (f.GetRedirectURL().GetLength()) {
		base = f.GetRedirectURL();
	}
	else {
		base = fn;
	}

	if (fn.Find(L"://") > 0) {
		base.Truncate(base.ReverseFind('/'));
	} else {
		RemoveFileSpec(base);
	}

	std::map<CString, CAudioItemList> audio_fns;
	CString audioId;

	std::vector<CPlaylistItem> playlist;

	CStringW title;
	CStringW album;
	REFERENCE_TIME duration = 0;

	INT_PTR c = curPlayList.GetCount();
	CStringW str;
	while (f.ReadString(str)) {
		FastTrim(str);

		if (str.IsEmpty() || (StartsWith(str, L"#EXTM3U"))) {
			continue;
		}

		if (str.GetAt(0) == L'#') {
			auto DeleteLeft = [](const auto pos, auto& str) {
				str = str.Mid(pos, str.GetLength() - pos);
				str.TrimLeft();
			};

			if (StartsWith(str, L"#EXTINF:")) {
				DeleteLeft(8, str);

				int pos = str.Find(L',');
				if (pos > 0) {
					const auto tmp = str.Left(pos);
					int dur = 0;
					if (swscanf_s(tmp, L"%dx", &dur) == 1) {
						pos++;
						str = str.Mid(pos, str.GetLength() - pos);

						if (dur > 0) {
							duration = UNITS * dur;
						}
					}
				}
				title = str.TrimLeft();
			}
			else if (StartsWith(str, L"#EXTALB:")) {
				DeleteLeft(8, str);
				album = str;
			}
			else if (StartsWith(str, L"#EXT-X-STREAM-INF:")) {
				DeleteLeft(18, str);
				title = str;

				audioId = RegExpParse(str.GetString(), LR"(AUDIO=\"(\S*?)\")");
			}
			else if (StartsWith(str, L"#EXT-X-MEDIA:") && str.Find(L"TYPE=AUDIO") >= 13) {
				const auto id = RegExpParse(str.GetString(), LR"(GROUP-ID=\"(\S*?)\")");
				if (!id.IsEmpty()) {
					const auto url = RegExpParse(str.GetString(), LR"(URI=\"(.*?)\")");
					if (!url.IsEmpty()) {
						auto& audio_items = audio_fns[id];
						audio_items.emplace_back(MakePath(CombinePath(base, url)));
					}
				}
			}
			else if (StartsWith(str, L"#EXT-X-MEDIA-SEQUENCE:")) {
				return false;
			}
		} else {
			const auto path = MakePath(CombinePath(base, str));
			if (!fn.CompareNoCase(path)) {
				continue;
			}

			if (!::PathIsURLW(path)) {
				const auto ext = GetFileExt(path).MakeLower();
				if (ext == L".m3u" || ext == L".m3u8") {
					if (ParseM3UPlayList(path)) {
						continue;
					}
				} else if (ext == L".mpcpl") {
					if (ParseMPCPlayList(path)) {
						continue;
					}
				} else {
					std::list<CString> redir;
					const auto ct = Content::GetType(path, &redir);
					if (!redir.empty()) {
						for (const auto& r : redir) {
							ParsePlayList(r, nullptr);
						}
						continue;
					}
				}
			}

			CPlaylistItem pli;

			pli.m_fi = path;
			if (!audioId.IsEmpty()) {
				const auto it = audio_fns.find(audioId);
				if (it != audio_fns.cend()) {
					const auto& audio_items = it->second;
					pli.m_auds.insert(pli.m_auds.end(), audio_items.begin(), audio_items.end());
				}
				audioId.Empty();
			}

			if (title.GetLength()) {
				if (album.GetLength()) {
					pli.m_label = album + L" - " + title;
				} else {
					pli.m_label = title;
				}
			} else if (album.GetLength()) {
				pli.m_label = album;
			}

			pli.m_duration = duration;

			playlist.emplace_back(pli);

			title.Empty();
			album.Empty();
			duration = 0;
		}
	}

	bool bNeedParse = false;
	if (playlist.size() == 1) {
		const auto& pli = playlist.front();
		const auto& fn = pli.m_fi;
		const auto ext = GetFileExt(fn).MakeLower();

		if (ext == L".m3u" || ext == L".m3u8") {
			Content::Online::Clear(fn);
			std::list<CString> redir;
			const auto ct = Content::GetType(fn, &redir);
			if (ct == Content::kM3UPlaylistType || ct == Content::kM3ULivePlaylistType) {
				bNeedParse = ParseM3UPlayList(fn);
			}
		}
	}

	if (!bNeedParse) {
		for (auto& pli : playlist) {
			const auto& fn = pli.m_fi;
			if (::PathIsURLW(fn) && m_pMainFrame->OpenYoutubePlaylist(fn, TRUE)) {
				continue;
			}
			AppendItem(curPlayList, pli, AfxGetAppSettings().bPlaylistDetermineDuration);
		}
	}

	return (curPlayList.GetCount() > c);
}

bool CPlayerPlaylistBar::ParseCUEPlayList(CString fn)
{
	CString Title, Performer;
	std::list<CUETrack> CUETrackList;
	if (!ParseCUESheetFile(fn, CUETrackList, Title, Performer)) {
		return false;
	}

	std::list<CString> fileNames;
	for (const auto& cueTrack : CUETrackList) {
		if (std::find(fileNames.cbegin(), fileNames.cend(), cueTrack.m_fn) == fileNames.cend()) {
			fileNames.emplace_back(cueTrack.m_fn);
		}
	}

	CStringW base = GetFolderPath(fn);
	AddSlash(base);

	INT_PTR c = curPlayList.GetCount();

	for (const auto& fName : fileNames){
		CString fullPath = MakePath(base + fName);
		BOOL bExists = TRUE;
		if (!::PathFileExistsW(fullPath)) {
			CString ext = GetFileExt(fullPath);
			bExists = FALSE;

			CString filter;
			std::vector<CString> mask;
			AfxGetAppSettings().m_Formats.GetAudioFilter(filter, mask);
			std::list<CString> sl;
			Explode(mask[0], sl, L';');

			for (CString _mask : sl) {
				_mask.Delete(0, 1);

				CString newPath = fullPath;
				newPath.Replace(ext, _mask);

				if (::PathFileExistsW(newPath)) {
					fullPath = newPath;
					bExists = TRUE;
					break;
				}
			}
		}

		if (bExists) {
			CPlaylistItem pli;
			MakeCUETitle(pli.m_label, Title, Performer);

			CFileItem fi = fullPath;
			BOOL bFirst = TRUE;
			for (const auto& cueTrack : CUETrackList) {
				if (cueTrack.m_fn == fName) {
					CString cueTrackTitle;
					MakeCUETitle(cueTrackTitle, cueTrack.m_Title, cueTrack.m_Performer, cueTrack.m_trackNum);
					fi.AddChapter(cueTrackTitle, cueTrack.m_rt);

					if (bFirst && fileNames.size() > 1) {
						MakeCUETitle(pli.m_label, cueTrack.m_Title, cueTrack.m_Performer);
					}
					bFirst = FALSE;
				}
			}

			fi.SetTitle(pli.m_label);

			ChaptersList chaplist;
			fi.GetChapters(chaplist);
			BOOL bTrustedChap = FALSE;
			for (size_t i = 0; i < chaplist.size(); i++) {
				if (chaplist[i].rt > 0) {
					bTrustedChap = TRUE;
					break;
				}
			}
			if (!bTrustedChap) {
				fi.ClearChapter();
			}

			pli.m_fi = fi;

			AppendItem(curPlayList, pli, AfxGetAppSettings().bPlaylistDetermineDuration);
		}
	}

	return (curPlayList.GetCount() > c);
}

bool CPlayerPlaylistBar::ParseASXPlayList(CString fn)
{
	Content::Online::Disconnect(fn);

	CWebTextFile f(CP_UTF8, CP_ACP, false, 3 * MEGABYTE);
	if (!f.Open(fn)) {
		return false;
	}

	CStringW base;
	if (f.GetRedirectURL().GetLength()) {
		base = f.GetRedirectURL();
	} else {
		base = fn;
	}

	if (fn.Find(L"://") > 0) {
		base.Truncate(base.ReverseFind('/'));
	} else {
		RemoveFileSpec(base);
	}

	INT_PTR c = curPlayList.GetCount();

	CStringW str;
	CStringW allContents;
	while (f.ReadString(str)) {
		FastTrim(str);
		if (str.IsEmpty() || (allContents.IsEmpty() && !StartsWith(str, L"<ASX"))) {
			continue;
		}

		allContents.Append(str);
	}

	if (!allContents.IsEmpty()) {
		auto bPlaylistDetermineDuration = AfxGetAppSettings().bPlaylistDetermineDuration;

		const std::wregex entryRegex(L"<Entry>(.+?)</Entry>", std::regex_constants::icase);
		const std::wregex titleRegex(L"<title>(.+?)</title>", std::regex_constants::icase);
		const std::wregex refRegex(L"<REF HREF[ \\t]*=[ \\t]*\"([^\"\\n]+)\"", std::regex_constants::icase);

		auto getMatch = [](const wchar_t* str, const std::wregex& regex) -> CStringW {
			std::wcmatch match;
			if (std::regex_search(str, match, regex) && match.size() == 2) {
				CStringW entry(match[1].first, match[1].length());
				return entry;
			}

			return {};
		};

		std::wcmatch match;
		auto start = allContents.GetString();
		while (std::regex_search(start, match, entryRegex) && match.size() == 2) {
			start = match[0].second;

			CStringW entry(match[1].first, match[1].length());
			if (!entry.IsEmpty()) {
				auto path = getMatch(entry.GetString(), refRegex);
				if (!path.IsEmpty()) {
					path = MakePath(CombinePath(base, path));
					if (!fn.CompareNoCase(path)) {
						continue;
					}

					auto title = getMatch(entry.GetString(), titleRegex);

					CPlaylistItem pli;
					pli.m_fi = path;
					pli.m_label = title;
					AppendItem(curPlayList, pli, bPlaylistDetermineDuration);
				}
			}
		}
	}

	return (curPlayList.GetCount() > c);
}

bool CPlayerPlaylistBar::ParseDplPlayList(CString fn)
{
	CTextFile f(CP_UTF8, CP_ACP, false);
	if (!f.Open(fn)) {
		return false;
	}

	CStringW str;
	if (!f.ReadString(str) || str != "DAUMPLAYLIST") {
		return false;
	}

	CStringW base = GetFolderPath(fn);
	INT_PTR c = curPlayList.GetCount();

	auto submatch_compare = [](const std::wcsub_match submatch, const wchar_t* str)
		{
			const size_t len = std::char_traits<wchar_t>::length(str);
			if (len == (size_t)submatch.length() && wcsncmp(submatch.first, str, len) == 0) {
				return true;
			}
			return false;
		};

	const std::wregex entrylineRegex(L"(\\d+)\\*([a-z]+)\\*(.+)");
	UINT cur_idx = 0;
	CStringW path;
	CStringW title;

	while (f.ReadString(str)) {
		FastTrim(str);
		if (str.IsEmpty()) {
			continue;
		}

		std::wcmatch match;
		if (std::regex_match(str.GetString(), match, entrylineRegex) && match.size() == 4) {
			UINT idx;
			if (StrToUInt32(match[1].first, idx)) {
				if (idx != cur_idx) {
					if (path.GetLength()) {
						CPlaylistItem pli;
						pli.m_fi = path;
						pli.m_label = title;
						curPlayList.Append(pli);
					}
					path.Empty();
					title.Empty();
					cur_idx = idx;
				}
				if (submatch_compare(match[2], L"file")) {
					path.SetString(match[3].first, match[3].length());
				}
				else if (submatch_compare(match[2], L"title")) {
					title.SetString(match[3].first, match[3].length());
				}
			}
		}
	}
	if (path.GetLength()) {
		CPlaylistItem pli;
		pli.m_fi = path;
		pli.m_label = title;
		curPlayList.Append(pli);
	}

	return (curPlayList.GetCount() > c);
}

void CPlayerPlaylistBar::Refresh()
{
	SetupList();
	ResizeListColumn();
}

bool CPlayerPlaylistBar::Empty()
{
	if (GetCurTab().type == PL_EXPLORER) {
		return false;
	}

	bool bWasPlaying = curPlayList.RemoveAll();
	m_list.DeleteAllItems();
	m_groups.clear();
	m_collapsedGroups.clear();
	SavePlaylist();

	return bWasPlaying;
}

void CPlayerPlaylistBar::RemoveMissingFiles()
{
	if (GetCurTab().type == PL_BASIC) {
		auto& PlayList = GetCurPlayList();

		int n = 0;

		POSITION pos = PlayList.GetHeadPosition();
		while (pos) {
			POSITION cur = pos;
			CPlaylistItem& pli = PlayList.GetNext(pos);
			if (pli.m_type == CPlaylistItem::file) {
				LPCWSTR path = pli.m_fi;
				if (!::PathIsURLW(path) && !::PathFileExistsW(path)) {
					PlayList.RemoveAt(cur);
					n++;
				}
			}
		}

		if (n) {
			SetupList();
			SavePlaylist();
		}
	}
}

void CPlayerPlaylistBar::Remove(const std::vector<int>& selected, const bool bDelete)
{
	std::vector<int> items; // without the headers of the groups
	std::copy_if(selected.cbegin(), selected.cend(), std::back_inserter(items), [this](const int item) { return FindPos(item) != nullptr; });

	if (!items.empty()) {
		std::list<CString> fns;
		if (bDelete) {
			for (const auto& item : items) {
				if (POSITION pos = FindPos(item)) {
					CollectFiles(curPlayList.GetAt(pos), fns);
				}
			}
			fns.sort();
			fns.unique();

			const INT_PTR count = curPlayList.GetCount();
			if (!fns.empty() && !ConfirmRecycle(this, fns)) {
				SetFocus();
				return;
			}
			if (count != curPlayList.GetCount()) {
				// the playlist was changed while the question was shown
				return;
			}
		}

		m_list.SetRedraw(FALSE);

		bool bWasPlaying = false;

		for (int i = (int)items.size() - 1; i >= 0; --i) {
			POSITION pos = FindPos(items[i]);

			if (curPlayList.RemoveAt(pos)) {
				if (m_pMainFrame->m_eMediaLoadState == MLS_LOADED) {
					bWasPlaying = true;
				}
				CloseMedia();
			}
			m_list.DeleteItem(items[i]);
		}

		const int top = m_list.GetTopIndex();
		int next = std::max(std::min(items.front(), m_list.GetItemCount() - 1), 0);
		if (IsGrouped()) {
			// the next file, after the last one the previous
			while (next < m_list.GetItemCount() - 1 && !FindPos(next)) {
				next++;
			}
			while (next > 0 && !FindPos(next)) {
				next--;
			}
			POSITION pos = FindPos(next);
			SetupList(); // a group can be empty now
			next = pos ? std::max(FindItem(pos), 0) : 0;
		}
		m_list.SetItemState(-1, 0, LVIS_SELECTED);
		m_list.SetItemState(next, LVIS_SELECTED, LVIS_SELECTED);

		ResizeListColumn();
		SavePlaylist();
		UpdateList();

		m_list.SetRedraw();
		if (IsGrouped()) {
			// the same place of the list
			m_list.EnsureVisible(m_list.GetItemCount() - 1, FALSE);
			m_list.EnsureVisible(std::min(top, next), FALSE);
			m_list.EnsureVisible(next, FALSE);
		}

		if (bDelete && !fns.empty()) {
			for (const auto& fn : fns) {
				FileOperationDelete(fn, GetSafeHwnd());
			}

			if (bWasPlaying) {
				ShowFollowing(FindPos(next));
				m_pMainFrame->OpenCurPlaylistItem();
			}
		}

		SetFocus();
	}
}

void CPlayerPlaylistBar::CollectFiles(CPlaylistItem item, std::list<CString>& fns)
{
	if (item.m_type != CPlaylistItem::file || item.m_bDirectory || !item.m_fi.Valid()) {
		return;
	}
	item.AutoLoadFiles(); // not known yet if the item was not played

	const CStringW ext = item.m_fi.GetExt().MakeLower();
	if (ext == L".ifo" || ext == L".bdmv" || ext == L".mpls") {
		return;
	}

	if (::PathFileExistsW(item.m_fi)) {
		fns.emplace_back(item.m_fi);
	}
	for (const auto& aud : item.m_auds) {
		if (::PathFileExistsW(aud)) {
			fns.emplace_back(aud);
		}
	}
	for (const auto& sub : item.m_subs) {
		if (::PathFileExistsW(sub)) {
			fns.emplace_back(sub);
		}
	}
}

bool CPlayerPlaylistBar::ConfirmRecycle(CWnd* pWnd, const std::list<CString>& fns)
{
	CString text = ResStr(IDS_PLAYLIST_DELETE_QUESTION);
	text.Append(L"\n");

	size_t n = 0;
	for (const auto& fn : fns) {
		if (n++ == 10) {
			text.AppendFormat(L"\n... (+%Iu)", fns.size() - 10);
			break;
		}
		text.Append(L"\n" + GetFileName(fn));
	}

	return pWnd->MessageBoxW(text, nullptr, MB_ICONQUESTION | MB_YESNO) == IDYES;
}

POSITION CPlayerPlaylistBar::FindItemById(const UINT id, size_t& index)
{
	for (size_t i = 0; i < m_pls.size(); i++) {
		POSITION pos = m_pls[i]->GetHeadPosition();
		while (pos) {
			POSITION cur = pos;
			if (m_pls[i]->GetNext(pos).m_id == id) {
				index = i;
				return cur;
			}
		}
	}

	return nullptr;
}

std::list<CString> CPlayerPlaylistBar::GetItemFiles(const UINT id)
{
	std::list<CString> fns;
	size_t index = 0;
	if (POSITION pos = FindItemById(id, index)) {
		CollectFiles(m_pls[index]->GetAt(pos), fns);
	}

	return fns;
}

void CPlayerPlaylistBar::SetItemPosition(const UINT id, const REFERENCE_TIME rt)
{
	size_t index = 0;
	if (POSITION pos = FindItemById(id, index)) {
		m_pls[index]->GetAt(pos).m_position = rt;
		if (index == m_nCurPlayListIndex) {
			m_list.Invalidate();
		}
		SavePlaylist(index);
	}
}

bool CPlayerPlaylistBar::RemoveItem(const UINT id)
{
	size_t index = 0;
	POSITION pos = FindItemById(id, index);
	if (!pos) {
		return false;
	}

	auto& playlist = *m_pls[index];

	auto IsPlayable = [&](POSITION p) {
		const auto& item = playlist.GetAt(p);
		return !item.m_bDirectory && !item.MustBeSkipped();
	};

	// continue with the next item, after the last one with the previous
	POSITION next = pos;
	do {
		playlist.GetNext(next);
	} while (next && !IsPlayable(next));
	if (!next) {
		next = pos;
		do {
			playlist.GetPrev(next);
		} while (next && !IsPlayable(next));
	}

	const bool bWasCurrent = playlist.RemoveAt(pos);
	if (bWasCurrent) {
		playlist.SetPos(next);
	}
	if (m_tabs[index].type == PL_EXPLORER) {
		playlist.CalcCountFiles();
	}

	const bool bShown = (index == m_nCurPlayListIndex);
	if (bShown) {
		m_list.SetRedraw(FALSE);
		SetupList();
		m_list.SetRedraw(); // the list does not scroll without it
		ShowFollowing(playlist.GetPos());
	}
	SavePlaylist(index);

	return bWasCurrent && bShown && next;
}

static bool IsInFolder(const CString& path, const CString& folder)
{
	return !folder.IsEmpty() && _wcsnicmp(path, folder, folder.GetLength()) == 0;
}

static CString GetParentFolder(const CString& folder)
{
	return GetAddSlash(GetFolderPath(GetRemoveSlash(folder)));
}

CString CPlayerPlaylistBar::GetFolder()
{
	auto IsLocalFile = [](const CString& path) {
		return !path.IsEmpty() && path.Find(L"://") < 0;
	};

	// the folder that includes all files
	CString common;
	bool bFiles = false;
	POSITION pos = curPlayList.GetHeadPosition();
	while (pos) {
		const CPlaylistItem& pli = curPlayList.GetNext(pos);
		const CString path = pli.m_fi.GetPath();
		if (pli.m_bDirectory || pli.m_type != CPlaylistItem::file || !IsLocalFile(path)) {
			continue;
		}
		const CString folder = GetAddSlash(GetFolderPath(path));
		if (!bFiles) {
			bFiles = true;
			common = folder;
		}
		while (!common.IsEmpty() && !IsInFolder(folder, common)) {
			const CString parent = GetParentFolder(common);
			common = parent.GetLength() < common.GetLength() ? parent : CString();
		}
	}

	const CString lastFolder = GetAddSlash(AfxGetAppSettings().strLastOpenDir);
	if (!bFiles) {
		return GetCurTab().folder.IsEmpty() ? lastFolder : GetCurTab().folder;
	}

	// the folder that was opened may have subfolders
	if (GetCurTab().bFolderKnown) {
		if (IsInFolder(common, GetCurTab().folder)) {
			return GetCurTab().folder;
		}
	} else if (IsInFolder(common, lastFolder) && !::PathIsRootW(lastFolder)) {
		return lastFolder;
	}

	if (common.IsEmpty() || ::PathIsRootW(common)) {
		// files from different places
		const CString path = GetCurFileName();
		if (IsLocalFile(path)) {
			common = GetAddSlash(GetFolderPath(path));
		}
	}

	// the folder of a disc
	for (LPCWSTR name : { L"PLAYLIST", L"BDMV", L"VIDEO_TS" }) {
		if (GetFileName(GetRemoveSlash(common)).CompareNoCase(name) == 0) {
			common = GetParentFolder(common);
		}
	}

	return common;
}

void CPlayerPlaylistBar::Open(const CString& fn)
{
	std::list<CString> fns;
	fns.emplace_front(fn);

	m_bSingleElement = true;
	Open(fns, false);
	m_bSingleElement = false;
}

void CPlayerPlaylistBar::Open(std::list<CString>& fns, const bool bMulti, CSubtitleItemList* subs/* = nullptr*/, bool bCheck/* = true*/)
{
	SelectDefaultPlaylist();

	Empty();

	SetFolder(fns);
	ResolveLinkFiles(fns);
	Append(fns, bMulti, subs, bCheck);
}

void CPlayerPlaylistBar::SetFolder(const std::list<CString>& fns)
{
	auto& tab = GetCurTab();
	tab.bFolderKnown = true;
	tab.folder.Empty();
	// the first entry is a folder if a whole folder is opened, the others are its subfolders
	if (!fns.empty() && ::PathIsDirectoryW(fns.front())) {
		const CString folder = GetAddSlash(fns.front());
		if (std::all_of(fns.cbegin(), fns.cend(), [&](const CString& fn) { return IsInFolder(GetAddSlash(fn), folder); })) {
			tab.folder = folder;
		}
	}
}

void CPlayerPlaylistBar::OpenInNewTab(std::list<CString>& fns, const bool bMulti, CSubtitleItemList* subs/* = nullptr*/)
{
	if (fns.empty() || m_pls[0]->IsEmpty()) {
		Open(fns, bMulti, subs);
		return;
	}

	m_pMainFrame->m_bRememberSelectedTracks = false;

	const CString first = fns.front();
	const bool bFolder  = ::PathIsDirectoryW(first);

	// the file is already in a playlist
	if (!bFolder && (bMulti || fns.size() == 1) && (!subs || subs->empty())) {
		for (size_t n = 0; n < m_tabs.size(); n++) {
			const size_t i = (m_nCurPlayListIndex + n) % m_tabs.size(); // the shown one is the first
			if (m_tabs[i].type != PL_BASIC) {
				continue;
			}
			std::set<CString> files;
			for (POSITION pos = m_pls[i]->GetHeadPosition(); pos;) {
				files.emplace(CString(m_pls[i]->GetNext(pos).m_fi.GetPath()).MakeLower());
			}
			// all of them, the others would be missing
			if (!std::all_of(fns.cbegin(), fns.cend(), [&](CString fn) { return files.count(fn.MakeLower()) > 0; })) {
				continue;
			}
			for (POSITION pos = m_pls[i]->GetHeadPosition(); pos; m_pls[i]->GetNext(pos)) {
				if (m_pls[i]->GetAt(pos).FindFile(first)) {
					TSwitchTab(i);
					curPlayList.m_nSelectedAudioTrack = curPlayList.m_nSelectedSubtitleTrack = -1;
					curPlayList.SetPos(pos);
					if (IsGrouped()) {
						m_collapsedGroups.erase(GetGroupIndex(curPlayList.GetAt(pos)));
						SetupList();
					}
					ShowFollowing(pos);
					return;
				}
			}
		}
	}

	CString name = GetFileName(GetRemoveSlash(first));
	if (!bFolder && !::PathIsURLW(first)) {
		name = GetRemoveFileExt(name);
	}
	TSwitchTab(TAddTab(name));
	m_collapsedGroups.clear();
	SetFolder(fns);

	ResolveLinkFiles(fns);
	Append(fns, bMulti, subs);
}

void CPlayerPlaylistBar::Append(const CString& fn)
{
	std::list<CString> fns;
	fns.emplace_front(fn);
	Append(fns, false);
}

static void CorrectPaths(std::list<CString>& fns)
{
	for (auto& fn : fns) {
		if (std::regex_match(fn.GetString(), std::wregex(LR"(magnet:\?xt=urn:btih:[0-9a-fA-F]+(?:&\S+|$))"))) {
			fn.Format(AfxGetAppSettings().strTorrServerAddress, fn.GetString());
		} else if (fn.Right(8) == L".torrent" && ::PathFileExistsW(fn)) {
			CTorrentInfo torrentInfo;
			if (torrentInfo.Read(fn)) {
				const auto magnet = torrentInfo.Magnet();
				if (!magnet.empty()) {
					fn.Format(AfxGetAppSettings().strTorrServerAddress, magnet.c_str());
				}
			}
		}
	}
}

void CPlayerPlaylistBar::Append(std::list<CString>& fns, const bool bMulti, CSubtitleItemList* subs/* = nullptr*/, bool bCheck/* = true*/)
{
	const INT_PTR idx = curPlayList.GetCount();
	const bool bFolder = !fns.empty() && ::PathIsDirectoryW(fns.front());

	CorrectPaths(fns);

	if (GetCurTab().type == PL_EXPLORER) {
		curPlayList.m_nFocused_idx = TGetFocusedElement();
		m_nCurPlayListIndex = 0;

		TEnsureVisible(m_nCurPlayListIndex);
		TSelectTab();
	}

	for (auto& fn : fns) {
		ConvertFileUriToPath(fn);
		/*
		if (!ConvertFileUriToPath(fn)) {
			if (::PathIsURLW(fn)) {
				Unescape(fn);
			}
		}
		*/
	}

	if (bMulti) {
		ASSERT(subs == nullptr || subs->size() == 0);

		m_bManyFiles = fns.size() > 1;
		for (const auto& fn : fns) {
			ParsePlayList(fn, nullptr, bCheck);
		}
		m_bManyFiles = false;
	} else {
		ParsePlayList(fns, subs, bCheck);
	}

	Refresh();
	if (IsPlayingHere()) {
		ShowFollowing(curPlayList.GetPos()); // not the added files
	} else if (curPlayList.m_nSelected_idx != INT_MAX) {
		ShowFollowing(FindByOrder(curPlayList.m_nSelected_idx + 1));
	} else if (!idx && bFolder) {
		// A new list of a folder starts at its top. With groups the first file of the folder can be anywhere in the list.
		ShowFollowing(curPlayList.GetHeadPosition());
	} else {
		ShowFollowing(FindByOrder((int)idx));
	}
	if (!idx && AfxGetAppSettings().bShufflePlaylistItems && GetCount() > 2) {
		SetNext();
	}
	SavePlaylist();

	UpdateList();

	curPlayList.m_nSelected_idx = INT_MAX;
}

void CPlayerPlaylistBar::Append(const CFileItemList& fis)
{
	if (GetCurTab().type == PL_EXPLORER) {
		curPlayList.m_nFocused_idx = TGetFocusedElement();
		m_nCurPlayListIndex = 0;

		TEnsureVisible(m_nCurPlayListIndex);
		TSelectTab();
	}

	INT_PTR idx = curPlayList.GetCount();
	if (idx != 0) {
		idx++;
	}

	for (const auto& fi : fis) {
		CPlaylistItem pli;
		pli.m_fi = fi.GetPath();
		pli.m_label = fi.GetTitle();
		pli.m_duration = fi.GetDuration();
		AppendItem(curPlayList, pli, AfxGetAppSettings().bPlaylistDetermineDuration);
	}

	Refresh();
	if (IsPlayingHere()) {
		ShowFollowing(curPlayList.GetPos());
	} else {
		EnsureVisible(FindByOrder((int)idx));
	}
	SavePlaylist();

	UpdateList();
}

void CPlayerPlaylistBar::Open(const CStringW& vdn, const CStringW& adn, const int vinput, const int vchannel, const int ainput)
{
	Empty();
	Append(vdn, adn, vinput, vchannel, ainput);
}

void CPlayerPlaylistBar::Append(const CStringW& vdn, const CStringW& adn, const int vinput, const int vchannel, const int ainput)
{
	CPlaylistItem pli;
	pli.m_type = CPlaylistItem::device;
	pli.m_fi       = vdn;
	pli.m_auds.emplace_back(adn);
	pli.m_vinput   = vinput;
	pli.m_vchannel = vchannel;
	pli.m_ainput   = ainput;
	std::list<CStringW> sl;
	CStringW vfn = GetFriendlyName(vdn);
	CStringW afn = GetFriendlyName(adn);
	if (!vfn.IsEmpty()) {
		sl.emplace_back(vfn);
	}
	if (!afn.IsEmpty()) {
		sl.emplace_back(afn);
	}
	CStringW label = Implode(sl, '|');
	label.Replace(L"|", L" - ");
	pli.m_label = CString(label);
	curPlayList.AddTail(pli);

	Refresh();
	EnsureVisible(curPlayList.GetTailPosition());
	SavePlaylist();
}

void CPlayerPlaylistBar::SetupList()
{
	m_list.SetRedraw(FALSE);
	m_list.DeleteAllItems();
	m_groups.clear();

	auto& PlayList = GetCurPlayList();

	const bool bGrouped = IsGrouped();
	const int  mode     = AfxGetAppSettings().nPlaylistGroup;
	if (bGrouped) {
		CWaitCursor wait;
		if (mode == PLAYLIST_GROUP_LENGTH) {
			RequestLengths();
		}
		PlayList.SortIntoGroups(mode);

		for (POSITION pos = PlayList.GetHeadPosition(); pos;) {
			const CPlaylistItem& pli = PlayList.GetNext(pos);
			const int index = GetGroupIndex(pli);
			if (m_groups.empty() || m_groups.back().index != index) {
				group_t group;
				group.index = index;
				m_groups.emplace_back(group);
			}
			m_groups.back().count++;
			m_groups.back().size += std::max(pli.m_size, 0LL);
			m_groups.back().length += pli.m_duration;
		}
	}

	int  i = 0;
	int  group = -1;
	bool bCollapsed = false;
	for (POSITION pos = PlayList.GetHeadPosition(); pos;) {
		const DWORD_PTR dwData = (DWORD_PTR)pos;
		CPlaylistItem& pli = PlayList.GetNext(pos);
		if (bGrouped) {
			const int index = GetGroupIndex(pli);
			if (index != group) {
				group = index;
				bCollapsed = m_collapsedGroups.count(group) > 0;
				// odd number: a header, the address of an item is always even
				m_list.SetItemData(m_list.InsertItem(i, PlayList.GetGroupName(group)), ((DWORD_PTR)group << 1) | 1);
				i++;
			}
			if (bCollapsed) {
				continue;
			}
		}
		m_list.SetItemData(m_list.InsertItem(i, pli.GetLabel(0)), dwData);
		m_list.SetItemText(i, COL_TIME, pli.GetLabel(1));
		i++;
	}
	m_list.SetRedraw();
	m_list.Invalidate();
}

bool CPlayerPlaylistBar::IsGrouped()
{
	return AfxGetAppSettings().nPlaylistGroup != PLAYLIST_GROUP_NONE && m_nCurPlayListIndex < m_tabs.size() && GetCurTab().type == PL_BASIC;
}

int CPlayerPlaylistBar::GetGroupIndex(const CPlaylistItem& pli) const
{
	return pli.m_group;
}

int CPlayerPlaylistBar::GetHeaderGroup(const int nItem)
{
	if (nItem < 0 || nItem >= m_list.GetItemCount()) {
		return -1;
	}
	const DWORD_PTR data = m_list.GetItemData(nItem);
	return (data & 1) ? (int)(data >> 1) : -1;
}

void CPlayerPlaylistBar::SetGroupMode(const int mode, const bool bRestoreOrder)
{
	auto& s = AfxGetAppSettings();
	if (s.nPlaylistGroup == mode) {
		return;
	}
	s.nPlaylistGroup = mode;
	m_collapsedGroups.clear();

	if (mode == PLAYLIST_GROUP_NONE) {
		for (auto& pPlaylist : m_pls) {
			if (bRestoreOrder || pPlaylist != &curPlayList) {
				pPlaylist->RestoreOrder();
			} else {
				for (POSITION pos = pPlaylist->GetHeadPosition(); pos;) {
					pPlaylist->GetNext(pos).m_order = 0;
				}
			}
		}
	}
}

void CPlayerPlaylistBar::ToggleGroup(const int index)
{
	if (!m_collapsedGroups.erase(index)) {
		m_collapsedGroups.insert(index);
	}

	const int top = m_list.GetTopIndex();
	m_list.SetRedraw(FALSE);
	SetupList();
	m_list.SetRedraw();
	// the same place of the list
	m_list.EnsureVisible(m_list.GetItemCount() - 1, FALSE);
	m_list.EnsureVisible(std::min(top, m_list.GetItemCount() - 1), FALSE);
	for (int i = 0; i < m_list.GetItemCount(); i++) {
		if (GetHeaderGroup(i) == index) {
			m_list.SetItemState(i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
			m_list.EnsureVisible(i, FALSE);
			break;
		}
	}
	ResizeListColumn();
	m_list.Invalidate();
}

void CPlayerPlaylistBar::CollapseGroups(const bool bCollapse)
{
	m_collapsedGroups.clear();
	if (bCollapse) {
		for (const auto& group : m_groups) {
			m_collapsedGroups.insert(group.index);
		}
	}
}

bool CPlayerPlaylistBar::IsGroupedByLength()
{
	return AfxGetAppSettings().nPlaylistGroup == PLAYLIST_GROUP_LENGTH && IsGrouped();
}

void CPlayerPlaylistBar::RequestLengths()
{
	for (POSITION pos = curPlayList.GetHeadPosition(); pos;) {
		QueueDuration(curPlayList.GetNext(pos));
	}
}

void CPlayerPlaylistBar::ScheduleRegroup()
{
	if (!m_bRegroupTimer) {
		m_bRegroupTimer = SetTimer(TIMER_REGROUP, std::max(1000U, m_regroupDelay), nullptr) != 0;
	}
}

// Sorts the videos again when their lengths are known, the visible part of the list and the selection stay the same.
void CPlayerPlaylistBar::Regroup()
{
	if (m_bEdit || m_bDragging || m_bDrawDragImage || bTMenuPopup) {
		return; // the timer tries it again
	}
	KillTimer(TIMER_REGROUP);
	m_bRegroupTimer = false;
	if (!IsGroupedByLength()) {
		return;
	}
	const ULONGLONG start = ::GetTickCount64();

	const int top  = m_list.GetTopIndex();
	const int page = m_list.GetCountPerPage();
	const POSITION playing = curPlayList.GetPos();
	bool bPlayingVisible = false;
	POSITION anchor = nullptr; // a visible video that does not move to another group
	int offset = 0;
	std::set<POSITION> selected;
	POSITION focused = nullptr;
	for (int i = 0, count = m_list.GetItemCount(); i < count; i++) {
		const POSITION pos = FindPos(i);
		if (!pos) {
			continue;
		}
		const UINT state = m_list.GetItemState(i, LVIS_SELECTED | LVIS_FOCUSED);
		if (state & LVIS_SELECTED) {
			selected.emplace(pos);
		}
		if (state & LVIS_FOCUSED) {
			focused = pos;
		}
		if (i >= top && i < top + page) {
			bPlayingVisible = bPlayingVisible || pos == playing;
			const CPlaylistItem& pli = curPlayList.GetAt(pos);
			if (!anchor && PlaylistGroups::GetLengthIndex(pli.m_duration) == pli.m_group) {
				anchor = pos;
				offset = i - top;
			}
		}
	}

	SetupList();

	m_list.SetRedraw(FALSE);
	for (int i = 0, count = m_list.GetItemCount(); i < count; i++) {
		const POSITION pos = FindPos(i);
		if (pos) {
			const UINT state = (selected.count(pos) ? LVIS_SELECTED : 0) | (pos == focused ? LVIS_FOCUSED : 0);
			if (state) {
				m_list.SetItemState(i, state, state);
			}
		}
	}
	if (top > 0 && !bPlayingVisible) {
		const int row  = anchor ? FindRow(anchor) : -1;
		const int last = m_list.GetItemCount() - 1;
		m_list.EnsureVisible(last, FALSE);
		m_list.EnsureVisible(std::clamp(row >= 0 ? row - offset : top, 0, std::max(last, 0)), FALSE);
	}
	m_list.SetRedraw();
	if (bPlayingVisible) {
		ScrollToFollowing(playing);
	}
	ResizeListColumn();
	m_list.Invalidate();
	CWnd::Invalidate(FALSE);

	// a very long list is not sorted all the time
	m_regroupDelay = (UINT)std::min(20ULL * (::GetTickCount64() - start), 15000ULL);
}

// Returns the item by its original position, the groups have another order.
POSITION CPlayerPlaylistBar::FindByOrder(const int i)
{
	if (!IsGrouped()) {
		return curPlayList.FindIndex(i);
	}
	const auto order = curPlayList.GetOriginalOrder();
	return i >= 0 && i < (int)order.size() ? order[i] : nullptr;
}

void CPlayerPlaylistBar::UpdateList()
{
	auto& PlayList = GetCurPlayList();

	if (IsGrouped()) {
		return; // the list is always built again
	}

	POSITION pos = PlayList.GetHeadPosition();
	for (int i = 0, len = m_list.GetItemCount(); pos && i < len; i++) {
		DWORD_PTR dwData = (DWORD_PTR)pos;
		CPlaylistItem& pli = PlayList.GetNext(pos);
		m_list.SetItemData(i, dwData);
		m_list.SetItemText(i, COL_NAME, pli.GetLabel(0));
		m_list.SetItemText(i, COL_TIME, pli.GetLabel(1));
	}
}

void CPlayerPlaylistBar::EnsureVisible(POSITION pos, bool bMatchPos)
{
	if (pos == nullptr) {
		return;
	}

	int i = FindItem(pos);
	if (i < 0) {
		return;
	}

	m_list.SetItemState(-1, 0, LVIS_SELECTED);
	m_list.EnsureVisible(i - 1 + bMatchPos, TRUE);
	m_list.SetItemState(i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);

	m_list.Invalidate();
}

// The video of the list that is playing or was played last, otherwise another item.
void CPlayerPlaylistBar::ShowCurrent(POSITION other)
{
	const POSITION pos = GetCurTab().type == PL_BASIC ? curPlayList.GetPos() : nullptr;
	if (pos) {
		ShowFollowing(pos);
	} else {
		EnsureVisible(other);
	}
}

bool CPlayerPlaylistBar::IsPlayingHere()
{
	return GetCurTab().id == m_nCurPlaybackListId && curPlayList.GetPos() && m_pMainFrame->GetLoadState() != MLS_CLOSED;
}

// Selects the item and scrolls it to the top, so that the following items are visible.
void CPlayerPlaylistBar::ShowFollowing(POSITION pos)
{
	EnsureVisible(pos);
	ScrollToFollowing(pos);
	m_anchorPos = pos;
	m_anchorTop = m_list.GetTopIndex();
}

// Row of the item. If its group is collapsed, this is the header of the group.
int CPlayerPlaylistBar::FindRow(POSITION pos)
{
	const int index = pos ? FindItem(pos) : -1;
	if (pos && index < 0 && IsGrouped()) {
		const int group = GetGroupIndex(curPlayList.GetAt(pos));
		for (int i = 0; i < m_list.GetItemCount(); i++) {
			if (GetHeaderGroup(i) == group) {
				return i;
			}
		}
	}
	return index;
}

void CPlayerPlaylistBar::ScrollToFollowing(POSITION pos)
{
	const int index = FindRow(pos);
	// a few videos before it stay visible, but at most half of the list
	constexpr int previous = 5;
	int first = index;
	for (int videos = 0; first > 0 && videos < previous && index - first < m_list.GetCountPerPage() / 2; first--) {
		if (GetHeaderGroup(first - 1) < 0) {
			videos++;
		}
	}
	const int rows = first - m_list.GetTopIndex();
	CRect rc;
	if (index >= 0 && rows != 0 && m_list.GetItemRect(index, &rc, LVIR_BOUNDS)) {
		m_list.Scroll(CSize(0, rows * rc.Height())); // the list stops at its end
		m_list.Invalidate();
	}
}

int CPlayerPlaylistBar::FindItem(POSITION pos)
{
	for (int i = 0; i < m_list.GetItemCount(); i++) {
		if ((POSITION)m_list.GetItemData(i) == pos) {
			return i;
		}
	}

	return -1;
}

POSITION CPlayerPlaylistBar::FindPos(int i)
{
	if (i < 0 || i >= m_list.GetItemCount()) {
		return nullptr;
	}
	const DWORD_PTR data = m_list.GetItemData(i);
	return (data & 1) ? nullptr : (POSITION)data; // odd number: header of a group
}

int CPlayerPlaylistBar::GetCount(const bool bOnlyFiles/* = false*/)
{
	if (bOnlyFiles && GetCurTab().type == PL_EXPLORER) {
		return curPlayList.m_nFilesCount;
	}

	return curPlayList.GetCount();
}

int CPlayerPlaylistBar::GetSelIdx()
{
	int i = 0;
	for (POSITION pos = curPlayList.GetHeadPosition(); pos; i++) {
		if (pos == curPlayList.GetPos()) {
			return i;
		}
		curPlayList.GetNext(pos);
	}
	return -1;
}

// With bUpdatePos i is the position without the groups, for example that of an item that was just added.
void CPlayerPlaylistBar::SetSelIdx(int i, bool bUpdatePos/* = false*/)
{
	POSITION pos = bUpdatePos ? FindByOrder(i) : curPlayList.FindIndex(i);
	curPlayList.SetPos(pos);
	if (bUpdatePos) {
		ShowFollowing(pos);
	}
}

bool CPlayerPlaylistBar::IsAtEnd()
{
	POSITION pos = curPlayList.GetPos(), tail = curPlayList.GetTailPosition();
	bool isAtEnd = (pos && pos == tail);

	if (!isAtEnd && pos) {
		isAtEnd = curPlayList.GetNextWrap(pos).MustBeSkipped();
		while (isAtEnd && pos && pos != tail) {
			isAtEnd = curPlayList.GetNextWrap(pos).MustBeSkipped();
		}
	}

	return isAtEnd;
}

bool CPlayerPlaylistBar::GetCur(CPlaylistItem& pli)
{
	if (!curPlayList.GetPos()) {
		return false;
	}
	pli = curPlayList.GetAt(curPlayList.GetPos());
	return true;
}

CPlaylistItem* CPlayerPlaylistBar::GetCur()
{
	return !curPlayList.GetPos() ? nullptr : &curPlayList.GetAt(curPlayList.GetPos());
}

CString CPlayerPlaylistBar::GetCurFileName()
{
	CString fn;
	CPlaylistItem* pli = GetCur();
	if (pli && pli->m_fi.Valid()) {
		fn = pli->m_fi.GetPath();
	}
	return fn;
}

bool CPlayerPlaylistBar::SetNext()
{
	POSITION pos = curPlayList.GetPos(), org = pos;
	if (!pos) {
		org = pos = curPlayList.GetHeadPosition();
	}

	for (;;) {
		const auto& playlist = curPlayList.GetNextWrap(pos);
		if ((playlist.MustBeSkipped() || playlist.m_bDirectory) && pos != org) {
			continue;
		}
		break;
	}
	curPlayList.SetPos(pos);
	ShowFollowing(pos);

	return (pos != org);
}

bool CPlayerPlaylistBar::SetPrev()
{
	POSITION pos = curPlayList.GetPos(), org = pos;
	if (!pos) {
		org = pos = curPlayList.GetHeadPosition();
	}

	for (;;) {
		const auto& playlist = curPlayList.GetPrevWrap(pos);
		if ((playlist.MustBeSkipped() || playlist.m_bDirectory) && pos != org) {
			continue;
		}
		break;
	}
	curPlayList.SetPos(pos);
	ShowFollowing(pos);

	return (pos != org);
}

void CPlayerPlaylistBar::SetFirstSelected()
{
	POSITION pos = m_list.GetFirstSelectedItemPosition();
	if (pos) {
		pos = FindPos(m_list.GetNextSelectedItem(pos));
	}
	if (!pos) {
		pos = curPlayList.GetTailPosition();
		POSITION org = pos;
		for (;;) {
			const auto& playlist = curPlayList.GetNextWrap(pos);
			if ((playlist.MustBeSkipped() || playlist.m_bDirectory) && pos != org) {
				continue;
			}
			break;
		}
	}
	curPlayList.SetPos(pos);
	const int index = pos ? FindItem(pos) : -1;
	if (index >= 0 && index < m_list.GetTopIndex() + m_list.GetCountPerPage() - 2) {
		EnsureVisible(pos); // do not move the list under the mouse
	} else {
		ShowFollowing(pos);
	}
}

void CPlayerPlaylistBar::SetFirst()
{
	POSITION pos = curPlayList.GetTailPosition(), org = pos;
	for (;;) {
		const auto& playlist = curPlayList.GetNextWrap(pos);
		if ((playlist.MustBeSkipped() || playlist.m_bDirectory) && pos != org) {
			continue;
		}
		break;
	}
	curPlayList.SetPos(pos);
	ShowFollowing(pos);
}

void CPlayerPlaylistBar::SetLast()
{
	POSITION pos = curPlayList.GetHeadPosition(), org = pos;
	for (;;) {
		const auto& playlist = curPlayList.GetPrevWrap(pos);
		if ((playlist.MustBeSkipped() || playlist.m_bDirectory) && pos != org) {
			continue;
		}
		break;
	}
	curPlayList.SetPos(pos);
	ShowFollowing(pos);
}

void CPlayerPlaylistBar::SetCurValid(const bool bValid)
{
	for (size_t i = 0; i < m_tabs.size(); i++) {
		if (m_nCurPlaybackListId == m_tabs[i].id) {
			POSITION pos = m_pls[i]->GetPos();
			if (pos) {
				auto& pli = m_pls[i]->GetAt(pos);
				pli.m_bInvalid = !bValid;
				if (i == m_nCurPlayListIndex) {
					auto index = FindItem(pos);
					if (index >= 0) {
						m_list.SetItemText(index, COL_NAME, pli.GetLabel(0));
						m_list.SetItemText(index, COL_TIME, pli.GetLabel(1));
					}
				}
			}
			break;
		}
	}
}

void CPlayerPlaylistBar::SetCurLabel(const CString& label)
{
	for (size_t i = 0; i < m_tabs.size(); i++) {
		if (m_nCurPlaybackListId == m_tabs[i].id) {
			POSITION pos = m_pls[i]->GetPos();
			if (pos) {
				auto& pli = m_pls[i]->GetAt(pos);
				pli.m_label = label;
				pli.m_autolabel = false;

				if (i == m_nCurPlayListIndex) {
					auto index = FindItem(pos);
					if (index >= 0) {
						m_list.SetItemText(index, COL_NAME, pli.GetLabel(0));
					}
				}
			}
			break;
		}
	}
}

void CPlayerPlaylistBar::Randomize()
{
	SetGroupMode(PLAYLIST_GROUP_NONE, false);
	curPlayList.Randomize();
	SetupList();
	SavePlaylist();
	EnsureVisible(curPlayList.GetPos(), true);
}

void CPlayerPlaylistBar::SetCurTime(REFERENCE_TIME rt)
{
	for (size_t i = 0; i < m_tabs.size(); i++) {
		if (m_nCurPlaybackListId == m_tabs[i].id) {
			POSITION pos = m_pls[i]->GetPos();
			if (pos) {
				auto& pli = m_pls[i]->GetAt(pos);
				pli.m_duration = rt;
				if (i == m_nCurPlayListIndex) {
					auto index = FindItem(pos);
					if (index >= 0) {
						m_list.SetItemText(index, COL_TIME, pli.GetLabel(1));
					}
					if (IsGroupedByLength() && PlaylistGroups::GetLengthIndex(rt) != pli.m_group) {
						ScheduleRegroup();
					}
				}
			}
			break;
		}
	}
}

OpenMediaData* CPlayerPlaylistBar::GetCurOMD(REFERENCE_TIME rtStart)
{
	CPlaylistItem* pli = GetCur();
	if (pli == nullptr) {
		return nullptr;
	}

	pli->AutoLoadFiles();

	CStringW fn = pli->m_fi.GetPath();
	fn.MakeLower();

	if (TGetPathType(fn) != IT_FILE) {
		return nullptr;
	}

	if (m_nCurPlaybackListId != GetCurTab().id) {
		m_nCurPlaybackListId = GetCurTab().id;
		// the tab has a mark
		TCalcLayout();
		TEnsureVisible(m_nCurPlayListIndex);
		TCalcLayout();
		TDrawBar();
	}

	if (fn.Find(L"video_ts.ifo") >= 0) {
		if (OpenDVDData* p = DNew OpenDVDData()) {
			p->path = pli->m_fi.GetPath();
			p->subs = pli->m_subs;
			return p;
		}
	}

	if (pli->m_type == CPlaylistItem::device) {
		if (OpenDeviceData* p = DNew OpenDeviceData()) {
			p->DisplayName[0] = pli->m_fi.GetPath();
			auto it = pli->m_auds.cbegin();
			for (unsigned i = 1; i < std::size(p->DisplayName) && it != pli->m_auds.cend(); ++i, ++it) {
				p->DisplayName[i] = (*it).GetPath();
			}

			p->vinput = pli->m_vinput;
			p->vchannel = pli->m_vchannel;
			p->ainput = pli->m_ainput;
			return p;
		}
	} else {
		if (OpenFileData* p = DNew OpenFileData()) {
			p->fi = pli->m_fi;
			p->auds = pli->m_auds;
			p->subs = pli->m_subs;
			p->rtStart = rtStart;
			return p;
		}
	}

	return nullptr;
}

bool CPlayerPlaylistBar::SelectFileInPlaylist(const CString& filename)
{
	if (filename.IsEmpty()) {
		return false;
	}
	POSITION pos = curPlayList.GetHeadPosition();
	while (pos) {
		CPlaylistItem& pli = curPlayList.GetAt(pos);
		if (pli.FindFile(filename)) {
			curPlayList.SetPos(pos);
			if (GetCurTab().type == PL_BASIC) {
				ShowFollowing(pos);
			} else {
				EnsureVisible(pos, false);
			}
			return true;
		}
		curPlayList.GetNext(pos);
	}
	return false;
}

void CPlayerPlaylistBar::LoadPlaylist(const CString& filename)
{
	const CAppSettings& s = AfxGetAppSettings();

	CStringW base;
	if (AfxGetMyApp()->GetAppSavePath(base)) {
		int curpl = m_nCurPlayListIndex;
		for (size_t i = 0; i < m_tabs.size(); i++) {
			m_nCurPlayListIndex = i;
			const CStringW pl_path = base + m_tabs[i].mpcpl_fn;

			if (::PathFileExistsW(pl_path)) {
				if (m_nCurPlayListIndex > 0 || s.bRememberPlaylistItems) {
					ParseMPCPlayList(pl_path);
					if ((int)i != curpl && m_tabs[i].type == PL_BASIC && !curPlayList.IsEmpty()) {
						// needed to continue and to save it again
						curPlayList.SetPos(curPlayList.FindIndex(curPlayList.m_nSelected_idx != INT_MAX ? curPlayList.m_nSelected_idx + 1 : 0));
					}
				}
				else {
					::DeleteFileW(pl_path);
				}
			}
			else if (m_tabs[i].type == PL_EXPLORER) {
				TParseFolder(L".\\");
			}
		}
		m_nCurPlayListIndex = curpl;
	}

	Refresh();

	if (curPlayList.m_nSelected_idx != INT_MAX) {
		SetSelIdx(curPlayList.m_nSelected_idx + 1, true);
		curPlayList.m_nFocused_idx = curPlayList.m_nSelected_idx;
		curPlayList.m_nSelected_idx = INT_MAX;
	}
	else {
		if (!SelectFileInPlaylist(filename)) {
			EnsureVisible(FindPos(0));
		}
	}

	TDrawBar();
}

void CPlayerPlaylistBar::SavePlaylist()
{
	const CAppSettings& s = AfxGetAppSettings();

	CString base;
	if (AfxGetMyApp()->GetAppSavePath(base)) {
		CString file = base + GetCurTab().mpcpl_fn;

		if (m_nCurPlayListIndex > 0 || s.bRememberPlaylistItems) {
			// create this folder when needed only
			if (!::PathFileExistsW(base)) {
				::CreateDirectoryW(base, nullptr);
			}

			SaveMPCPlayList(file, CP_UTF8, false, true);
		}
		else if (::PathFileExistsW(file)) {
			::DeleteFileW(file);
		}
	}
}

void CPlayerPlaylistBar::SavePlaylist(const size_t index)
{
	const auto nCurPlayListIndex = m_nCurPlayListIndex;
	m_nCurPlayListIndex = index;
	SavePlaylist();
	m_nCurPlayListIndex = nCurPlayListIndex;
}

BEGIN_MESSAGE_MAP(CPlayerPlaylistBar, CSizingControlBarG)
	ON_WM_WINDOWPOSCHANGED()
	ON_WM_SIZE()
	ON_NOTIFY(LVN_KEYDOWN, IDC_PLAYLIST, OnLvnKeyDown)
	ON_NOTIFY(NM_DBLCLK, IDC_PLAYLIST, OnNMDblclkList)
	ON_NOTIFY(NM_CUSTOMDRAW, IDC_PLAYLIST, OnCustomdrawList)
	ON_WM_DRAWITEM()
	ON_COMMAND_EX(ID_PLAY_PLAY, OnPlayPlay)
	ON_NOTIFY(LVN_BEGINDRAG, IDC_PLAYLIST, OnBeginDrag)
	ON_WM_MOUSEMOVE()
	ON_WM_PAINT()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_MOUSELEAVE()
	ON_WM_LBUTTONUP()
	ON_NOTIFY_EX_RANGE(TTN_NEEDTEXTW, 0, 0xFFFF, OnToolTipNotify)
	ON_WM_TIMER()
	ON_WM_CONTEXTMENU()
	ON_NOTIFY(LVN_BEGINLABELEDITW, IDC_PLAYLIST, OnLvnBeginlabeleditList)
	ON_NOTIFY(LVN_ENDLABELEDITW, IDC_PLAYLIST, OnLvnEndlabeleditList)
	ON_WM_MEASUREITEM()
	ON_WM_SETFOCUS()
	ON_MESSAGE(WM_PLAYLIST_DURATIONS, OnDurations)
END_MESSAGE_MAP()

// CPlayerPlaylistBar message handlers

void CPlayerPlaylistBar::ResizeListColumn()
{
	if (::IsWindow(m_list.m_hWnd)) {
		const auto& s = AfxGetAppSettings();

		// the list still shows the current video if it was not scrolled since then
		const int rows = m_list.GetCountPerPage();
		const bool bAnchor = m_anchorPos && m_anchorPos == curPlayList.GetPos() && m_list.GetTopIndex() == m_anchorTop;

		CRect r;
		GetClientRect(&r);
		r.top += GetHeaderHeight();
		r.bottom -= GetFooterHeight();
		if (s.bShowPlaylistSearchBar) {
			r.bottom -= m_nSearchBarHeight;
		}

		m_list.SetRedraw(FALSE);
		m_list.MoveWindow(r);
		m_list.GetClientRect(&r);
		m_list.SetColumnWidth(COL_NAME, r.Width() - m_nTimeColWidth);
		m_list.SetRedraw();

		if (s.bUseDarkTheme) {
			InitializeCoolSB(m_list.m_hWnd, ThemeRGB);
			SCROLLINFO si = { sizeof(SCROLLINFO), SIF_ALL };
			m_list.GetScrollInfo(SB_VERT, &si);

			CoolSB_SetScrollInfo(m_list.m_hWnd, SB_VERT, &si, TRUE);
			CoolSB_SetStyle(m_list.m_hWnd, SB_VERT, CSBS_HOTTRACKED);
			if (SysVersion::IsWin8orLater()) {
				CoolSB_SetSize(m_list.m_hWnd, SB_VERT, m_pMainFrame->GetSystemMetricsDPI(SM_CYVSCROLL), m_pMainFrame->GetSystemMetricsDPI(SM_CXVSCROLL));
			}

			GetClientRect(&r);
			r.top += GetHeaderHeight();
			r.bottom -= GetFooterHeight();
			if (s.bShowPlaylistSearchBar) {
				r.bottom -= m_nSearchBarHeight;
			}

			m_list.SetRedraw(FALSE);
			m_list.MoveWindow(r);
			m_list.GetClientRect(&r);
			m_list.SetColumnWidth(COL_NAME, r.Width() - m_nTimeColWidth);
			m_list.SetRedraw();
		} else {
			UninitializeCoolSB(m_list.m_hWnd);
		}

		if (bAnchor && m_list.GetCountPerPage() != rows) {
			ScrollToFollowing(m_anchorPos);
			m_anchorTop = m_list.GetTopIndex();
		}
	}
}

void CPlayerPlaylistBar::OnWindowPosChanged(WINDOWPOS* lpwndpos)
{
	__super::OnWindowPosChanged(lpwndpos);

	if (lpwndpos->flags & SWP_HIDEWINDOW) {
		m_bVisible = false;
		m_pMainFrame->SetFocus();
	} else if (lpwndpos->flags & SWP_SHOWWINDOW) {
		m_bVisible = true;
	}
}

void CPlayerPlaylistBar::OnSize(UINT nType, int cx, int cy)
{
	CSizingControlBarG::OnSize(nType, cx, cy);

	ResizeListColumn();
	TCalcLayout();
	TEnsureVisible(m_nCurPlayListIndex);
	TCalcLayout();
	TCalcREdit();
}

void CPlayerPlaylistBar::OnLvnKeyDown(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMLVKEYDOWN pLVKeyDown = reinterpret_cast<LPNMLVKEYDOWN>(pNMHDR);

	*pResult = FALSE;

	switch (pLVKeyDown->wVKey) {
	case VK_DELETE:
		if (GetCurTab().type == PL_BASIC && m_list.GetSelectedCount() > 0) {
			std::vector<int> items;
			items.reserve(m_list.GetSelectedCount());
			POSITION pos = m_list.GetFirstSelectedItemPosition();
			while (pos) {
				items.emplace_back(m_list.GetNextSelectedItem(pos));
			}
			// Delete moves the files to the Recycle Bin (after a confirmation), Shift+Delete only removes the entries
			Remove(items, GetKeyState(VK_SHIFT) >= 0);

			*pResult = TRUE;
		}
		break;
	}
}

void CPlayerPlaylistBar::OnNMDblclkList(NMHDR* pNMHDR, LRESULT* pResult)
{
	LPNMLISTVIEW lpnmlv = (LPNMLISTVIEW)pNMHDR;
	auto& curTab = GetCurTab();

	if (curTab.type == PL_BASIC) {
		if (lpnmlv->iItem >= 0 && lpnmlv->iSubItem >= 0 && GetHeaderGroup(lpnmlv->iItem) < 0) {
			POSITION pos = FindPos(lpnmlv->iItem);
			// If the file is already playing, don't try to restore a previously saved position
			if (m_pMainFrame->GetPlaybackMode() == PM_FILE && pos == curPlayList.GetPos()) {
				const CPlaylistItem& pli = curPlayList.GetAt(pos);
				//AfxGetAppSettings().RemoveFile(pli.m_fns);
			}
			else {
				curPlayList.SetPos(pos);
			}

			m_list.Invalidate();
			m_pMainFrame->OpenCurPlaylistItem();
		}
	}
	else if (curTab.type == PL_EXPLORER) {
		if (TNavigate()) {
		}
		else if (lpnmlv->iItem >= 0 && lpnmlv->iSubItem >= 0) {
			POSITION pos = FindPos(lpnmlv->iItem);
			// If the file is already playing, don't try to restore a previously saved position
			if (m_pMainFrame->GetPlaybackMode() == PM_FILE && pos == curPlayList.GetPos()) {
				const CPlaylistItem& pli = curPlayList.GetAt(pos);
				//AfxGetAppSettings().RemoveFile(pli.m_fns);
			}
			else {
				curPlayList.SetPos(pos);
			}

			m_list.Invalidate();
			m_pMainFrame->OpenCurPlaylistItem();
		}
	}

	*pResult = 0;
}

void CPlayerPlaylistBar::OnMouseLeave()
{
	m_tab_idx = -1;
	m_button_idx = -1;
	TDrawBar();
}

void CPlayerPlaylistBar::OnPaint()
{
	CPaintDC dc(this);
	TDrawBar();
	TDrawSearchBar();
}

void CPlayerPlaylistBar::OnCustomdrawList(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLVCUSTOMDRAW* pLVCD = reinterpret_cast<NMLVCUSTOMDRAW*>(pNMHDR);
	*pResult = CDRF_DODEFAULT;

	if (CDDS_PREPAINT == pLVCD->nmcd.dwDrawStage) {
		if (!m_bEdit) {
			ResizeListColumn();
		}

		CRect r;
		GetClientRect(&r);
		FillRect(pLVCD->nmcd.hdc, &r, CBrush(m_crBackground));

		TDrawFooter(); // maybe the number of files has changed

		*pResult = CDRF_NOTIFYPOSTPAINT | CDRF_NOTIFYITEMDRAW;

	}
}

HICON CPlayerPlaylistBar::GetExplorerIcon(const CPlaylistItem& pli, const int size, CString& label)
{
	auto& icons = size > 24 ? m_icons_large : m_icons;

	if (LastChar(label) == L'<') {
		label = L"[..]";
		return icons[L"_folder_"].get();
	}
	if (LastChar(label) == L'>') {
		label.TrimRight(L'>');
		label = L"[" + label + L"]";
		return icons[L"_folder_"].get();
	}

	CString path;
	if (pli.m_fi.Valid()) {
		path = pli.m_fi.GetPath();
	}
	auto ext = GetFileExt(path).MakeLower();
	if (ext.IsEmpty() && LastChar(path) == L':') {
		ext = path;
	}
	return icons[ext].get();
}

void CPlayerPlaylistBar::DrawGroupHeader(CDC& dc, const CRect& rcItem, const int nItem)
{
	const auto& s = AfxGetAppSettings();
	const int index = GetHeaderGroup(nItem);
	const auto it = std::find_if(m_groups.cbegin(), m_groups.cend(), [&](const group_t& group) { return group.index == index; });
	if (it == m_groups.cend()) {
		return;
	}

	const bool bSelected  = !!m_list.GetItemState(nItem, LVIS_SELECTED);
	const bool bCollapsed = m_collapsedGroups.count(index) > 0;
	// each group has its own color, neighbours differ clearly
	const bool bSizes     = s.nPlaylistGroup == PLAYLIST_GROUP_WINDOWS || s.nPlaylistGroup == PLAYLIST_GROUP_STEPS || s.nPlaylistGroup == PLAYLIST_GROUP_LENGTH;
	const COLORREF color  = GetVariedColor(bSizes ? index : (int)(it - m_groups.cbegin()));
	const COLORREF base   = s.bUseDarkTheme ? m_crBackground : ::GetSysColor(COLOR_WINDOW);
	const COLORREF text   = s.bUseDarkTheme ? color : BlendColor(color, RGB(0, 0, 0), 50);
	const COLORREF back   = BlendColor(base, color, bSelected ? 40 : 27);

	const int saved = dc.SaveDC();
	dc.IntersectClipRect(rcItem);
	dc.SetBkMode(TRANSPARENT);
	dc.FillSolidRect(rcItem, back);
	dc.FillSolidRect(rcItem.left, rcItem.bottom - 1, rcItem.Width(), 1, base); // a gap between collapsed groups
	dc.FillSolidRect(rcItem.left, rcItem.top, std::max(m_pMainFrame->ScaleX(4), 2), rcItem.Height() - 1, color);

	// arrow
	const int size = std::max(m_pMainFrame->ScaleY(4), 3);
	const CPoint center(rcItem.left + m_pMainFrame->ScaleX(13), rcItem.CenterPoint().y);
	CPen pen(PS_SOLID, std::max(m_pMainFrame->ScaleY(2), 1), text);
	dc.SelectObject(&pen);
	if (bCollapsed) {
		const POINT points[] = { { center.x - size / 2, center.y - size }, { center.x + size / 2, center.y }, { center.x - size / 2, center.y + size } };
		dc.Polyline(points, 3);
	} else {
		const POINT points[] = { { center.x - size, center.y - size / 2 }, { center.x, center.y + size / 2 }, { center.x + size, center.y - size / 2 } };
		dc.Polyline(points, 3);
	}

	CString info;
	info.Format(L"%d", it->count);
	if (s.nPlaylistGroup == PLAYLIST_GROUP_LENGTH) {
		if (it->length > 0) {
			info += L" \x00B7 " + ReftimeToString2(it->length);
		}
	} else if (it->size > 0) {
		info += L" \x00B7 " + PlaylistGroups::FormatSize(it->size);
	}
	const int padding = m_pMainFrame->ScaleX(10);
	dc.SelectObject(&m_font);
	CRect rcInfo(rcItem);
	rcInfo.right -= padding;
	rcInfo.left   = std::max(rcInfo.right - (int)dc.GetTextExtent(info).cx, rcItem.left);
	const CString name = m_list.GetItemText(nItem, COL_NAME);
	CRect rcName(rcItem);
	rcName.left += m_pMainFrame->ScaleX(24);

	dc.SelectObject(&m_titleFont);
	if (rcName.left + dc.GetTextExtent(name).cx + padding <= rcInfo.left) {
		rcName.right = rcInfo.left - padding;
		dc.SelectObject(&m_font);
		dc.SetTextColor(BlendColor(text, back, 15));
		dc.DrawTextW(info, &rcInfo, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		dc.SelectObject(&m_titleFont);
	}
	dc.SetTextColor(text);
	dc.DrawTextW(name, &rcName, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

	dc.RestoreDC(saved);
}

void CPlayerPlaylistBar::DrawThemeRow(CDC& dc, const CRect& rcItem, const int nItem)
{
	POSITION pos = FindPos(nItem);
	if (!pos) {
		return;
	}

	const auto& s = AfxGetAppSettings();
	const CPlaylistItem& pli = curPlayList.GetAt(pos);
	const bool bTiles    = UseTileBar();
	const bool bSelected = !!m_list.GetItemState(nItem, LVIS_SELECTED);
	const bool bCurrent  = pos == curPlayList.GetPos() && !pli.m_bInvalid;
	const bool bPlaying  = bCurrent && GetCurTab().id == m_nCurPlaybackListId && m_pMainFrame->GetLoadState() == MLS_LOADED;

	const COLORREF white = RGB(255, 255, 255);
	COLORREF back = nItem % 2 ? m_crBackground : bTiles ? ThemeRGB(26, 18, 38) : ThemeRGB(24, 29, 34);
	if (bCurrent) {
		back = bTiles ? ThemeRGB(48, 34, 66) : ThemeRGB(42, 48, 54);
	}
	if (bSelected) {
		back = BlendColor(back, s.clrAccent, bCurrent ? 12 : 22);
	}

	const int saved = dc.SaveDC();
	dc.IntersectClipRect(rcItem);
	dc.SetBkMode(TRANSPARENT);
	dc.FillSolidRect(rcItem, back);

	const int padding = m_pMainFrame->ScaleX(10);
	const int space   = m_pMainFrame->ScaleX(12);

	// times
	REFERENCE_TIME rtDur = pli.m_duration;
	REFERENCE_TIME rtPos = pli.m_bInvalid ? 0 : pli.m_position;
	if (bPlaying && m_pMainFrame->m_wndSeekBar.GetRange() > 0) {
		rtDur = m_pMainFrame->m_wndSeekBar.GetRange();
		rtPos = m_pMainFrame->m_wndSeekBar.GetPosReal();
	}
	rtPos = std::clamp(rtPos, 0LL, std::max(rtDur, 0LL));
	const bool bTimes = bPlaying && rtDur > 0;

	dc.SelectObject(bCurrent ? &m_playingFont : &m_font);
	const int italic = bCurrent ? m_pMainFrame->ScaleX(3) : 0; // the last letter of an italic text is wider

	auto ShortTime = [](CString str) {
		if (str.GetLength() > 7 && str[0] == L'0') {
			str.Delete(0);
		}
		return str;
	};
	CString time = ShortTime(m_list.GetItemText(nItem, COL_TIME));
	if (bTimes || (rtPos > 0 && !time.IsEmpty())) {
		const CString times = ShortTime(ReftimeToString2(rtPos)) + L" / " + (bTimes ? ShortTime(ReftimeToString2(rtDur)) : time);
		if (dc.GetTextExtent(times).cx + padding * 2 < rcItem.Width() * (bTimes ? 65 : 50) / 100) {
			time = times;
		}
	}
	int timeLeft = rcItem.right - padding;
	if (!time.IsEmpty()) {
		const int width = dc.GetTextExtent(time).cx + italic;
		if (width + padding * 2 < rcItem.Width() * 2 / 3) {
			timeLeft -= width;
		} else {
			time.Empty();
		}
	}

	// name
	CString name = m_list.GetItemText(nItem, COL_NAME);
	int nameLeft = rcItem.left + padding;
	CString size;
	int sizeLeft = timeLeft;
	if (IsGrouped()) {
		nameLeft = rcItem.left + m_pMainFrame->ScaleX(24); // below the name of the group
		const bool bDate = s.nPlaylistGroup == PLAYLIST_GROUP_DATE;
		if (bDate ? pli.m_time > 0 : pli.m_size >= 0) {
			// a column next to the times
			size = bDate ? PlaylistGroups::FormatDate(pli.m_time) : PlaylistGroups::FormatSize(pli.m_size);
			const int timeWidth = std::max((int)rcItem.right - padding - timeLeft, (int)dc.GetTextExtent(L"0:00:00").cx + italic);
			sizeLeft = rcItem.right - padding - timeWidth - space - dc.GetTextExtent(size).cx - italic;
			if (sizeLeft - nameLeft < rcItem.Width() * 30 / 100) {
				size.Empty();
				sizeLeft = timeLeft;
			}
		}
	}
	const int infoLeft = sizeLeft; // end of the space for the name and the heartbeat
	HICON hIcon = nullptr;
	const int iconSize = rcItem.Height() - m_pMainFrame->ScaleY(8);
	if (GetCurTab().type == PL_EXPLORER) {
		hIcon = GetExplorerIcon(pli, iconSize, name);
		nameLeft += iconSize + m_pMainFrame->ScaleX(6);
	}
	const int nameRight = std::min(nameLeft + (int)dc.GetTextExtent(name).cx + italic, infoLeft - (time.IsEmpty() && size.IsEmpty() ? 0 : space));

	// played part
	const int  played  = rtDur > 0 ? (int)(rtPos * rcItem.Width() / rtDur) : 0;
	const bool bFilled = bCurrent && s.nPlaylistRowStyle == PLAYLIST_ROW_FILLED;
	const int  playedX = rcItem.left + played;
	const int  scale   = m_pMainFrame->ScaleY(100);
	const bool bRoom   = infoLeft - nameRight > space * 3; // for the heartbeat

	if (bFilled) {
		dc.FillSolidRect(rcItem.left, rcItem.top, played, rcItem.Height(), s.clrAccent);
		if (bPlaying && bRoom) {
			CBeatLine::line_t line;
			line.rect.SetRect(nameRight + space / 2, rcItem.top, std::min(playedX, infoLeft - space / 2) - m_pMainFrame->ScaleX(2), rcItem.bottom);
			line.color = ContrastTextColor(s.clrAccent);
			line.width = 18;
			m_pMainFrame->m_beatLine.Draw(dc, scale, line);
		}
	} else if (bCurrent) {
		const int thickness = std::max(m_pMainFrame->ScaleY(1), 1);
		const int margin    = m_pMainFrame->ScaleY(2);
		dc.FillSolidRect(playedX, rcItem.bottom - margin - thickness, rcItem.right - playedX, thickness, BlendColor(back, white, 18));
		CBeatLine::line_t line;
		line.rect.SetRect(rcItem.left, rcItem.top, playedX, rcItem.bottom);
		line.baseline = 100 - (margin * 2 + thickness) * 50 / std::max(rcItem.Height(), 1);
		line.space.SetRect(nameRight, 0, bRoom ? infoLeft : nameRight + 1, 0);
		line.color = s.clrAccent;
		line.width = 18;
		line.opacityLeft   = 45;
		line.opacityMiddle = 60;
		line.opacityRight  = 100;
		m_pMainFrame->m_beatLine.Draw(dc, scale, line);
	}

	if (hIcon) {
		DrawIconEx(dc, rcItem.left + padding, rcItem.top + (rcItem.Height() - iconSize) / 2, hIcon, iconSize, iconSize, 0, nullptr, DI_NORMAL);
	}

	// texts, they have another color on the filled part
	auto DrawTexts = [&](const CRect& rcClip, const COLORREF nameColor, const COLORREF timeColor) {
		const int state = dc.SaveDC();
		dc.IntersectClipRect(rcClip);
		CRect rcName(nameLeft, rcItem.top, nameRight, rcItem.bottom);
		dc.SetTextColor(nameColor);
		dc.DrawTextW(name, &rcName, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
		dc.SetTextColor(timeColor);
		if (!size.IsEmpty()) {
			CRect rcSize(sizeLeft, rcItem.top, rcItem.right, rcItem.bottom);
			dc.DrawTextW(size, &rcSize, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		}
		if (!time.IsEmpty()) {
			CRect rcTime(timeLeft, rcItem.top, rcItem.right, rcItem.bottom);
			dc.DrawTextW(time, &rcTime, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
		}
		dc.RestoreDC(state);
	};

	if (bFilled && played > 0) {
		const COLORREF ink = ContrastTextColor(s.clrAccent);
		DrawTexts(CRect(rcItem.left, rcItem.top, playedX, rcItem.bottom), ink, ink);
		DrawTexts(CRect(playedX, rcItem.top, rcItem.right, rcItem.bottom), white, white);
	} else if (bCurrent) {
		DrawTexts(rcItem, s.clrAccent, white);
	} else {
		const COLORREF text = BlendColor(white, back, pli.m_bInvalid ? 65 : 12);
		DrawTexts(rcItem, text, BlendColor(white, back, pli.m_bInvalid ? 65 : 45));
	}

	dc.RestoreDC(saved);
}

void CPlayerPlaylistBar::RefreshList()
{
	if (m_list.m_hWnd) {
		m_list.Invalidate();
	}
}

void CPlayerPlaylistBar::UpdateCurrentRow()
{
	if (!m_hWnd || !IsWindowVisible() || m_bEdit || m_bDragging || m_bDrawDragImage
			|| !AfxGetAppSettings().bUseDarkTheme
			|| m_nCurPlayListIndex >= m_tabs.size() || GetCurTab().id != m_nCurPlaybackListId) {
		return;
	}

	POSITION pos = curPlayList.GetPos();
	if (!pos) {
		return;
	}
	if (!m_collapsedGroups.empty() && IsGrouped() && m_collapsedGroups.count(GetGroupIndex(curPlayList.GetAt(pos)))) {
		return; // the item is not in the list
	}
	if (FindPos(m_nCurrentRow) != pos) {
		m_nCurrentRow = FindItem(pos);
	}
	CRect rc, rcClient;
	if (m_nCurrentRow < 0 || !m_list.GetItemRect(m_nCurrentRow, &rc, LVIR_BOUNDS)) {
		return;
	}
	m_list.GetClientRect(&rcClient);
	if (rc.IsRectEmpty() || !rcClient.IntersectRect(rcClient, rc)) {
		return;
	}

	// during a pause only a change of the position is visible
	const int state = (int)(m_pMainFrame->m_wndSeekBar.GetPosReal() / (UNITS / 10));
	if (m_pMainFrame->GetMediaState() != State_Running && state == m_currentRowState) {
		return;
	}
	m_currentRowState = state;

	// The row is drawn directly, because a repaint of the list also calculates its layout.
	CClientDC dc(&m_list);
	CDC mdc;
	mdc.CreateCompatibleDC(&dc);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height());
	CBitmap* pOldBitmap = mdc.SelectObject(&bitmap);
	DrawThemeRow(mdc, CRect(0, 0, rc.Width(), rc.Height()), m_nCurrentRow);
	dc.BitBlt(rc.left, rc.top, rc.Width(), rc.Height(), &mdc, 0, 0, SRCCOPY);
	mdc.SelectObject(pOldBitmap);
}

void CPlayerPlaylistBar::OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct)
{
	if (nIDCtl != IDC_PLAYLIST) {
		if (!nIDCtl && lpDrawItemStruct->CtlType == ODT_MENU && AfxGetAppSettings().bUseDarkTheme && AfxGetAppSettings().bDarkMenu) {
			CMenuEx::DrawItem(lpDrawItemStruct);
			return;
		}

		__super::OnDrawItem(nIDCtl, lpDrawItemStruct);
		return;
	}

	const int nItem = lpDrawItemStruct->itemID;
	const CRect& rcItem = lpDrawItemStruct->rcItem;
	CRect rcText(rcItem);

	POSITION pos = FindPos(nItem);
	if (!pos) {
		if (GetHeaderGroup(nItem) >= 0) {
			DrawGroupHeader(*CDC::FromHandle(lpDrawItemStruct->hDC), rcItem, nItem);
		}
		return;
	}

	const CAppSettings& s = AfxGetAppSettings();
	const auto bSelected = pos == curPlayList.GetPos();
	const CPlaylistItem& pli = curPlayList.GetAt(pos);

	CDC* pDC = CDC::FromHandle(lpDrawItemStruct->hDC);
	if (s.bUseDarkTheme && !m_bDrawDragImage) {
		DrawThemeRow(*pDC, rcItem, nItem);
		return;
	}
	int oldDC = pDC->SaveDC();

	if (!!m_list.GetItemState(nItem, LVIS_SELECTED)) {
		if (s.bUseDarkTheme) {
			GRADIENT_RECT gr = { 0, 1 };
			tvSelected[0].x = rcItem.left; tvSelected[0].y = rcItem.top;
			tvSelected[1].x = rcItem.right; tvSelected[1].y = rcItem.bottom;
			pDC->GradientFill(tvSelected, 2, &gr, 1, GRADIENT_FILL_RECT_V);
			pDC->Draw3dRect(rcItem, m_crAvtiveItem3dRectTopLeft, m_crAvtiveItem3dRectBottomRight);
		}
		else {
			FillRect(pDC->m_hDC, rcItem, CBrush(0x00F1DACC));
			pDC->SetBkColor(0x00F1DACC);
			FrameRect(pDC->m_hDC, rcItem, CBrush(0xC56A31));
		}
	} else {
		if (s.bUseDarkTheme) {
			GRADIENT_RECT gr = { 0, 1 };
			tvNormal[0].x = rcItem.left; tvNormal[0].y = rcItem.top;
			tvNormal[1].x = rcItem.right; tvNormal[1].y = rcItem.bottom;
			pDC->GradientFill(tvNormal, 2, &gr, 1, GRADIENT_FILL_RECT_V);
		}
		else {
			FillRect(pDC->m_hDC, rcItem, CBrush(m_crBackground));
			pDC->SetBkColor(m_crBackground);
		}
	}

	// the item being played is filled with the accent color
	const bool bAccentFill = s.bUseDarkTheme && bSelected && !pli.m_bInvalid && !m_bDrawDragImage;
	if (bAccentFill) {
		pDC->FillSolidRect(rcItem, s.clrAccent);
		if (!!m_list.GetItemState(nItem, LVIS_SELECTED)) {
			pDC->Draw3dRect(rcItem, m_crTS, m_crTS);
		}
		pDC->SetBkMode(TRANSPARENT);
	}

	if (s.bUseDarkTheme && m_bDrawDragImage) {
		FillRect(pDC->m_hDC, rcItem, CBrush(m_crDragImage));
		pDC->SetBkColor(m_crDragImage);
	}

	COLORREF textcolor = bSelected ? 0xFF : 0;

	if (s.bUseDarkTheme) {
		textcolor = bAccentFill ? ContrastTextColor(s.clrAccent) : bSelected ? m_crActiveItem : (!!m_list.GetItemState(nItem, LVIS_SELECTED) ? m_crSelectedItem : m_crNormalItem);
	}

	if (pli.m_bInvalid) {
		textcolor |= 0xA0A0A0;
	}

	pDC->SetTextColor(textcolor);

	CString time = m_list.GetItemText(nItem, COL_TIME);
	if (time.GetLength()) {
		if (pli.m_position > 0 && !pli.m_bInvalid) {
			// show where the playback was left, if there is enough room
			const CString timepos = ReftimeToString2(pli.m_position) + L" / " + time;
			if ((3 + pDC->GetTextExtent(timepos).cx + 3) < rcItem.Width() / 2) {
				time = timepos;
			}
		}
		CSize timesize = pDC->GetTextExtent(time);
		if ((3 + timesize.cx + 3) < rcItem.Width() / 2) {
			CRect rc(rcItem);
			rc.left = rc.right - (3 + timesize.cx + 3);
			pDC->DrawTextW(time, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

			rcText.right -= (timesize.cx + 6);
		}
	}

	CString fmt, file;
	fmt.Format(L"%%0%dd. %%s", (int)log10(0.1 + curPlayList.GetCount()) + 1);
	file.Format(fmt, nItem + 1, m_list.GetItemText(nItem, COL_NAME));

	int offset = 0;
	if (GetCurTab().type == PL_EXPLORER) {
		file = m_list.GetItemText(nItem, COL_NAME);
		const int w = rcItem.Height() - 4;

		bool bfsFolder = false;
		if (LastChar(file) == L'<') {
			file = L"[..]";
			bfsFolder = true;
		}
		else if (LastChar(file) == L'>'){
			file.TrimRight(L'>');
			file = L"[" + file + L"]";
			bfsFolder = true;
		}

		HICON hIcon = nullptr;
		if (bfsFolder) { // draw Folder Icon
			hIcon = w > 24 ? m_icons_large[L"_folder_"].get() : m_icons[L"_folder_"].get();
		}
		else { // draw Files Icon
			CString path;
			if (POSITION pos = FindPos(nItem); pos) {
				const CPlaylistItem& pli = curPlayList.GetAt(pos);
				if (pli.m_fi.Valid()) {
					path = pli.m_fi.GetPath();
				}
			}

			auto ext = GetFileExt(path).MakeLower();
			if (ext.IsEmpty() && LastChar(path) == L':') {
				ext = path;
			}

			hIcon = w > 24 ? m_icons_large[ext].get() : m_icons[ext].get();
		}

		DrawIconEx(pDC->m_hDC, rcItem.left + 2, rcItem.top + 2, hIcon, w, w, 0, nullptr, DI_NORMAL);

		offset = rcItem.Height();
	}

	rcText.left += (3 + offset);
	rcText.right -= 6;
	pDC->DrawTextW(file, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);

	pDC->RestoreDC(oldDC);
}

BOOL CPlayerPlaylistBar::OnPlayPlay(UINT nID)
{
	m_list.Invalidate();
	return FALSE;
}

void CPlayerPlaylistBar::DropFiles(std::list<CString>& slFiles)
{
	if (GetCurTab().type == PL_EXPLORER) {
		return;
	}

	SetForegroundWindow();
	m_list.SetFocus();

	if (!m_pMainFrame->ParseDirs(slFiles)) {
		return;
	}

	Append(slFiles, true);
}

void CPlayerPlaylistBar::OnBeginDrag(NMHDR* pNMHDR, LRESULT* pResult)
{
	if (GetCurTab().type == PL_EXPLORER || IsGrouped()) { // the groups set the order
		return;
	}

	ModifyStyle(WS_EX_ACCEPTFILES, 0);

	m_nDragIndex = ((LPNMLISTVIEW)pNMHDR)->iItem;

	UINT nSelected = m_list.GetSelectedCount();
	m_DragIndexes.clear();
	m_DragIndexes.reserve(nSelected);

	int nItem = -1;
	bool valid = false;
	for (UINT i = 0; i < nSelected; i++) {
		nItem = m_list.GetNextItem(nItem, LVNI_SELECTED);
		m_DragIndexes.emplace_back(nItem);
		if (nItem == m_nDragIndex) {
			valid = true;
		}
	}

	if (!valid) {
		ASSERT(0);
		m_DragIndexes.resize(1);
		m_DragIndexes.front() = m_nDragIndex;
	}

	const auto& s = AfxGetAppSettings();

	m_bDrawDragImage = true;
	CPoint p;
	m_pDragImage = m_list.CreateDragImageEx(&p);
	m_bDrawDragImage = false;

	CPoint p2 = ((LPNMLISTVIEW)pNMHDR)->ptAction;

	m_pDragImage->BeginDrag(0, p2 - p);
	m_pDragImage->DragEnter(GetDesktopWindow(), ((LPNMLISTVIEW)pNMHDR)->ptAction);

	m_bDragging = TRUE;
	m_nDropIndex = -1;

	SetCapture();
}

void CPlayerPlaylistBar::OnMouseMove(UINT nFlags, CPoint point)
{
	TRACKMOUSEEVENT tme;
	tme.cbSize = sizeof(tme);
	tme.hwndTrack = GetSafeHwnd();
	tme.dwFlags = TME_LEAVE;
	TrackMouseEvent(&tme);

	TDrawBar();

	if (m_bDragging) {
		m_ptDropPoint = point;
		ClientToScreen(&m_ptDropPoint);

		m_pDragImage->DragMove(m_ptDropPoint);
		m_pDragImage->DragShowNolock(FALSE);

		const auto CWnd = WindowFromPoint(m_ptDropPoint);
		if (CWnd && CWnd->GetSafeHwnd() == m_list.GetSafeHwnd()) {
			CWnd->ScreenToClient(&m_ptDropPoint);

			m_pDragImage->DragShowNolock(TRUE);

			int iOverItem = m_list.HitTest(m_ptDropPoint);
			int iTopItem = m_list.GetTopIndex();
			int iBottomItem = m_list.GetBottomIndex();

			if (iOverItem == iTopItem && iTopItem != 0) { // top of list
				SetTimer(1, 100, nullptr);
			} else {
				KillTimer(1);
			}

			if ((iOverItem >= iBottomItem && iBottomItem != (m_list.GetItemCount() - 1))) { // bottom of list
				SetTimer(2, 100, nullptr);
			} else {
				KillTimer(2);
			}
		} else {
			m_pDragImage->DragShowNolock(TRUE);
			KillTimer(1);
			KillTimer(2);
		}
	}

	__super::OnMouseMove(nFlags, point);
}

void CPlayerPlaylistBar::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == TIMER_REGROUP) {
		Regroup();
		return;
	}

	int iTopItem = m_list.GetTopIndex();
	int iBottomItem = iTopItem + m_list.GetCountPerPage() - 1;

	if (m_bDragging) {
		m_pDragImage->DragShowNolock(FALSE);

		if (nIDEvent == 1) {
			m_list.EnsureVisible(iTopItem - 1, false);
			m_list.UpdateWindow();
			if (m_list.GetTopIndex() == 0) {
				KillTimer(1);
			}
		} else if (nIDEvent == 2) {
			m_list.EnsureVisible(iBottomItem + 1, false);
			m_list.UpdateWindow();
			if (m_list.GetBottomIndex() == (m_list.GetItemCount() - 1)) {
				KillTimer(2);
			}
		}

		m_pDragImage->DragShowNolock(TRUE);
	}

	__super::OnTimer(nIDEvent);
}

void CPlayerPlaylistBar::OnLButtonDblClk(UINT nFlags, CPoint point)
{
	CRect rcBar;
	GetClientRect(&rcBar);

	bool bTitle = point.y < GetHeaderHeight();
	for (const auto& button : m_tab_buttons) {
		bTitle = bTitle && !button.r.PtInRect(point);
	}
	for (const auto& tab : m_tabs) {
		bTitle = bTitle && !tab.r.PtInRect(point);
	}
	if (!rcBar.PtInRect(point) || bTitle) {
		__super::OnLButtonDblClk(nFlags, point);
	}
}

void CPlayerPlaylistBar::OnLButtonDown(UINT nFlags, CPoint point)
{
	CRect rcBar;
	GetClientRect(&rcBar);

	if (!rcBar.PtInRect(point)) {
		__super::OnLButtonDown(nFlags, point);
	}

	int button = -1;
	for (int i = 0; i < BUTTON_COUNT; i++) {
		if (m_tab_buttons[i].bVisible && m_tab_buttons[i].r.PtInRect(point)) {
			button = i;
		}
	}
	if (button == MENU) {
		TOnMenu();
		return;
	} else if (button == ADD_FOLDER) {
		OnAddFolder();
		return;
	} else if (button == CLEAR) {
		OnClear();
		return;
	} else if (button == CLOSE) {
		m_pMainFrame->PostMessageW(WM_COMMAND, ID_VIEW_PLAYLIST);
		return;
	} else if (button == NEW_TAB) {
		TOnNewTab();
		return;
	} else if (button == SEARCH) {
		auto& s = AfxGetAppSettings();
		s.bShowPlaylistSearchBar = !s.bShowPlaylistSearchBar;
		ResizeListColumn();
		TCalcLayout();
		TCalcREdit();
		RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
		if (s.bShowPlaylistSearchBar) {
			m_FilterEdit.SetFocus();
		}
		return;
	} else if (point.y < GetHeaderHeight()) {
		if (m_tab_buttons[RIGHT].bVisible && m_tab_buttons[RIGHT].r.PtInRect(point)) {
			TSetOffset();
			TCalcLayout();
			TDrawBar();
		} else if (m_tab_buttons[LEFT].bVisible && m_tab_buttons[LEFT].r.PtInRect(point)) {
			TSetOffset(true);
			TCalcLayout();
			TDrawBar();
		} else {
			for (size_t i = 0; i < m_tabs.size(); i++) {
				if (TIsOverTab(i, point)) {
					if (m_tabs[i].rcClose.PtInRect(point)) {
						TDeleteTab(i);
					} else if (i != m_nCurPlayListIndex) {
						TSwitchTab(i);
						// the video of this playlist continues if the one of another playlist is played
						const auto state = m_pMainFrame->GetLoadState();
						if ((state == MLS_LOADED || state == MLS_LOADING) && GetCurTab().type == PL_BASIC
								&& GetCurTab().id != m_nCurPlaybackListId && !curPlayList.IsEmpty()) {
							if (!curPlayList.GetPos()) {
								curPlayList.SetPos(curPlayList.GetHeadPosition());
							}
							m_pMainFrame->OpenCurPlaylistItem();
						}
					}
					return;
				}
			}
			// the empty part of the title moves the playlist
			__super::OnLButtonDown(nFlags, point);
			return;
		}
	}
	m_list.SetFocus();
}

void CPlayerPlaylistBar::OnLButtonUp(UINT nFlags, CPoint point)
{
	if (m_bDragging) {
		::ReleaseCapture();

		m_bDragging = FALSE;
		m_pDragImage->DragLeave(GetDesktopWindow());
		m_pDragImage->EndDrag();

		delete m_pDragImage;
		m_pDragImage = nullptr;

		KillTimer(1);
		KillTimer(2);

		CPoint pt(point);
		ClientToScreen(&pt);

		if (WindowFromPoint(pt) == &m_list) {
			DropItemOnList();
		}
	}

	ModifyStyle(0, WS_EX_ACCEPTFILES);

	__super::OnLButtonUp(nFlags, point);
}

void CPlayerPlaylistBar::DropItemOnList()
{
	m_ptDropPoint.y += 10;
	m_nDropIndex = m_list.HitTest(CPoint(10, m_ptDropPoint.y));

	if (m_nDropIndex == m_nDragIndex || m_DragIndexes.empty()) {
		return;
	}
	if (m_nDropIndex < 0) {
		m_nDropIndex = m_list.GetItemCount();
	}

	WCHAR szLabel[MAX_PATH];
	LVITEMW lvi = {};
	lvi.stateMask = LVIS_DROPHILITED | LVIS_FOCUSED | LVIS_SELECTED;
	lvi.pszText = szLabel;
	lvi.cchTextMax = MAX_PATH;

	const int nColumnCount = ((CHeaderCtrl*)m_list.GetDlgItem(0))->GetItemCount();

	int dropIdx = m_nDropIndex;
	// copy dragged items to new positions
	for (const auto& dragIdx : m_DragIndexes) {
		lvi.mask = LVIF_TEXT | LVIF_IMAGE | LVIF_STATE | LVIF_PARAM;
		lvi.iItem = dragIdx;
		lvi.iSubItem = 0;
		m_list.GetItem(&lvi);

		lvi.iItem = dropIdx;
		m_list.InsertItem(&lvi);

		// update m_DragIndexes
		for (auto& idx : m_DragIndexes) {
			if (idx >= dropIdx) {
				idx += 1;
			}
		}

		// copy data from other columns
		for (int col = 1; col < nColumnCount; col++) {
			lvi.mask = LVIF_TEXT;
			wcscpy_s(lvi.pszText, MAX_PATH, (LPCWSTR)(m_list.GetItemText(dragIdx, col)));
			lvi.iSubItem = col;
			m_list.SetItem(&lvi);
		}

		dropIdx++;
	}

	// delete dragged items in old positions
	for (int i = (int)m_DragIndexes.size()-1; i >= 0; --i) {
		m_list.DeleteItem(m_DragIndexes[i]);
	}

	std::vector<CPlaylistItem> pli_tmp;
	pli_tmp.reserve(m_list.GetItemCount());

	UINT id = (UINT)-1;
	for (int i = 0; i < m_list.GetItemCount(); i++) {
		POSITION pos = (POSITION)m_list.GetItemData(i);
		CPlaylistItem& pli = curPlayList.GetAt(pos);
		pli_tmp.emplace_back(pli);
		if (pos == curPlayList.GetPos()) {
			id = pli.m_id;
		}
	}
	curPlayList.RemoveAll();

	for (size_t i = 0; i < pli_tmp.size(); i++) {
		CPlaylistItem& pli = pli_tmp[i];
		curPlayList.AddTail(pli);
		if (pli.m_id == id) {
			curPlayList.SetPos(curPlayList.GetTailPosition());
		}
		m_list.SetItemData((int)i, (DWORD_PTR)curPlayList.GetTailPosition());
	}

	ResizeListColumn();
}

BOOL CPlayerPlaylistBar::OnToolTipNotify(UINT id, NMHDR* pNMHDR, LRESULT* pResult)
{
	TOOLTIPTEXTW* pTTT = (TOOLTIPTEXTW*)pNMHDR;

	if ((HWND)pTTT->lParam != m_list.m_hWnd || !AfxGetAppSettings().bShowPlaylistTooltip) {
		return FALSE;
	}

	const int row = ((pNMHDR->idFrom - 1) >> 10) & 0x3fffff;
	const int col = (pNMHDR->idFrom - 1) & 0x3ff;

	if (row < 0 || !FindPos(row) || col == COL_TIME) {
		return FALSE;
	}

	const CPlaylistItem& pli = curPlayList.GetAt(FindPos(row));

	static CString strTipText; // static string
	strTipText.Empty();

	strTipText = pli.m_fi.GetPath();
	if (pli.m_bDirectory) {
		strTipText.TrimRight(L"<>");
	}
	for (const auto& fi : pli.m_auds) {
		strTipText += L"\n" + fi.GetPath();
	}

	if (pli.m_type == CPlaylistItem::device) {
		if (pli.m_vinput >= 0) {
			strTipText.AppendFormat(L"\nVideo Input %d", pli.m_vinput);
		}
		if (pli.m_vchannel >= 0) {
			strTipText.AppendFormat(L"\nVideo Channel %d", pli.m_vchannel);
		}
		if (pli.m_ainput >= 0) {
			strTipText.AppendFormat(L"\nAudio Input %d", pli.m_ainput);
		}
	} else {
		if (PathIsURLW(strTipText)) {
			EllipsisURL(strTipText, 300);
		} else {
			EllipsisPath(strTipText, 300);
		}
	}

	::SendMessageW(pNMHDR->hwndFrom, TTM_SETMAXTIPWIDTH, 0, (LPARAM)(INT)800);

	static auto wndStyle = ::GetWindowLongPtrW(pNMHDR->hwndFrom, GWL_STYLE);
	if ((wndStyle & TTS_NOPREFIX) == 0) {
		wndStyle |= TTS_NOPREFIX;
		::SetWindowLongPtrW(pNMHDR->hwndFrom, GWL_STYLE, wndStyle);
	}

	pTTT->lpszText = (LPWSTR)strTipText.GetString();

	*pResult = 0;

	return TRUE;
}

void CPlayerPlaylistBar::OnContextMenu(CWnd* /*pWnd*/, CPoint p)
{
	if (bTMenuPopup) {
		return;
	}

	CRect rcBar;
	GetClientRect(&rcBar);
	CRect rcFooter(rcBar);
	rcFooter.top = rcFooter.bottom - GetFooterHeight();
	rcBar.bottom = rcBar.top + GetHeaderHeight();

	CPoint pt;
	GetCursorPos(&pt);
	ScreenToClient(&pt);

	if (rcBar.PtInRect(pt) || rcFooter.PtInRect(pt)) {
		for (size_t i = 0; i < m_tabs.size(); i++) {
			if (TIsOverTab(i, pt)) {
				TOnTabMenu(i);
				return;
			}
		}
		TOnMenu(true);
		return;
	}
	//else if (WindowFromPoint(pt) == &m_list) {
	//
	//}

	if (p.x == -1 && p.y == -1 && m_list.GetSelectedCount()) {
		// hack for the menu invoked with the VK_APPS key
		POSITION pos = m_list.GetFirstSelectedItemPosition();
		int nItem = m_list.GetNextSelectedItem(pos);
		RECT r;
		if (m_list.GetItemRect(nItem, &r, LVIR_LABEL)) {
			p.x = r.left;
			p.y = r.bottom;
			m_list.ClientToScreen(&p);
		}
	}

	auto& curTab = GetCurTab();

	LVHITTESTINFO lvhti;
	lvhti.pt = p;
	m_list.ScreenToClient(&lvhti.pt);
	m_list.SubItemHitTest(&lvhti);

	POSITION pos = FindPos(lvhti.iItem);

	ItemType item_type = IT_NONE;
	CString sCurrentPath;

	if (pos) {
		CPlaylistItem& pli = curPlayList.GetAt(pos);
		if (pli.m_fi.Valid()) {
			sCurrentPath = pli.m_fi.GetPath();

			if (curTab.type == PL_EXPLORER) {
				item_type = (ItemType)TGetPathType(sCurrentPath);
			}
			else if (::PathIsURLW(sCurrentPath)) {
				item_type = IT_URL;
			}
			else if (sCurrentPath == L"pipe://stdin") {
				item_type = IT_PIPE;
			}
			else if (::PathFileExistsW(sCurrentPath)) {
				item_type = IT_FILE;
			}
		}
	}
	const bool bOnItem = !!(lvhti.flags & LVHT_ONITEM);

	CMenu m;
	m.CreatePopupMenu();

	enum operation {
		M_OPEN = 1,
		M_ADD,
		M_REMOVE,
		M_DELETE,
		M_CLEAR,
		M_REMOVEMISSINGFILES,
		M_TOCLIPBOARD,
		M_FROMCLIPBOARD,
		M_SAVEAS,
		M_SORTBYNAME,
		M_SORTBYPATH,
		M_SORTBYDATE,
		M_SORTBYDATECREATED,
		M_SORTBYSIZE,
		M_SORTREVERSE,
		M_RANDOMIZE,
		M_SORTBYID, // restore
		M_SHUFFLE,
		M_REFRESH,
		M_OPENFOLDER,
		M_MEDIAINFO,
		M_SHOWTOOLTIP,
		M_SHOWSEARCHBAR,
		M_HIDEFULLSCREEN,
		M_NEXTONERROR,
		M_SKIPINVALID,
		M_DURATION
	};

	CAppSettings& s = AfxGetAppSettings();

	m.AppendMenuW(MF_STRING | (bOnItem ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_OPEN, ResStr(IDS_PLAYLIST_OPEN) + L"\tEnter");
	if (curTab.type == PL_BASIC) {
		m.AppendMenuW(MF_STRING | MF_ENABLED, M_ADD, ResStr(IDS_PLAYLIST_ADD));
		m.AppendMenuW(MF_STRING | (bOnItem ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_REMOVE, ResStr(IDS_PLAYLIST_REMOVE) + L"\tShift+Delete");
		m.AppendMenuW(MF_SEPARATOR);
		m.AppendMenuW(MF_STRING | (bOnItem ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_DELETE, ResStr(IDS_PLAYLIST_DELETE) + L"\tDelete");
		m.AppendMenuW(MF_SEPARATOR);
		m.AppendMenuW(MF_STRING | (curPlayList.GetCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_CLEAR, ResStr(IDS_PLAYLIST_CLEAR));
		m.AppendMenuW(MF_STRING | (curPlayList.GetCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_REMOVEMISSINGFILES, ResStr(IDS_PLAYLIST_REMOVEMISSINGFILES));
		m.AppendMenuW(MF_SEPARATOR);
	}
	m.AppendMenuW(MF_STRING | (m_list.GetSelectedCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_TOCLIPBOARD, ResStr(IDS_PLAYLIST_COPYTOCLIPBOARD) + L"\tCtrl+C");
	if (curTab.type == PL_EXPLORER) {
		const bool bReverse = !!(curTab.sort >> 8);
		const auto sort = (SORT)(curTab.sort & 0xF);

		m.AppendMenuW(MF_SEPARATOR);
		CMenu submenu2;
		submenu2.CreatePopupMenu();
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED | (sort == SORT::NAME ? (MFT_RADIOCHECK | MFS_CHECKED) : 0), M_SORTBYNAME, ResStr(IDS_PLAYLIST_SORTBYNAME));
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED | (sort == SORT::DATE ? (MFT_RADIOCHECK | MFS_CHECKED) : 0), M_SORTBYDATE, ResStr(IDS_PLAYLIST_SORTBYDATE));
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED | (sort == SORT::DATE_CREATED ? (MFT_RADIOCHECK | MFS_CHECKED) : 0), M_SORTBYDATECREATED, ResStr(IDS_PLAYLIST_SORTBYDATECREATED));
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED | (sort == SORT::SIZE ? (MFT_RADIOCHECK | MFS_CHECKED) : 0), M_SORTBYSIZE, ResStr(IDS_PLAYLIST_SORTBYSIZE));
		submenu2.AppendMenuW(MF_SEPARATOR);
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED | (bReverse ? MF_CHECKED : MF_UNCHECKED), M_SORTREVERSE, ResStr(IDS_PLAYLIST_SORTREVERSE));
		m.AppendMenuW(MF_STRING | MF_POPUP | (curPlayList.GetCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), (UINT_PTR)submenu2.Detach(), ResStr(IDS_PLAYLIST_SORT));
		m.AppendMenuW(MF_SEPARATOR);

		m.AppendMenuW(MF_STRING | MF_ENABLED, M_REFRESH, ResStr(IDS_PLAYLIST_EXPLORER_REFRESH));
		m.AppendMenuW(MF_SEPARATOR);
		m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bShufflePlaylistItems ? MF_CHECKED : MF_UNCHECKED), M_SHUFFLE, ResStr(IDS_PLAYLIST_SHUFFLE));
		m.AppendMenuW(MF_SEPARATOR);
	}
	else { // (curTab.type == PL_BASIC)
		m.AppendMenuW(MF_STRING | ((::IsClipboardFormatAvailable(CF_UNICODETEXT) || ::IsClipboardFormatAvailable(CF_HDROP)) ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_FROMCLIPBOARD, ResStr(IDS_PLAYLIST_PASTEFROMCLIPBOARD) + L"\tCtrl+V");
		m.AppendMenuW(MF_STRING | (curPlayList.GetCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_SAVEAS, ResStr(IDS_PLAYLIST_SAVEAS));
		m.AppendMenuW(MF_SEPARATOR);
		CMenu submenu2;
		submenu2.CreatePopupMenu();
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED, M_SORTBYNAME, ResStr(IDS_PLAYLIST_SORTBYLABEL));
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED, M_SORTBYPATH, ResStr(IDS_PLAYLIST_SORTBYPATH));
		submenu2.AppendMenuW(MF_STRING | MF_ENABLED, M_SORTREVERSE, ResStr(IDS_PLAYLIST_SORTREVERSE));
		m.AppendMenuW(MF_STRING | MF_POPUP | (curPlayList.GetCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), (UINT_PTR)submenu2.Detach(), ResStr(IDS_PLAYLIST_SORT));
		m.AppendMenuW(MF_STRING | (curPlayList.GetCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_RANDOMIZE, ResStr(IDS_PLAYLIST_RANDOMIZE));
		m.AppendMenuW(MF_STRING | (curPlayList.GetCount() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_SORTBYID, ResStr(IDS_PLAYLIST_RESTORE));
		m.AppendMenuW(MF_SEPARATOR);
		m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bShufflePlaylistItems ? MF_CHECKED : MF_UNCHECKED), M_SHUFFLE, ResStr(IDS_PLAYLIST_SHUFFLE));
		m.AppendMenuW(MF_SEPARATOR);
	}
	m.AppendMenuW(MF_STRING | (bOnItem && item_type == IT_FILE ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)), M_MEDIAINFO, L"MediaInfo");
	if (item_type == IT_FILE) {
		m.AppendMenuW(MF_STRING | MF_ENABLED, M_OPENFOLDER, ResStr(IDS_PLAYLIST_OPENFOLDER));
	}
	m.AppendMenuW(MF_SEPARATOR);
	m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bShowPlaylistTooltip ? MF_CHECKED : MF_UNCHECKED), M_SHOWTOOLTIP, ResStr(IDS_PLAYLIST_SHOWTOOLTIP));
	m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bShowPlaylistSearchBar ? MF_CHECKED : MF_UNCHECKED), M_SHOWSEARCHBAR, ResStr(IDS_PLAYLIST_SHOWSEARCHBAR));
	m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bHidePlaylistFullScreen ? MF_CHECKED : MF_UNCHECKED), M_HIDEFULLSCREEN, ResStr(IDS_PLAYLIST_HIDEFS));
	m.AppendMenuW(MF_SEPARATOR);
	m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bPlaylistNextOnError ? MF_CHECKED : MF_UNCHECKED), M_NEXTONERROR, ResStr(IDS_PLAYLIST_NEXTONERROR));
	m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bPlaylistSkipInvalid ? MF_CHECKED : MF_UNCHECKED), M_SKIPINVALID, ResStr(IDS_PLAYLIST_SKIPINVALID));

	if (curTab.type == PL_BASIC) {
		m.AppendMenuW(MF_SEPARATOR);
		m.AppendMenuW(MF_STRING | MF_ENABLED | (s.bPlaylistDetermineDuration ? MF_CHECKED : MF_UNCHECKED), M_DURATION, ResStr(IDS_PLAYLIST_DETERMINEDURATION));
	}

	m_pMainFrame->SetColorMenu(m);

	int nID = (int)m.TrackPopupMenu(TPM_LEFTBUTTON | TPM_RETURNCMD, p.x, p.y, this);

	switch (nID) {
		case M_OPEN:
			if (!TNavigate()) {
				curPlayList.SetPos(pos);
				m_list.Invalidate();
				m_pMainFrame->OpenCurPlaylistItem();
			}
			break;
		case M_ADD:
			if (curTab.type == PL_BASIC) {
				if (m_pMainFrame->GetPlaybackMode() == PM_CAPTURE) {
					m_pMainFrame->AddCurDevToPlaylist();
					curPlayList.SetPos(curPlayList.GetTailPosition());
				} else {
					CString filter;
					std::vector<CString> mask;
					s.m_Formats.GetFilter(filter, mask);

					DWORD dwFlags = OFN_EXPLORER | OFN_ENABLESIZING | OFN_HIDEREADONLY | OFN_ALLOWMULTISELECT | OFN_ENABLEINCLUDENOTIFY | OFN_NOCHANGEDIR;
					if (!s.bKeepHistory) {
						dwFlags |= OFN_DONTADDTORECENT;
					}

					COpenFileDialog fd(nullptr, nullptr, dwFlags, filter, this);
					if (fd.DoModal() == IDOK) {
						std::list<CString> fns;
						fd.GetFilePaths(fns);

						Append(fns, fns.size() > 1, nullptr);
					}
				}
			}
			break;
		case M_REMOVE:
		case M_DELETE:
			if (curTab.type == PL_BASIC) {
				std::vector<int> items;
				items.reserve(m_list.GetSelectedCount());
				POSITION pos = m_list.GetFirstSelectedItemPosition();
				while (pos) {
					items.emplace_back(m_list.GetNextSelectedItem(pos));
				}

				Remove(items, nID == M_DELETE);
			}
			break;
		case M_CLEAR:
			if (curTab.type == PL_BASIC) {
				if (Empty()) {
					CloseMedia();
				}
			}
			break;
		case M_REMOVEMISSINGFILES:
			RemoveMissingFiles();
			break;
		case M_SORTBYID:
			if (curTab.type == PL_BASIC) {
				SetGroupMode(PLAYLIST_GROUP_NONE, false);
				curPlayList.SortById();
				SetupList();
				SavePlaylist();
				EnsureVisible(curPlayList.GetPos(), true);
			}
			break;
		case M_SORTBYNAME:
			if (curTab.type == PL_EXPLORER) {
				const auto sort = (SORT)(curTab.sort & 0xF);
				if (sort != SORT::NAME) {
					const auto bReverse = curTab.sort >> 8;
					curTab.sort = (bReverse << 8) | SORT::NAME;
					TSaveSettings();
					TFillPlaylist();
				}
			}
			else { // (curTab.type == PL_BASIC)
				SetGroupMode(PLAYLIST_GROUP_NONE, false);
				curPlayList.SortByName();
				SetupList();
				SavePlaylist();
				EnsureVisible(curPlayList.GetPos(), true);
			}
			break;
		case M_SORTBYPATH:
			if (curTab.type == PL_BASIC) {
				SetGroupMode(PLAYLIST_GROUP_NONE, false);
				curPlayList.SortByPath();
				SetupList();
				SavePlaylist();
				EnsureVisible(curPlayList.GetPos(), true);
			}
			break;
		case M_SORTBYDATE:
			if (curTab.type == PL_EXPLORER) {
				const auto sort = (SORT)(curTab.sort & 0xF);
				if (sort != SORT::DATE) {
					const auto bReverse = curTab.sort >> 8;
					curTab.sort = (bReverse << 8) | SORT::DATE;
					TSaveSettings();
					TFillPlaylist();
				}
			}
			break;
		case M_SORTBYDATECREATED:
			if (curTab.type == PL_EXPLORER) {
				const auto sort = (SORT)(curTab.sort & 0xF);
				if (sort != SORT::DATE_CREATED) {
					const auto bReverse = curTab.sort >> 8;
					curTab.sort = (bReverse << 8) | SORT::DATE_CREATED;
					TSaveSettings();
					TFillPlaylist();
				}
			}
			break;
		case M_SORTBYSIZE:
			if (curTab.type == PL_EXPLORER) {
				const auto sort = (SORT)(curTab.sort & 0xF);
				if (sort != SORT::SIZE) {
					const auto bReverse = curTab.sort >> 8;
					curTab.sort = (bReverse << 8) | SORT::SIZE;
					TSaveSettings();
					TFillPlaylist();
				}
			}
			break;
		case M_SORTREVERSE:
			if (curTab.type == PL_EXPLORER) {
				const auto bReverse = curTab.sort >> 8;
				const auto sort = (SORT)(curTab.sort & 0xF);
				curTab.sort = (!bReverse << 8) | sort;
				TSaveSettings();
				TFillPlaylist();
			}
			else { // (curTab.type == PL_BASIC)
				SetGroupMode(PLAYLIST_GROUP_NONE, false);
				curPlayList.ReverseSort();
				SetupList();
				SavePlaylist();
				EnsureVisible(curPlayList.GetPos(), true);
			}
			break;
		case M_RANDOMIZE:
			if (curTab.type == PL_BASIC) {
				Randomize();
			}
			break;
		case M_TOCLIPBOARD:
			CopyToClipboard();
			break;
		case M_FROMCLIPBOARD:
			PasteFromClipboard();
			break;
		case M_SAVEAS: {
			if (curTab.type == PL_BASIC) {
				CSaveTextFileDialog fd(
					CP_UTF8, nullptr, nullptr,
					L"nimPlayer playlist (*.mpcpl)|*.mpcpl|Playlist (*.pls)|*.pls|Winamp playlist (*.m3u)|*.m3u|Windows Media playlist (*.asx)|*.asx||",
					this);

				fd.m_ofn.lpstrInitialDir = s.strLastSavedPlaylistDir;
				if (fd.DoModal() != IDOK) {
					break;
				}

				UINT encoding = fd.GetEncoding();
				if (encoding == CP_ASCII) {
					encoding = CP_ACP;
				}

				int idx = fd.m_pOFN->nFilterIndex;

				CStringW path(fd.GetPathName());
				CStringW base = GetFolderPath(path);
				s.strLastSavedPlaylistDir = GetAddSlash(base);

				if (GetFileExt(path).IsEmpty()) {
					switch (idx) {
					case 1:
						path.Append(L".mpcpl");
						break;
					case 2:
						path.Append(L".pls");
						break;
					case 3:
						path.Append(L".m3u");
						break;
					case 4:
						path.Append(L".asx");
						break;
					default:
						break;
					}
				}

				bool fRemovePath = true;

				pos = curPlayList.GetHeadPosition();
				while (pos && fRemovePath) {
					CPlaylistItem& pli = curPlayList.GetNext(pos);

					if (pli.m_type != CPlaylistItem::file) {
						fRemovePath = false;
					} else {
						{
							CStringW fpath = GetFolderPath(pli.m_fi);
							if (base != fpath) {
								fRemovePath = false;
							}
						}
						auto it_a = pli.m_auds.begin();
						while (it_a != pli.m_auds.end() && fRemovePath) {
							CStringW apath = GetFolderPath(*it_a++);
							if (base != apath) {
								fRemovePath = false;
							}
						}
						auto it_s = pli.m_subs.begin();
						while (it_s != pli.m_subs.end() && fRemovePath) {
							CStringW spath = GetFolderPath(*it_s++);
							if (base != spath) {
								fRemovePath = false;
							}
						}
					}
				}

				if (idx == 1) {
					SaveMPCPlayList(path, encoding, fRemovePath);
					break;
				}

				CTextFile f;
				if (!f.Save(path, encoding)) {
					break;
				}

				if (idx == 2) {
					f.WriteString(L"[playlist]\n");
				} else if (idx == 3) {
					f.WriteString(L"#EXTM3U\n");
				} else if (idx == 4) {
					f.WriteString(L"<ASX version = \"3.0\">\n");
				}

				pos = curPlayList.GetHeadPosition();
				CString str;
				int i;
				for (i = 0; pos; i++) {
					CPlaylistItem& pli = curPlayList.GetNext(pos);

					if (pli.m_type != CPlaylistItem::file) {
						continue;
					}

					CString fn = pli.m_fi;

					//if (fRemovePath) {
					//	fn = GetFileOnly(fn);
					//}
					LPCWSTR labelstr = (pli.m_label.GetLength() && !pli.m_autolabel) ? pli.m_label.GetString() : L"";

					switch (idx) {
					case 2:
						str.Format(L"File%d=%s\n", i + 1, fn.GetString());
						if (labelstr[0]) {
							str.AppendFormat(L"Title%d=%s\n", i + 1, labelstr);
						}
						if (pli.m_duration > 0) {
							str.AppendFormat(L"Length%d=%I64d\n", i + 1, (pli.m_duration + UNITS / 2) / UNITS);
						}
						break;
					case 3:
						str.Empty();
						if (labelstr[0] || pli.m_duration > 0) {
							str.AppendFormat(L"#EXTINF:%I64d,%s\n",
								pli.m_duration > 0 ? (pli.m_duration + UNITS / 2) / UNITS : -1LL,
								labelstr);
						}
						str.AppendFormat(L"%s\n", fn.GetString());
						break;
					case 4:
						str = L"<Entry>";
						if (labelstr[0]) {
							str.AppendFormat(L"<title>%s</title>", labelstr);
						}
						str.AppendFormat(L"<Ref href = \"%s\"/>", fn.GetString());
						str.Append(L"</Entry>\n");
						break;
					default:
						break;
					}
					f.WriteString(str.GetString());
				}

				if (idx == 2) {
					str.Format(L"NumberOfEntries=%d\n", i);
					f.WriteString(str.GetString());
					f.WriteString(L"Version=2\n");
				} else if (idx == 4) {
					f.WriteString(L"</ASX>\n");
				}
			}
		}
		break;
		case M_SHUFFLE:
			s.bShufflePlaylistItems = !s.bShufflePlaylistItems;
			break;
		case M_REFRESH:
			if (curTab.type == PL_EXPLORER) {
				CString selected_path;
				const auto focusedElement = TGetFocusedElement();
				POSITION pos = curPlayList.FindIndex(focusedElement);
				if (pos) {
					selected_path = curPlayList.GetAt(pos).m_fi.GetPath();
				}

				auto path = curPlayList.GetHead().m_fi.GetPath();
				if (LastChar(path) == L'<') {
					path.TrimRight(L'<');
					curPlayList.RemoveAll();
					if (::PathFileExistsW(path)) {
						TParseFolder(path);
					} else {
						TParseFolder(L".\\");
					}
				} else {
					curPlayList.RemoveAll();
					TParseFolder(L".\\");
				}

				Refresh();

				if (!SelectFileInPlaylist(selected_path)) {
					EnsureVisible(curPlayList.GetHeadPosition());
				}
			}
			break;
		case M_MEDIAINFO:
			{
				const auto nID = s.nLastFileInfoPage;
				s.nLastFileInfoPage = IDD_FILEMEDIAINFO;
				std::list<CString> files = { sCurrentPath };
				CPPageFileInfoSheet fileInfo(files, m_pMainFrame, m_pMainFrame, true);
				fileInfo.DoModal();
				s.nLastFileInfoPage = nID;
			}
			break;
		case M_OPENFOLDER:
			ShellExecuteW(nullptr, nullptr, L"explorer.exe", L"/select,\"" + sCurrentPath + L"\"", nullptr, SW_SHOWNORMAL);
			break;
		case M_SHOWTOOLTIP:
			s.bShowPlaylistTooltip = !s.bShowPlaylistTooltip;
			break;
		case M_SHOWSEARCHBAR:
			s.bShowPlaylistSearchBar = !s.bShowPlaylistSearchBar;
			ResizeListColumn();
			TCalcLayout();
			TCalcREdit();
			TDrawBar();
			TDrawSearchBar();
			break;
		case M_HIDEFULLSCREEN:
			s.bHidePlaylistFullScreen = !s.bHidePlaylistFullScreen;
			break;
		case M_NEXTONERROR:
			s.bPlaylistNextOnError = !s.bPlaylistNextOnError;
			break;
		case M_SKIPINVALID:
			s.bPlaylistSkipInvalid = !s.bPlaylistSkipInvalid;
			break;
		case M_DURATION:
			s.bPlaylistDetermineDuration = !s.bPlaylistDetermineDuration;
			break;
	}
}

void CPlayerPlaylistBar::OnLvnBeginlabeleditList(NMHDR* pNMHDR, LRESULT* pResult)
{
	if (GetHeaderGroup(reinterpret_cast<NMLVDISPINFO*>(pNMHDR)->item.iItem) >= 0) {
		*pResult = TRUE; // the name of a group cannot be changed
		return;
	}

	auto hwnd = (HWND)m_list.SendMessage(LVM_GETEDITCONTROL);
	if (::IsWindow(hwnd)) {
		m_bEdit = true;
	}
}

void CPlayerPlaylistBar::OnLvnEndlabeleditList(NMHDR* pNMHDR, LRESULT* pResult)
{
	NMLVDISPINFO* pDispInfo = reinterpret_cast<NMLVDISPINFO*>(pNMHDR);

	if (pDispInfo->item.pszText && FindPos(pDispInfo->item.iItem)) {
		CPlaylistItem& pli = curPlayList.GetAt((POSITION)m_list.GetItemData(pDispInfo->item.iItem));
		pli.m_label = pDispInfo->item.pszText;
		pli.m_autolabel = false;
		m_list.SetItemText(pDispInfo->item.iItem, 0, pDispInfo->item.pszText);
	}
	m_bEdit = false;

	*pResult = 0;
}

void CPlayerPlaylistBar::OnMeasureItem(int nIDCtl, LPMEASUREITEMSTRUCT lpMeasureItemStruct)
{
	if (!nIDCtl && lpMeasureItemStruct->CtlType == ODT_MENU && AfxGetAppSettings().bUseDarkTheme && AfxGetAppSettings().bDarkMenu) {
		CMenuEx::MeasureItem(lpMeasureItemStruct);
		return;
	}

	__super::OnMeasureItem(nIDCtl, lpMeasureItemStruct);
}

void CPlayerPlaylistBar::OnSetFocus(CWnd* pOldWnd)
{
	__super::OnSetFocus(pOldWnd);

	if (IsWindow(m_list.GetSafeHwnd())) {
		m_list.SetFocus();
	}
}

int CPlayerPlaylistBar::GetHeaderHeight() const
{
	return m_iTFontSize + m_pMainFrame->ScaleY(20);
}

int CPlayerPlaylistBar::GetFooterHeight() const
{
	return m_iTFontSize + m_pMainFrame->ScaleY(26);
}

void CPlayerPlaylistBar::TCalcLayout()
{
	CClientDC dc(this);
	CDC mdc;
	mdc.CreateCompatibleDC(&dc);
	mdc.SelectObject(&m_playingFont);

	CRect rcClient;
	GetClientRect(&rcClient);

	m_nLayoutWidth = rcClient.Width();

	CRect rcTabBar(rcClient);
	rcTabBar.bottom = rcTabBar.top + GetHeaderHeight();
	const int wButton = rcTabBar.Height();

	for (auto& button : m_tab_buttons) {
		button.bVisible = false;
		button.r.SetRectEmpty();
	}

	// a floating window has its own title
	int right = rcTabBar.right;
	if (!IsFloating()) {
		m_tab_buttons[CLOSE].bVisible = true;
		m_tab_buttons[CLOSE].r.SetRect(right - wButton, rcTabBar.top, right, rcTabBar.bottom);
		right -= wButton;
	}

	// buttons at the bottom
	const int footerHeight = GetFooterHeight();
	for (int i = MENU, x = rcClient.right - m_pMainFrame->ScaleX(4); i >= SEARCH; i--) {
		// the content of a folder tab cannot be cleared
		if (i == CLEAR && (m_nCurPlayListIndex >= m_tabs.size() || GetCurTab().type != PL_BASIC)) {
			continue;
		}
		m_tab_buttons[i].bVisible = true;
		m_tab_buttons[i].r.SetRect(x - footerHeight, rcClient.bottom - footerHeight, x, rcClient.bottom);
		x -= footerHeight;
	}

	// the button for a new tab is behind the last one
	const int wNewTab = wButton * 3 / 4;
	right -= wNewTab;

	m_rcTPage = rcTabBar;
	m_rcTPage.left += m_pMainFrame->ScaleX(6);
	m_rcTPage.right = std::max(right, (int)m_rcTPage.left);

	// long names are shortened before the tabs are scrolled
	std::vector<int> widths;
	int wTsSize = 0;
	for (int maxText = 150; maxText >= 60; maxText -= 10) {
		widths.clear();
		wTsSize = 0;
		for (size_t i = 0; i < m_tabs.size(); i++) {
			widths.emplace_back(TGetTabWidth(mdc, i, m_pMainFrame->ScaleX(i ? maxText : std::max(maxText, 90))));
			wTsSize += widths.back();
		}
		if (wTsSize <= m_rcTPage.Width()) {
			break;
		}
	}

	// the first tab always stays visible, the others are scrolled
	const int xMain = m_rcTPage.left;
	if (!widths.empty()) {
		m_rcTPage.left = std::min(m_rcTPage.left + widths[0], m_rcTPage.right);
	}

	const bool bArrows = m_tabs.size() > 1 && wTsSize - widths[0] > m_rcTPage.Width();
	if (bArrows) {
		const int wArrow = wButton / 2;
		m_tab_buttons[LEFT].bVisible = true;
		m_tab_buttons[RIGHT].bVisible = true;
		m_tab_buttons[LEFT].r.SetRect(m_rcTPage.left, rcTabBar.top, m_rcTPage.left + wArrow, rcTabBar.bottom);
		m_tab_buttons[RIGHT].r.SetRect(right - wArrow, rcTabBar.top, right, rcTabBar.bottom);
		m_rcTPage.left  += wArrow;
		m_rcTPage.right -= wArrow;
		if (m_rcTPage.right < m_rcTPage.left) {
			m_rcTPage.right = m_rcTPage.left;
		}
		for (size_t i = 1; i < widths.size(); i++) {
			widths[i] = std::min(widths[i], m_rcTPage.Width()); // the button to close it must be visible
		}
		m_cntOffset = std::clamp<size_t>(m_cntOffset, 1, m_tabs.size() - 1);
		// no empty space behind the last tab
		int rest = 0;
		for (size_t i = m_cntOffset; i < widths.size(); i++) {
			rest += widths[i];
		}
		while (m_cntOffset > 1 && rest + widths[m_cntOffset - 1] <= m_rcTPage.Width()) {
			rest += widths[--m_cntOffset];
		}
	} else {
		m_cntOffset = 0;
	}

	int x = m_rcTPage.left;
	for (size_t i = 1; i < m_cntOffset; i++) {
		x -= widths[i];
	}
	for (size_t i = 0; i < m_tabs.size(); i++) {
		auto& tab = m_tabs[i];
		tab.rcClose.SetRectEmpty();
		if (i == 0) {
			tab.r.SetRect(xMain, rcTabBar.top, xMain + widths[i], rcTabBar.bottom);
		} else {
			tab.r.SetRect(x, rcTabBar.top, x + widths[i], rcTabBar.bottom);
			x += widths[i];
			tab.rcClose.SetRect(tab.r.right - m_iTFontSize - m_pMainFrame->ScaleX(14), tab.r.top, tab.r.right - m_pMainFrame->ScaleX(4), tab.r.bottom);
		}
	}

	m_tab_buttons[NEW_TAB].bVisible = true;
	m_tab_buttons[NEW_TAB].r.SetRect(0, rcTabBar.top, wNewTab, rcTabBar.bottom);
	m_tab_buttons[NEW_TAB].r.OffsetRect(bArrows ? right : x, 0);
	TUpdateToolTips();

	mdc.DeleteDC();

	CRect rcWindow;
	GetWindowRect(&rcWindow);
	// independent of the names, otherwise the playlist changes its size with the tabs
	const int width = std::max(m_pMainFrame->ScaleX(320), footerHeight * 5) + (rcWindow.Width() - rcClient.Width()) * 2;
	const CSize cz(width + (SysVersion::IsWin8orLater() ? m_pMainFrame->GetSystemMetricsDPI(SM_CXVSCROLL) : SM_CXVSCROLL),
				   rcTabBar.Height() * 2 + footerHeight + (AfxGetAppSettings().bShowPlaylistSearchBar ? m_nSearchBarHeight * 2 : 0));
	m_szMinFloat = m_szMinHorz = m_szMinVert = m_szFixedFloat = cz;
}

void CPlayerPlaylistBar::TCalcREdit()
{
	if (IsWindow(m_FilterEdit.GetSafeHwnd())) {
		m_FilterEdit.ShowWindow(AfxGetAppSettings().bShowPlaylistSearchBar ? SW_SHOWNA : SW_HIDE);
	}
	if (IsWindow(m_FilterEdit.GetSafeHwnd()) && AfxGetAppSettings().bShowPlaylistSearchBar) {
		CRect rcTabBar;
		GetClientRect(&rcTabBar);

		CRect rc(rcTabBar);
		rc.DeflateRect(m_pMainFrame->ScaleX(8), 1);
		rc.bottom -= GetFooterHeight();
		rc.top = rc.bottom - m_nSearchBarHeight + 2;
		m_FilterEdit.MoveWindow(rc.left, rc.top, rc.Width(), rc.Height());
	}
}

void CPlayerPlaylistBar::TIndexHighighted()
{
	CPoint p;
	GetCursorPos(&p);
	ScreenToClient(&p);

	m_tab_idx = -1;
	m_button_idx = -1;
	m_bOverTabClose = false;
	for (size_t i = 0; i < m_tabs.size(); i++) {
		if (TIsOverTab(i, p)) {
			m_tab_idx = i;
			m_bOverTabClose = m_tabs[i].rcClose.PtInRect(p);
			return;
		}
	}
	for (size_t i = 0; i < std::size(m_tab_buttons); i++) {
		if (m_tab_buttons[i].bVisible && m_tab_buttons[i].r.PtInRect(p)) {
			m_button_idx = i;
			return;
		}
	}
}

void CPlayerPlaylistBar::TDrawBar()
{
	if (!IsWindowVisible()) {
		return;
	}
	CRect rcClient;
	GetClientRect(&rcClient);
	if (rcClient.Width() != m_nLayoutWidth) {
		TCalcLayout();
		TEnsureVisible(m_nCurPlayListIndex);
		TCalcLayout();
	}
	CClientDC dc(this);
	TIndexHighighted();

	const bool bDark = AfxGetAppSettings().bUseDarkTheme;
	const COLORREF back   = bDark ? m_crBackground : m_crBkBar;
	const COLORREF active = bDark ? RGB(255, 255, 255) : RGB(0, 0, 0);
	const COLORREF accent = AfxGetAppSettings().clrAccent;

	CDC mdc;
	mdc.CreateCompatibleDC(&dc);
	CFont* pOldFont = mdc.SelectObject(&m_font);

	CRect rcTabBar;
	GetClientRect(&rcTabBar);
	rcTabBar.bottom = rcTabBar.top + GetHeaderHeight();

	CBitmap bm;
	bm.CreateCompatibleBitmap(&dc, rcTabBar.Width(), rcTabBar.Height());
	CBitmap* pOldBm = mdc.SelectObject(&bm);
	mdc.SetBkMode(TRANSPARENT);
	mdc.FillSolidRect(rcTabBar, back);

	for (const int i : { LEFT, RIGHT, CLOSE, NEW_TAB }) {
		TDrawButton(mdc, i);
	}

	const int saved = mdc.SaveDC();
	const int scale = m_pMainFrame->ScaleY(100);
	for (size_t i = 0; i < m_tabs.size(); i++) {
		const auto& tab = m_tabs[i];
		if (i == 1) {
			mdc.IntersectClipRect(m_rcTPage); // the first tab is not scrolled
		}
		if (i > 0 && (tab.r.right <= m_rcTPage.left || tab.r.left >= m_rcTPage.right)) {
			continue;
		}
		const bool bActive = i == m_nCurPlayListIndex;
		const bool bHover  = (int)i == m_tab_idx;

		// the name of the file has a number, so a tab keeps its color
		const int number = i ? _wtoi(tab.mpcpl_fn.Mid(tab.mpcpl_fn.FindOneOf(L"0123456789"))) : 0;
		const COLORREF color = i ? GetVariedColor(number) : accent;
		const COLORREF fill  = bActive ? color : BlendColor(back, color, bHover ? 32 : 18);
		const COLORREF ink   = bActive ? BlendColor(color, RGB(0, 0, 0), 88) : BlendColor(active, back, bHover ? 0 : 20);

		CRect rcTile(tab.r);
		rcTile.DeflateRect(0, m_pMainFrame->ScaleY(5), m_pMainFrame->ScaleX(1), m_pMainFrame->ScaleY(5));
		DrawTile(mdc, rcTile, scale, fill);

		const int icon = m_iTFontSize;
		const int top  = rcTile.CenterPoint().y - icon / 2;
		CRect rcText(rcTile);
		rcText.left += m_pMainFrame->ScaleX(12);
		if (tab.id == m_nCurPlaybackListId) {
			DrawTileIcon(mdc, CRect(CPoint(rcText.left - m_pMainFrame->ScaleX(2), top), CSize(icon, icon)), TILE_ICON_PLAY, bActive ? ink : color);
			rcText.left += icon + m_pMainFrame->ScaleX(2);
		}
		if (i > 0) {
			rcText.right = tab.rcClose.left;
			const bool bOver = bHover && m_bOverTabClose;
			DrawTileIcon(mdc, CRect(CPoint(tab.rcClose.left + (tab.rcClose.Width() - icon) / 2, top), CSize(icon, icon)), TILE_ICON_CLOSE,
				bOver ? (bActive ? RGB(0, 0, 0) : active) : BlendColor(ink, fill, 30));
		} else {
			rcText.right -= m_pMainFrame->ScaleX(10);
		}
		mdc.SelectObject(&m_playingFont);
		mdc.SetTextColor(ink);
		mdc.DrawTextW(tab.name, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	}
	mdc.RestoreDC(saved);

	dc.BitBlt(0, 0, rcTabBar.Width(), rcTabBar.Height(), &mdc, 0, 0, SRCCOPY);

	mdc.SelectObject(pOldFont);
	mdc.SelectObject(pOldBm);

	TDrawFooter();
}

// number of files, total time and the buttons
void CPlayerPlaylistBar::TDrawFooter()
{
	if (!IsWindowVisible()) {
		return;
	}
	CClientDC dc(this);

	const bool bDark = AfxGetAppSettings().bUseDarkTheme;
	const COLORREF back = bDark ? m_crBackground : m_crBkBar;
	const COLORREF dim  = BlendColor(bDark ? RGB(255, 255, 255) : RGB(0, 0, 0), back, 45);

	CRect rc;
	GetClientRect(&rc);
	rc.top = rc.bottom - GetFooterHeight();

	CDC mdc;
	mdc.CreateCompatibleDC(&dc);
	CBitmap bm;
	bm.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height());
	CBitmap* pOldBm = mdc.SelectObject(&bm);
	CFont* pOldFont = mdc.SelectObject(&m_font);
	mdc.SetViewportOrg(0, -rc.top);
	mdc.SetBkMode(TRANSPARENT);
	mdc.FillSolidRect(rc, back);
	mdc.FillSolidRect(rc.left, rc.top, rc.Width(), 1, BlendColor(back, dim, 40));

	int textRight = rc.right;
	for (int i = SEARCH; i <= MENU; i++) {
		if (m_tab_buttons[i].bVisible) {
			textRight = std::min(textRight, (int)m_tab_buttons[i].r.left);
			TDrawButton(mdc, i);
		}
	}

	if (m_nCurPlayListIndex < m_tabs.size()) {
		int count = 0;
		REFERENCE_TIME duration = 0;
		bool bComplete = true;
		POSITION pos = curPlayList.GetHeadPosition();
		while (pos) {
			const CPlaylistItem& pli = curPlayList.GetNext(pos);
			if (!pli.m_bDirectory) {
				count++;
				duration += pli.m_duration;
				bComplete = bComplete && pli.m_duration > 0;
			}
		}
		CString text;
		text.Format(ResStr(count == 1 ? IDS_PLAYLIST_FILE : IDS_PLAYLIST_FILES), count);
		LONGLONG size = 0;
		for (const auto& group : m_groups) {
			size += group.size;
		}
		if (size > 0) {
			const CString str = L" \x00B7 " + PlaylistGroups::FormatSize(size);
			if (mdc.GetTextExtent(text + str).cx <= textRight - rc.left - m_pMainFrame->ScaleX(14)) {
				text += str;
			}
		}
		if (count && bComplete) {
			CString time;
			const int minutes = (int)((duration + 30 * UNITS) / (60 * UNITS));
			if (minutes >= 60) {
				time.Format(L" \x00B7 %d:%02d h", minutes / 60, minutes % 60);
			} else {
				time.Format(L" \x00B7 %d min", std::max(minutes, 1));
			}
			const int space = textRight - rc.left - m_pMainFrame->ScaleX(14);
			if (mdc.GetTextExtent(text + time).cx <= space) {
				text += time;
			}
		}
		CRect rcText(rc.left + m_pMainFrame->ScaleX(10), rc.top, textRight, rc.bottom);
		mdc.SetTextColor(dim);
		mdc.DrawTextW(text, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
	}

	mdc.SetViewportOrg(0, 0);
	dc.BitBlt(rc.left, rc.top, rc.Width(), rc.Height(), &mdc, 0, 0, SRCCOPY);
	mdc.SelectObject(pOldFont);
	mdc.SelectObject(pOldBm);
}

void CPlayerPlaylistBar::TDrawButton(CDC& dc, const int index)
{
	const auto& button = m_tab_buttons[index];
	if (!button.bVisible) {
		return;
	}

	const auto& s = AfxGetAppSettings();
	const COLORREF back = s.bUseDarkTheme ? m_crBackground : m_crBkBar;
	const COLORREF ink  = s.bUseDarkTheme ? RGB(255, 255, 255) : RGB(0, 0, 0);
	COLORREF color = BlendColor(ink, back, 35);
	if (index == m_button_idx) {
		color = s.bUseDarkTheme ? s.clrAccent : ink;
	} else if (index == SEARCH && s.bShowPlaylistSearchBar) {
		color = BlendColor(ink, back, 15);
	}

	if (index == LEFT || index == RIGHT) {
		dc.SetTextColor(color);
		CRect rc(button.r);
		dc.DrawTextW(index == LEFT ? L"\x2039" : L"\x203A", 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		return;
	}

	if (index == NEW_TAB) {
		const CPoint center = button.r.CenterPoint();
		const int half  = std::max(m_pMainFrame->ScaleY(5), 3);
		const int width = std::max(m_pMainFrame->ScaleY(3) / 2, 1);
		dc.FillSolidRect(center.x - half, center.y - width / 2, half * 2 + width, width, color);
		dc.FillSolidRect(center.x - width / 2, center.y - half, width, half * 2 + width, color);
		dc.SetBkMode(TRANSPARENT);
		return;
	}

	tile_icon_t icon = TILE_ICON_CLOSE;
	switch (index) {
	case SEARCH:     icon = TILE_ICON_SEARCH;     break;
	case ADD_FOLDER: icon = TILE_ICON_ADD_FOLDER; break;
	case CLEAR:      icon = TILE_ICON_CLEAR_LIST; break;
	case MENU:       icon = TILE_ICON_DOTS;       break;
	}
	const int size = m_iTFontSize + m_pMainFrame->ScaleY(index == CLOSE ? 6 : 11);
	const CPoint pt(button.r.left + (button.r.Width() - size) / 2, button.r.top + (button.r.Height() - size) / 2);
	DrawTileIcon(dc, CRect(pt, CSize(size, size)), icon, color);
}

void CPlayerPlaylistBar::TUpdateToolTips()
{
	if (m_buttonToolTip.m_hWnd) {
		const std::pair<int, UINT> tips[] = {
			{ SEARCH,     IDS_PLAYLIST_SEARCH_TIP },
			{ ADD_FOLDER, IDS_PLAYLIST_ADD_FOLDER },
			{ CLEAR,      IDS_PLAYLIST_CLEAR_TIP },
			{ MENU,       IDS_PLAYLIST_MENU_TIP },
			{ CLOSE,      IDS_AG_CLOSE },
			{ NEW_TAB,    IDS_PLAYLIST_ADD_NEW },
		};
		for (const auto& [index, id] : tips) {
			m_buttonToolTip.UpdateTipText(ResStr(id), this, index + 1);
			m_buttonToolTip.SetToolRect(this, index + 1, m_tab_buttons[index].r); // empty if it is not visible
		}
	}
}

void CPlayerPlaylistBar::OnAddFolder()
{
	std::list<CString> paths;
	if (m_pMainFrame->SelectDirectory(paths)) {
		Append(paths, true);
	}
}

void CPlayerPlaylistBar::OnClear()
{
	if (curPlayList.IsEmpty()
			|| AfxMessageBox(ResStr(IDS_PLAYLIST_CLEAR_ASK), MB_ICONQUESTION | MB_YESNO) != IDYES) {
		return;
	}

	if (Empty()) {
		CloseMedia();
	}
}

void CPlayerPlaylistBar::TDrawSearchBar()
 {
	CClientDC dc(this);
	if (IsWindowVisible() && AfxGetAppSettings().bShowPlaylistSearchBar) {
		CRect rc;
		GetClientRect(&rc);
		rc.bottom -= GetFooterHeight();
		rc.top = rc.bottom - m_nSearchBarHeight;

		CDC mdc;
		mdc.CreateCompatibleDC(&dc);
		CBitmap bm;
		bm.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height());

		CBitmap* pOldBm = mdc.SelectObject(&bm);
		mdc.SetBkMode(TRANSPARENT);

		mdc.FillSolidRect(0, 0, rc.Width(), rc.Height(), AfxGetAppSettings().bUseDarkTheme ? m_crBackground : m_crBkBar);
		const int margin = m_pMainFrame->ScaleX(8) - 1;
		mdc.Draw3dRect(margin, 0, rc.Width() - margin * 2, rc.Height(), m_crBNL, m_crBNL);
		dc.BitBlt(rc.left, rc.top, rc.Width(), rc.Height(), &mdc, 0, 0, SRCCOPY);

		mdc.SelectObject(pOldBm);
		bm.DeleteObject();
		mdc.DeleteDC();
	}
}

void CPlayerPlaylistBar::TOnMenu(bool bUnderCursor)
{
	m_button_idx = -1;
	bTMenuPopup = true;

	CPoint p;
	if (bUnderCursor) {
		GetCursorPos(&p);
	}
	else {
		p.x = m_tab_buttons[MENU].r.right;
		p.y = m_tab_buttons[MENU].r.top;
		ClientToScreen(&p);
	}

	CMenu menu;
	menu.CreatePopupMenu();

	CAppSettings& s = AfxGetAppSettings();

	for (size_t i = 0; i < m_tabs.size(); i++) {
		UINT flags = MF_BYPOSITION | MF_STRING | MF_ENABLED;
		if (i == m_nCurPlayListIndex) {
			flags |= MF_CHECKED | MFT_RADIOCHECK;
		}
		menu.AppendMenuW(flags, 1 + i, m_tabs[i].name);
	}
	menu.AppendMenuW(MF_SEPARATOR);

	CMenu addPlaylistSubMenu;
	addPlaylistSubMenu.CreatePopupMenu();
	addPlaylistSubMenu.AppendMenuW(MF_BYPOSITION | MF_STRING | MF_ENABLED, ID_PLSMENU_ADD_PLAYLIST, ResStr(IDS_PLAYLIST_ADD_PLAYLIST));
	addPlaylistSubMenu.AppendMenuW(MF_BYPOSITION | MF_STRING | MF_ENABLED, ID_PLSMENU_ADD_EXPLORER, ResStr(IDS_PLAYLIST_ADD_EXPLORER));
	menu.AppendMenuW(MF_BYPOSITION | MF_STRING | MF_POPUP | MF_ENABLED, (UINT_PTR)addPlaylistSubMenu.Detach(), ResStr(IDS_PLAYLIST_ADD_NEW));
	menu.AppendMenuW(MF_BYPOSITION | MF_STRING | ((m_nCurPlayListIndex > 0) ? MF_ENABLED : (MF_DISABLED | MF_GRAYED))
		, ID_PLSMENU_RENAME_PLAYLIST, ResStr(IDS_PLAYLIST_RENAME_CURRENT));
	menu.AppendMenuW(MF_BYPOSITION | MF_STRING | ((m_nCurPlayListIndex > 0) ? MF_ENABLED : (MF_DISABLED | MF_GRAYED))
		, ID_PLSMENU_DELETE_PLAYLIST, ResStr(IDS_PLAYLIST_DELETE_CURRENT));

	auto dockBarID = GetParent()->GetDlgCtrlID();

	menu.AppendMenuW(MF_SEPARATOR);
	{
		CMenu groupSubMenu;
		groupSubMenu.CreatePopupMenu();
		const std::pair<int, UINT> modes[] = {
			{ PLAYLIST_GROUP_NONE,    IDS_PLAYLIST_GROUP_NONE },
			{ PLAYLIST_GROUP_NAME,    IDS_PLAYLIST_GROUP_NAME },
			{ PLAYLIST_GROUP_TYPE,    IDS_PLAYLIST_GROUP_TYPE },
			{ PLAYLIST_GROUP_DATE,    IDS_PLAYLIST_GROUP_DATE },
			{ PLAYLIST_GROUP_LENGTH,  IDS_PLAYLIST_GROUP_LENGTH },
			{ PLAYLIST_GROUP_WINDOWS, IDS_PLAYLIST_GROUP_WINDOWS },
			{ PLAYLIST_GROUP_STEPS,   IDS_PLAYLIST_GROUP_STEPS },
		};
		for (const auto& [mode, id] : modes) {
			groupSubMenu.AppendMenuW(MF_STRING | MF_ENABLED | (mode == s.nPlaylistGroup ? (MF_CHECKED | MFT_RADIOCHECK) : 0), ID_PLSMENU_GROUP + mode, ResStr(id));
		}
		groupSubMenu.AppendMenuW(MF_SEPARATOR);
		const UINT groupFlags = MF_STRING | (IsGrouped() && !m_groups.empty() ? MF_ENABLED : (MF_DISABLED | MF_GRAYED));
		groupSubMenu.AppendMenuW(groupFlags, ID_PLSMENU_GROUP_EXPAND, ResStr(IDS_PLAYLIST_GROUP_EXPAND));
		groupSubMenu.AppendMenuW(groupFlags, ID_PLSMENU_GROUP_COLLAPSE, ResStr(IDS_PLAYLIST_GROUP_COLLAPSE));
		// a folder tab has its own order
		const UINT popupFlags = MF_STRING | MF_POPUP | (GetCurTab().type == PL_BASIC ? MF_ENABLED : (MF_DISABLED | MF_GRAYED));
		menu.AppendMenuW(popupFlags, (UINT_PTR)groupSubMenu.Detach(), ResStr(IDS_PLAYLIST_GROUP));
		menu.AppendMenuW(MF_SEPARATOR);
	}
	CMenu positionPlaylistSubMenu;
	positionPlaylistSubMenu.CreatePopupMenu();

	UINT flags = MF_BYPOSITION | MF_STRING | MF_ENABLED;
	if (dockBarID == AFX_IDW_DOCKBAR_LEFT) {
		flags |= MF_CHECKED | MFT_RADIOCHECK;
	}
	positionPlaylistSubMenu.AppendMenuW(flags, ID_PLSMENU_POSITION_LEFT, ResStr(IDS_PLAYLIST_POSITION_LEFT));

	flags = MF_BYPOSITION | MF_STRING | MF_ENABLED;
	if (dockBarID == AFX_IDW_DOCKBAR_TOP) {
		flags |= MF_CHECKED | MFT_RADIOCHECK;
	}
	positionPlaylistSubMenu.AppendMenuW(flags, ID_PLSMENU_POSITION_TOP, ResStr(IDS_PLAYLIST_POSITION_TOP));

	flags = MF_BYPOSITION | MF_STRING | MF_ENABLED;
	if (dockBarID == AFX_IDW_DOCKBAR_RIGHT) {
		flags |= MF_CHECKED | MFT_RADIOCHECK;
	}
	positionPlaylistSubMenu.AppendMenuW(flags, ID_PLSMENU_POSITION_RIGHT, ResStr(IDS_PLAYLIST_POSITION_RIGHT));

	flags = MF_BYPOSITION | MF_STRING | MF_ENABLED;
	if (dockBarID == AFX_IDW_DOCKBAR_BOTTOM) {
		flags |= MF_CHECKED | MFT_RADIOCHECK;
	}
	positionPlaylistSubMenu.AppendMenuW(flags, ID_PLSMENU_POSITION_BOTTOM, ResStr(IDS_PLAYLIST_POSITION_BOTTOM));

	flags = MF_BYPOSITION | MF_STRING | MF_ENABLED;
	if (dockBarID == AFX_IDW_DOCKBAR_FLOAT) {
		flags |= MF_CHECKED | MFT_RADIOCHECK;
	}
	positionPlaylistSubMenu.AppendMenuW(flags, ID_PLSMENU_POSITION_FLOAT, ResStr(IDS_PLAYLIST_POSITION_FLOAT));

	menu.AppendMenuW(MF_BYPOSITION | MF_STRING | MF_POPUP | MF_ENABLED, (UINT_PTR)positionPlaylistSubMenu.Detach(), ResStr(IDS_PLAYLIST_POSITION));

	m_pMainFrame->SetColorMenu(menu);

	int nID = (int)menu.TrackPopupMenu(TPM_LEFTBUTTON | TPM_RETURNCMD | (bUnderCursor ? 0 : TPM_BOTTOMALIGN | TPM_RIGHTALIGN), p.x, p.y, this);
	int size = m_tabs.size();

	bTMenuPopup = false;

	bool bNewExplorer = false;

	if (nID >= ID_PLSMENU_GROUP && nID <= ID_PLSMENU_GROUP_COLLAPSE) {
		if (nID < ID_PLSMENU_GROUP + PLAYLIST_GROUP_COUNT) {
			SetGroupMode(nID - ID_PLSMENU_GROUP, true);
		} else {
			CollapseGroups(nID == ID_PLSMENU_GROUP_COLLAPSE);
		}
		Refresh();
		SavePlaylist();
		ShowFollowing(curPlayList.GetPos());
		TDrawBar();
		return;
	}

	if (nID > 0 && nID <= size) {
		SavePlaylist();
		curPlayList.m_nFocused_idx = TGetFocusedElement();
		m_nCurPlayListIndex = nID - 1;
		TEnsureVisible(m_nCurPlayListIndex);
		TSelectTab();
	} else {
		CString strDefName;
		CString strGetName;

		switch (nID) {
			case ID_PLSMENU_ADD_PLAYLIST:
				{
					unsigned number = 1;
					CString mpcpl_fn;
					for (;;) {
						mpcpl_fn.Format(L"Playlist%u.mpcpl", number);
						auto it = std::find_if(m_tabs.begin(), m_tabs.end(), [&mpcpl_fn](const tab_t& tab) {
							return tab.mpcpl_fn == mpcpl_fn; // also a copied explorer tab
						});
						if (it == m_tabs.end()) {
							break;
						}

						number++;
					}

					strDefName.Format(L"%s %u", ResStr(IDS_PLAYLIST_NAME).GetString(), number);
					CPlaylistNameDlg dlg(strDefName);
					if (dlg.DoModal() != IDOK) {
						return;
					}
					strGetName = dlg.m_name;
					if (strGetName.IsEmpty()) {
						return;
					}

					tab_t tab;
					tab.type = PL_BASIC;
					tab.name = strGetName;
					tab.mpcpl_fn = mpcpl_fn;
					tab.id = GetNextId();
					m_tabs.insert(m_tabs.begin() + m_nCurPlayListIndex + 1, tab);

					CPlaylist* pl = DNew CPlaylist;
					m_pls.insert(m_pls.begin() + m_nCurPlayListIndex + 1, pl);

					SavePlaylist(); // save current playlist
					m_nCurPlayListIndex++;
					SavePlaylist(); //save new playlist

					TSelectTab();
					TEnsureVisible(m_nCurPlayListIndex);
					TCalcLayout();
				}
				break;
			case ID_PLSMENU_ADD_EXPLORER:
				{
					unsigned number = 1;
					CString mpcpl_fn;
					for (;;) {
						mpcpl_fn.Format(L"Explorer%u.mpcpl", number);
						auto it = std::find_if(m_tabs.begin(), m_tabs.end(), [&mpcpl_fn](const tab_t& tab) {
							return tab.type == PL_EXPLORER && tab.mpcpl_fn == mpcpl_fn;
						});
						if (it == m_tabs.end()) {
							break;
						}

						number++;
					}

					strDefName.Format(L"%s %u", ResStr(IDS_PLAYLIST_EXPLORER_NAME).GetString(), number);
					CPlaylistNameDlg dlg(strDefName);
					if (dlg.DoModal() != IDOK) {
						return;
					}
					strGetName = dlg.m_name;
					if (strGetName.IsEmpty()) {
						return;
					}

					tab_t tab;
					tab.type = PL_EXPLORER;
					tab.name = strGetName;
					tab.mpcpl_fn = mpcpl_fn;
					tab.id = GetNextId();
					m_tabs.insert(m_tabs.begin() + m_nCurPlayListIndex + 1, tab);

					CPlaylist* pl = DNew CPlaylist;
					m_pls.insert(m_pls.begin() + m_nCurPlayListIndex + 1, pl);

					SavePlaylist(); //save current playlist
					m_nCurPlayListIndex++;
					SavePlaylist(); //save new playlist

					TSelectTab();
					TEnsureVisible(m_nCurPlayListIndex);
					TCalcLayout();
					TParseFolder(L".\\");

					bNewExplorer = true;
				}
				break;
			case ID_PLSMENU_RENAME_PLAYLIST:
				{
					strDefName = GetCurTab().name;
					CPlaylistNameDlg dlg(strDefName);
					if (dlg.DoModal() != IDOK) {
						return;
					}
					strGetName = dlg.m_name;
					if (strGetName.IsEmpty()) {
						return;
					}
					GetCurTab().name = strGetName;
					SavePlaylist();
					TSaveSettings();
				}
				break;
			case ID_PLSMENU_DELETE_PLAYLIST:
				{
					TDeleteTab(m_nCurPlayListIndex);
				}
				break;
			case ID_PLSMENU_POSITION_FLOAT:
				if (dockBarID != AFX_IDW_DOCKBAR_FLOAT) {
					auto pMainFrame = AfxGetMainFrame();

					CRect rectMain;
					pMainFrame->GetWindowRect(rectMain);
					CPoint p(rectMain.right, rectMain.top);

					CRect rectDesktop;
					GetDesktopWindow()->GetWindowRect(&rectDesktop);

					CRect rect;
					GetWindowRect(rect);

					if (p.x < rectDesktop.left) {
						p.x = rectDesktop.left;
					}

					if (p.y < rectDesktop.top) {
						p.y = rectDesktop.top;
					}

					if (p.x + rect.Width() > rectDesktop.right) {
						p.x = rectDesktop.left;
					}

					if (p.y + rect.Height() > rectDesktop.bottom) {
						p.y = rectDesktop.top;
					}

					pMainFrame->m_wndToolBar.m_pDockSite->FloatControlBar(this, p);
				}
				break;
			case ID_PLSMENU_POSITION_LEFT:
				if (dockBarID != AFX_IDW_DOCKBAR_LEFT) {
					AfxGetMainFrame()->m_wndToolBar.m_pDockSite->DockControlBar(this, AFX_IDW_DOCKBAR_LEFT);
				}
				break;
			case ID_PLSMENU_POSITION_TOP:
				if (dockBarID != AFX_IDW_DOCKBAR_TOP) {
					AfxGetMainFrame()->m_wndToolBar.m_pDockSite->DockControlBar(this, AFX_IDW_DOCKBAR_TOP);
				}
				break;
			case ID_PLSMENU_POSITION_RIGHT:
				if (dockBarID != AFX_IDW_DOCKBAR_RIGHT) {
					AfxGetMainFrame()->m_wndToolBar.m_pDockSite->DockControlBar(this, AFX_IDW_DOCKBAR_RIGHT);
				}
				break;
			case ID_PLSMENU_POSITION_BOTTOM:
				if (dockBarID != AFX_IDW_DOCKBAR_BOTTOM) {
					AfxGetMainFrame()->m_wndToolBar.m_pDockSite->DockControlBar(this, AFX_IDW_DOCKBAR_BOTTOM);
				}
				break;
			case 0:
			default:
				return;
		}
	}

	Refresh();
	TCalcLayout();
	TDrawBar();

	if (bNewExplorer) {
		EnsureVisible(FindPos(0));
	}
	else {
		ShowCurrent(FindPos(curPlayList.m_nFocused_idx));
	}
}

void CPlayerPlaylistBar::TDeleteAllPlaylists()
{
	m_pMainFrame->SendMessageW(WM_COMMAND, ID_FILE_CLOSEMEDIA);

	CStringW base;
	if (AfxGetMyApp()->GetAppSavePath(base)) {
		for (size_t i = 0; i < m_tabs.size(); i++) {
			const CStringW pl_path = base + m_tabs[i].mpcpl_fn;
			::DeleteFileW(pl_path);
		}
	}
}

void CPlayerPlaylistBar::TSaveAllPlaylists()
{
	const auto nCurPlayListIndex = m_nCurPlayListIndex;

	for (size_t i = 0; i < m_tabs.size(); i++) {
		m_nCurPlayListIndex = i;
		SavePlaylist();
	}

	m_nCurPlayListIndex = nCurPlayListIndex;
}

void CPlayerPlaylistBar::TSelectTab()
{
	TSaveSettings();
	Refresh();

	if (curPlayList.m_nSelected_idx != INT_MAX) {
		SetSelIdx(curPlayList.m_nSelected_idx + 1, true);
		curPlayList.m_nSelected_idx = INT_MAX;
	}

	TCalcLayout();
	ShowCurrent(FindPos(curPlayList.m_nFocused_idx));
	if (IsWindowVisible()) {
		TDrawBar();
		m_list.SetFocus();
	}
}

void CPlayerPlaylistBar::TParseFolder(const CString& path)
{
	CAppSettings& s = AfxGetAppSettings();
	CMediaFormats& mf = s.m_Formats;

	SHFILEINFOW shFileInfo = {};
	UINT uFlags = SHGFI_ICON | SHGFI_SMALLICON;
	UINT uFlagsLargeIcon = SHGFI_ICON | SHGFI_LARGEICON;

	if (path == L".\\") { // root
		int nPos = 0;
		CString strDrive = "?:\\";
		DWORD dwDriveList = ::GetLogicalDrives();

		while (dwDriveList) {
			if (dwDriveList & 1) {
				strDrive.SetAt(0, 0x41 + nPos);
				strDrive = strDrive.Left(2);

				CPlaylistItem pli;
				pli.m_bDirectory = true;
				pli.m_fi = strDrive;
				curPlayList.AddTail(pli);

				if (m_icons.find(strDrive) == m_icons.cend()) {
					SHGetFileInfoW(strDrive, 0, &shFileInfo, sizeof(SHFILEINFOW), uFlags);
					m_icons.emplace(strDrive, shFileInfo.hIcon);

					SHGetFileInfoW(strDrive, 0, &shFileInfo, sizeof(SHFILEINFOW), uFlagsLargeIcon);
					m_icons_large.emplace(strDrive, shFileInfo.hIcon);
				}
			}
			dwDriveList >>= 1;
			nPos++;
		}

		curPlayList.CalcCountFiles();

		return;
	}

	CPlaylistItem pli;
	pli.m_bDirectory = true;
	pli.m_fi = GetRemoveSlash(path) + L"<"; // Parent folder mark;
	curPlayList.AddTail(pli);

	const CString folder(L"_folder_");
	if (m_icons.find(folder) == m_icons.cend()) {
		SHGetFileInfoW(folder, FILE_ATTRIBUTE_DIRECTORY, &shFileInfo, sizeof(SHFILEINFOW), uFlags | SHGFI_USEFILEATTRIBUTES);
		m_icons.emplace(folder, shFileInfo.hIcon);

		SHGetFileInfoW(folder, FILE_ATTRIBUTE_DIRECTORY, &shFileInfo, sizeof(SHFILEINFOW), uFlagsLargeIcon | SHGFI_USEFILEATTRIBUTES);
		m_icons_large.emplace(folder, shFileInfo.hIcon);
	}

	auto& curTab = GetCurTab();
	auto& directory = curTab.directory; directory.clear();
	auto& files = curTab.files; files.clear();

	const CString mask = GetAddSlash(path) + L"*.*";
	WIN32_FIND_DATAW FindFileData = {};
	HANDLE hFind = FindFirstFileW(mask, &FindFileData);
	if (hFind != INVALID_HANDLE_VALUE) {
		do {
			const CString fileName = FindFileData.cFileName;

			if (FindFileData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
				if (!(FindFileData.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) && fileName != L"." && fileName != L"..") {
					file_data_t file_data;
					file_data.name = GetAddSlash(path) + fileName;
					file_data.time_created.LowPart  = FindFileData.ftCreationTime.dwLowDateTime;
					file_data.time_created.HighPart = FindFileData.ftCreationTime.dwHighDateTime;
					file_data.time.LowPart  = FindFileData.ftLastWriteTime.dwLowDateTime;
					file_data.time.HighPart = FindFileData.ftLastWriteTime.dwHighDateTime;
					file_data.size.LowPart  = FindFileData.nFileSizeLow;
					file_data.size.HighPart = FindFileData.nFileSizeHigh;
					directory.emplace_back(file_data);
				}
			}
			else {
				const CString ext = GetFileExt(FindFileData.cFileName).MakeLower();
				auto mfc = mf.FindMediaByExt(ext);
				if (ext == L".iso" || (mfc && mfc->GetFileType() != TPlaylist)) {
					file_data_t file_data;
					file_data.name = GetAddSlash(path) + fileName;
					file_data.time_created.LowPart  = FindFileData.ftCreationTime.dwLowDateTime;
					file_data.time_created.HighPart = FindFileData.ftCreationTime.dwHighDateTime;
					file_data.time.LowPart  = FindFileData.ftLastWriteTime.dwLowDateTime;
					file_data.time.HighPart = FindFileData.ftLastWriteTime.dwHighDateTime;
					file_data.size.LowPart  = FindFileData.nFileSizeLow;
					file_data.size.HighPart = FindFileData.nFileSizeHigh;
					files.emplace_back(file_data);
				}
			}
		} while (::FindNextFileW(hFind, &FindFileData));
		::FindClose(hFind);
	}

	TFillPlaylist(true);
}

void CPlayerPlaylistBar::TFillPlaylist(const bool bFirst/* = false*/)
{
	auto& curTab = GetCurTab();
	auto& directory = curTab.directory;
	auto& files = curTab.files;

	if (directory.empty() && files.empty()) {
		return;
	}

	CString selected_path;
	if (!bFirst) {
		const auto focusedElement = TGetFocusedElement();
		POSITION pos = curPlayList.FindIndex(focusedElement);
		if (pos) {
			selected_path = curPlayList.GetAt(pos).m_fi.GetPath();
		}

		CPlaylistItem pli = curPlayList.GetHead(); // parent
		curPlayList.RemoveAll();
		curPlayList.AddTail(pli);
	}

	const bool bReverse = !!(curTab.sort >> 8);
	const auto sort = (SORT)(curTab.sort & 0xF);

	if (sort == SORT::NAME) {
		std::sort(directory.begin(), directory.end(), [&](const file_data_t& a, const file_data_t& b) {
			return (!bReverse ? StrCmpLogicalW(a.name, b.name) < 0 : StrCmpLogicalW(a.name, b.name) > 0);
		});

		std::sort(files.begin(), files.end(), [&](const file_data_t& a, const file_data_t& b) {
			return (!bReverse ? StrCmpLogicalW(a.name, b.name) < 0 : StrCmpLogicalW(a.name, b.name) > 0);
		});
	}
	else if (sort == SORT::DATE) {
		std::sort(directory.begin(), directory.end(), [&](const file_data_t& a, const file_data_t& b) {
			return (!bReverse ? a.time.QuadPart < b.time.QuadPart : a.time.QuadPart > b.time.QuadPart);
		});

		std::sort(files.begin(), files.end(), [&](const file_data_t& a, const file_data_t& b) {
			return (!bReverse ? a.time.QuadPart < b.time.QuadPart : a.time.QuadPart > b.time.QuadPart);
		});
	}
	else if (sort == SORT::DATE_CREATED) {
		std::sort(directory.begin(), directory.end(), [&](const file_data_t& a, const file_data_t& b) {
			return (!bReverse ? a.time_created.QuadPart < b.time_created.QuadPart : a.time_created.QuadPart > b.time_created.QuadPart);
		});

		std::sort(files.begin(), files.end(), [&](const file_data_t& a, const file_data_t& b) {
			return (!bReverse ? a.time_created.QuadPart < b.time_created.QuadPart : a.time_created.QuadPart > b.time_created.QuadPart);
		});
	}
	else if (sort == SORT::SIZE) {
		std::sort(directory.begin(), directory.end(), [](const file_data_t& a, const file_data_t& b) {
			return (StrCmpLogicalW(a.name, b.name) < 0);
		});

		std::sort(files.begin(), files.end(), [&](const file_data_t& a, const file_data_t& b) {
			return (!bReverse ? a.size.QuadPart < b.size.QuadPart : a.size.QuadPart > b.size.QuadPart);
		});
	}

	for (const auto& dir : directory) {
		CPlaylistItem pli;
		pli.m_bDirectory = true;
		pli.m_fi = dir.name + L">"; // Folders mark
		curPlayList.AddTail(pli);
	}

	for (const auto& file : files) {
		CPlaylistItem pli;
		pli.m_fi = file.name;
		curPlayList.AddTail(pli);

		if (bFirst) {
			const auto ext = GetFileExt(file.name).MakeLower();
			if (m_icons.find(ext) == m_icons.cend()) {
				SHFILEINFOW shFileInfo = {};

				SHGetFileInfoW(file.name, 0, &shFileInfo, sizeof(SHFILEINFOW), SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
				m_icons.emplace(ext, shFileInfo.hIcon);

				SHGetFileInfoW(file.name, 0, &shFileInfo, sizeof(SHFILEINFOW), SHGFI_ICON | SHGFI_LARGEICON | SHGFI_USEFILEATTRIBUTES);
				m_icons_large.emplace(ext, shFileInfo.hIcon);
			}
		}
	}

	curPlayList.CalcCountFiles();

	if (!bFirst) {
		Refresh();

		if (!SelectFileInPlaylist(selected_path)) {
			EnsureVisible(curPlayList.GetHeadPosition());
		}
	}
}

int CPlayerPlaylistBar::TGetPathType(const CString& path) const
{
	if (path.IsEmpty()) {
		return -1;
	}

	const auto suffix = LastChar(path);
	if (suffix == L':') {
		return IT_DRIVE;
	}
	else if (suffix == L'<') {
		return IT_PARENT;
	}
	else if (suffix == L'>') {
		return IT_FOLDER;
	}

	return IT_FILE;
}

void CPlayerPlaylistBar::TTokenizer(const CString& strFields, LPCWSTR strDelimiters, std::vector<CString>& arFields)
{
	arFields.clear();

	int curPos = 0;
	CString token = strFields.Tokenize(strDelimiters, curPos);
	while (!token.IsEmpty()) {
		arFields.emplace_back(token);
		token = strFields.Tokenize(strDelimiters, curPos);
	}
}

void CPlayerPlaylistBar::TSaveSettings()
{
	CString str;

	if (!m_tabs.empty()) {
		// the first stroke has only saved last active playlist index and tabs offset (first visible tab on tabbar)
		str.AppendFormat(L"%zu;%zu;|", m_nCurPlayListIndex, m_cntOffset);
		const auto last = m_tabs.size() - 1;
		for (size_t i = 0; i <= last; i++) {
			const auto& tab = m_tabs[i];
			str.AppendFormat(L"%d;%s;%u%s%s", tab.type, GetRemoveFileExt(tab.mpcpl_fn.GetString()).GetString(), tab.sort, i > 0 ? CString(L";" + tab.name).GetString() : L"", i < last ? L"|" : L"");
		}
	}

	AfxGetAppSettings().strTabs = str;
	AfxGetAppSettings().SavePlaylistTabSetting();
}

void CPlayerPlaylistBar::TGetSettings()
{
	std::vector<CString> arStrokes, arFields;
	// parse strokes
	TTokenizer(AfxGetAppSettings().strTabs, L"|", arStrokes);

	for (size_t i = 0; i < arStrokes.size(); i++) {
		// parse fields in stroke
		TTokenizer(arStrokes[i], L";", arFields);
		if (arFields.size() < 2) {
			continue;
		}

		if (i == 0) { // the first stroke has only saved last active playlist index and tabs offset (first visible tab on tabbar)
			m_nCurPlayListIndex = _wtoi(arFields[0]);
			m_cntOffset = _wtoi(arFields[1]);
			continue;
		}

		// add tab
		tab_t tab;
		tab.type = (PLAYLIST_TYPE)_wtoi(arFields[0]);
		tab.name = m_pls.empty() ? ResStr(IDS_PLAYLIST_MAIN_NAME) : arFields[1];
		tab.mpcpl_fn = arFields[1] + (L".mpcpl");
		tab.id = GetNextId();
		if (arFields.size() >= 3) {
			tab.sort = _wtoi(arFields[2]);
		}
		if (!m_pls.empty() && arFields.size() >= 4) {
			tab.name = arFields[3];
		}
		m_tabs.emplace_back(tab);

		// add playlist
		CPlaylist* pl = DNew CPlaylist;
		m_pls.emplace_back(pl);
	}

	// if we have no tabs settings, create "Main"
	if (m_tabs.size() == 0) {
		tab_t tab;
		tab.type = PL_BASIC;
		tab.name = ResStr(IDS_PLAYLIST_MAIN_NAME);
		tab.mpcpl_fn = L"Default.mpcpl";
		tab.id = GetNextId();
		m_tabs.emplace_back(tab);

		// add playlist
		CPlaylist* pl = DNew CPlaylist;
		m_pls.emplace_back(pl);
	}

	if (m_cntOffset >= m_tabs.size()) {
		m_cntOffset = 0;
	}

	if (m_nCurPlayListIndex >= m_tabs.size()) {
		m_nCurPlayListIndex = 0;
	}
}

void CPlayerPlaylistBar::TSetOffset(bool toRight)
{
	// TCalcLayout keeps it inside of the limits
	if (!toRight) {
		m_cntOffset++;
	} else if (m_cntOffset > 0) {
		m_cntOffset--;
	}
}

void CPlayerPlaylistBar::TEnsureVisible(int idx)
{
	if (idx <= 0) {
		return; // the first tab is always visible
	}
	if ((size_t)idx < m_cntOffset) {
		m_cntOffset = idx;
		return;
	}

	m_cntOffset = std::max<size_t>(m_cntOffset, 1);
	int width = 0;
	for (size_t i = m_cntOffset; i <= (size_t)idx && i < m_tabs.size(); i++) {
		width += m_tabs[i].r.Width();
	}
	while (m_cntOffset < (size_t)idx && width > m_rcTPage.Width()) {
		width -= m_tabs[m_cntOffset].r.Width();
		m_cntOffset++;
	}
}

bool CPlayerPlaylistBar::TIsOverTab(const size_t index, const CPoint& point) const
{
	return m_tabs[index].r.PtInRect(point) && (index == 0 || m_rcTPage.PtInRect(point));
}

int CPlayerPlaylistBar::TGetTabWidth(CDC& dc, const size_t index, const int maxText)
{
	const auto& tab = m_tabs[index];
	dc.SelectObject(&m_playingFont);

	int width = std::min((int)dc.GetTextExtent(tab.name).cx + m_pMainFrame->ScaleX(3), maxText) + m_pMainFrame->ScaleX(23);
	if (tab.id == m_nCurPlaybackListId) {
		width += m_iTFontSize + m_pMainFrame->ScaleX(2);
	}
	if (index > 0) {
		width += m_iTFontSize + m_pMainFrame->ScaleX(3);
	}
	return width;
}

size_t CPlayerPlaylistBar::TAddTab(CString name)
{
	tab_t tab;
	for (unsigned number = 1; ; number++) {
		tab.mpcpl_fn.Format(L"Playlist%u.mpcpl", number);
		if (std::none_of(m_tabs.cbegin(), m_tabs.cend(), [&](const tab_t& other) { return !other.mpcpl_fn.CompareNoCase(tab.mpcpl_fn); })) {
			if (name.IsEmpty()) {
				name.Format(L"%s %u", ResStr(IDS_PLAYLIST_NAME).GetString(), number);
			}
			break;
		}
	}

	// separators in the settings
	name.Replace(L'|', L' ');
	name.Replace(L';', L',');
	tab.type = PL_BASIC;
	tab.name = name;
	tab.id   = GetNextId();
	m_tabs.emplace_back(tab);
	m_pls.emplace_back(DNew CPlaylist);

	return m_tabs.size() - 1;
}

void CPlayerPlaylistBar::TSwitchTab(const size_t index)
{
	SavePlaylist();
	curPlayList.m_nFocused_idx = TGetFocusedElement();
	m_nCurPlayListIndex = index;
	TCalcLayout();
	TEnsureVisible(m_nCurPlayListIndex);
	TSelectTab();
}

void CPlayerPlaylistBar::TOnNewTab()
{
	TSwitchTab(TAddTab(L""));
	SavePlaylist();
}

void CPlayerPlaylistBar::TDeleteTab(const size_t index)
{
	if (index == 0 || index >= m_tabs.size()) {
		return; // the first playlist always exists
	}

	const unsigned id = m_tabs[index].id;
	if (id == m_nCurPlaybackListId) {
		// not ID_FILE_CLOSEPLAYLIST, which leaves fullscreen and can reset the window size
		m_pMainFrame->SendMessageW(WM_COMMAND, ID_FILE_CLOSEMEDIA);
	}
	if (index >= m_tabs.size() || m_tabs[index].id != id) {
		return;
	}

	CString base;
	if (AfxGetMyApp()->GetAppSavePath(base)) {
		::DeleteFileW(base + m_tabs[index].mpcpl_fn);
	}

	const bool bShown = index == m_nCurPlayListIndex;
	if (bShown) {
		m_list.DeleteAllItems(); // the items point to the playlist
	}
	m_tabs.erase(m_tabs.begin() + index);
	SAFE_DELETE(m_pls[index]);
	m_pls.erase(m_pls.begin() + index);
	if (index <= m_nCurPlayListIndex) {
		m_nCurPlayListIndex--;
	}

	TCalcLayout();
	TEnsureVisible(m_nCurPlayListIndex);
	if (bShown) {
		TSelectTab();
	} else {
		TSaveSettings();
		TCalcLayout();
		TDrawBar();
	}
}

// Puts a copy of the playlist behind the tab, the playback is not changed.
void CPlayerPlaylistBar::TDuplicateTab(const size_t index)
{
	const size_t last = TAddTab(m_tabs[index].name); // finds a free file name
	tab_t tab = m_tabs[index];
	tab.id = m_tabs[last].id;
	tab.mpcpl_fn = m_tabs[last].mpcpl_fn;
	CPlaylist* pl = m_pls[last];
	m_tabs.erase(m_tabs.begin() + last);
	m_pls.erase(m_pls.begin() + last);

	for (POSITION pos = m_pls[index]->GetHeadPosition(); pos;) {
		const bool bCurrent = pos == m_pls[index]->GetPos();
		const POSITION copy = pl->AddTail(m_pls[index]->GetNext(pos));
		if (bCurrent) {
			pl->SetPos(copy);
		}
	}
	pl->CalcCountFiles();

	m_tabs.insert(m_tabs.begin() + index + 1, tab);
	m_pls.insert(m_pls.begin() + index + 1, pl);
	if (m_nCurPlayListIndex > index) {
		m_nCurPlayListIndex++;
	}
	TSwitchTab(index + 1);
	SavePlaylist();
	ShowFollowing(curPlayList.GetPos());
}

void CPlayerPlaylistBar::TRenameTab(const size_t index)
{
	const unsigned id = m_tabs[index].id;
	CPlaylistNameDlg dlg(m_tabs[index].name);
	if (dlg.DoModal() != IDOK || dlg.m_name.IsEmpty()) {
		return;
	}
	const size_t current = TFindTab(id);
	if (current < m_tabs.size()) {
		CString name = dlg.m_name;
		// separators in the settings
		name.Replace(L'|', L' ');
		name.Replace(L';', L',');
		m_tabs[current].name = name;
		TSaveSettings();
		TCalcLayout();
		TDrawBar();
	}
}

// Closes the tabs on the right side or all the others, the first playlist always exists.
void CPlayerPlaylistBar::TDeleteOtherTabs(const size_t index, const bool bOnlyRight)
{
	const unsigned id = m_tabs[index].id;
	std::vector<unsigned> ids;
	for (size_t i = m_tabs.size() - 1; i > 0; i--) {
		if (i > index || (i < index && !bOnlyRight)) {
			ids.emplace_back(m_tabs[i].id);
		}
	}
	if (std::find(ids.cbegin(), ids.cend(), GetCurTab().id) != ids.cend()) {
		TSwitchTab(index);
	}
	for (const auto other : ids) {
		TDeleteTab(TFindTab(other));
	}
	const size_t current = TFindTab(id);
	if (current < m_tabs.size()) {
		TCalcLayout();
		TEnsureVisible((int)current);
		TCalcLayout();
		TDrawBar();
	}
}

// Returns the number of tabs if there is no such tab.
size_t CPlayerPlaylistBar::TFindTab(const unsigned id) const
{
	size_t i = 0;
	while (i < m_tabs.size() && m_tabs[i].id != id) {
		i++;
	}
	return i;
}

// The menu of a single tab like in a browser.
void CPlayerPlaylistBar::TOnTabMenu(const size_t index)
{
	enum {
		M_NEW = 1,
		M_DUPLICATE,
		M_RENAME,
		M_CLOSE,
		M_CLOSE_OTHERS,
		M_CLOSE_RIGHT,
	};
	const unsigned id = m_tabs[index].id;
	const size_t closable = m_tabs.size() - 1;
	auto Flags = [](const bool bEnabled) {
		return (UINT)(MF_STRING | (bEnabled ? MF_ENABLED : (MF_DISABLED | MF_GRAYED)));
	};

	CMenu menu;
	menu.CreatePopupMenu();
	menu.AppendMenuW(Flags(true), M_NEW, ResStr(IDS_PLAYLIST_TAB_NEW));
	menu.AppendMenuW(Flags(true), M_DUPLICATE, ResStr(IDS_PLAYLIST_TAB_DUPLICATE));
	menu.AppendMenuW(Flags(index > 0), M_RENAME, ResStr(IDS_PLAYLIST_TAB_RENAME));
	menu.AppendMenuW(MF_SEPARATOR);
	menu.AppendMenuW(Flags(index > 0), M_CLOSE, ResStr(IDS_PLAYLIST_TAB_CLOSE));
	menu.AppendMenuW(Flags(closable > (index > 0 ? 1u : 0u)), M_CLOSE_OTHERS, ResStr(IDS_PLAYLIST_TAB_CLOSE_OTHERS));
	menu.AppendMenuW(Flags(index < closable), M_CLOSE_RIGHT, ResStr(IDS_PLAYLIST_TAB_CLOSE_RIGHT));
	m_pMainFrame->SetColorMenu(menu);

	CPoint p;
	GetCursorPos(&p);
	bTMenuPopup = true;
	const int nID = (int)menu.TrackPopupMenu(TPM_LEFTBUTTON | TPM_RETURNCMD, p.x, p.y, this);
	bTMenuPopup = false;

	// the tabs can change while the menu is open
	const size_t current = TFindTab(id);
	if (current >= m_tabs.size()) {
		return;
	}
	switch (nID) {
		case M_NEW:
			TOnNewTab();
			break;
		case M_DUPLICATE:
			TDuplicateTab(current);
			break;
		case M_RENAME:
			TRenameTab(current);
			break;
		case M_CLOSE:
			TDeleteTab(current);
			break;
		case M_CLOSE_OTHERS:
		case M_CLOSE_RIGHT:
			TDeleteOtherTabs(current, nID == M_CLOSE_RIGHT);
			break;
	}
}

static COLORREF ColorBrightness(const int lSkale, const COLORREF color)
{
	const int R = std::clamp(GetRValue(color) + lSkale, 0, 255);
	const int G = std::clamp(GetGValue(color) + lSkale, 0, 255);
	const int B = std::clamp(GetBValue(color) + lSkale, 0, 255);

	return RGB(R, G, B);
}

void CPlayerPlaylistBar::SetColor()
{
	if (AfxGetAppSettings().bUseDarkTheme) {
		m_crBkBar = ThemeRGB(45, 50, 55);           // background tab bar

		m_crBN = m_crBkBar;                         // backgroung normal
		m_crBNL = ColorBrightness(+15, m_crBN);     // backgroung normal lighten (for light edge)
		m_crBND = ColorBrightness(-15, m_crBN);     // backgroung normal darken (for dark edge)

		m_crBS = ColorBrightness(-15, m_crBN);      // backgroung selected background
		m_crBSL = ColorBrightness(+30, m_crBS);     // backgroung selected lighten (for light edge)
		m_crBSD = ColorBrightness(-15, m_crBS);     // backgroung selected darken (for dark edge)

		m_crBH = ColorBrightness(+20, m_crBN);      // backgroung highlighted background
		m_crBHL = ColorBrightness(+15, m_crBH);     // backgroung highlighted lighten (for light edge)
		m_crBHD = ColorBrightness(-30, m_crBH);     // backgroung highlighted darken (for dark edge)

		m_crBSH = ColorBrightness(-20, m_crBN);     // backgroung selected highlighted background
		m_crBSHL = ColorBrightness(+40, m_crBSL);   // backgroung selected highlighted lighten (for light edge)
		m_crBSHD = ColorBrightness(-0, m_crBSH);    // backgroung selected highlighted darken (for dark edge)

		m_crTN = ColorBrightness(+60, m_crBN);      // text normal
		m_crTH = ColorBrightness(+80, m_crTN);      // text normal lighten
		m_crTS = ThemeRGB(0xFF, 0xFF, 0xFF);        // text selected

		m_crBackground = UseTileBar() ? TileBarColor() : ThemeRGB(10, 15, 20); // background
		m_crDragImage = m_crBackground;             // drag'n'drop image
		m_crActiveItem = AfxGetAppSettings().clrAccent; // active item
		m_crSelectedItem = ThemeRGB(165, 170, 175); // selected item
		m_crNormalItem = ThemeRGB(135, 140, 145);   // normal item

		m_crAvtiveItem3dRectTopLeft = ThemeRGB(80, 85, 90);
		m_crAvtiveItem3dRectBottomRight = ThemeRGB(30, 35, 40);

		// gradients
		int R, G, B;
		ThemeRGB(60, 65, 70, R, G, B);
		tvSelected[0] = { 0, 0, COLOR16(R * 256), COLOR16(G * 256), COLOR16(B * 256), 255 * 256 };
		ThemeRGB(50, 55, 60, R, G, B);
		tvSelected[1] = { 0, 0, COLOR16(R * 256), COLOR16(G * 256), COLOR16(B * 256), 255 * 256 };

		ThemeRGB(10, 15, 20, R, G, B);
		tvNormal[0] = tvNormal[1] = { 0, 0, COLOR16(R * 256), COLOR16(G * 256), COLOR16(B * 256), 255 * 256 };
	}
	else {
		m_crBkBar = GetSysColor(COLOR_BTNFACE);   // background tab bar

		m_crBN = m_crBkBar;                       // backgroung normal
		m_crBNL = ColorBrightness(+15, m_crBN);   // backgroung normal lighten (for light edge)
		m_crBND = ColorBrightness(-15, m_crBN);   // backgroung normal darken (for dark edge)

		m_crBS = 0x00f1dacc;                      // backgroung selected background
		m_crBSL = 0xc56a31;                       // backgroung selected lighten (for light edge)
		m_crBSD = ColorBrightness(-15, m_crBS);   // backgroung selected darken (for dark edge)

		m_crBH = 0x00f1dacc;                      // backgroung highlighted background
		m_crBHL = ColorBrightness(+15, m_crBH);   // backgroung highlighted lighten (for light edge)
		m_crBHD = ColorBrightness(-30, m_crBH);   // backgroung highlighted darken (for dark edge)

		m_crBSH = ColorBrightness(+20, m_crBS);   // backgroung selected highlighted background
		m_crBSHL =ColorBrightness(-20, m_crBSL);  // backgroung selected highlighted lighten (for light edge)
		m_crBSHD = ColorBrightness(-0, m_crBSH);  // backgroung selected highlighted darken (for dark edge)

		m_crTN = RGB(50, 50, 50);                 // text normal
		m_crTH = RGB(0, 0, 0);                    // text normal lighten
		m_crTS = 0xff;                            // text selected

		m_crBackground = RGB(255, 255, 255);      // background
	}

	if (IsWindow(m_FilterEdit.GetSafeHwnd())) {
		if (AfxGetAppSettings().bUseDarkTheme) {
			m_FilterEdit.SetBkColor(m_crBND);
			m_FilterEdit.SetTextColor(m_crTH);
		} else {
			m_FilterEdit.SetBkColor(::GetSysColor(COLOR_WINDOW));
			m_FilterEdit.SetTextColor(::GetSysColor(COLOR_WINDOWTEXT));
		}
	}
}

bool CPlayerPlaylistBar::TNavigate()
{
	if (GetCurTab().type == PL_EXPLORER) {
		m_list.SetFocus();

		int item = m_list.GetNextItem(-1, LVNI_SELECTED);
		if (item < 0) {
			item++;
		}

		POSITION pos = FindPos(item);
		if (pos) {
			const auto& pli = curPlayList.GetAt(pos);
			if (pli.m_bDirectory && pli.m_fi.Valid()) {
				CString path = pli.m_fi.GetPath();
				if (!path.IsEmpty()) {
					auto oldPath = path;

					const auto type = TGetPathType(path);
					switch (type) {
						case IT_DRIVE:
							break;
						case IT_PARENT:
							path.TrimRight(L"\\<");
							RemoveFileSpec(path);
							if (LastChar(path) == L':') {
								path = L".";
							}
							oldPath.TrimRight(L"\\<");
							break;
						case IT_FOLDER:
							path.TrimRight(L'>');
							break;
						default:
							return false;
					}
					AddSlash(path);

					curPlayList.RemoveAll();
					m_list.DeleteAllItems();

					TParseFolder(path);
					Refresh();

					if (type == IT_PARENT) {
						TSelectFolder(oldPath);
					} else {
						EnsureVisible(curPlayList.GetHeadPosition());
					}

					return true;
				}
			}
		}
	}

	return false;
}

bool CPlayerPlaylistBar::TSelectFolder(const CString& path)
{
	if (path.IsEmpty()) {
		return false;
	}

	POSITION pos = curPlayList.GetHeadPosition();
	while (pos) {
		const auto& pli = curPlayList.GetAt(pos);
		if (pli.m_bDirectory && pli.FindFolder(path)) {
			curPlayList.SetPos(pos);
			EnsureVisible(pos, false);
			return true;
		}
		curPlayList.GetNext(pos);
	}
	return false;
}

int CPlayerPlaylistBar::TGetFocusedElement() const
{
	for (int i = 0; i < m_list.GetItemCount(); i++) {
		if (m_list.GetItemState(i, LVIS_FOCUSED)) {
			return i;
		}
	}

	return 0;
}

void CPlayerPlaylistBar::CloseMedia() const
{
	if (m_nCurPlaybackListId == m_tabs[m_nCurPlayListIndex].id) {
		// not ID_FILE_CLOSEPLAYLIST, which leaves fullscreen and can reset the window size
		m_pMainFrame->SendMessageW(WM_COMMAND, ID_FILE_CLOSEMEDIA);
	}
}

void CPlayerPlaylistBar::CopyToClipboard()
{
	std::vector<int> items;
	items.reserve(m_list.GetSelectedCount());
	POSITION pos = m_list.GetFirstSelectedItemPosition();
	while (pos) {
		items.emplace_back(m_list.GetNextSelectedItem(pos));
	}

	if (items.size()) {
		CString str;
		for (const auto& item : items) {
			if (!FindPos(item)) {
				continue;
			}
			CPlaylistItem& pli = curPlayList.GetAt(FindPos(item));
			str = str.IsEmpty() ? pli.m_fi.GetPath() : str + L"\r\n" + pli.m_fi.GetPath();
			if (items.size() == 1) {
				for (const auto& fi : pli.m_auds) {
					str += L"\r\n" + fi.GetPath();
				}
			}
		}

		CopyStringToClipboard(this->m_hWnd, str);
	}
}

void CPlayerPlaylistBar::PasteFromClipboard()
{
	std::list<CString> sl;
	if (m_pMainFrame->GetFromClipboard(sl)) {
		if (!(sl.size() == 1 && m_pMainFrame->OpenYoutubePlaylist(sl.front(), TRUE))) {
			Append(sl, sl.size() > 1, nullptr);
		}
	}
}
