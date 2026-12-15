@echo off
setlocal
cd /d %~dp0
echo == Script mod tests ==
python tests\test_script_mod.py || exit /b 1
echo == DLL/package tests ==
python tests\test_dll_package.py || exit /b 1
echo.
echo ALL TESTS PASSED
