#ifndef RECOIL_OBJECT_COMPOSER_H
#define RECOIL_OBJECT_COMPOSER_H

#ifndef BAR_LIKE_COMPOSER_BASE_H
# error "recoil_object_composer.h registers a composer type; include bar_like_composer.h instead."
#endif

/**
 * @file recoil_object_composer.h
 * This header registers the composer type that every object of RecoilEngine carries: a unit, a
 * feature, a projectile, a weapon, a mover and an order queue all derive from Recoil's CObject,
 * and the copy of it in recoil/System/Object.h derives from vc::object_t under this type.
 * The type is registered here, and not beside CObject, so that the source files of bar-like
 * that never read a header of Recoil still count it and agree on the ids. It is registered
 * ahead of the types of the game of bar-like, which Recoil's source files do not read.
 * 01-12-2026
 */
VIRT_COMPOSER_REGISTER_TYPE(BL_TYPE_RECOIL_OBJECT);

#endif
