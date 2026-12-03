// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Open Salamander Authors & fila-73
// Amazon S3 Plugin: opening the plugin's own HTML Help (s3.chm)

#include "precomp.h"
#include "help.h"

#include <string>
#include <vector>

// HtmlHelp commands (htmlhelp.h); hhctrl.ocx is loaded on first use, htmlhelp.lib is not linked.
#define S3_HH_DISPLAY_TOC 0x0001
#define S3_HH_HELP_CONTEXT 0x000F

typedef HWND(WINAPI* FHtmlHelpW)(HWND hwndCaller, LPCWSTR pszFile, UINT uCommand, DWORD_PTR dwData);

static HMODULE HHCtrl = NULL;
static FHtmlHelpW HtmlHelpWPtr = NULL;
static std::vector<HWND> S3HelpWindows; // help windows opened by this plugin (closed on unload)

static const wchar_t* S3_CHM_NAME = L"s3.chm";

// Directory of 'module' (NULL = Salamander's exe) without a trailing backslash; "" on failure.
static std::wstring S3GetModuleDir(HMODULE module)
{
    std::vector<wchar_t> buf(32768);
    DWORD len = GetModuleFileNameW(module, buf.data(), (DWORD)buf.size());
    if (len == 0 || len >= buf.size())
        return std::wstring();
    std::wstring path(buf.data(), len);
    size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
}

// Language of the help = language of the .slg the plugin actually loaded: every language module carries
// its help folder name in IDS_HELP_LANGDIR ("english" in english.slg, "czech" in czech.slg).
static const wchar_t* S3HelpLanguage()
{
    if (HLanguage != NULL)
    {
        char dir[32] = "";
        if (LoadStringA(HLanguage, IDS_HELP_LANGDIR, dir, sizeof(dir)) > 0 && _stricmp(dir, "czech") == 0)
            return L"czech";
    }
    return L"english";
}

static bool S3FileExists(const std::wstring& path)
{
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static bool S3LoadHtmlHelp()
{
    if (HtmlHelpWPtr != NULL)
        return true;
    if (HHCtrl == NULL)
        HHCtrl = LoadLibraryW(L"hhctrl.ocx");
    if (HHCtrl != NULL)
        HtmlHelpWPtr = (FHtmlHelpW)GetProcAddress(HHCtrl, "HtmlHelpW");
    return HtmlHelpWPtr != NULL;
}

// "Help not found" box. The folder is passed to Salamander's (ANSI) message box only when it converts to the
// ANSI code page without loss; otherwise a Unicode MessageBoxW shows it exactly.
static void S3ShowHelpNotFound(HWND parent, const std::wstring& folder)
{
    const char* fmt = LoadStr(IDS_HELP_NOT_FOUND);
    BOOL lossy = FALSE;
    int n = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, folder.c_str(), -1, NULL, 0, NULL, &lossy);
    if (n > 0 && !lossy)
    {
        std::vector<char> folderA(n);
        WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, folder.c_str(), -1, folderA.data(), n, NULL, NULL);
        std::vector<char> msg(strlen(fmt) + folderA.size() + 16);
        _snprintf_s(msg.data(), msg.size(), _TRUNCATE, fmt, folderA.data());
        SalamanderGeneral->SalMessageBox(parent, msg.data(), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
        return;
    }
    int fn = MultiByteToWideChar(CP_ACP, 0, fmt, -1, NULL, 0);
    std::vector<wchar_t> fmtW(fn > 0 ? fn : 1, 0);
    if (fn > 0)
        MultiByteToWideChar(CP_ACP, 0, fmt, -1, fmtW.data(), fn);
    std::vector<wchar_t> msg(fmtW.size() + folder.size() + 16);
    _snwprintf_s(msg.data(), msg.size(), _TRUNCATE, fmtW.data(), folder.c_str()); // %s = wide string here
    const char* title = LoadStr(IDS_PLUGINNAME);
    wchar_t titleW[200] = L"";
    MultiByteToWideChar(CP_ACP, 0, title, -1, titleW, _countof(titleW));
    MessageBoxW(parent, msg.data(), titleW, MB_OK | MB_ICONINFORMATION);
}

void S3OpenHelp(HWND parent, DWORD contextId)
{
    std::wstring lang = S3HelpLanguage();
    std::wstring pluginDir = S3GetModuleDir(DLLInstance);
    std::wstring salDir = S3GetModuleDir(NULL);

    std::vector<std::wstring> candidates;
    if (!pluginDir.empty())
    {
        candidates.push_back(pluginDir + L"\\help\\" + lang + L"\\" + S3_CHM_NAME);
        candidates.push_back(pluginDir + L"\\help\\english\\" + S3_CHM_NAME);
    }
    if (!salDir.empty())
    {
        candidates.push_back(salDir + L"\\help\\" + lang + L"\\" + S3_CHM_NAME);
        candidates.push_back(salDir + L"\\help\\english\\" + S3_CHM_NAME);
    }

    std::wstring chm;
    for (const std::wstring& c : candidates)
    {
        if (S3FileExists(c))
        {
            chm = c;
            break;
        }
    }

    if (chm.empty())
    {
        S3ShowHelpNotFound(parent, pluginDir + L"\\help\\" + lang + L"\\");
        return;
    }

    if (!S3LoadHtmlHelp())
    {
        SalamanderGeneral->SalMessageBox(parent, LoadStr(IDS_HELP_NO_HHCTRL), LoadStr(IDS_PLUGINNAME),
                                         MB_OK | MB_ICONEXCLAMATION);
        return;
    }

    // ">main": the plugin's own window type from s3.hhp (own TOC), not the host's shared $global_ssdefault
    std::wstring target = chm + L">main";
    HWND owner = SalamanderGeneral->GetMainWindowHWND();
    HWND hh = NULL;
    if (contextId != 0)
        hh = HtmlHelpWPtr(owner, target.c_str(), S3_HH_HELP_CONTEXT, (DWORD_PTR)contextId);
    if (hh == NULL)
        hh = HtmlHelpWPtr(owner, target.c_str(), S3_HH_DISPLAY_TOC, 0);
    if (hh != NULL)
    {
        bool known = false;
        for (HWND w : S3HelpWindows)
            known |= (w == hh);
        if (!known)
            S3HelpWindows.push_back(hh);
    }
}

void S3HelpRelease()
{
    // Close only the windows this plugin opened (HH_CLOSE_ALL would also close the host's and other plugins' help).
    for (HWND w : S3HelpWindows)
    {
        if (IsWindow(w))
            SendMessage(w, WM_CLOSE, 0, 0);
    }
    S3HelpWindows.clear();
    if (HHCtrl != NULL)
    {
        FreeLibrary(HHCtrl);
        HHCtrl = NULL;
        HtmlHelpWPtr = NULL;
    }
}
