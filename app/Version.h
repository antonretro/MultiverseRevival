#pragma once
// The release version: title footer, release file names (tools/make_release.ps1), the Android versionName and the
// Windows file properties (app/windows_version.rc; MVR_VERSION_NUM = major, minor, beta, beta patch; 10 = the release after beta 9).
#define MVR_VERSION "1.0.1"
#define MVR_VERSION_NUM 1, 0, 10, 1
// Keep development builds visibly marked until release.
#define MVR_PRERELEASE ""
