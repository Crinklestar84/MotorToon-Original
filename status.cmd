@echo off
rem Small progress window: rereads work\status.txt every 5 seconds. Close it at any time.
title Motor Toon progress
mode con: cols=64 lines=12
:again
cls
type "%~dp0work\status.txt" 2>nul || echo   No progress file yet.
ping -n 6 127.0.0.1 >nul
goto again
