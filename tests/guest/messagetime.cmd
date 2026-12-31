@echo off
rem The time of messages is the one that GetTickCount says (src\messagetime.cpp).
C:\t\messagetime.exe
echo exit code %errorlevel%
