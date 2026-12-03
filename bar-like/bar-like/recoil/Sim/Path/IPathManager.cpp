/* This file is part of the Spring engine (GPL v2 or later), see LICENSE.html */

#include "IPathManager.h"
#include "QTPFS/PathManager.h"
// bar-like: QTPFS is the only path finder bar-like has, and no other is read here
#include "System/Log/ILog.h"

IPathManager nullPathManager;
IPathManager* pathManager = &nullPathManager;

IPathManager* IPathManager::GetInstance(int type) {
	if (pathManager == &nullPathManager) {
		const char* fmtStr = "[IPathManager::%s] using %sPFS";
		const char* typeStr = "";

		switch (type) {
			case NOPFS_TYPE: { typeStr = "NO";                                          } break;
			// bar-like: QTPFS is the only path finder that is made here
			case QTPFS_TYPE: { typeStr = "QT"; pathManager = new QTPFS::PathManager();  } break;
		}

		LOG(fmtStr, __func__, typeStr);
	}

	return pathManager;
}

void IPathManager::FreeInstance(IPathManager* pm) {
	assert(pm == pathManager);

	if (pm != &nullPathManager)
		delete pm;

	pathManager = &nullPathManager;
}

