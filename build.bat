@echo off
rem Builds and runs the C++ side without Node (g++ from MSYS2/MinGW).
rem   build.bat          build the tests, the benchmark and the MIR-QBSH evaluation
rem   build.bat test     build and run the engine tests
rem   build.bat check    tests built with UBSan + checked std containers
rem   build.bat bench    build and run the benchmark
rem   build.bat eval     build and run the MIR-QBSH evaluation (needs data\external\MIR-QBSH-corpus)
rem The web app still builds with npm (npm run build); the WebAssembly engine with npm run build:engine.

setlocal
set CXX=g++
set FLAGS=-std=c++17 -O2 -Wall -Wextra -static -Iengine
set CHECK=-std=c++17 -O1 -g -Wall -Wextra -static -Iengine -fsanitize=undefined -fsanitize-undefined-trap-on-error -D_GLIBCXX_DEBUG
set ENGINE=engine\pitch.cpp engine\encoding.cpp engine\trie.cpp engine\library.cpp engine\rbtree.cpp engine\matcher.cpp

if not exist build mkdir build

echo building engine tests...
%CXX% %FLAGS% -Iengine\tests %ENGINE% engine\tests\test_main.cpp -o build\engine_tests.exe || goto :fail
echo building benchmark...
%CXX% %FLAGS% engine\encoding.cpp engine\trie.cpp engine\rbtree.cpp bench\bench.cpp -o build\bench.exe || goto :fail
echo building MIR-QBSH evaluation...
%CXX% %FLAGS% -Ieval %ENGINE% eval\qbsh_eval.cpp -o build\qbsh_eval.exe || goto :fail

if "%1"=="test" goto :test
if "%1"=="check" goto :check
if "%1"=="bench" goto :bench
if "%1"=="eval" goto :eval
echo done.
goto :eof

:test
build\engine_tests.exe || goto :fail
goto :eof

:check
echo building sanitizer tests...
%CXX% %CHECK% -Iengine\tests %ENGINE% engine\tests\test_main.cpp -o build\engine_tests_check.exe || goto :fail
build\engine_tests_check.exe || goto :fail
goto :eof

:bench
build\bench.exe
goto :eof

:eval
if not exist data\external\MIR-QBSH-corpus\midiFile (
  echo MIR-QBSH corpus not found. See docs\results.md for where to get it.
  goto :fail
)
build\qbsh_eval.exe data\external\MIR-QBSH-corpus both 1.0 --list build\qbsh_ranks.csv
goto :eof

:fail
echo BUILD OR TEST FAILED
exit /b 1
