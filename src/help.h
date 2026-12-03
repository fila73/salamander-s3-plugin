// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (c) 2026 Open Salamander Authors & fila-73
// Amazon S3 Plugin: opening the plugin's own HTML Help (s3.chm)

#pragma once

// Opens s3.chm in the language of the loaded language module (czech.slg -> czech, otherwise english).
// Search order: <plugin dir>\help\<lang>, <plugin dir>\help\english, <Salamander dir>\help\<lang>,
// <Salamander dir>\help\english. 'contextId' == 0 shows the table of contents, otherwise the topic
// mapped to that ID in the CHM [MAP] section. If no CHM is found, a plugin message box names the
// expected folder (the host's "help not found" box is never used).
void S3OpenHelp(HWND parent, DWORD contextId = 0);

// Closes help windows and unloads hhctrl.ocx (plugin unload).
void S3HelpRelease();
