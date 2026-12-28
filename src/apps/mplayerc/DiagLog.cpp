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
#include <set>
#include <thread>
#include <Tlhelp32.h>
#include <Psapi.h>
#include <DbgHelp.h>
#include "Version.h"
#include "DiagLog.h"

namespace
{
	constexpr ULONGLONG HANG_TIME    = 5 * 10000000ull;
	constexpr LONGLONG  MAX_LOG_SIZE = 1024 * 1024;
	constexpr int       MAX_REPORTS  = 5; // per start of the player
	constexpr int       MAX_FRAMES   = 64;
	constexpr int       MAX_THREADS  = 200;

	HANDLE g_hFile = INVALID_HANDLE_VALUE;
	DWORD  g_mainThreadId = 0;
	std::atomic<ULONGLONG> g_lastTick = 0;

	struct stack_t {
		DWORD threadId = 0;
		int   count    = 0;
		DWORD64 frames[MAX_FRAMES] = {};
	};

	// without the time in standby
	ULONGLONG GetTime()
	{
		ULONGLONG time = 0;
		::QueryUnbiasedInterruptTime(&time);
		return time;
	}

	void CALLBACK OnTimer(HWND, UINT, UINT_PTR, DWORD)
	{
		g_lastTick = GetTime();
	}

	// Reads the stack of a suspended thread. No memory may be allocated here, the thread can own the lock of the heap.
	int WalkStack(CONTEXT& context, DWORD64* frames)
	{
		int count = 0;
#ifdef _M_X64
		__try {
			while (count < MAX_FRAMES && context.Rip) {
				frames[count++] = context.Rip;

				DWORD64 imageBase = 0;
				if (auto pFunction = ::RtlLookupFunctionEntry(context.Rip, &imageBase, nullptr)) {
					void* handlerData = nullptr;
					DWORD64 establisherFrame = 0;
					::RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, context.Rip, pFunction, &context, &handlerData, &establisherFrame, nullptr);
				} else {
					// a function without a stack frame
					context.Rip = *(const DWORD64*)context.Rsp;
					context.Rsp += sizeof(DWORD64);
				}
			}
		} __except (EXCEPTION_EXECUTE_HANDLER) {
		}
#else
		frames[count++] = context.Eip;
#endif
		return count;
	}

	bool ReadStack(const DWORD threadId, stack_t& stack)
	{
		stack.threadId = threadId;
		stack.count = 0;

		const HANDLE hThread = ::OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, threadId);
		if (!hThread) {
			return false;
		}
		if (::SuspendThread(hThread) != (DWORD)-1) {
			CONTEXT context = {};
			context.ContextFlags = CONTEXT_FULL;
			if (::GetThreadContext(hThread, &context)) {
				stack.count = WalkStack(context, stack.frames);
			}
			::ResumeThread(hThread);
		}
		::CloseHandle(hThread);

		return stack.count > 0;
	}

	// Module and offset. The functions for modules are not used, they wait for the lock of the loader.
	CString GetAddressText(const DWORD64 address)
	{
		CString str;
		MEMORY_BASIC_INFORMATION mbi = {};
		wchar_t name[MAX_PATH] = {};
		if (::VirtualQuery((LPCVOID)address, &mbi, sizeof(mbi)) && mbi.AllocationBase
				&& ::GetMappedFileNameW(::GetCurrentProcess(), mbi.AllocationBase, name, std::size(name))) {
			str.Format(L"%s+0x%I64x", ::PathFindFileNameW(name), address - (DWORD64)mbi.AllocationBase);
		} else {
			str.Format(L"0x%I64x", address);
		}
		return str;
	}

	void WriteStack(const stack_t& stack)
	{
		CString str;
		str.Format(L"thread %u%s", stack.threadId, stack.threadId == g_mainThreadId ? L" (main)" : L"");
		for (int i = 0; i < stack.count; i++) {
			str += L"\r\n    " + GetAddressText(stack.frames[i]);
		}
		DiagLog::Write(L"%s", str.GetString());
	}

	// The names of the exported functions help with the system and the drivers. This can block, so it is the last part of the report.
	void WriteNames(const std::vector<stack_t>& stacks)
	{
		const HMODULE hDbgHelp = ::LoadLibraryExW(L"dbghelp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
		if (!hDbgHelp) {
			return;
		}
		const auto pSymInitialize = (decltype(&SymInitializeW))::GetProcAddress(hDbgHelp, "SymInitializeW");
		const auto pSymCleanup    = (decltype(&SymCleanup))::GetProcAddress(hDbgHelp, "SymCleanup");
		const auto pSymFromAddr   = (decltype(&SymFromAddrW))::GetProcAddress(hDbgHelp, "SymFromAddrW");
		// an own handle, the process handle is used by the report for crashes
		const HANDLE hProcess = ::OpenProcess(PROCESS_ALL_ACCESS, FALSE, ::GetCurrentProcessId());

		if (hProcess && pSymInitialize && pSymCleanup && pSymFromAddr && pSymInitialize(hProcess, nullptr, TRUE)) {
			std::set<DWORD64> known;
			CString str(L"names");
			for (const auto& stack : stacks) {
				for (int i = 0; i < stack.count; i++) {
					if (!known.insert(stack.frames[i]).second) {
						continue;
					}
					alignas(SYMBOL_INFOW) BYTE buffer[sizeof(SYMBOL_INFOW) + 256 * sizeof(wchar_t)] = {};
					auto pSymbol = (SYMBOL_INFOW*)buffer;
					pSymbol->SizeOfStruct = sizeof(SYMBOL_INFOW);
					pSymbol->MaxNameLen   = 256;
					DWORD64 displacement = 0;
					if (pSymFromAddr(hProcess, stack.frames[i], &displacement, pSymbol)) {
						str.AppendFormat(L"\r\n    %s = %s+0x%I64x", GetAddressText(stack.frames[i]).GetString(), pSymbol->Name, displacement);
					}
				}
			}
			DiagLog::Write(L"%s", str.GetString());
			pSymCleanup(hProcess);
		}

		if (hProcess) {
			::CloseHandle(hProcess);
		}
		::FreeLibrary(hDbgHelp);
	}

	void WriteReport(const ULONGLONG lastTick)
	{
		// everything is allocated before a thread is suspended
		std::vector<stack_t> stacks;
		stacks.reserve(MAX_THREADS + 3);

		const HANDLE hProcess = ::GetCurrentProcess();
		PROCESS_MEMORY_COUNTERS_EX memory = { sizeof(memory) };
		::GetProcessMemoryInfo(hProcess, (PROCESS_MEMORY_COUNTERS*)&memory, sizeof(memory));
		DiagLog::Write(L"HANG: no response for %I64u s, GDI %u, USER %u, memory %u MB",
			(GetTime() - lastTick) / 10000000,
			::GetGuiResources(hProcess, GR_GDIOBJECTS), ::GetGuiResources(hProcess, GR_USEROBJECTS),
			(UINT)(memory.PrivateUsage / (1024 * 1024)));

		// different stacks of the main thread: it is busy, equal stacks: it waits
		for (int i = 0; i < 3; i++) {
			if (i) {
				::Sleep(500);
			}
			stack_t& stack = stacks.emplace_back();
			ReadStack(g_mainThreadId, stack);
			WriteStack(stack);
		}

		std::vector<DWORD> threads;
		const HANDLE hSnapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
		if (hSnapshot != INVALID_HANDLE_VALUE) {
			THREADENTRY32 te = { sizeof(te) };
			for (BOOL bOk = ::Thread32First(hSnapshot, &te); bOk; bOk = ::Thread32Next(hSnapshot, &te)) {
				if (te.th32OwnerProcessID == ::GetCurrentProcessId() && te.th32ThreadID != g_mainThreadId
						&& te.th32ThreadID != ::GetCurrentThreadId() && threads.size() < MAX_THREADS) {
					threads.emplace_back(te.th32ThreadID);
				}
			}
			::CloseHandle(hSnapshot);
		}
		for (const auto threadId : threads) {
			stack_t& stack = stacks.emplace_back();
			if (ReadStack(threadId, stack)) {
				WriteStack(stack);
			}
		}

		WriteNames(stacks);
		DiagLog::Write(L"end of the report");
	}

	void Watch()
	{
		for (int reports = 0; reports < MAX_REPORTS;) {
			::Sleep(1000);

			const ULONGLONG lastTick = g_lastTick;
			if (GetTime() < lastTick + HANG_TIME || ::IsDebuggerPresent()) {
				continue;
			}

			reports++;
			WriteReport(lastTick);
			while (g_lastTick == lastTick) {
				::Sleep(250);
			}
			DiagLog::Write(L"responds again after %I64u s", (g_lastTick - lastTick) / 10000000);
		}
	}
}

void DiagLog::Start(const CString& folder)
{
	if (g_hFile != INVALID_HANDLE_VALUE) {
		return;
	}

	::CreateDirectoryW(folder, nullptr);
	const CString path = folder + L"nimPlayer.log";
	::MoveFileExW(folder + L"mpcPlayerNim.log", path, 0); // the name until build 50
	WIN32_FILE_ATTRIBUTE_DATA data = {};
	if (::GetFileAttributesExW(path, GetFileExInfoStandard, &data) && (data.nFileSizeHigh || data.nFileSizeLow > MAX_LOG_SIZE)) {
		::MoveFileExW(path, folder + L"nimPlayer.old.log", MOVEFILE_REPLACE_EXISTING);
	}

	g_hFile = ::CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (g_hFile == INVALID_HANDLE_VALUE) {
		return;
	}

	Write(L"start, version %s", MPC_VERSION_FULL_WSTR);

	g_mainThreadId = ::GetCurrentThreadId();
	g_lastTick = GetTime();
	if (::SetTimer(nullptr, 0, 1000, OnTimer)) {
		// it runs until the end of the process, so that it also sees a player that does not close
		std::thread(Watch).detach();
	}
}

void DiagLog::Write(LPCWSTR format, ...)
{
	if (g_hFile == INVALID_HANDLE_VALUE) {
		return;
	}

	SYSTEMTIME st;
	::GetLocalTime(&st);
	CString str;
	str.Format(L"%04u-%02u-%02u %02u:%02u:%02u.%03u [%u] ",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, ::GetCurrentProcessId());

	va_list args;
	va_start(args, format);
	str.AppendFormatV(format, args);
	va_end(args);
	str += L"\r\n";

	// one call for each entry, so that the entries of several threads are not mixed
	const CStringA utf8(CW2A(str, CP_UTF8));
	DWORD written;
	::WriteFile(g_hFile, utf8.GetString(), utf8.GetLength(), &written, nullptr);
}
