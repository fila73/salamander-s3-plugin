// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Open Salamander Authors & fila-73
// Amazon S3 Plugin: opening the plugin's own HTML Help (s3.chm)

#include "precomp.h"
#include "help.h"

// HtmlHelp commands (htmlhelp.h); hhctrl.ocx is loaded on first use, htmlhelp.lib is not linked.
#define S3_HH_DISPLAY_TOC 0x0001
#define S3_HH_HELP_CONTEXT 0x000F
#define S3_HH_CLOSE_ALL 0x0012

typedef HWND(WINAPI* FHtmlHelpW)(HWND hwndCaller, LPCWSTR pszFile, UINT uCommand, DWORD_PTR dwData);

static HMODULE HHCtrl = NULL;
static FHtmlHelpW HtmlHelpWPtr = NULL;

static const wchar_t* S3_CHM_NAME = L"s3.chm";

static bool S3GetModuleDir(HMODULE module, wchar_t* dir, DWORD size)
{
    DWORD len = GetModuleFileNameW(module, dir, size);
    if (len == 0 || len >= size)
        return false;
    wchar_t* slash = wcsrchr(dir, L'\\');
    if (slash == NULL)
        return false;
    *slash = 0;
    return true;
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

static bool S3BuildChmPath(const wchar_t* baseDir, const wchar_t* lang, wchar_t* out, size_t outSize)
{
    int n = _snwprintf_s(out, outSize, _TRUNCATE, L"%s\\help\\%s\\%s", baseDir, lang, S3_CHM_NAME);
    return n > 0;
}

static bool S3FileExists(const wchar_t* path)
{
    DWORD attr = GetFileAttributesW(path);
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

void S3OpenHelp(HWND parent, DWORD contextId)
{
    const wchar_t* lang = S3HelpLanguage();
    wchar_t pluginDir[MAX_PATH] = L"";
    wchar_t salDir[MAX_PATH] = L"";
    bool havePluginDir = S3GetModuleDir(DLLInstance, pluginDir, MAX_PATH);
    bool haveSalDir = S3GetModuleDir(NULL, salDir, MAX_PATH);

    struct
    {
        const wchar_t* dir;
        const wchar_t* lang;
    } candidates[] = {
        {havePluginDir ? pluginDir : NULL, lang},
        {havePluginDir ? pluginDir : NULL, L"english"},
        {haveSalDir ? salDir : NULL, lang},
        {haveSalDir ? salDir : NULL, L"english"},
    };

    wchar_t chm[MAX_PATH * 2] = L"";
    bool found = false;
    for (const auto& c : candidates)
    {
        if (c.dir != NULL && S3BuildChmPath(c.dir, c.lang, chm, _countof(chm)) && S3FileExists(chm))
        {
            found = true;
            break;
        }
    }

    if (found && HHCtrl == NULL)
    {
        HHCtrl = LoadLibraryW(L"hhctrl.ocx");
        if (HHCtrl != NULL)
            HtmlHelpWPtr = (FHtmlHelpW)GetProcAddress(HHCtrl, "HtmlHelpW");
    }

    if (found && HtmlHelpWPtr != NULL)
    {
        HWND owner = SalamanderGeneral->GetMainWindowHWND();
        HWND hh = NULL;
        if (contextId != 0)
            hh = HtmlHelpWPtr(owner, chm, S3_HH_HELP_CONTEXT, (DWORD_PTR)contextId);
        if (hh == NULL)
            hh = HtmlHelpWPtr(owner, chm, S3_HH_DISPLAY_TOC, 0);
        if (hh != NULL)
            return;
    }

    // Not found (or hhctrl.ocx unusable): tell where the help is expected.
    wchar_t expected[MAX_PATH * 2] = L"";
    if (havePluginDir)
        _snwprintf_s(expected, _countof(expected), _TRUNCATE, L"%s\\help\\%s\\", pluginDir, lang);
    char expectedA[MAX_PATH * 2] = "";
    WideCharToMultiByte(CP_ACP, 0, expected, -1, expectedA, sizeof(expectedA), NULL, NULL);
    char msg[MAX_PATH * 3];
    _snprintf_s(msg, sizeof(msg), _TRUNCATE, LoadStr(IDS_HELP_NOT_FOUND), expectedA);
    SalamanderGeneral->SalMessageBox(parent, msg, LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
}

void S3HelpRelease()
{
    if (HHCtrl != NULL)
    {
        if (HtmlHelpWPtr != NULL)
            HtmlHelpWPtr(NULL, NULL, S3_HH_CLOSE_ALL, 0);
        FreeLibrary(HHCtrl);
        HHCtrl = NULL;
        HtmlHelpWPtr = NULL;
    }
}
