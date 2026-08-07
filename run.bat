@echo off
chcp 65001 >nul
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"

set "EXE=%~dp0quadtree_compress.exe"
if not exist "%EXE%" set "EXE=%~dp0build\quadtree_compress.exe"
if not exist "%EXE%" (
  echo [ОШИБКА] Не найден quadtree_compress.exe рядом с этим скриптом.
  goto :end
)

set "TARGET_N=2000"
set "THRESHOLD=0.25"
set "DATA_DIR="
set "HDR="

REM ============================================================
REM  Режим 1: перетащили .hdr или папку на этот .bat
REM ============================================================
if "%~1"=="" goto :no_args

if /I "%~x1"==".hdr" (
  set "HDR=%~f1"
  set "DATA_DIR=%~dp1"
  goto :resolve
)

if exist "%~1\" (
  set "DATA_DIR=%~f1"
  if not "!DATA_DIR:~-1!"=="\" set "DATA_DIR=!DATA_DIR!\"
  goto :find_hdr
)

echo [ОШИБКА] Перетащите на run.bat либо файл .hdr, либо папку с данными.
echo Получено: %~1
goto :end

:no_args
REM ============================================================
REM  Режим 2: двойной щелчок — ищем данные в текущей папке
REM ============================================================
set "DATA_DIR=%~dp0"
goto :find_hdr

:find_hdr
set "HDR="
for %%F in ("%DATA_DIR%*_DIS.hdr") do (
  if exist "%%~fF" (
    set "HDR=%%~fF"
    goto :resolve
  )
)
for %%F in ("%DATA_DIR%*.hdr") do (
  if exist "%%~fF" (
    set "HDR=%%~fF"
    goto :resolve
  )
)

echo.
echo В папке не найден .hdr:
echo   %DATA_DIR%
echo.
echo Укажите полный путь к .hdr ^(или Enter для выхода^):
set /p "HDR="
if not defined HDR goto :end
if not exist "%HDR%" (
  echo [ОШИБКА] Файл не найден: %HDR%
  goto :end
)
for %%F in ("%HDR%") do (
  set "DATA_DIR=%%~dpF"
)

:resolve
if not defined HDR (
  echo [ОШИБКА] Не задан .hdr файл.
  goto :end
)
if not exist "%HDR%" (
  echo [ОШИБКА] HDR не найден: %HDR%
  goto :end
)
if not defined DATA_DIR (
  for %%F in ("%HDR%") do set "DATA_DIR=%%~dpF"
)

echo.
echo HDR:          %HDR%
echo Папка данных: %DATA_DIR%
echo.

call :find_one "DIS" "файл смещений (*_DIS)"
if errorlevel 1 goto :end
set "DISPLACEMENT=!FOUND!"

call :find_one "DEM" "файл D / DEM (*_DEM)"
if errorlevel 1 goto :end
set "FILE_D=!FOUND!"

call :find_one "ALOS" "файл A (*_ALOS)"
if errorlevel 1 goto :end
set "FILE_A=!FOUND!"

call :find_one "ILOS" "файл I (*_ILOS)"
if errorlevel 1 goto :end
set "FILE_I=!FOUND!"

call :find_one "COH" "маска качества (*_COH)"
if errorlevel 1 goto :end
set "MASK=!FOUND!"

echo Найдены файлы:
echo   смещения : !DISPLACEMENT!
echo   D / DEM  : !FILE_D!
echo   A / ALOS : !FILE_A!
echo   I / ILOS : !FILE_I!
echo   маска    : !MASK!
echo.

set /p "TASK=Порог маски качества [Enter = %THRESHOLD%]: "
if defined TASK set "THRESHOLD=!TASK!"

REM thr025 для 0.25, thr030 для 0.3 и т.п.
set "THRTAG="
for /f "usebackq delims=" %%A in (`powershell -NoProfile -Command "$t=[double]::Parse('!THRESHOLD!'.Replace(',','.'), [cultureinfo]::InvariantCulture); if ($t -le 0) { exit 1 }; 'thr{0:D3}' -f [int][math]::Round($t * 100)"`) do set "THRTAG=%%A"
if not defined THRTAG (
  echo [ОШИБКА] Некорректный порог: !THRESHOLD!
  goto :end
)

for %%F in ("%HDR%") do set "BASE=%%~nF"
if /I "!BASE:~-4!"=="_DIS" set "BASE=!BASE:~0,-4!"

set "OUT_QBT=%DATA_DIR%!BASE!_!THRTAG!_quadtree.qbt"
set "OUT_RECON=%DATA_DIR%!BASE!_!THRTAG!_recon.bin"

echo.
echo Порог: !THRESHOLD!  ^(!THRTAG!^)
echo Выход:
echo   !OUT_QBT!
echo   !OUT_RECON!
echo.
echo Запуск...
echo.
"%EXE%" "%HDR%" "!DISPLACEMENT!" "!FILE_D!" "!FILE_A!" "!FILE_I!" "!MASK!" "!OUT_QBT!" "!OUT_RECON!" !THRESHOLD! !TARGET_N!
set "ERR=!ERRORLEVEL!"
echo.
if "!ERR!"=="0" (
  echo Готово.
) else (
  echo [ОШИБКА] Код выхода: !ERR!
)
goto :end

REM ------------------------------------------------------------
:find_one
set "SUFFIX=%~1"
set "LABEL=%~2"
set "FOUND="

for %%F in ("%DATA_DIR%*_%SUFFIX%") do (
  if exist "%%~fF" (
    if /I not "%%~xF"==".hdr" (
      set "FOUND=%%~fF"
      exit /b 0
    )
  )
)
for %%E in (bin dat img) do (
  for %%F in ("%DATA_DIR%*_%SUFFIX%.%%E") do (
    if exist "%%~fF" (
      set "FOUND=%%~fF"
      exit /b 0
    )
  )
)

echo [ОШИБКА] Не найден %LABEL%
echo Папка: %DATA_DIR%
echo.
set /p "FOUND=Укажите полный путь вручную ^(Enter = выход^): "
if not defined FOUND exit /b 1
if not exist "!FOUND!" (
  echo [ОШИБКА] Файл не найден: !FOUND!
  exit /b 1
)
exit /b 0

:end
echo.
pause
endlocal
