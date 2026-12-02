/**
 * @file recoil_message_box.cpp
 * This file gives RecoilEngine its message box. Recoil shows an error to the player by
 * starting a dialog program of the desktop and waiting until the player closes it, which has
 * no place in a program whose window is the one of bar-like, and which would stop a test until
 * a person came by. Recoil's own file is left out of the program, and the message goes to the
 * log. It is compiled as a file of RecoilEngine is. 01-12-2026
 */

#include "System/Log/ILog.h"
#include "System/Platform/MessageBox.h"

void Platform::MsgBox(const char* message, const char* caption, unsigned int) {
    LOG_L(L_ERROR, "[bar-like] Recoil asked for a message box: %s: %s", caption, message);
}
