# This makefile builds the two programs of bar-like, each with the engine of RecoilEngine linked
# into it: build/bar-like-gl, which plain `make` builds, and build/bar-like-recoil. It follows
# the makefiles of ~/workspace/math_writer, except that every object file goes under build/,
# the objects of utils included, so nothing is written into the utils directory. 02-12-2026

OBJ_DIR   := build/obj
UTILS     := ../../../utils

CXX       := g++
# Everything is compiled as C++23, the standard that RecoilEngine is written for. 30-11-2026
CXX_FLAGS := -std=c++23 -O2 -g -export-dynamic -Wall -Wextra -Wno-format-security

# The Vulkan headers of this machine are older than the ones utils is written against, and this
# header, read ahead of every source file, declares what they lack. 29-11-2026
CXX_FLAGS += -include includes/vulkan_compat.h

# The coroutine component of the composer registers a type, and a type's id is its place among
# the registrations a source file reads. Reading the component right after virt_composer.h in
# every source file, the ones of utils too, is what makes all of them agree on the ids.
# 29-11-2026
CXX_FLAGS += -include virt_composer.h -include virt_composer_coroutines.h

INCLCUDES := -Iincludes -Iinterfaces
INCLCUDES += -I${UTILS} -I${UTILS}/ap -I${UTILS}/generic -I${UTILS}/vulkan

LIBS      := -lpthread -ldl -lglfw -lvulkan -lbacktrace

# These are the libraries that compile GLSL to SPIR-V. Their names differ from one install to
# another, so the two probes ask the linker which of them it can find; the list is the one of
# utils/tests/makefile. 29-11-2026
LIBS += -Wl,--start-group
LIBS += -lglslang -lSPIRV -lOSDependent -lglslang-default-resource-limits
LIBS += -lSPIRV-Tools -lSPIRV-Tools-opt -lSPVRemapper
SHADERC_ERR := $(shell ${CXX} -lshaderc_shared 2>&1)
ifneq (,$(findstring cannot find -lshaderc_shared,$(SHADERC_ERR)))
LIBS += -lOGLCompiler -lHLSL
else
LIBS += -lshaderc_shared
endif
MACHINE_INDEPENDENT_ERR := $(shell ${CXX} -lMachineIndependent 2>&1)
ifeq (,$(findstring cannot find -lMachineIndependent,$(MACHINE_INDEPENDENT_ERR)))
LIBS += -lMachineIndependent -lGenericCodeGen
endif
LIBS += -Wl,--end-group

# The files of src/recoil/ are the bridge to RecoilEngine. They read Recoil's headers, so they
# are compiled as Recoil's code is, by a rule of their own further down, once for each flavour
# of Recoil. 02-12-2026
BRIDGE_SRCS := $(wildcard src/recoil/*.cpp)
BRIDGE_OBJS := $(BRIDGE_SRCS:%.cpp=${OBJ_DIR}/%.o)

# The files of src/gl/ are the OpenGL layer of bar-like, all but gl_absent.cpp. They are
# compiled by a rule of their own further down, and only the program that runs Recoil's
# windowed flavour is linked with them. 01-12-2026
GL_ABSENT_OBJ := ${OBJ_DIR}/src/gl/gl_absent.o
GL_LAYER_SRCS := $(filter-out src/gl/gl_absent.cpp,$(wildcard src/gl/*.cpp))

SRCS       := $(filter-out ${BRIDGE_SRCS} ${GL_LAYER_SRCS},$(wildcard src/*.cpp) \
	$(wildcard src/*/*.cpp))
OBJS       := $(SRCS:%.cpp=${OBJ_DIR}/%.o)

UTILS_SRCS := virt_composer.cpp virt_composer_plugins.cpp virt_composer_coroutines.cpp
UTILS_SRCS += vulkan/vulkan_utils.cpp
UTILS_OBJS := $(UTILS_SRCS:%.cpp=${OBJ_DIR}/utils/%.o)

ALL_OBJS   := ${OBJS} ${UTILS_OBJS}

# RecoilEngine is built by its own build system, from the clone beside bar-like, into
# build/recoil_cmake. Nothing of it is copied or listed here: the build of Recoil is given a
# launcher of ours for the compiler, recoil_seams/cxx_launcher.sh, which puts the Lua and the
# composer of bar-like under Recoil's own code. 30-11-2026
RECOIL_DIR   := ../RecoilEngine
RECOIL_BUILD := build/recoil_cmake

# Recoil's build needs these libraries on the machine: SDL2, OpenAL, Ogg and Vorbis for sound,
# DevIL for pictures, zlib, curl, freetype and fontconfig. The engine's own AIs are not built.
# 30-11-2026
RECOIL_OPTS  := -DCMAKE_BUILD_TYPE=RELEASE -DCMAKE_CXX_FLAGS=-g1 -DAI_TYPES=NONE
RECOIL_OPTS  += -DCMAKE_CXX_COMPILER_LAUNCHER=$(abspath recoil_seams/cxx_launcher.sh)

# Recoil's build reads recoil_seams/path_finders.cmake where it declares its project, which it
# names Spring. That file takes out of the build the path finders of Recoil that
# recoil/Sim/Path/ holds no directory of. 02-12-2026
RECOIL_OPTS  += -DCMAKE_PROJECT_Spring_INCLUDE=$(abspath recoil_seams/path_finders.cmake)

# These directories hold the object files that are compiled against Recoil's headers: the ones
# of Recoil's build, and the ones of ours, of which a directory is named only once it exists.
# 02-12-2026
STALE_DIRS    = ${RECOIL_BUILD} $(wildcard ${OBJ_DIR} ${GL_OBJ_DIR})

DEPS       := $(ALL_OBJS:.o=.d) $(BRIDGE_OBJS:.o=.d) ${OBJ_DIR}/recoil/LuaUser.d
DEPS       += $(wildcard ${OBJ_DIR}/recoil/luasocket/*.d)

all: with-gl

${ALL_OBJS}: makefile

# virt_composer.cpp is the one source file that carries the implementation of Lua, and it asks
# for it by defining LUA_IMPL before it includes virt_composer.h. The forced include above reads
# that header first, so the definition is given here instead, with the same empty value.
# 29-11-2026
${OBJ_DIR}/utils/virt_composer.o: CXX_FLAGS += -DLUA_IMPL=

# Where a library function of Lua wants a whole number and is given a fraction, Lua 5.4 raises
# an error and Lua 5.1 cuts the fraction off. The scripts of Beyond All Reason are written for
# 5.1 and rely on that, so Lua is compiled to round such a fraction down. The switch is read
# only where Lua's implementation is compiled. 30-11-2026
${OBJ_DIR}/utils/virt_composer.o: CXX_FLAGS += -DLUA_FLOORN2I=F2Ifloor

${OBJS}:${OBJ_DIR}/%.o:%.cpp
	@mkdir -p $(dir $@)
	${CXX} -c ${CXX_FLAGS} ${INCLCUDES} -MMD -MP $< -o $@

${UTILS_OBJS}:${OBJ_DIR}/utils/%.o:${UTILS}/%.cpp
	@mkdir -p $(dir $@)
	${CXX} -c ${CXX_FLAGS} ${INCLCUDES} -MMD -MP $< -o $@

# `make recoil` builds Recoil's engine without a window, and Recoil's sound library, which that
# engine leaves out and bar-like keeps. It goes on past a file that fails, so that one run shows
# everything that does not build yet. An object file that was compiled before a copy under
# recoil/ was added or edited is removed first, because no build learns of a new copy by
# itself. The last step of Recoil's build links Recoil's own program and always fails, because
# that program has no Lua in it; the failure is passed over, and a check of ours then tells
# whether everything bar-like links was built. `make with-recoil` links it into
# build/bar-like-recoil. 02-12-2026
recoil:
	cmake -S ${RECOIL_DIR} -B ${RECOIL_BUILD} ${RECOIL_OPTS}
	recoil_seams/drop_stale.sh ${STALE_DIRS}
	-${MAKE} -C ${RECOIL_BUILD} -k engine-headless sound
	recoil_seams/check_built.sh ${RECOIL_BUILD}

# The program build/bar-like-recoil has Recoil's flavour without a window in it and no OpenGL
# layer, for which src/gl/gl_absent.cpp stands in. The bridge is compiled with the switches
# that Recoil's build wrote for its own engine, read from that build, and goes through the
# same launcher as Recoil's files. The program is then linked from our object files, the
# bridge, and what recoil_seams/link_args.sh lists of Recoil's build, once a check of ours
# finds that none of them was compiled from Recoil's original of a file that recoil/ holds a
# copy of. `make recoil` comes first. 02-12-2026
RECOIL_NAME     := build/bar-like-recoil
RECOIL_HEADLESS := ${RECOIL_BUILD}/rts/builds/headless/CMakeFiles/engine-headless.dir
RECOIL_FLAGS    := $(shell sed -n \
	's/^CXX_DEFINES = //p; s/^CXX_INCLUDES = //p; s/^CXX_FLAGS = //p' \
	${RECOIL_HEADLESS}/flags.make 2>/dev/null)

# Recoil's build has two flavours of the engine that bar-like links: the one without a window,
# and the windowed one, which the program build/bar-like-gl is made of. Three kinds of files of
# ours are compiled once for each flavour, with that flavour's switches, which a rule gives in
# FLAVOUR_FLAGS; each recipe is written once. 01-12-2026
define compile_bridge
	@mkdir -p $(dir $@)
	recoil_seams/cxx_launcher.sh ${CXX} ${FLAVOUR_FLAGS} -MMD -MP -c $(abspath $<) -o $@
endef

${BRIDGE_OBJS}: FLAVOUR_FLAGS = ${RECOIL_FLAGS}
${BRIDGE_OBJS}:${OBJ_DIR}/%.o:%.cpp makefile
	${compile_bridge}

# LuaUser.cpp is Recoil's own code for the memory, the locks and the random numbers of its Lua
# states, and Recoil keeps it inside its Lua library, which bar-like does not link. It is
# compiled here from the clone, against the Lua of bar-like. It stands beside Recoil's own
# LuaInclude.h and would read that one, so our copy is read ahead of it. 30-11-2026
LUA_USER_SRC := ${RECOIL_DIR}/rts/lib/lua/include/LuaUser.cpp
LUA_USER_OBJ := ${OBJ_DIR}/recoil/LuaUser.o

define compile_lua_user
	@mkdir -p $(dir $@)
	BL_SEAM=force recoil_seams/cxx_launcher.sh ${CXX} ${FLAVOUR_FLAGS} -MMD -MP \
		-include recoil/lib/lua/include/LuaInclude.h -c $(abspath $<) -o $@
endef

${LUA_USER_OBJ}: FLAVOUR_FLAGS = ${RECOIL_FLAGS}
${LUA_USER_OBJ}: ${LUA_USER_SRC} makefile
	${compile_lua_user}

# luasocket is the library for network sockets that Recoil gives to the scripts of a game's
# interface. Recoil's build compiles it against Lua 5.1, so its files are compiled here from
# the clone, unchanged, against the Lua of bar-like; recoil_seams/lua51_auxlib.h gives them the
# four names of Lua 5.1 they are written with. The file for Windows is left out. 30-11-2026
SOCKET_DIR  := ${RECOIL_DIR}/rts/lib/luasocket/src
SOCKET_SRCS := $(filter-out ${SOCKET_DIR}/wsocket.cpp,$(wildcard ${SOCKET_DIR}/*.cpp))
SOCKET_OBJS := $(SOCKET_SRCS:${SOCKET_DIR}/%.cpp=${OBJ_DIR}/recoil/luasocket/%.o)

define compile_socket
	@mkdir -p $(dir $@)
	BL_SEAM=force recoil_seams/cxx_launcher.sh ${CXX} ${FLAVOUR_FLAGS} -w -MMD -MP \
		-include recoil/lib/lua/include/LuaInclude.h -include recoil_seams/lua51_auxlib.h \
		-c $(abspath $<) -o $@
endef

${SOCKET_OBJS}: FLAVOUR_FLAGS = ${RECOIL_FLAGS}
${SOCKET_OBJS}:${OBJ_DIR}/recoil/luasocket/%.o:${SOCKET_DIR}/%.cpp makefile
	${compile_socket}

RECOIL_OURS := ${BRIDGE_OBJS} ${LUA_USER_OBJ} ${SOCKET_OBJS}

# A program with Recoil in it is linked again when Recoil's build made one of its parts anew,
# as it does after a changed copy under recoil/ was edited. The parts are the object files and
# the libraries that link_args.sh lists for a flavour. 01-12-2026
recoil_parts = $(filter %.o %.a,$(shell recoil_seams/link_args.sh ${RECOIL_BUILD} $(1) \
	2>/dev/null))

with-recoil: ${RECOIL_NAME}

${RECOIL_NAME}: ${ALL_OBJS} ${RECOIL_OURS} $(call recoil_parts,headless)
	recoil_seams/check_copies.sh ${RECOIL_BUILD} ${OBJ_DIR}
	${CXX} ${CXX_FLAGS} ${ALL_OBJS} ${RECOIL_OURS} \
		$$(recoil_seams/link_args.sh ${RECOIL_BUILD}) ${LIBS} -o $@

# `make recoil-gl` builds Recoil's windowed flavour, the target engine-legacy of its build, as
# `make recoil` builds the one without a window. Recoil's own program is not linked here
# either, and the same check tells whether everything bar-like links was built. 01-12-2026
recoil-gl:
	cmake -S ${RECOIL_DIR} -B ${RECOIL_BUILD} ${RECOIL_OPTS}
	recoil_seams/drop_stale.sh ${STALE_DIRS}
	-${MAKE} -C ${RECOIL_BUILD} -k engine-legacy
	recoil_seams/check_built.sh ${RECOIL_BUILD} legacy

# The program build/bar-like-gl runs Recoil's windowed flavour, whose drawing code is all
# there, on the OpenGL layer of bar-like: the layer of src/gl/ stands where glad would load a
# driver, and there is no window of Recoil's and no OpenGL driver. The object files that
# depend on the flavour go under build/obj_gl/, apart from the ones of bar-like-recoil: the
# bridge, LuaUser.cpp and luasocket are compiled again with the switches of the windowed
# flavour, because the layout of Recoil's classes differs between the two. `make recoil-gl`
# comes first. 01-12-2026
GL_NAME       := build/bar-like-gl
GL_OBJ_DIR    := build/obj_gl
RECOIL_LEGACY := ${RECOIL_BUILD}/rts/builds/legacy/CMakeFiles/engine-legacy.dir
LEGACY_FLAGS  := $(shell sed -n \
	's/^CXX_DEFINES = //p; s/^CXX_INCLUDES = //p; s/^CXX_FLAGS = //p' \
	${RECOIL_LEGACY}/flags.make 2>/dev/null)

GL_BRIDGE_OBJS := $(BRIDGE_SRCS:%.cpp=${GL_OBJ_DIR}/%.o)
GL_USER_OBJ    := ${GL_OBJ_DIR}/recoil/LuaUser.o
GL_SOCKET_OBJS := $(SOCKET_SRCS:${SOCKET_DIR}/%.cpp=${GL_OBJ_DIR}/recoil/luasocket/%.o)
GL_LAYER_OBJS  := $(GL_LAYER_SRCS:%.cpp=${GL_OBJ_DIR}/%.o)

${GL_BRIDGE_OBJS} ${GL_USER_OBJ} ${GL_SOCKET_OBJS}: FLAVOUR_FLAGS = ${LEGACY_FLAGS}

${GL_BRIDGE_OBJS}:${GL_OBJ_DIR}/%.o:%.cpp makefile
	${compile_bridge}

${GL_USER_OBJ}: ${LUA_USER_SRC} makefile
	${compile_lua_user}

${GL_SOCKET_OBJS}:${GL_OBJ_DIR}/recoil/luasocket/%.o:${SOCKET_DIR}/%.cpp makefile
	${compile_socket}

# The list of the OpenGL functions and flags is made from the header of glad in the clone, so
# the layer follows that header without a list written by hand. 01-12-2026
GL_NAMES := build/gen/gl_names.inc

${GL_NAMES}: ${RECOIL_DIR}/rts/lib/glad/glad.h src/gl/gl_names.awk
	@mkdir -p $(dir $@)
	awk -f src/gl/gl_names.awk $< > $@

# The layer is our code and is compiled with our switches, not Recoil's. It does not read the
# composer; it reads the headers of glad and of SDL, whose functions it stands in for.
# 01-12-2026
GL_CXX_FLAGS := -std=c++23 -O2 -g -Wall -Wextra
GL_INCLUDES  := -Iincludes -Ibuild/gen -I${RECOIL_DIR}/rts/lib $(shell sdl2-config --cflags)

${GL_LAYER_OBJS}:${GL_OBJ_DIR}/%.o:%.cpp makefile ${GL_NAMES}
	@mkdir -p $(dir $@)
	${CXX} -c ${GL_CXX_FLAGS} ${GL_INCLUDES} -MMD -MP $< -o $@

GL_OURS := ${GL_BRIDGE_OBJS} ${GL_USER_OBJ} ${GL_SOCKET_OBJS} ${GL_LAYER_OBJS}
DEPS    += $(GL_OURS:.o=.d)

with-gl: ${GL_NAME}

# The program is linked after the same check of the copies as build/bar-like-recoil. It is
# linked under a temporary name, and takes its own name only when a check of ours finds that
# it can reach neither a window system nor an OpenGL driver. 02-12-2026
${GL_NAME}: ${ALL_OBJS} ${GL_OURS} $(call recoil_parts,legacy)
	recoil_seams/check_copies.sh ${RECOIL_BUILD} ${OBJ_DIR} ${GL_OBJ_DIR}
	${CXX} ${CXX_FLAGS} $(filter-out ${GL_ABSENT_OBJ},${ALL_OBJS}) ${GL_OURS} \
		$$(recoil_seams/link_args.sh ${RECOIL_BUILD} legacy) ${LIBS} -o $@.unchecked
	recoil_seams/check_no_window.sh $@.unchecked
	mv $@.unchecked $@

-include ${DEPS}

clean:
	rm -rf ${OBJ_DIR} ${GL_OBJ_DIR} build/gen
	rm -f ${RECOIL_NAME} ${GL_NAME}

.PHONY: all clean recoil with-recoil recoil-gl with-gl
