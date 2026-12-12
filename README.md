# Amazon S3 Plugin for Open Salamander (x64)

A standalone **Amazon S3** and S3-compatible cloud object storage filesystem plugin for [Open Salamander 5.0](https://github.com/OpenSalamander/salamander) (x64).

> Copyright © 2026 fila-73  
> Based on Open Salamander SDK.

**Current version: 1.1** (release tag `v1.1`; file version of `s3.spl` / `.slg` is `1.1 (x64)`). The first public release `v0.1.0` already carried file version `1.0`, so this release continues at 1.1 to stay newer in the update catalog.

---

## Key Features

- **Broad Cloud Storage Compatibility**:
  - **AWS S3** (all standard AWS regions)
  - **MinIO** (self-hosted / on-premises)
  - **Cloudflare R2**
  - **Wasabi Hot Cloud Storage**
  - **Backblaze B2** (S3-compatible API)
  - **Ceph / LocalStack / DigitalOcean Spaces / Linode Object Storage**

- **Authentication & Security**:
  - Full **AWS Signature Version 4 (SigV4)** request signing implementation.
  - Native Windows Cryptography Next Generation (**`bcrypt.dll`**) for fast SHA-256 and HMAC-SHA256 calculation.
  - Temporary credentials: **STS session token** field in the Connect dialog (also read from `aws_session_token` in AWS profiles), sent as `x-amz-security-token`.
  - Automatic detection and parsing of local **`~/.aws/credentials`** and **`~/.aws/config`** profiles (e.g., `[default]`, `[prod]`, `[stage]`).
  - Manual credential configuration with custom region and endpoint URL support.
  - Saved sessions in Open Salamander's configuration (registry or configuration file); the secret access key and session token are encrypted with Windows DPAPI (current Windows user, this computer).

- **Filesystem & Object Operations**:
  - Root bucket listing (`s3:/`) displaying all accessible buckets.
  - Virtual folder navigation within buckets.
  - Copy (F5) between S3 and disk in both directions, with a progress window (single uploads up to 5 GiB; interrupted transfers are not resumed).
  - View files (F3): the object is downloaded to Salamander's cache and opened in the viewer.
  - Delete files, folders and buckets (F8).
  - Create buckets and folders (F7).
  - Rename objects and folders (Shift+F6) via S3 `CopyObject` + `DeleteObject`, with verification before the original is deleted.
  - Calculate folder sizes (plugin menu).
  - Not supported: Move (F6), editing remote files in place (F4), a properties dialog, changing attributes, copying S3 to S3.

- **Modern Architecture & UI**:
  - Native high-performance HTTPS/HTTP networking via **WinHTTP** (`winhttp.dll`), supporting TLS 1.2/1.3 and system proxy settings.
  - Full Dark Mode integration matching Open Salamander theme.
  - Multi-language localization (`English.slg` and `Czech.slg`).

---

## Project Structure

| File / Directory | Description |
|------------------|-------------|
| `src/s3sigv4.h/.cpp` | AWS SigV4 request signing engine (Canonical Request, string to sign, HMAC SHA-256 derivation). |
| `src/awscred.h/.cpp` | Parser for `~/.aws/credentials` and `~/.aws/config` configuration files. |
| `src/s3conn.h/.cpp` | REST API communication layer over Windows WinHTTP (ListBuckets, ListObjectsV2 with continuation tokens, GetObject, PutObject, DeleteObject, HeadObject). |
| `src/s3glue.h/.cpp` | Integration glue between Open Salamander FS interface and `CS3Connection`. |
| `src/fs1.cpp` | Connection dialog (`ConnectDlgProc`), profile tree, and credential setup UI. |
| `src/fs2.cpp` | Main filesystem operations (ChangePath, ListCurrentPath, Copy, Delete, CreateDir, QuickRename, Properties). |
| `src/menu.cpp` | Menu command handlers (Calculate Folder Size, Disconnect, Help). |
| `src/help.h/.cpp` | Opens the plugin's own CHM (language from the loaded `.slg`, fallback to English). |
| `src/lang/` | English and Czech resource string definitions and dialog templates. |
| `test/test_sigv4.cpp` | Unit tests for SigV4 signing and AWS credential parsing. |

---

## Building

Requires Visual Studio (MSVC, x64) and the Open Salamander plugin SDK (`plugins\shared`). The SDK is looked up in `..\..\samandarin\src` relative to this repository; override with `/p:SalamanderSdkDir=<path to a directory containing plugins\shared>`.

```powershell
MSBuild src\vcxproj\s3.vcxproj /p:Configuration=Release /p:Platform=x64
```

Output goes to `build\Release_x64\`: `s3.spl`, `lang\english.slg` and `lang\czech.slg`.

The version is set in `src/versinfo.rh2` (`VERSINFO_MAJOR`, `VERSINFO_MINORA`, `VERSINFO_MINORB`) and must match the release tag (tag `v1.1` = `1 / 1 / 0`, file version `1.1 (x64)`), because the updater compares the file version of `s3.spl` with its catalog (the platform suffix is ignored).

### Help

The plugin has an in-plugin HTML Help (CHM) in English and Czech: a user guide, a step-by-step procedure for obtaining AWS credentials (IAM user, access key, minimal S3 policy), notes on S3-compatible services (MinIO, Backblaze B2, Wasabi, ...) and troubleshooting. It opens with the **Help** button / **F1** in the Connect dialog and with the **Help (S3)** item of the plugin menu.

**Building help.** Requires HTML Help Workshop (`hhc.exe`; found in `%LOCALAPPDATA%\Programs\HTML Help Workshop` or `Program Files (x86)`, or set the `HHC` environment variable). Sources are in `src\help\english` and `src\help\czech` (UTF-8 pages; the Czech `.hhp/.hhc/.hhk` are Windows-1250 on purpose, as required by the compiler). Run:

```powershell
src\help\compile.bat
```

Output: `build\Release_x64\help\english\s3.chm` and `build\Release_x64\help\czech\s3.chm`, i.e. in `help\<language>\` next to `s3.spl`. The `.chm` files are not committed.

**How the help is found.** The plugin opens its CHM itself (not through Salamander's help lookup). The language is the language of the plugin's loaded language module: `czech.slg` opens the Czech help, any other language the English one. The first existing file wins:

1. `<plugin folder>\help\<language>\s3.chm`
2. `<plugin folder>\help\english\s3.chm`
3. `<Salamander folder>\help\<language>\s3.chm`, then `<Salamander folder>\help\english\s3.chm`

If none exists, a message box shows the folder where the help is expected (1).

**Release zip layout** (contents of `build\Release_x64`, unpacked to `plugins\s3\`):

```
plugins\s3\s3.spl
plugins\s3\lang\english.slg
plugins\s3\lang\czech.slg
plugins\s3\help\english\s3.chm
plugins\s3\help\czech\s3.chm
```

---

## License
Open Salamander SDK (SPDX / GPL-2.0-or-later). Core custom components Copyright © 2026 fila-73.
