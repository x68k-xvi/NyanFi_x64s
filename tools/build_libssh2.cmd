@echo off
rem Build libssh2.dll (x64, static OpenSSL, static CRT) for NyanFi SFTP support.
rem Requires git, CMake and Visual Studio (with vcpkg). Output: build\libssh2\libssh2.dll
rem OpenSSL is built by vcpkg; its version is fixed by tools\vcpkg\vcpkg.json.
rem The commit is pinned: libssh2 1.11.1 lacks the 2026 security fixes.
rem ssh-rsa (SHA-1) is off by default. It is enabled for old servers (e.g. OpenSSH 5.3).
setlocal
set COMMIT=3bfcaac57ec2d9f57f8bb2b4c39092c5caae54ae
set WORK=%~dp0..\build\libssh2
set VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set VSDIR=%%i
set VCPKG=%VSDIR%\VC\vcpkg\vcpkg.exe
if not exist "%VCPKG%" echo vcpkg not found && exit /b 1
set VCP=%~dp0..\build\vcpkg
set X_VCPKG_REGISTRIES_CACHE=%VCP%\registries
if not exist "%X_VCPKG_REGISTRIES_CACHE%" mkdir "%X_VCPKG_REGISTRIES_CACHE%"
"%VCPKG%" install --triplet x64-windows-static --x-manifest-root="%~dp0vcpkg" ^
  --x-install-root="%VCP%\installed" --x-buildtrees-root="%VCP%\bt" ^
  --x-packages-root="%VCP%\pkg" --downloads-root="%VCP%\downloads" || exit /b 1
set SSL=%VCP%\installed\x64-windows-static
if not exist "%WORK%\src\.git" git clone https://github.com/libssh2/libssh2.git "%WORK%\src" || exit /b 1
git -C "%WORK%\src" checkout -q %COMMIT% || exit /b 1
cmake -S "%WORK%\src" -B "%WORK%\out-openssl" -A x64 -DBUILD_SHARED_LIBS=ON -DBUILD_STATIC_LIBS=OFF ^
  -DCRYPTO_BACKEND=OpenSSL -DENABLE_ZLIB_COMPRESSION=OFF ^
  -DOPENSSL_ROOT_DIR="%SSL%" -DOPENSSL_USE_STATIC_LIBS=ON -DOPENSSL_MSVC_STATIC_RT=ON ^
  -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF ^
  -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded ^
  "-DCMAKE_C_FLAGS=/DWIN32 /D_WINDOWS /DLIBSSH2_RSA_SHA1_ENABLE" || exit /b 1
cmake --build "%WORK%\out-openssl" --config Release || exit /b 1
for /r "%WORK%\out-openssl" %%f in (libssh2.dll) do if exist "%%f" copy /y "%%f" "%WORK%\libssh2.dll"
if not exist "%WORK%\libssh2.dll" exit /b 1
copy /y "%SSL%\share\openssl\copyright" "%~dp0..\source\libssh2\COPYING.openssl"
