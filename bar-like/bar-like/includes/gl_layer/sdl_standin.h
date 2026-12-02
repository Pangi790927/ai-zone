#ifndef GL_SDL_STANDIN_H
#define GL_SDL_STANDIN_H

/**
 * @file sdl_standin.h
 * This header is internal to the stand-in for SDL of the OpenGL layer. It declares what the
 * files of the stand-in share: the queue of events RecoilEngine asks SDL for. 01-12-2026
 */

#include <SDL.h>

/**
 * sdl_standin_queue puts an event at the end of the queue Recoil asks SDL for events from,
 * with the time SDL would give it. 01-12-2026
 */
void sdl_standin_queue(SDL_Event event);

/**
 * sdl_standin_waits answers whether an event of a kind waits in the queue. 01-12-2026
 *
 * @param kind  The kind, such as SDL_KEYMAPCHANGED.
 */
bool sdl_standin_waits(Uint32 kind);

/**
 * sdl_standin_text_wanted answers whether Recoil has asked SDL for typed text. 01-12-2026
 */
bool sdl_standin_text_wanted();

#endif
