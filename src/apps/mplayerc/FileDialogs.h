/*
 * (C) 2024 see Authors.txt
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

//
// COpenFileDialog
//

class COpenFileDialog : public CFileDialog
{
	DECLARE_DYNAMIC(COpenFileDialog)

private:
	CFileDialog::GetStartPosition;
	CFileDialog::GetNextPathName;

	CStringW m_strInitialDir;
	CStringW m_strFileBuffer;

public:
	COpenFileDialog(
		LPCWSTR lpszDefExt = NULL,
		LPCWSTR lpszFileName = NULL,
		DWORD dwFlags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		LPCWSTR lpszFilter = NULL,
		CWnd* pParentWnd = NULL);
	virtual ~COpenFileDialog() = default;

	// Returns the file path selected for opening. Long paths are supported.
	// PS: parent CFileDialog::GetPathName does not work for long paths.
	CStringW GetPathName();

	// Returns the file paths selected for opening. Long paths are supported.
	// PS: parent CFileDialog::GetNextPathName does not work for long paths.
	void GetFilePaths(std::list<CStringW>& filepaths);
};

//
// CFolderPreselect
//
// Lets a folder dialog start in the parent of the given folder with this folder selected.
// Must exist while the dialog is shown.
//

class CFolderPreselect : public IFileDialogEvents
{
	CComPtr<IFileDialog> m_pDialog;
	CComPtr<IShellItem> m_pFolder;
	DWORD m_dwCookie = 0;
	bool m_bAdvised  = false;
	bool m_bSelected = false;

public:
	CFolderPreselect(IFileDialog* pDialog, CStringW folder);
	~CFolderPreselect();
	CFolderPreselect(const CFolderPreselect&) = delete;
	CFolderPreselect& operator=(const CFolderPreselect&) = delete;

	// IUnknown, the lifetime is not controlled by references
	STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override;
	STDMETHODIMP_(ULONG) AddRef() override { return 2; }
	STDMETHODIMP_(ULONG) Release() override { return 1; }

	// IFileDialogEvents
	STDMETHODIMP OnFileOk(IFileDialog*) override { return S_OK; }
	STDMETHODIMP OnFolderChanging(IFileDialog*, IShellItem*) override { return S_OK; }
	STDMETHODIMP OnFolderChange(IFileDialog* pfd) override;
	STDMETHODIMP OnSelectionChange(IFileDialog*) override { return S_OK; }
	STDMETHODIMP OnShareViolation(IFileDialog*, IShellItem*, FDE_SHAREVIOLATION_RESPONSE*) override { return E_NOTIMPL; }
	STDMETHODIMP OnTypeChange(IFileDialog*) override { return S_OK; }
	STDMETHODIMP OnOverwrite(IFileDialog*, IShellItem*, FDE_OVERWRITE_RESPONSE*) override { return E_NOTIMPL; }
};

//
// CSaveFileDialog
//

class CSaveFileDialog : public CFileDialog
{
	DECLARE_DYNAMIC(CSaveFileDialog)

private:
	CStringW m_strInitialDir;

public:
	CSaveFileDialog(
		LPCWSTR lpszDefExt = NULL,
		LPCWSTR lpszFileName = NULL,
		DWORD dwFlags = OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
		LPCWSTR lpszFilter = NULL,
		CWnd* pParentWnd = NULL);
	virtual ~CSaveFileDialog() = default;

	// Returns the file path selected for saving. Long paths are supported.
	// PS: parent CFileDialog::GetPathName does not work for long paths.
	CStringW GetPathName();
};
