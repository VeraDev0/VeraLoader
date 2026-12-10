#include <Windows.h>

#include <algorithm>
#include <string>
#include <vector>
#include <wchar.h>

// Everything in version.dll that the game and its tools import. proxy.asm has a thunk for each of them that jumps to the
// function with the same name in System32\version.dll.
#define VERSION_FUNCTIONS(X) \
	X(GetFileVersionInfoA) X(GetFileVersionInfoByHandle) X(GetFileVersionInfoExA) X(GetFileVersionInfoExW) \
	X(GetFileVersionInfoSizeA) X(GetFileVersionInfoSizeExA) X(GetFileVersionInfoSizeExW) X(GetFileVersionInfoSizeW) \
	X(GetFileVersionInfoW) X(VerFindFileA) X(VerFindFileW) X(VerInstallFileA) X(VerInstallFileW) \
	X(VerQueryValueA) X(VerQueryValueW)

extern "C" {
#define DEFINE_TARGET(name) PVOID P##name = nullptr;
	VERSION_FUNCTIONS(DEFINE_TARGET)
#undef DEFINE_TARGET
}

static std::wstring gLog;

static void logLine(const std::wstring& line) {
	gLog += line;
	gLog += L"\r\n";
}

static void writeLog(const std::wstring& path) {
	const int size = WideCharToMultiByte(CP_UTF8, 0, gLog.c_str(), static_cast<int>(gLog.size()), nullptr, 0, nullptr, nullptr);
	if (size <= 0)
		return;

	std::string utf8(size, '\0');
	WideCharToMultiByte(CP_UTF8, 0, gLog.c_str(), static_cast<int>(gLog.size()), utf8.data(), size, nullptr, nullptr);

	HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE)
		return;

	DWORD written;
	WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
	CloseHandle(file);
}

static void loadRealVersionDll() {
	wchar_t systemDirectory[MAX_PATH];
	const UINT length = GetSystemDirectoryW(systemDirectory, MAX_PATH);
	if (length == 0 || length >= MAX_PATH) {
		logLine(L"FAILED to get the system directory (error " + std::to_wstring(GetLastError()) + L")");
		return;
	}

	const std::wstring path = std::wstring(systemDirectory) + L"\\version.dll";
	HMODULE real = LoadLibraryW(path.c_str());
	if (!real) {
		logLine(L"FAILED to load " + path + L" (error " + std::to_wstring(GetLastError()) + L")");
		return;
	}

#define RESOLVE_TARGET(name) P##name = reinterpret_cast<PVOID>(GetProcAddress(real, #name));
	VERSION_FUNCTIONS(RESOLVE_TARGET)
#undef RESOLVE_TARGET
}

// Loads every DLL in DLLModules\<exe name without extension>, e.g. DLLModules\ContentCompiler for ContentCompiler.exe.
static void loadModules() {
	std::wstring exePath(MAX_PATH, L'\0');
	for (;;) {
		const DWORD length = GetModuleFileNameW(nullptr, exePath.data(), static_cast<DWORD>(exePath.size()));
		if (length == 0)
			return;

		if (length < exePath.size()) {
			exePath.resize(length);
			break;
		}

		exePath.resize(exePath.size() * 2);
	}

	const size_t slash = exePath.find_last_of(L"\\/");
	if (slash == std::wstring::npos)
		return;

	std::wstring exeName = exePath.substr(slash + 1);
	const size_t dot = exeName.find_last_of(L'.');
	if (dot != std::wstring::npos)
		exeName.resize(dot);

	const std::wstring moduleDirectory = exePath.substr(0, slash) + L"\\DLLModules\\" + exeName;

	WIN32_FIND_DATAW data;
	HANDLE find = FindFirstFileW((moduleDirectory + L"\\*.dll").c_str(), &data);
	if (find == INVALID_HANDLE_VALUE)
		return;

	std::vector<std::wstring> dlls;
	do {
		if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
			dlls.emplace_back(data.cFileName);
	} while (FindNextFileW(find, &data));

	FindClose(find);

	std::sort(dlls.begin(), dlls.end(), [](const std::wstring& a, const std::wstring& b) {
		return _wcsicmp(a.c_str(), b.c_str()) < 0;
	});

	logLine(L"VeraLoader: " + exePath);
	logLine(L"Module directory: " + moduleDirectory);

	for (const std::wstring& dll : dlls) {
		if (LoadLibraryExW((moduleDirectory + L"\\" + dll).c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH))
			logLine(L"Loaded " + dll);
		else
			logLine(L"FAILED " + dll + L" (error " + std::to_wstring(GetLastError()) + L")");
	}

	writeLog(moduleDirectory + L"\\VeraLoader.log");
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
	if (reason == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(module);

		// The proxied exports have to work before any mod runs.
		loadRealVersionDll();
		loadModules();
	}

	return TRUE;
}
