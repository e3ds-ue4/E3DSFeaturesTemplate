// Copyright Eagle 3D Streaming, All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "E3DSPixelStreamingBridge.generated.h"

/**
 * [E3DS-PS2-BRIDGE] Which Pixel Streaming plugin(s) the bridge talks to.
 */
UENUM(BlueprintType)
enum class EE3DSPixelStreamingVersion : uint8
{
	None UMETA(DisplayName = "None (no Pixel Streaming plugin enabled)"),
	PS1 UMETA(DisplayName = "Pixel Streaming 1"),
	PS2 UMETA(DisplayName = "Pixel Streaming 2"),
	Both UMETA(DisplayName = "Pixel Streaming 1 and 2")
};

/**
 * [E3DS-PS2-BRIDGE] Drop-in replacement for Pixel Streaming 1's "Pixel Streaming Input" component that works with
 * Pixel Streaming 1 AND Pixel Streaming 2.
 *
 * Same members as UPixelStreamingInput (OnInputEvent, SendPixelStreamingResponse, GetJsonStringValue,
 * AddJsonStringValue), so Blueprints made for PS1 load against it unchanged (see the class redirect in E3DSFeatures.cpp).
 *
 * At BeginPlay it adds the real input component of every Pixel Streaming plugin that is loaded
 * (PixelStreamingInput and/or PixelStreaming2Input) to the same actor, listens to their OnInputEvent and forwards
 * responses to them. No compile-time dependency on either plugin: everything goes through reflection.
 */
UCLASS(Blueprintable, ClassGroup = (E3DS), meta = (BlueprintSpawnableComponent, DisplayName = "E3DS Pixel Streaming Input (PS1 + PS2)"))
class E3DSFEATURES_API UE3DSPixelStreamingInput : public UActorComponent
{
	GENERATED_BODY()

public:
	UE3DSPixelStreamingInput(const FObjectInitializer& ObjectInitializer);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Same name and signature as UPixelStreamingInput::FOnInput, so bound events in PS1 Blueprints keep working.
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInput, const FString&, Descriptor);

	/** A UI interaction (emitUIInteraction / the E3DS page) arrived from a viewer. */
	UPROPERTY(BlueprintAssignable, Category = "E3DS|Pixel Streaming")
	FOnInput OnInputEvent;

	/** Send a response (descriptor string, usually JSON) to the viewers' page. Works with PS1 and PS2. */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Pixel Streaming")
	void SendPixelStreamingResponse(const FString& Descriptor);

	/** Read a string field from a JSON descriptor. FieldName may be dotted ("Resolution.Width"). Numbers/bools are returned as text. */
	UFUNCTION(BlueprintPure, Category = "E3DS|Pixel Streaming")
	void GetJsonStringValue(FString Descriptor, FString FieldName, FString& StringValue, bool& Success);

	/** Add a string field to a JSON descriptor (correctly escaped). */
	UFUNCTION(BlueprintPure, Category = "E3DS|Pixel Streaming")
	void AddJsonStringValue(const FString& Descriptor, FString FieldName, FString StringValue, FString& NewDescriptor, bool& Success);

	/** Which Pixel Streaming plugin(s) this component is connected to (valid after BeginPlay). */
	UFUNCTION(BlueprintPure, Category = "E3DS|Pixel Streaming")
	EE3DSPixelStreamingVersion GetConnectedPixelStreamingVersion() const { return ConnectedVersion; }

private:
	UFUNCTION()
	void HandleInnerInput(const FString& Descriptor);

	void AddInner(const TCHAR* ClassPath, EE3DSPixelStreamingVersion Version);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UActorComponent>> InnerInputs;

	EE3DSPixelStreamingVersion ConnectedVersion = EE3DSPixelStreamingVersion::None;
};

/**
 * [E3DS-PS2-BRIDGE] Replacement for the two PS1 "Pixel Streaming Blueprints" functions the E3DS Blueprints use.
 */
UCLASS()
class E3DSFEATURES_API UE3DSPixelStreamingBlueprints : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Ids of the viewers connected to the streamer (PS2, else PS1). */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Pixel Streaming")
	static TArray<FString> GetConnectedPlayers();

	/** SFU simulcast layer preference. Pixel Streaming 1 only; with Pixel Streaming 2 it logs a warning and does nothing. */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Pixel Streaming")
	static void SetPlayerLayerPreference(FString PlayerId, int SpatialLayerId, int TemporalLayerId);

	/** Send a response to every viewer without needing a component in the level (PS2, else PS1). */
	UFUNCTION(BlueprintCallable, Category = "E3DS|Pixel Streaming", meta = (DisplayName = "E3DS Send Response (PS1 + PS2)"))
	static void SendResponse(FString Descriptor);

	/** Which Pixel Streaming plugin(s) are loaded in this process. */
	UFUNCTION(BlueprintPure, Category = "E3DS|Pixel Streaming", meta = (DisplayName = "E3DS Get Pixel Streaming Version"))
	static EE3DSPixelStreamingVersion GetLoadedPixelStreamingVersion();
};

namespace E3DSPixelStreaming
{
	/** Call a UFunction by name on an object, setting its string / int parameters in order. Returns false (and logs) if not found. */
	bool CallByName(UObject* Target, FName FunctionName, const TArray<FString>& StringArgs, const TArray<int32>& IntArgs, TArray<FString>* OutStringArray = nullptr);

	/** Escape a string for use inside a JSON string literal (quotes, backslashes, control characters). */
	E3DSFEATURES_API FString EscapeJson(const FString& In);
}
