# Desktop WAV render harness for Randylogue oscillators.
CXX ?= clang++
CXXFLAGS ?= -std=c++11 -O2 -Wall -Wextra -Werror

render: render.cpp ../oscillators/superrandysaw/supersaw.h
	$(CXX) $(CXXFLAGS) -o $@ render.cpp

clean:
	rm -f render

.PHONY: clean
