#pragma once
// The release version: title footer, release file names (tools/make_release.ps1), the Android versionName and the
// Windows file properties (app/windows_version.rc; MVR_VERSION_NUM = major, minor, patch, beta number).
#define MVR_VERSION "1.0 Beta 5"
#define MVR_VERSION_NUM 1, 0, 0, 5
// The title footer says "preview" until the Beta 5 release builds are made (set to "" for the release).
#define MVR_PRERELEASE " preview"
