// Copyright Eagle 3D Streaming, All Rights Reserved.

#include "E3DSFeatures.h"
#include "Interfaces/IPluginManager.h"
#include "UObject/CoreRedirects.h"

DEFINE_LOG_CATEGORY(LogE3DSFeatures);

#define LOCTEXT_NAMESPACE "FE3DSFeaturesModule"

/*
 * [E3DS-PS2-BRIDGE] Pixel Streaming 1 OR 2, same plugin, same Blueprint nodes.
 *
 * The plugin's Blueprints (BP_E3DS_PS_Actor, BPFL_E3DS_PS_Functions, BPFL_E3DS_PS_MessageConstructionLibrary) were
 * made against Pixel Streaming 1 classes:
 *   /Script/PixelStreaming.PixelStreamingInput        (component: OnInputEvent, SendPixelStreamingResponse, GetJsonStringValue)
 *   /Script/PixelStreaming.PixelStreamingBlueprints   (GetConnectedPlayers, SetPlayerLayerPreference)
 *
 * - Project with Pixel Streaming 1 enabled: nothing changes, the Blueprints use the real PS1 classes.
 * - Project WITHOUT Pixel Streaming 1 (Pixel Streaming 2 only - the UE 5.5+ default): those classes do not exist, so
 *   here, before any asset loads, the two class names are redirected to OUR bridge classes, which have the same
 *   function names and the same delegate. The bridge forwards to Pixel Streaming 2 (or to PS1 if it is there).
 *   The Blueprints load and compile unchanged; customer projects keep every node name.
 *
 * The redirect is NOT added when PS1 is enabled, so a customer's own use of PixelStreamingInput is never touched.
 */
void FE3DSFeaturesModule::StartupModule()
{
	bool bPS1Enabled = false;
	bool bPS2Enabled = false;
	if (TSharedPtr<IPlugin> PS1 = IPluginManager::Get().FindPlugin(TEXT("PixelStreaming")))
	{
		bPS1Enabled = PS1->IsEnabled();
	}
	if (TSharedPtr<IPlugin> PS2 = IPluginManager::Get().FindPlugin(TEXT("PixelStreaming2")))
	{
		bPS2Enabled = PS2->IsEnabled();
	}

	UE_LOG(LogE3DSFeatures, Log, TEXT("[E3DS-PS2-BRIDGE] Pixel Streaming plugins enabled: PS1=%s PS2=%s"),
		bPS1Enabled ? TEXT("yes") : TEXT("no"), bPS2Enabled ? TEXT("yes") : TEXT("no"));

	if (bPS1Enabled)
	{
		if (bPS2Enabled)
		{
			UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] Both Pixel Streaming 1 and 2 are enabled. The E3DS Blueprints use Pixel Streaming 1; enable only ONE Pixel Streaming plugin."));
		}
		return;
	}

	// Another E3DS plugin (e.g. Multiplayer Server Scaling) may register the same redirect first; add only what is missing.
	const TCHAR* Pairs[][2] = {
		{ TEXT("/Script/PixelStreaming.PixelStreamingInput"), TEXT("/Script/E3DSFeatures.E3DSPixelStreamingInput") },
		{ TEXT("/Script/PixelStreaming.PixelStreamingBlueprints"), TEXT("/Script/E3DSFeatures.E3DSPixelStreamingBlueprints") },
	};
	TArray<FCoreRedirect> Redirects;
	for (const auto& Pair : Pairs)
	{
		const FCoreRedirectObjectName Old{ FString(Pair[0]) };
		const FCoreRedirectObjectName Current = FCoreRedirects::GetRedirectedName(ECoreRedirectFlags::Type_Class, Old);
		if (!(Current == Old))
		{
			UE_LOG(LogE3DSFeatures, Log, TEXT("[E3DS-PS2-BRIDGE] %s already redirected to %s - kept"), Pair[0], *Current.ToString());
			continue;
		}
		Redirects.Emplace(ECoreRedirectFlags::Type_Class, FString(Pair[0]), FString(Pair[1]));
	}
	if (Redirects.Num() > 0 && !FCoreRedirects::AddRedirectList(Redirects, TEXT("E3DSFeatures PS2 bridge")))
	{
		UE_LOG(LogE3DSFeatures, Error, TEXT("[E3DS-PS2-BRIDGE] could not add the Pixel Streaming class redirects - E3DS Blueprints will not load without Pixel Streaming 1"));
		return;
	}
	UE_LOG(LogE3DSFeatures, Log, TEXT("[E3DS-PS2-BRIDGE] Pixel Streaming 1 is not enabled: E3DS Blueprints use the E3DS bridge (Pixel Streaming %s)"),
		bPS2Enabled ? TEXT("2") : TEXT("- none enabled, messages will not be sent"));
}

void FE3DSFeaturesModule::ShutdownModule()
{
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FE3DSFeaturesModule, E3DSFeatures)
