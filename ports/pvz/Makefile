# The game for the MiSTer, called by build.sh in the pinedra-arm container: SRC the patched source, SDL the runtime's
# SDL2, LIB its libraries, MPT libopenmpt's source with its built library, FMT the fmt library's source, P3 this folder's sdl/
CXX := arm-linux-gnueabihf-g++
CC := arm-linux-gnueabihf-gcc
CPU := -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard
OPT := $(CPU) -O2 -fno-math-errno -fno-trapping-math -freciprocal-math -fno-signed-zeros -ftree-vectorize $(LTO) -g1 -pthread
CPPFLAGS := -DFMT_HEADER_ONLY -isystem $(SRC)/src/include_polyfills -isystem $(FMT)/include -I$(P3) -isystem $(SDL)/include \
    -I$(MPT) -I. -I$(SRC)/src -I$(SRC)/src/SexyAppFramework -I$(SRC)/src/SexyAppFramework/platform/default $(DEFS)
F := $(SRC)/src/SexyAppFramework
CPP := $(wildcard $(SRC)/src/*.cpp $(F)/*.cpp $(addprefix $(F)/,$(addsuffix /*.cpp,graphics imagelib misc paklib sound widget \
    platform/default)) $(SRC)/src/PvzpLib/*.cpp $(SRC)/src/Lawn/*.cpp $(SRC)/src/Lawn/Widget/*.cpp $(SRC)/src/Lawn/System/*.cpp)
CS := $(wildcard $(F)/fcaseopen/*.c $(SRC)/src/PvzpLib/*.c)
CPPO := $(patsubst $(SRC)/src/%,%.o,$(CPP))
CO := $(patsubst $(SRC)/src/%,%.o,$(CS))
OBJ := $(CPPO) $(CO) p3.o p3mix.o
LIBS := $(MPT)/bin/libopenmpt.a -L$(LIB) -Wl,-rpath-link,$(LIB) -lSDL2 -lvorbisfile -lvorbis -logg -lz -ldl

pvz: $(OBJ)
	$(CXX) $(OPT) -o $@ $(OBJ) $(LIBS)
$(CPPO): %.cpp.o: $(SRC)/src/%.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++20 $(OPT) $(CPPFLAGS) -MMD -w -c -o $@ $<
$(CO): %.c.o: $(SRC)/src/%.c
	@mkdir -p $(@D)
	$(CC) $(OPT) $(CPPFLAGS) -MMD -w -c -o $@ $<
p3.o p3mix.o: %.o: $(P3)/%.cpp
	$(CXX) -std=c++17 $(OPT) -I$(SDL)/include -I$(SDL)/include/SDL2 -MMD -Wall -c -o $@ $<
-include $(shell find . -name '*.d' 2> /dev/null)
