@echo off
REM Run the market history test suite (Windows).
REM Usage: run_tests.bat [output_dir]
REM   output_dir defaults to results\

setlocal EnableDelayedExpansion

set "SCRIPT_DIR=%~dp0"
set "PROJECT_ROOT=%SCRIPT_DIR%..\..\"
set "TEST_FILE=%SCRIPT_DIR%market_history_test.cpp"
if "%~1"=="" (
    set "OUTPUT_DIR=%SCRIPT_DIR%results\"
) else (
    set "OUTPUT_DIR=%~1"
    if not "%OUTPUT_DIR:~-1%"=="\" set "OUTPUT_DIR=%OUTPUT_DIR%\"
)

set "JSON_OUT=%OUTPUT_DIR%market_history_results.json"
set "HTML_OUT=%OUTPUT_DIR%market_history_results.html"
set "RAW_OUT=%OUTPUT_DIR%test_raw_output.txt"

if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"

echo ==================================================
echo  Market History Test Suite
echo  Project root: %PROJECT_ROOT%
echo  Test file:    %TEST_FILE%
echo  Output dir:   %OUTPUT_DIR%
echo ==================================================

REM --- Compile ---
echo [1/2] Compiling test...
g++ -std=c++17 -O2 ^
    -I"%PROJECT_ROOT%backend\src" ^
    -I"%PROJECT_ROOT%backend\build\_deps\crow-src\include" ^
    -I"%PROJECT_ROOT%backend\build\_deps\asio-src\asio\include" ^
    "%TEST_FILE%" ^
    "%PROJECT_ROOT%backend\src\market\MarketData.cpp" ^
    "%PROJECT_ROOT%backend\src\market\HistoricalDataStore.cpp" ^
    "%PROJECT_ROOT%backend\src\market\ReplayEngine.cpp" ^
    "%PROJECT_ROOT%backend\src\util\Sha256.cpp" ^
    "%PROJECT_ROOT%backend\src\util\TimeUtil.cpp" ^
    -pthread ^
    -o "%OUTPUT_DIR%market_history_test.exe"

if %errorlevel% neq 0 (
    echo ERROR: Compilation failed.
    exit /b 1
)
echo Compilation OK.

REM --- Run ---
echo [2/2] Running test...
cd /d "%PROJECT_ROOT%"
"%OUTPUT_DIR%market_history_test.exe" > "%RAW_OUT%" 2>&1
set "RAW_EXIT=%errorlevel%"
type "%RAW_OUT%"

REM Build JSON result
if %RAW_EXIT% equ 0 (
    set "STATUS=passed"
) else (
    set "STATUS=failed"
)

> "%JSON_OUT%" (
    echo {
    echo   "suite": "market_history",
    echo   "status": "%STATUS%",
    echo   "exit_code": %RAW_EXIT%,
    echo   "test_file": "market_history_test.cpp",
    echo   "generated_at": "%date% %time%",
    echo   "output": "see test_raw_output.txt"
    echo }
)

REM Build HTML result
echo ^<!DOCTYPE html> > "%HTML_OUT%"
echo ^<html lang="en"^> >> "%HTML_OUT%"
echo ^<head^> >> "%HTML_OUT%"
echo ^<meta charset="utf-8"^> >> "%HTML_OUT%"
echo ^<title^>Market History Test Results^</title^> >> "%HTML_OUT%"
echo ^<style^> >> "%HTML_OUT%"
echo body { font-family: Arial, Helvetica, sans-serif; margin: 2rem; background: #f5f5f5; } ^>> "%HTML_OUT%"
echo h1 { color: #1f3864; } ^>> "%HTML_OUT%"
echo .status { font-size: 1.2rem; font-weight: bold; padding: 0.5rem 1rem; border-radius: 4px; display: inline-block; } ^>> "%HTML_OUT%"
echo .passed { background: #d4edda; color: #155724; border: 1px solid #c3e6cb; } ^>> "%HTML_OUT%"
echo .failed { background: #f8d7da; color: #721c24; border: 1px solid #f5c6cb; } ^>> "%HTML_OUT%"
echo pre { background: #fff; border: 1px solid #ccc; padding: 1rem; overflow-x: auto; white-space: pre-wrap; } ^>> "%HTML_OUT%"
echo .meta { color: #555; font-size: 0.9rem; margin-bottom: 1rem; } ^>> "%HTML_OUT%"
echo ^</style^> >> "%HTML_OUT%"
echo ^</head^> >> "%HTML_OUT%"
echo ^<body^> >> "%HTML_OUT%"
echo ^<h1^>Market History Test Suite^</h1^> >> "%HTML_OUT%"
echo ^<div class="meta"^> >> "%HTML_OUT%"
echo ^<strong^>Status:^</strong^> <span class="status %STATUS%">%STATUS% (exit code %RAW_EXIT%)^</span><br^> >> "%HTML_OUT%"
echo ^<strong^>Test file:^</strong^> market_history_test.cpp<br^> >> "%HTML_OUT%"
echo ^<strong^>Generated at:^</strong^> %date% %time%<br^> >> "%HTML_OUT%"
echo ^<strong^>Output dir:^</strong^> %OUTPUT_DIR%<br^> >> "%HTML_OUT%"
echo ^</div^> >> "%HTML_OUT%"
echo ^<h2^>Raw Output^</h2^> >> "%HTML_OUT%"
echo ^<pre^> >> "%HTML_OUT%"
type "%RAW_OUT%" >> "%HTML_OUT%"
echo ^</pre^> >> "%HTML_OUT%"
echo ^</body^> >> "%HTML_OUT%"
echo ^</html^> >> "%HTML_OUT%"

echo.
echo ==================================================
echo  Results:
echo   JSON: %JSON_OUT%
echo   HTML: %HTML_OUT%
echo   Raw:  %RAW_OUT%
echo  Status: %STATUS% (exit code %RAW_EXIT%)
echo ==================================================

exit /b %RAW_EXIT%
