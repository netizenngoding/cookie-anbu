@echo off
setlocal
pushd "%~dp0" || exit /b 1
if not exist ".\Proxy.exe" (
    echo Proxy.exe tidak ditemukan. Ekstrak seluruh ZIP lalu letakkan launcher ini di sebelah Proxy.exe.
    pause
    popd
    exit /b 1
)
".\Proxy.exe" %*
set "result=%errorlevel%"
if not "%result%"=="0" (
    echo.
    echo Proxy berhenti dengan kode %result%. Lihat pesan di atas atau proxy.log jika tersedia.
    pause
)
popd
exit /b %result%
