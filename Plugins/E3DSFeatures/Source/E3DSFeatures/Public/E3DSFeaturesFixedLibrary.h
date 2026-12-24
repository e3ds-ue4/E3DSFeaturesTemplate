// Copyright Eagle 3D Streaming, All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "E3DSFeaturesFixedLibrary.generated.h"

/**
 * [E3DS-FEATURES-FIXED-NODES] C++ versions of the Features-plugin nodes found broken in the 1 Oct 2026 review
 * (process/UE-PLUGIN-REVIEW-FeaturesPlugin-2026-10-01.md, R1-R3): session id, email, clipboard, on-screen keyboard,
 * ChatGPT, in-app purchase. Every message is built with JSON escaping (R1) and sent through the PS1/PS2 bridge, so no
 * BP_E3DS_PS_Actor is needed for these nodes. Works with Pixel Streaming 1 and 2.
 *
 * The page side (E3DS player) must understand the commands - see the player PR named in plugins/PLUGINS-PS2-UE59.md.
 */
UCLASS()
class E3DSFEATURES_API UE3DSFeaturesFixedLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * The E3DS session id (the -PixelStreamingID=<id> the E3DS launcher passes to the app). Fixes "E3DS GetSessionID",
	 * which looked for "-PixelStreamingID= " with a trailing space and so found nothing on current launchers.
	 */
	UFUNCTION(BlueprintPure, Category = "E3DS|Features", meta = (DisplayName = "E3DS Get Session ID (fixed)"))
	static FString GetSessionId(bool& bFound);

	/** Open the viewer's mail app with address, subject and body (the old node used the address for all three). */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Features", meta = (DisplayName = "E3DS Launch Email (fixed)"))
	static void LaunchEmail(const FString& To, const FString& Subject, const FString& Body);

	/** Put text on the viewer's clipboard (browser asks for no permission for writes after a click). */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Features", meta = (DisplayName = "E3DS Copy Text To User Clipboard (fixed)"))
	static void CopyTextToUserClipboard(const FString& Text);

	/**
	 * Ask the viewer's page for its clipboard text. The answer arrives as a message
	 * {"type":"clipboardText","value":"..."} on "E3DS On Arrival of PS Message" (or the bridge's OnInputEvent).
	 * The browser may ask the viewer for permission.
	 */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Features", meta = (DisplayName = "E3DS Get Text From User Clipboard (fixed)"))
	static void RequestUserClipboardText();

	/**
	 * Show a text box on the viewer's page (phones: brings up the on-screen keyboard). When the viewer confirms, the page
	 * sends {"TextCommitedForWidgetUsingE3dsOnscreenKeyboard":"<text>","id":"<WidgetId>"}, which fires the existing
	 * "E3DS on Text Commited" interface event.
	 */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Features", meta = (DisplayName = "E3DS Show On-Screen Keyboard (fixed)"))
	static void ShowOnScreenKeyboard(const FString& WidgetId, const FString& CurrentText, const FString& Hint);

	/**
	 * Ask ChatGPT. E3DS no longer runs a ChatGPT service for apps: the page answers
	 * {"type":"e3dsFeatureUnavailable","cmd":"askChatGpt",...} so the app can show a message instead of waiting forever.
	 */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Features", meta = (DisplayName = "E3DS Ask ChatGPT (unavailable - answers with an error)"))
	static void AskChatGpt(const FString& Question);

	/**
	 * In-app purchase. There is no E3DS payment service for apps: the page answers
	 * {"type":"e3dsFeatureUnavailable","cmd":"doInAppPurchase",...}. Sell through your own web page around the stream.
	 */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Features", meta = (DisplayName = "E3DS In-App Purchase (unavailable - answers with an error)"))
	static void DoInAppPurchase(const FString& ItemId);

	/** Build {"cmd":"<Cmd>","value":"<Value>"} with correct JSON escaping (quotes, backslashes, Windows paths). */
	UFUNCTION(BlueprintPure, Category = "E3DS|Features", meta = (DisplayName = "E3DS Make Command Message (escaped)"))
	static FString MakeCommandMessage(const FString& Cmd, const FString& Value);
};
