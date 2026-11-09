@echo off
REM Run the Finnhub API integration test suite (Windows).
REM Usage: run_tests.bat [output_dir]
REM   output_dir defaults to results\
REM
REM The API key is read ONLY from FINNHUB_API_KEY in <project root>\.env
REM (project root = two levels above this script). No environment-variable
REM or other-path fallback.
REM
REM Outputs: finnhub_results.json, finnhub_results.html, test_raw_output.txt

setlocal EnableDelayedExpansion

set "SCRIPT_DIR=%~dp0"
set "PROJECT_ROOT=%SCRIPT_DIR%..\..\"
set "ENV_FILE=%PROJECT_ROOT%.env"
set "TEST_FILE=%SCRIPT_DIR%finnhub_integration_test.cpp"
if "%~1"=="" (
    set "OUTPUT_DIR=%SCRIPT_DIR%results"
) else (
    set "OUTPUT_DIR=%~1"
)
REM Remove trailing backslash (a trailing \ before a closing quote breaks argument passing)
if "%OUTPUT_DIR:~-1%"=="\" set "OUTPUT_DIR=%OUTPUT_DIR:~0,-1%"

set "JSON_OUT=%OUTPUT_DIR%\finnhub_results.json"
set "HTML_OUT=%OUTPUT_DIR%\finnhub_results.html"
set "RAW_OUT=%OUTPUT_DIR%\test_raw_output.txt"
set "BIN_OUT=%OUTPUT_DIR%\finnhub_test.exe"

if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"

echo ==================================================
echo  Finnhub API Integration Test Suite
echo  Project root: %PROJECT_ROOT%
echo  Env file:     %ENV_FILE%
echo  Test file:    %TEST_FILE%
echo  Output dir:   %OUTPUT_DIR%
echo ==================================================

REM --- Check .env (the key itself is parsed by the test program; never printed) ---
if not exist "%ENV_FILE%" (
    echo ERROR: %ENV_FILE% not found.
    echo   Create it with a line:  FINNHUB_API_KEY=your_key
    exit /b 2
)
findstr /i /c:"FINNHUB_API_KEY" "%ENV_FILE%" >nul
if errorlevel 1 (
    echo ERROR: FINNHUB_API_KEY is not defined in %ENV_FILE%
    exit /b 2
)
echo .env found, FINNHUB_API_KEY entry present.

REM --- Compile ---
echo [1/2] Compiling test...
g++ -std=c++17 -O2 ^
    -I"%PROJECT_ROOT%backend\src" ^
    -I"%PROJECT_ROOT%backend\build\_deps\crow-src\include" ^
    -I"%PROJECT_ROOT%backend\build\_deps\asio-src\asio\include" ^
    "%TEST_FILE%" ^
    -lcurl -lpthread ^
    -o "%BIN_OUT%"

if %errorlevel% neq 0 (
    echo ERROR: Compilation failed.
    exit /b 1
)
echo Compilation OK.

REM --- Run (real exit code is captured) ---
echo [2/2] Running test (makes live Finnhub API calls)...
cd /d "%PROJECT_ROOT%"
"%BIN_OUT%" "%ENV_FILE%" "%OUTPUT_DIR%" > "%RAW_OUT%" 2>&1
set "RAW_EXIT=%errorlevel%"
type "%RAW_OUT%"

if %RAW_EXIT% equ 0 (
    set "STATUS=passed"
) else (
    set "STATUS=failed"
)

echo.
echo ==================================================
echo  Results:
echo   JSON: %JSON_OUT%
echo   HTML: %HTML_OUT%
echo   Raw:  %RAW_OUT%
echo  Status: %STATUS% (exit code %RAW_EXIT%)
echo ==================================================

exit /b %RAW_EXIT%
