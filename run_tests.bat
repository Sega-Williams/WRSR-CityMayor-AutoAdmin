@echo off
setlocal
cd /d %~dp0
echo == Script mod tests ==
python tests\test_script_mod.py || exit /b 1
echo == DLL/package tests ==
python tests\test_dll_package.py || exit /b 1
echo == Native signature tests (vs installed SOVIET64.exe) ==
python tests\test_native_signatures.py || exit /b 1
echo == Planner unit test ==
call build_planner_test.bat || exit /b 1
echo.
echo ALL TESTS PASSED
