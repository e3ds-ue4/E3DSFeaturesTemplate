// Copyright Eagle 3D Streaming, All Rights Reserved.

#pragma once

#include "Modules/ModuleManager.h"

DECLARE_LOG_CATEGORY_EXTERN(LogE3DSFeatures, Log, All);

class E3DSFEATURES_API FE3DSFeaturesModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
