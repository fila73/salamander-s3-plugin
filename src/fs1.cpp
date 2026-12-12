// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Open Salamander Authors & Dupl3xx
// Amazon S3 Connection Dialog and FS Management

#include "precomp.h"
#include "s3glue.h"
#include "help.h"

char AssignedFSName[MAX_PATH] = "s3";
int AssignedFSNameLen = 2;

HIMAGELIST DFSImageList = NULL;

bool ShowConnectDialog(HWND parent);

static bool g_PwdShown = false;
static std::string g_LoadedName; // saved session currently loaded into the Connection page ("" = none)

#define S3_MAX_SESSION_NAME 200
#define WM_APP_SHOW_UNREADABLE (WM_APP + 1)
static std::vector<AwsProfile> g_AwsProfiles;

BOOL InitFS()
{
    DFSImageList = ImageList_Create(16, 16, ILC_MASK | SalamanderGeneral->GetImageListColorFlags(), 2, 0);
    if (DFSImageList == NULL)
        return FALSE;

    ImageList_SetImageCount(DFSImageList, 2);
    ImageList_SetBkColor(DFSImageList, SalamanderGeneral->GetCurrentColor(SALCOL_ITEM_BK_NORMAL));
    ImageList_ReplaceIcon(DFSImageList, 0, LoadIcon(DLLInstance, MAKEINTRESOURCE(IDI_DIR)));
    ImageList_ReplaceIcon(DFSImageList, 1, LoadIcon(DLLInstance, MAKEINTRESOURCE(IDI_FILE)));

    return TRUE;
}

void ReleaseFS()
{
    if (DFSImageList != NULL)
    {
        ImageList_Destroy(DFSImageList);
        DFSImageList = NULL;
    }
}

CPluginFSInterfaceAbstract* WINAPI CPluginInterfaceForFS::OpenFS(const char* fsName, int fsNameIndex)
{
    return new CPluginFSInterface;
}

void WINAPI CPluginInterfaceForFS::CloseFS(CPluginFSInterfaceAbstract* fs)
{
    if (fs != NULL)
        delete (CPluginFSInterface*)fs;
}

void WINAPI CPluginInterfaceForFS::ExecuteChangeDriveMenuItem(int panel)
{
    if (ShowConnectDialog(SalamanderGeneral->GetMsgBoxParent()))
    {
        UpdateWindow(SalamanderGeneral->GetMainWindowHWND());
        char initialPath[MAX_PATH] = "/";
        if (!S3ActiveProfile.InitialBucket.empty())
        {
            if (S3ActiveProfile.InitialBucket[0] == '/')
                lstrcpynA(initialPath, S3ActiveProfile.InitialBucket.c_str(), MAX_PATH);
            else
                snprintf(initialPath, sizeof(initialPath), "/%s", S3ActiveProfile.InitialBucket.c_str());

            if (!S3ActiveProfile.InitialPath.empty() && S3ActiveProfile.InitialPath != "/")
            {
                S3Join(initialPath, S3ActiveProfile.InitialPath.c_str(), initialPath, MAX_PATH);
            }
        }
        else if (!S3ActiveProfile.InitialPath.empty())
        {
            lstrcpynA(initialPath, S3ActiveProfile.InitialPath.c_str(), MAX_PATH);
            S3Normalize(initialPath);
        }
        int failReason = 0;
        SalamanderGeneral->ChangePanelPathToPluginFS(panel, AssignedFSName, initialPath, &failReason);
    }
}

BOOL WINAPI CPluginInterfaceForFS::DisconnectFS(HWND parent, BOOL isInPanel, int panel,
                                                CPluginFSInterfaceAbstract* pluginFS,
                                                const char* pluginFSName, int pluginFSNameIndex)
{
    S3Conn.Disconnect();
    if (isInPanel)
    {
        SalamanderGeneral->DisconnectFSFromPanel(parent, panel);
    }
    return TRUE;
}

void WINAPI CPluginInterfaceForFS::ExecuteOnFS(int panel, CPluginFSInterfaceAbstract* pluginFS,
                                              const char* pluginFSName, int pluginFSNameIndex,
                                              CFileData& file, int isDir)
{
    CPluginFSInterface* fs = (CPluginFSInterface*)pluginFS;
    if (isDir) // subdirectory or up-dir
    {
        char newPath[MAX_PATH];
        if (isDir == 2) // parent directory
        {
            char currentPath[MAX_PATH];
            lstrcpynA(currentPath, fs->Path, MAX_PATH);
            S3Normalize(currentPath);
            size_t len = strlen(currentPath);
            if (len > 1 && currentPath[len - 1] == '/')
                currentPath[len - 1] = 0;
            const char* lastSlash = strrchr(currentPath, '/');
            char focusName[MAX_PATH] = "";
            if (lastSlash != NULL)
            {
                lstrcpynA(focusName, lastSlash + 1, MAX_PATH);
            }
            S3Parent(fs->Path, newPath, MAX_PATH);
            int failReason = 0;
            SalamanderGeneral->ChangePanelPathToPluginFS(panel, pluginFSName, newPath, &failReason, -1, focusName[0] ? focusName : NULL);
        }
        else // subdirectory
        {
            S3Join(fs->Path, file.Name, newPath, MAX_PATH);
            int failReason = 0;
            SalamanderGeneral->ChangePanelPathToPluginFS(panel, pluginFSName, newPath, &failReason);
        }
    }
    else // file: download to temp and open with associated application
    {
        SalamanderGeneral->SetUserWorkedOnPanelPath(panel);
        char remote[MAX_PATH];
        S3Join(fs->Path, file.Name, remote, MAX_PATH);
        std::string nameErr;
        if (!S3IsSafeLocalComponent(file.Name, remote, nameErr))
        {
            SalamanderGeneral->SalMessageBox(SalamanderGeneral->GetMsgBoxParent(), nameErr.c_str(),
                                             LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONEXCLAMATION);
            return;
        }
        // Fresh, unique temp folder: never overwrite an existing file in %TEMP%.
        char tmpBase[MAX_PATH], tmpDir[MAX_PATH], tmpFile[MAX_PATH];
        DWORD tmpLen = GetTempPathA(MAX_PATH, tmpBase);
        if (tmpLen == 0 || tmpLen >= MAX_PATH)
            return;
        bool haveDir = false;
        for (int attempt = 0; attempt < 100 && !haveDir; attempt++)
        {
            char sub[64];
            snprintf(sub, sizeof(sub), "s3plugin_%lu_%lu_%d", GetCurrentProcessId(), GetTickCount(), attempt);
            lstrcpynA(tmpDir, tmpBase, MAX_PATH);
            if (!SalamanderGeneral->SalPathAppend(tmpDir, sub, MAX_PATH))
                break;
            haveDir = CreateDirectoryA(tmpDir, NULL) != 0; // fails if it already exists
        }
        lstrcpynA(tmpFile, tmpDir, MAX_PATH);
        if (!haveDir || !SalamanderGeneral->SalPathAppend(tmpFile, file.Name, MAX_PATH))
        {
            SalamanderGeneral->SalMessageBox(SalamanderGeneral->GetMsgBoxParent(), "Cannot create a temporary file for the download.",
                                             LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONEXCLAMATION);
            return;
        }
        HWND parent = SalamanderGeneral->GetMsgBoxParent();
        std::string err;
        S3ProgressBegin(parent);
        if (S3EnsureConnected(parent) && S3DownloadSingleFile(remote, tmpFile, err, (int64_t)file.Size.Value))
        {
            S3ProgressEnd();
            ShellExecuteA(SalamanderGeneral->GetMainWindowHWND(), "open", tmpFile, NULL, tmpDir, SW_SHOWNORMAL);
        }
        else
        {
            S3ProgressEnd();
            char msg[600];
            snprintf(msg, sizeof(msg), LoadStr(IDS_ERR_DOWNLOAD), err.c_str());
            SalamanderGeneral->SalMessageBox(parent, msg, LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONEXCLAMATION);
        }
    }
}

BOOL WINAPI CPluginInterfaceForFS::ChangeDriveMenuItemContextMenu(HWND parent, int panel, int x, int y,
                                                                 CPluginFSInterfaceAbstract* pluginFS,
                                                                 const char* pluginFSName, int pluginFSNameIndex,
                                                                 BOOL isDetachedFS, BOOL& refreshMenu,
                                                                 BOOL& closeMenu, int& postCmd, void*& postCmdParam)
{
    return FALSE;
}

void WINAPI CPluginInterfaceForFS::ExecuteChangeDrivePostCommand(int panel, int postCmd, void* postCmdParam)
{
}

static void PopulateAwsProfiles(HWND hDlg)
{
    HWND hCombo = GetDlgItem(hDlg, IDC_PROFILES_COMBO);
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);

    SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)LoadStr(IDS_PROFILE_MANUAL));

    g_AwsProfiles = CAwsCredManager::LoadAllProfiles();
    for (const auto& p : g_AwsProfiles)
    {
        std::string label = "[" + p.Name + "] (" + (p.Region.empty() ? "us-east-1" : p.Region) + ")";
        SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)label.c_str());
    }

    SendMessage(hCombo, CB_SETCURSEL, g_AwsProfiles.empty() ? 0 : 1, 0);
}

static void PopulateRegions(HWND hDlg)
{
    HWND hCombo = GetDlgItem(hDlg, IDC_REGION);
    SendMessage(hCombo, CB_RESETCONTENT, 0, 0);

    const char* regions[] = {
        "us-east-1", "us-east-2", "us-west-1", "us-west-2",
        "eu-central-1", "eu-west-1", "eu-west-2", "eu-west-3", "eu-north-1",
        "ap-south-1", "ap-northeast-1", "ap-northeast-2", "ap-southeast-1", "ap-southeast-2",
        "ca-central-1", "sa-east-1"
    };

    for (const char* r : regions)
    {
        SendMessage(hCombo, CB_ADDSTRING, 0, (LPARAM)r);
    }
    SendMessage(hCombo, CB_SETCURSEL, 0, 0);
}

static void LoadProfileToDialog(HWND hDlg, const S3Profile& prof)
{
    SetDlgItemTextA(hDlg, IDC_ACCESSKEY, prof.AccessKeyId.c_str());
    SetDlgItemTextA(hDlg, IDC_SECRETKEY, prof.SecretAccessKey.c_str());
    SetDlgItemTextA(hDlg, IDC_SESSIONTOKEN, prof.SessionToken.c_str());
    SetDlgItemTextA(hDlg, IDC_REGION, prof.Region.empty() ? "us-east-1" : prof.Region.c_str());
    SetDlgItemTextA(hDlg, IDC_ENDPOINT, prof.Endpoint.c_str());
    SetDlgItemTextA(hDlg, IDC_BUCKET, prof.InitialBucket.c_str());
    SetDlgItemTextA(hDlg, IDC_PATH, prof.InitialPath.empty() ? "/" : prof.InitialPath.c_str());

    CheckDlgButton(hDlg, IDC_PATHSTYLE, prof.PathStyle ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(hDlg, IDC_USESSL, prof.UseSSL ? BST_CHECKED : BST_UNCHECKED);
}

// Whole text of a dialog control, any length (STS session tokens can be several kilobytes).
// The temporary buffer is wiped, because the control may hold a secret.
static std::string GetDlgItemString(HWND hDlg, int id)
{
    HWND hCtrl = GetDlgItem(hDlg, id);
    if (hCtrl == NULL)
        return std::string();
    int len = GetWindowTextLengthA(hCtrl);
    if (len <= 0)
        return std::string();
    std::vector<char> buf((size_t)len + 1, 0);
    int got = GetWindowTextA(hCtrl, buf.data(), len + 1);
    std::string s(buf.data(), got > 0 ? (size_t)got : 0);
    SecureZeroMemory(buf.data(), buf.size());
    return s;
}

static void ReadProfileFromDialog(HWND hDlg, S3Profile& prof)
{
    prof.AccessKeyId = GetDlgItemString(hDlg, IDC_ACCESSKEY);
    prof.SecretAccessKey = GetDlgItemString(hDlg, IDC_SECRETKEY);
    prof.SessionToken = GetDlgItemString(hDlg, IDC_SESSIONTOKEN);

    prof.Region = GetDlgItemString(hDlg, IDC_REGION);
    if (prof.Region.empty())
        prof.Region = "us-east-1";

    prof.Endpoint = GetDlgItemString(hDlg, IDC_ENDPOINT);
    prof.InitialBucket = GetDlgItemString(hDlg, IDC_BUCKET);
    prof.InitialPath = GetDlgItemString(hDlg, IDC_PATH);

    prof.PathStyle = (IsDlgButtonChecked(hDlg, IDC_PATHSTYLE) == BST_CHECKED);
    prof.UseSSL = (IsDlgButtonChecked(hDlg, IDC_USESSL) == BST_CHECKED);
}

// A stored secret that cannot be decrypted here (other Windows user or computer) is kept only for the same
// access key and only while the user leaves the field empty. A new secret key makes an undecryptable session
// token stale: it is dropped too (its blob is deleted on save).
static void CarryOverUnreadable(S3Profile& prof, const S3Profile& old)
{
    bool sameKey = (prof.AccessKeyId == old.AccessKeyId);
    bool newSecret = !prof.SecretAccessKey.empty() &&
                     (old.SecretUnreadable || prof.SecretAccessKey != old.SecretAccessKey);
    prof.SecretUnreadable = sameKey && old.SecretUnreadable && prof.SecretAccessKey.empty();
    prof.SecretBlob = prof.SecretUnreadable ? old.SecretBlob : std::vector<unsigned char>();
    prof.TokenUnreadable = sameKey && old.TokenUnreadable && prof.SessionToken.empty() && !newSecret;
    prof.TokenBlob = prof.TokenUnreadable ? old.TokenBlob : std::vector<unsigned char>();
}

static int FindSavedSession(const std::string& name)
{
    for (int i = 0; i < S3SavedProfileCount; i++)
    {
        if (S3SavedProfiles[i].Name == name)
            return i;
    }
    return -1;
}

static void RemoveSavedSession(int index)
{
    if (index < 0 || index >= S3SavedProfileCount)
        return;
    for (int i = index; i + 1 < S3SavedProfileCount; i++)
        S3SavedProfiles[i] = S3SavedProfiles[i + 1];
    S3SavedProfiles[S3SavedProfileCount - 1] = S3Profile();
    S3SavedProfileCount--;
}

static void PopulateSavedSessions(HWND hDlg, int select = 0)
{
    HWND hList = GetDlgItem(hDlg, IDC_SESSIONS);
    SendMessage(hList, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < S3SavedProfileCount; i++)
    {
        SendMessageA(hList, LB_ADDSTRING, 0, (LPARAM)S3SavedProfiles[i].Name.c_str());
    }
    if (S3SavedProfileCount > 0)
    {
        if (select < 0)
            select = 0;
        if (select >= S3SavedProfileCount)
            select = S3SavedProfileCount - 1;
        SendMessage(hList, LB_SETCURSEL, select, 0);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Session name prompt (IDD_INPUT)

struct CSessionNameParams
{
    const char* Title;
    std::string* Name;
};

static INT_PTR CALLBACK SessionNameDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        CSessionNameParams* p = (CSessionNameParams*)lParam;
        SetWindowLongPtr(hDlg, DWLP_USER, (LONG_PTR)p);
        PluginDarkMode_ApplyTitleBar(hDlg);
        SetWindowTextA(hDlg, p->Title);
        SetDlgItemTextA(hDlg, IDC_INPUTPROMPT, LoadStr(IDS_SESS_NAME_PROMPT));
        SendDlgItemMessage(hDlg, IDC_INPUTVAL, EM_LIMITTEXT, S3_MAX_SESSION_NAME, 0);
        SetDlgItemTextA(hDlg, IDC_INPUTVAL, p->Name->c_str());
        SendDlgItemMessage(hDlg, IDC_INPUTVAL, EM_SETSEL, 0, -1);
        SetFocus(GetDlgItem(hDlg, IDC_INPUTVAL));
        return FALSE; // focus set
    }

    case WM_THEMECHANGED:
    case WM_SETTINGCHANGE:
        PluginDarkMode_HandleThemeMessage(hDlg, uMsg, lParam);
        return TRUE;

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    {
        LRESULT brush = 0;
        if (PluginDarkMode_HandleCtlColor(uMsg, wParam, lParam, &brush))
            return (INT_PTR)brush;
        break;
    }

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK)
        {
            CSessionNameParams* p = (CSessionNameParams*)GetWindowLongPtr(hDlg, DWLP_USER);
            std::string name = GetDlgItemString(hDlg, IDC_INPUTVAL);
            size_t b = name.find_first_not_of(" \t");
            size_t e = name.find_last_not_of(" \t");
            name = (b == std::string::npos) ? std::string() : name.substr(b, e - b + 1);
            if (name.empty())
            {
                SalamanderGeneral->SalMessageBox(hDlg, LoadStr(IDS_SESS_NAME_EMPTY), LoadStr(IDS_PLUGINNAME),
                                                 MB_OK | MB_ICONEXCLAMATION);
                SetFocus(GetDlgItem(hDlg, IDC_INPUTVAL));
                return TRUE;
            }
            *p->Name = name;
            EndDialog(hDlg, IDOK);
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }
    return FALSE;
}

// Asks for a session name; 'name' is the proposed name on input. Returns false on Cancel.
static bool AskSessionName(HWND parent, int titleId, std::string& name)
{
    CSessionNameParams p;
    char title[200];
    lstrcpynA(title, LoadStr(titleId), sizeof(title));
    p.Title = title;
    p.Name = &name;
    return DialogBoxParamA(HLanguage, MAKEINTRESOURCEA(IDD_INPUT), parent, SessionNameDlgProc, (LPARAM)&p) == IDOK;
}

static bool ConfirmSessionMsg(HWND parent, int fmtId, const std::string& name)
{
    std::vector<char> msg(strlen(LoadStr(fmtId)) + name.size() + 16);
    _snprintf_s(msg.data(), msg.size(), _TRUNCATE, LoadStr(fmtId), name.c_str());
    return SalamanderGeneral->SalMessageBox(parent, msg.data(), LoadStr(IDS_PLUGINNAME),
                                            MB_YESNO | MB_ICONQUESTION) == IDYES;
}

static void ShowSaveResult(HWND hDlg, bool saved, bool reportSuccess)
{
    if (!saved)
        SalamanderGeneral->SalMessageBox(hDlg, LoadStr(IDS_MSG_SAVE_FAILED), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONEXCLAMATION);
    else if (reportSuccess)
        SalamanderGeneral->SalMessageBox(hDlg, LoadStr(IDS_MSG_SAVED), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
}

static void ShowUnreadableWarning(HWND hDlg, const S3Profile& prof)
{
    std::vector<char> msg(strlen(LoadStr(IDS_SECRET_UNREADABLE)) + prof.Name.size() + 16);
    _snprintf_s(msg.data(), msg.size(), _TRUNCATE, LoadStr(IDS_SECRET_UNREADABLE), prof.Name.c_str());
    SalamanderGeneral->SalMessageBox(hDlg, msg.data(), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONWARNING);
    SetFocus(GetDlgItem(hDlg, IDC_SECRETKEY));
}

static void ShowConnectPage(HWND hDlg, int page)
{
    BOOL showPage0 = (page == 0);
    HWND hChild = GetWindow(hDlg, GW_CHILD);
    while (hChild != NULL)
    {
        int id = GetDlgCtrlID(hChild);
        if (id != IDC_CATTREE && id != IDOK && id != IDC_SESS_SAVE && id != IDCANCEL && id != IDHELP)
        {
            if (id == IDC_SESSIONS || id == IDC_SESS_NEW || id == IDC_SESS_EDIT || id == IDC_SESS_SAVECUR ||
                id == IDC_SESS_DELETE || id == IDC_SESS_RENAME)
            {
                ShowWindow(hChild, showPage0 ? SW_HIDE : SW_SHOW);
            }
            else
            {
                ShowWindow(hChild, showPage0 ? SW_SHOW : SW_HIDE);
            }
        }
        hChild = GetWindow(hChild, GW_HWNDNEXT);
    }
    if (showPage0)
    {
        SetFocus(GetDlgItem(hDlg, IDC_ACCESSKEY));
    }
    else
    {
        PopulateSavedSessions(hDlg);
        SetFocus(GetDlgItem(hDlg, IDC_SESSIONS));
    }
    InvalidateRect(hDlg, NULL, TRUE);
}

// Switches to the Connection page through the tree (TVN_SELCHANGED shows the page).
static void SelectConnectionPage(HWND hDlg)
{
    HWND hTree = GetDlgItem(hDlg, IDC_CATTREE);
    TreeView_SelectItem(hTree, TreeView_GetRoot(hTree));
}

static int GetSelectedSession(HWND hDlg)
{
    int sel = (int)SendDlgItemMessage(hDlg, IDC_SESSIONS, LB_GETCURSEL, 0, 0);
    return (sel >= 0 && sel < S3SavedProfileCount) ? sel : -1;
}

// Loads saved session 'index' into the Connection page (Edit button, double-click).
static void LoadSavedSession(HWND hDlg, int index)
{
    S3ActiveProfile = S3SavedProfiles[index];
    g_LoadedName = S3ActiveProfile.Name;
    SelectConnectionPage(hDlg);
    LoadProfileToDialog(hDlg, S3ActiveProfile);
    if (S3ActiveProfile.SecretUnreadable || S3ActiveProfile.TokenUnreadable)
        ShowUnreadableWarning(hDlg, S3ActiveProfile);
}

static INT_PTR CALLBACK ConnectDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        PluginDarkMode_ApplyTitleBar(hDlg);
        PluginDarkMode_ApplyListTreeThemeRecursive(hDlg);

        PopulateAwsProfiles(hDlg);
        PopulateRegions(hDlg);

        HWND hTree = GetDlgItem(hDlg, IDC_CATTREE);
        TVINSERTSTRUCTA tvis = { 0 };
        tvis.hParent = TVI_ROOT;
        tvis.hInsertAfter = TVI_LAST;
        tvis.item.mask = TVIF_TEXT | TVIF_PARAM;
        tvis.item.pszText = LoadStr(IDS_TREE_CONNECTION);
        tvis.item.lParam = 0;
        HTREEITEM hItemConn = TreeView_InsertItem(hTree, &tvis);

        tvis.item.pszText = LoadStr(IDS_TREE_SAVED_SESSIONS);
        tvis.item.lParam = 1;
        TreeView_InsertItem(hTree, &tvis);

        TreeView_SelectItem(hTree, hItemConn);
        ShowConnectPage(hDlg, 0);

        g_PwdShown = false; // edit controls start masked (ES_PASSWORD)
        g_LoadedName.clear();
        if (!S3ActiveProfile.AccessKeyId.empty())
        {
            LoadProfileToDialog(hDlg, S3ActiveProfile);
            if (FindSavedSession(S3ActiveProfile.Name) >= 0)
                g_LoadedName = S3ActiveProfile.Name;
            if (S3ActiveProfile.SecretUnreadable || S3ActiveProfile.TokenUnreadable)
                PostMessage(hDlg, WM_APP_SHOW_UNREADABLE, 0, 0); // after the dialog is shown
        }
        else if (!g_AwsProfiles.empty())
        {
            S3Profile p;
            const auto& ap = g_AwsProfiles[0];
            p.AccessKeyId = ap.AccessKeyId;
            p.SecretAccessKey = ap.SecretAccessKey;
            p.SessionToken = ap.SessionToken;
            p.Region = ap.Region.empty() ? "us-east-1" : ap.Region;
            p.Endpoint = ap.EndpointUrl;
            p.UseSSL = true;
            p.PathStyle = ap.PathStyle;
            LoadProfileToDialog(hDlg, p);
        }
        else
        {
            CheckDlgButton(hDlg, IDC_USESSL, BST_CHECKED);
            SetDlgItemTextA(hDlg, IDC_REGION, "us-east-1");
            SetDlgItemTextA(hDlg, IDC_PATH, "/");
        }
        return TRUE;
    }

    case WM_APP_SHOW_UNREADABLE:
        ShowUnreadableWarning(hDlg, S3ActiveProfile);
        return TRUE;

    case WM_THEMECHANGED:
    case WM_SETTINGCHANGE:
    {
        PluginDarkMode_HandleThemeMessage(hDlg, uMsg, lParam);
        return TRUE;
    }

    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    {
        LRESULT brush = 0;
        if (PluginDarkMode_HandleCtlColor(uMsg, wParam, lParam, &brush))
            return (INT_PTR)brush;
        break;
    }

    case WM_NOTIFY:
    {
        NMHDR* pnm = (NMHDR*)lParam;
        if (pnm->idFrom == IDC_CATTREE && (pnm->code == TVN_SELCHANGEDA || pnm->code == TVN_SELCHANGEDW))
        {
            NMTREEVIEWA* pnmtv = (NMTREEVIEWA*)lParam;
            int page = (int)pnmtv->itemNew.lParam;
            ShowConnectPage(hDlg, page);
            return TRUE;
        }
        break;
    }

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case IDC_PROFILES_COMBO:
        {
            if (HIWORD(wParam) == CBN_SELCHANGE)
            {
                int sel = (int)SendDlgItemMessage(hDlg, IDC_PROFILES_COMBO, CB_GETCURSEL, 0, 0);
                if (sel > 0 && sel - 1 < (int)g_AwsProfiles.size())
                {
                    const auto& ap = g_AwsProfiles[sel - 1];
                    SetDlgItemTextA(hDlg, IDC_ACCESSKEY, ap.AccessKeyId.c_str());
                    SetDlgItemTextA(hDlg, IDC_SECRETKEY, ap.SecretAccessKey.c_str());
                    SetDlgItemTextA(hDlg, IDC_SESSIONTOKEN, ap.SessionToken.c_str());
                    if (!ap.Region.empty())
                        SetDlgItemTextA(hDlg, IDC_REGION, ap.Region.c_str());
                    if (!ap.EndpointUrl.empty())
                        SetDlgItemTextA(hDlg, IDC_ENDPOINT, ap.EndpointUrl.c_str());
                    CheckDlgButton(hDlg, IDC_PATHSTYLE, ap.PathStyle ? BST_CHECKED : BST_UNCHECKED);
                }
            }
            return TRUE;
        }

        case IDC_SESS_RELOAD_AWS:
        {
            PopulateAwsProfiles(hDlg);
            return TRUE;
        }

        case IDC_PWDEYE:
        {
            g_PwdShown = !g_PwdShown;
            const int secretIds[] = {IDC_SECRETKEY, IDC_SESSIONTOKEN};
            for (int id : secretIds)
            {
                HWND hPwd = GetDlgItem(hDlg, id);
                SendMessage(hPwd, EM_SETPASSWORDCHAR, g_PwdShown ? 0 : (WPARAM)'*', 0);
                InvalidateRect(hPwd, NULL, TRUE);
            }
            return TRUE;
        }

        case IDC_SESSIONS:
        {
            if (HIWORD(wParam) == LBN_DBLCLK)
            {
                int sel = GetSelectedSession(hDlg);
                if (sel >= 0)
                    LoadSavedSession(hDlg, sel);
            }
            return TRUE;
        }

        case IDC_SESS_EDIT:
        {
            int sel = GetSelectedSession(hDlg);
            if (sel >= 0)
                LoadSavedSession(hDlg, sel);
            else
                SalamanderGeneral->SalMessageBox(hDlg, LoadStr(IDS_SESS_NONE_SELECTED), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
            return TRUE;
        }

        case IDC_SESS_NEW:
        {
            // Empty Connection page with defaults (manual credentials, us-east-1, "/", HTTPS).
            g_LoadedName.clear();
            S3ActiveProfile = S3Profile();
            SendDlgItemMessage(hDlg, IDC_PROFILES_COMBO, CB_SETCURSEL, 0, 0);
            SelectConnectionPage(hDlg);
            LoadProfileToDialog(hDlg, S3Profile());
            SetFocus(GetDlgItem(hDlg, IDC_ACCESSKEY));
            return TRUE;
        }

        case IDC_SESS_DELETE:
        {
            int sel = GetSelectedSession(hDlg);
            if (sel < 0)
            {
                SalamanderGeneral->SalMessageBox(hDlg, LoadStr(IDS_SESS_NONE_SELECTED), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
                return TRUE;
            }
            std::string name = S3SavedProfiles[sel].Name;
            if (!ConfirmSessionMsg(hDlg, IDS_SESS_DELETE_CONFIRM, name))
                return TRUE;
            RemoveSavedSession(sel);
            if (g_LoadedName == name)
                g_LoadedName.clear();
            bool saved = S3SaveProfilesNow(); // rewrites ProfileN keys and deletes the now unused ones
            PopulateSavedSessions(hDlg, sel);
            SetFocus(GetDlgItem(hDlg, IDC_SESSIONS));
            ShowSaveResult(hDlg, saved, false);
            return TRUE;
        }

        case IDC_SESS_RENAME:
        {
            int sel = GetSelectedSession(hDlg);
            if (sel < 0)
            {
                SalamanderGeneral->SalMessageBox(hDlg, LoadStr(IDS_SESS_NONE_SELECTED), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONINFORMATION);
                return TRUE;
            }
            std::string oldName = S3SavedProfiles[sel].Name;
            std::string name = oldName;
            if (!AskSessionName(hDlg, IDS_SESS_RENAME_TITLE, name) || name == oldName)
                return TRUE;
            int other = FindSavedSession(name);
            if (other >= 0)
            {
                if (!ConfirmSessionMsg(hDlg, IDS_SESS_OVERWRITE, name))
                    return TRUE;
                RemoveSavedSession(other);
                if (other < sel)
                    sel--;
            }
            S3SavedProfiles[sel].Name = name;
            if (g_LoadedName == oldName)
                g_LoadedName = name;
            if (S3ActiveProfile.Name == oldName)
                S3ActiveProfile.Name = name;
            bool saved = S3SaveProfilesNow();
            PopulateSavedSessions(hDlg, sel);
            SetFocus(GetDlgItem(hDlg, IDC_SESSIONS));
            ShowSaveResult(hDlg, saved, false);
            return TRUE;
        }

        case IDC_SESS_SAVE:
        case IDC_SESS_SAVECUR:
        {
            S3Profile prof;
            ReadProfileFromDialog(hDlg, prof);

            // Proposed name: the session loaded into the page, else the initial bucket, else "S3-<region>".
            std::string name = g_LoadedName;
            if (name.empty())
                name = !prof.InitialBucket.empty() ? prof.InitialBucket : "S3-" + prof.Region;
            if (!AskSessionName(hDlg, IDS_SESS_SAVE_TITLE, name))
                return TRUE;
            prof.Name = name;

            int found = FindSavedSession(name);
            if (found >= 0)
            {
                if (!ConfirmSessionMsg(hDlg, IDS_SESS_OVERWRITE, name))
                    return TRUE;
                CarryOverUnreadable(prof, S3SavedProfiles[found]);
                S3SavedProfiles[found] = prof;
            }
            else if (S3SavedProfileCount < S3_MAX_PROFILES)
            {
                S3SavedProfiles[S3SavedProfileCount++] = prof;
                found = S3SavedProfileCount - 1;
            }
            else
            {
                char msg[512];
                _snprintf_s(msg, _TRUNCATE, LoadStr(IDS_SESS_TOO_MANY), S3_MAX_PROFILES);
                SalamanderGeneral->SalMessageBox(hDlg, msg, LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONEXCLAMATION);
                return TRUE;
            }
            g_LoadedName = name;
            if (S3ActiveProfile.Name == name)
                S3ActiveProfile = prof;
            bool saved = S3SaveProfilesNow();
            PopulateSavedSessions(hDlg, found);
            ShowSaveResult(hDlg, saved, true);
            return TRUE;
        }

        case IDOK:
        {
            {
                S3Profile prev = S3ActiveProfile;
                ReadProfileFromDialog(hDlg, S3ActiveProfile);
                CarryOverUnreadable(S3ActiveProfile, prev); // flags of the profile in use (warning on next open)
            }

            if (S3ActiveProfile.AccessKeyId.empty() || S3ActiveProfile.SecretAccessKey.empty())
            {
                SalamanderGeneral->SalMessageBox(hDlg, LoadStr(IDS_MSG_KEYS_EMPTY), LoadStr(IDS_PLUGINNAME), MB_OK | MB_ICONWARNING);
                return TRUE;
            }

            std::string err;
            if (!S3Conn.Connect(S3ActiveProfile, err))
            {
                SalamanderGeneral->SalMessageBox(hDlg, err.c_str(), LoadStr(IDS_TITLE_CONN_FAILED), MB_OK | MB_ICONERROR);
                return TRUE;
            }

            EndDialog(hDlg, IDOK);
            return TRUE;
        }

        case IDHELP:
            S3OpenHelp(hDlg, IDD_CONNECT);
            return TRUE;

        case IDCANCEL:
            EndDialog(hDlg, IDCANCEL);
            return TRUE;
        }
        break;
    }

    case WM_HELP:
        S3OpenHelp(hDlg, IDD_CONNECT);
        return TRUE;
    }
    return FALSE;
}

bool ShowConnectDialog(HWND parent)
{
    INT_PTR res = DialogBoxA(HLanguage, MAKEINTRESOURCEA(IDD_CONNECT), parent, ConnectDlgProc);
    return (res == IDOK);
}
