@echo off
rem Codin - compilacao no Windows com MinGW-w64 (gcc) no PATH
setlocal
where gcc >nul 2>nul || (echo gcc do MinGW-w64 nao encontrado no PATH. & exit /b 1)
if not exist build mkdir build
windres -I src -I docs --codepage=65001 src\app.rc -O coff -o build\app.res || exit /b 1
gcc -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows -c src\main.c -o build\main.o || exit /b 1
gcc -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows -c src\syntax.c -o build\syntax.o || exit /b 1
gcc -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows -c src\config.c -o build\config.o || exit /b 1
gcc -O2 -Wall -Wextra -DUNICODE -D_UNICODE -municode -mwindows -c src\tree.c -o build\tree.o || exit /b 1
gcc build\main.o build\syntax.o build\config.o build\tree.o build\app.res -o build\Codin.exe -municode -mwindows -static -static-libgcc -s -lcomctl32 -lcomdlg32 -lgdi32 -lshell32 -lole32 -luuid -luser32 -lkernel32 || exit /b 1
echo OK: build\Codin.exe
