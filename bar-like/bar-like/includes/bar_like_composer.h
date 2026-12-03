#ifndef BAR_LIKE_COMPOSER_H
#define BAR_LIKE_COMPOSER_H

/**
 * @file bar_like_composer.h
 * This header brings the composer of utils and every composer type of bar-like, always in the
 * same order. Every source file of bar-like includes it instead of the single headers, because a
 * type's id is counted from the order in which a source file reads the registrations, and two
 * files that read them in different orders would disagree on the ids. 29-11-2026
 *
 * A new composer type is added by including its header at the end of the list below.
 * src/main.cpp alone includes virt_composer_end.h after this header, which closes the list.
 */

/* The composer of utils and the type that Recoil's objects carry come first, from the header
that Recoil's own source files read alone. 01-12-2026 */
#include "bar_like_composer_base.h"

#include "camera_composer.h"
#include "ground.h"
#include "map_composer.h"
#include "recoil_unit_composer.h"
#include "ground_pieces_composer.h"

#endif
