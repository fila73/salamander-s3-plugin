# Amazon S3 Plugin for Open Salamander (x64)

A standalone **Amazon S3** and S3-compatible cloud object storage filesystem plugin for [Open Salamander 5.0](https://github.com/OpenSalamander/salamander) (x64).

> Copyright © 2026 fila-73  
> Based on Open Salamander SDK.

**Current version: 0.2.0** (file version of `s3.spl` / `.slg` is shown as `0.2 (x64)`; the trailing `.0` is omitted by the SDK version macro).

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
  - Support for Temporary Credentials & **STS Session Tokens** (`x-amz-security-token`).
  - Automatic detection and parsing of local **`~/.aws/credentials`** and **`~/.aws/config`** profiles (e.g., `[default]`, `[prod]`, `[stage]`).
  - Manual credential configuration with custom region and endpoint URL support.
  - Profile storage in the Windows Registry.

- **Filesystem & Object Operations**:
  - Root bucket listing (`s3:/`) displaying all accessible buckets.
  - Virtual folder navigation within buckets.
  - **Resumable Downloads & Uploads** with progress bar (using HTTP Range headers).
  - File and folder deletion (including bulk object deletion).
  - Create new buckets and virtual directories.
  - Rename and move objects via S3 `CopyObject` + `DeleteObject`.
  - Calculate folder sizes.
  - Edit remote files directly (F4 – downloads to temp, opens editor, auto-uploads on save).
  - Object metadata and properties viewer (StorageClass, ETag, Content-Length).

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
| `src/menu.cpp` | Menu command handlers (Disconnect, Calculate Size, Edit file). |
| `src/lang/` | English and Czech resource string definitions and dialog templates. |
| `test/test_sigv4.cpp` | Unit tests for SigV4 signing and AWS credential parsing. |

---

## Building

Requires Visual Studio (MSVC, x64) and the Open Salamander plugin SDK (`plugins\shared`). The SDK is looked up in `..\..\samandarin\src` relative to this repository; override with `/p:SalamanderSdkDir=<path to a directory containing plugins\shared>`.

```powershell
MSBuild src\vcxproj\s3.vcxproj /p:Configuration=Release /p:Platform=x64
```

Output goes to `build\Release_x64\`: `s3.spl`, `lang\english.slg` and `lang\czech.slg`.

The version is set in `srcersinfo.rh2` (`VERSINFO_MAJOR`, `VERSINFO_MINORA`, `VERSINFO_MINORB`) and must match the release tag (tag `v0.2.0` = `0 / 2 / 0`), because the updater compares the file version of `s3.spl` with its catalog.

### Help

The plugin has an in-plugin HTML Help (CHM) in English and Czech: a user guide, a step-by-step procedure for obtaining AWS credentials (IAM user, access key, minimal S3 policy), notes on S3-compatible services (MinIO, Backblaze B2, Wasabi, ...) and troubleshooting. It opens with the **Help** button / **F1** in the Connect dialog and with the **Help (S3)** item of the plugin menu.

**Building help.** Requires HTML Help Workshop (`hhc.exe`; found in `%LOCALAPPDATA%\Programs\HTML Help Workshop` or `Program Files (x86)`, or set the `HHC` environment variable). Sources are in `src\help\english` and `src\help\czech` (UTF-8 pages; the Czech `.hhp/.hhc/.hhk` are Windows-1250 on purpose, as required by the compiler). Run:

```powershell
src\help\compile.bat
```

Output: `build\Release_x64\help\english\s3.chm` and `build\Release_x64\help\czech\s3.chm`. The `.chm` files are not committed. Open Salamander looks for the plugin help (`SetHelpFileName("s3.chm")`) in its own `help\<language>\` folder, so for a release copy them to `help\english\s3.chm` and `help\czech\s3.chm` next to Salamander's `help` folder (release layout: `s3\s3.spl`, `s3\lang\*.slg`, `help\english\s3.chm`, `help\czech\s3.chm`).

---

## License
Open Salamander SDK (SPDX / GPL-2.0-or-later). Core custom components Copyright © 2026 fila-73.
