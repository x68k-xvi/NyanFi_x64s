@echo off
rem Build libssh2.dll (x64, WinCNG, static CRT) for NyanFi SFTP support.
rem Requires git, CMake and Visual Studio. Output: build\libssh2\libssh2.dll
rem The commit is pinned: libssh2 1.11.1 lacks the 2026 security fixes.
setlocal
set COMMIT=3bfcaac57ec2d9f57f8bb2b4c39092c5caae54ae
set WORK=%~dp0..\build\libssh2
if not exist "%WORK%\src\.git" git clone https://github.com/libssh2/libssh2.git "%WORK%\src" || exit /b 1
git -C "%WORK%\src" checkout -q %COMMIT% || exit /b 1
cmake -S "%WORK%\src" -B "%WORK%\out" -A x64 -DBUILD_SHARED_LIBS=ON -DBUILD_STATIC_LIBS=OFF ^
  -DCRYPTO_BACKEND=WinCNG -DENABLE_ECDSA_WINCNG=ON -DENABLE_ZLIB_COMPRESSION=OFF ^
  -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF ^
  -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded || exit /b 1
cmake --build "%WORK%\out" --config Release || exit /b 1
for /r "%WORK%\out" %%f in (libssh2.dll) do if exist "%%f" copy /y "%%f" "%WORK%\libssh2.dll"
if not exist "%WORK%\libssh2.dll" exit /b 1
