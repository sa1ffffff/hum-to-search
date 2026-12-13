# C++ side only. Use mingw32-make (MSYS2) or make (Linux).
#   make          build the tests, the benchmark and the MIR-QBSH evaluation
#   make test     run the engine tests
#   make check    tests built with UBSan + checked std containers
#   make bench    run the benchmark
#   make eval     run the MIR-QBSH evaluation (needs data/external/MIR-QBSH-corpus)
# The web app builds with npm (npm run build); the WebAssembly engine with npm run build:engine.

CXX     = g++
FLAGS   = -std=c++17 -O2 -Wall -Wextra -static -Iengine
CHECK   = -std=c++17 -O1 -g -Wall -Wextra -static -Iengine -fsanitize=undefined -fsanitize-undefined-trap-on-error -D_GLIBCXX_DEBUG
ENGINE  = engine/pitch.cpp engine/encoding.cpp engine/trie.cpp engine/library.cpp engine/rbtree.cpp engine/matcher.cpp
HEADERS = $(wildcard engine/*.h) $(wildcard eval/*.h) engine/tests/library.inc
CORPUS  = data/external/MIR-QBSH-corpus

all: build/engine_tests.exe build/bench.exe build/qbsh_eval.exe

build:
	-mkdir build

build/engine_tests.exe: $(ENGINE) engine/tests/test_main.cpp $(HEADERS) | build
	$(CXX) $(FLAGS) -Iengine/tests $(ENGINE) engine/tests/test_main.cpp -o $@

build/bench.exe: engine/encoding.cpp engine/trie.cpp engine/rbtree.cpp bench/bench.cpp $(HEADERS) | build
	$(CXX) $(FLAGS) engine/encoding.cpp engine/trie.cpp engine/rbtree.cpp bench/bench.cpp -o $@

build/qbsh_eval.exe: $(ENGINE) eval/qbsh_eval.cpp $(HEADERS) | build
	$(CXX) $(FLAGS) -Ieval $(ENGINE) eval/qbsh_eval.cpp -o $@

test: build/engine_tests.exe
	build/engine_tests.exe

check: | build
	$(CXX) $(CHECK) -Iengine/tests $(ENGINE) engine/tests/test_main.cpp -o build/engine_tests_check.exe
	build/engine_tests_check.exe

bench: build/bench.exe
	build/bench.exe

eval: build/qbsh_eval.exe
	build/qbsh_eval.exe $(CORPUS) both 1.0 --list build/qbsh_ranks.csv

.PHONY: all test check bench eval
