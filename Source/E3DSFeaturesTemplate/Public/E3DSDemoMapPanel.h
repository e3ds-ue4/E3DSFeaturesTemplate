// [E3DS-ONE-DEMO-MERGE] Map panel of the merged Feature Template, built in C++ (no widget asset), shown on every map.
// One button per part of the demo: the Feature Template maps, the Features plugin menu map, the third-person maps.
// Bottom-left, closed by default, so the template's own left-side UI stays as it was.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TimerManager.h"
#include "E3DSDemoMapPanel.generated.h"

class UVerticalBox;

struct FE3DSDemoMapEntry
{
	FString Label;
	FString MapPath;
	bool bNeedsCursor = false; // maps whose own game hides the cursor: keep it so the panel can be clicked
};

UCLASS()
class E3DSFEATURESTEMPLATE_API UE3DSDemoMapPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	static const TArray<FE3DSDemoMapEntry>& GetMaps();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void OpenIndex(int32 Index);

	UFUNCTION() void OnToggle();
	UFUNCTION() void Open0();
	UFUNCTION() void Open1();
	UFUNCTION() void Open2();
	UFUNCTION() void Open3();
	UFUNCTION() void Open4();
	UFUNCTION() void Open5();
	UFUNCTION() void Open6();
	UFUNCTION() void Open7();
	UFUNCTION() void Open8();
	UFUNCTION() void Open9();
	UFUNCTION() void Open10();
	UFUNCTION() void Open11();

	UPROPERTY() TObjectPtr<UVerticalBox> List;
};

struct FActorsInitializedParams;

// Shows the panel after every map load. Off with -E3DSNoMapPanel on the command line.
UCLASS()
class E3DSFEATURESTEMPLATE_API UE3DSDemoMapPanelSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void OnPostLoadMap(UWorld* World);
	void ShowPanel();
	void OnWorldActorsInitialized(const FActorsInitializedParams& Params);

	FDelegateHandle PostLoadMapHandle;
	FDelegateHandle ActorsInitHandle;
	FTimerHandle PanelTimer;
	TSharedPtr<class IInputProcessor> ClickProbe;
	int32 PanelTries = 0;
	bool bEnabled = true;
};
