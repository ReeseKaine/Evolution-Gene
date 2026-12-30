# Evolution Gene: the PC port of Space Invaders Infinity Gene. make: the Linux build in ../build/linux
CXX ?= g++
B := ../build/linux
SDL := third_party/sdl3-linux
FF := third_party/ffmpeg-linux
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Isrc -I$(SDL)/include -I$(FF)/include -MMD -MP
LDFLAGS := -L$(SDL)/lib -L$(FF)/lib -lSDL3 -lavformat -lavcodec -lswresample -lavutil -lz -static-libstdc++ -static-libgcc -Wl,--disable-new-dtags,-rpath,'$$ORIGIN'
SRC := $(wildcard src/*/*.cpp)
OBJ := $(patsubst src/%.cpp,$(B)/obj/%.o,$(SRC))

$(B)/evolution-gene: $(OBJ)
	$(CXX) $(OBJ) $(LDFLAGS) -o $@
	cp -P $(SDL)/lib/libSDL3.so* $(B)/
	cp -P $(FF)/lib/lib*.so* $(B)/
	mkdir -p $(B)/licenses
	cp $(FF)/COPYING.LGPLv2.1 $(FF)/FFMPEG-NOTICE.txt $(B)/licenses/
	cp third_party/sdl3-win/share/licenses/SDL3/LICENSE.txt $(B)/licenses/SDL3-LICENSE.txt   # (the same licence; the Linux build has no copy)

$(B)/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

-include $(OBJ:.o=.d)
