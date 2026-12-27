@echo off
call "%~dp0build.bat" Release test
exit /b %errorlevel%
