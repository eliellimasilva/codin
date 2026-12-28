@echo off
REM Batch sample
set NAME=world
for %%i in (1 2 3) do (
    echo Hello %NAME% (%%i)
)
if "%NAME%"=="world" echo ok
