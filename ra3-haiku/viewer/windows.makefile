# Builds the viewer for Windows with MSVC, as re-table's windows.makefile builds its viewer:
# main.cpp into build/viewer.exe, with imgui on GLFW and OpenGL 3. imgui and the shared headers
# come from the workspace (../../../imgui, ../../../utils, colib.h among them); GLFW from
# pc_deps/glfw, copied from re-table's pc_deps (GLFW 3.4, 64 bit), linked statically. It keeps its
# console, for what DBG prints. Needs MSVC's environment: build_win.bat sets it and makes the
# folders, then runs make. 14-11-2026

CXX        := cl
CXX_FLAGS  := /nologo /EHs /await:strict /std:c++20 /Zi /MD /Zc:preprocessor /O2 /W3 /DNOMINMAX
LIBS       := /link /SUBSYSTEM:CONSOLE
LIBS       += gdi32.lib user32.lib shell32.lib advapi32.lib ws2_32.lib opengl32.lib
LIBS       += pc_deps/glfw/glfw3.lib

WIN        := build/win
IMGUI      := ../../../imgui
UTILS      := ../../../utils

INCLCUDES  := /I${UTILS} /I${UTILS}/ap /I${UTILS}/co /I${UTILS}/generic /I${UTILS}/vulkan /I.
INCLCUDES  += /I${IMGUI} /I${IMGUI}/backends /Ipc_deps/glfw/include

IMGUI_SRCS := imgui.cpp imgui_draw.cpp imgui_tables.cpp imgui_widgets.cpp
BACKENDS   := imgui_impl_glfw.cpp imgui_impl_opengl3.cpp
OBJS       := $(addprefix ${WIN}/imgui/,$(IMGUI_SRCS:.cpp=.obj) $(BACKENDS:.cpp=.obj))

# colib.h is listed, so that a change to it rebuilds the viewer, which inlines it. 14-11-2026
DEPS       := $(wildcard *.h) ${UTILS}/colib.h windows.makefile

all: build/viewer.exe

build/viewer.exe: main.cpp ${OBJS} ${DEPS}
	${CXX} ${CXX_FLAGS} ${INCLCUDES} main.cpp ${OBJS} /Fo${WIN}/ /Fd${WIN}/ /Fe$@ ${LIBS}

${WIN}/imgui/%.obj: ${IMGUI}/%.cpp windows.makefile
	${CXX} /c ${CXX_FLAGS} /I${IMGUI} $< /Fo$@ /Fd${WIN}/imgui/

${WIN}/imgui/%.obj: ${IMGUI}/backends/%.cpp windows.makefile
	${CXX} /c ${CXX_FLAGS} /I${IMGUI} /I${IMGUI}/backends /Ipc_deps/glfw/include $< /Fo$@ \
		/Fd${WIN}/imgui/

clean:
	rm -rf build

.PHONY: all clean
