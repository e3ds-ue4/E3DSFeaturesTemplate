// [E3DS-ONE-DEMO-MERGE] Map panel of the merged Feature Template - see the header.

#include "E3DSDemoMapPanel.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UnrealType.h"
#include "GameFramework/InputSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UObject/UObjectGlobals.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"

DEFINE_LOG_CATEGORY_STATIC(LogE3DSDemoMapPanel, Log, All);

// [E3DS-ONE-DEMO-CLICK] -E3DSPanelDebug: log every mouse press / release with the widget that holds the mouse and the one with the focus
class FE3DSPanelClickProbe : public IInputProcessor
{
public:
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
		const bool bTouch = SlateApp.IsFakingTouchEvents();
		if (bTouch != bLastTouch)
		{
			bLastTouch = bTouch;
			UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-CLICK] mouse as touch is now %s"), bTouch ? TEXT("ON") : TEXT("off"));
		}
	}
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override { Print(SlateApp, Event, TEXT("down")); return false; }
	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& Event) override { Print(SlateApp, Event, TEXT("up")); return false; }

private:
	bool bLastTouch = false;
	static void Print(FSlateApplication& SlateApp, const FPointerEvent& Event, const TCHAR* What)
	{
		TSharedPtr<FSlateUser> User = SlateApp.GetCursorUser();
		TSharedPtr<SWidget> Captor = User ? User->GetCursorCaptor() : nullptr;
		TSharedPtr<SWidget> Focused = User ? User->GetFocusedWidget() : nullptr;
		FWidgetPath Path = SlateApp.LocateWindowUnderMouse(Event.GetScreenSpacePosition(), SlateApp.GetInteractiveTopLevelWindows());
		UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-CLICK] %s %s at %s (emulation %d), under it: %s, captured by: %s, focus: %s"), Event.IsTouchEvent() ? TEXT("touch") : TEXT("mouse"), What, *Event.GetScreenSpacePosition().ToString(), SlateApp.IsFakingTouchEvents() ? 1 : 0,
			Path.IsValid() ? *Path.GetLastWidget()->GetTypeAsString() : TEXT("nothing"), Captor ? *Captor->GetTypeAsString() : TEXT("nobody"), Focused ? *Focused->GetTypeAsString() : TEXT("nobody"));
	}
};

const TArray<FE3DSDemoMapEntry>& UE3DSDemoMapPanel::GetMaps()
{
	// Keep at most 12 (one handler per button below).
	static const TArray<FE3DSDemoMapEntry> Maps = {
		{ TEXT("Feature showroom (start)"), TEXT("/Game/E3DSFT/Maps/L_FeaturesMap"), false },
		{ TEXT("File upload / download"), TEXT("/Game/E3DSFT/Maps/L_FileUploadDownloadMap"), false },
		{ TEXT("Video player"), TEXT("/Game/E3DSFT/Maps/L_VideoPlayerMap"), false },
		{ TEXT("CSV export"), TEXT("/Game/E3DSFT/Maps/L_CSVMap"), false },
		{ TEXT("Visual map"), TEXT("/Game/E3DSFT/Maps/L_VisualMap"), false },
		{ TEXT("Features plugin: all nodes menu"), TEXT("/E3DSFeatures/E3DSFeatures/Demo/E3DSDemoMap"), true },
		{ TEXT("Third person: starter"), TEXT("/Game/ThirdPerson/Lvl_ThirdPerson"), true },
		{ TEXT("Third person: combat"), TEXT("/Game/Variant_Combat/Lvl_Combat"), true },
	};
	return Maps;
}

static UButton* MakePanelButton(UWidgetTree* Tree, const FString& Label, const FLinearColor& Color, int32 FontSize = 12)
{
	UButton* Button = Tree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetBackgroundColor(Color);
	UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(FText::FromString(Label));
	FSlateFontInfo Font = Text->GetFont();
	Font.Size = FontSize;
	Text->SetFont(Font);
	Button->AddChild(Text);
	return Button;
}

TSharedRef<SWidget> UE3DSDemoMapPanel::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;

		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
		Panel->SetPadding(FMargin(6.f));
		UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Panel);
		PanelSlot->SetAnchors(FAnchors(0.f, 1.f));
		PanelSlot->SetAlignment(FVector2D(0.f, 1.f));
		PanelSlot->SetPosition(FVector2D(10.f, -50.f)); // above the template's "Press 'M' to Show Mouse Cursor" text
		PanelSlot->SetAutoSize(true);

		UVerticalBox* Outer = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Outer);

		UButton* Toggle = MakePanelButton(WidgetTree, TEXT("Demo maps - press M for the mouse"), FLinearColor(0.1f, 0.35f, 0.8f), 14);
		Toggle->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::OnToggle);
		Outer->AddChildToVerticalBox(Toggle);

		List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Outer->AddChildToVerticalBox(List);

		const TArray<FE3DSDemoMapEntry>& Maps = GetMaps();
		for (int32 i = 0; i < Maps.Num() && i < 12; ++i)
		{
			UButton* B = MakePanelButton(WidgetTree, Maps[i].Label, Maps[i].bNeedsCursor ? FLinearColor(0.1f, 0.5f, 0.2f) : FLinearColor(0.25f, 0.25f, 0.25f));
			switch (i)
			{
			case 0: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open0); break;
			case 1: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open1); break;
			case 2: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open2); break;
			case 3: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open3); break;
			case 4: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open4); break;
			case 5: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open5); break;
			case 6: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open6); break;
			case 7: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open7); break;
			case 8: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open8); break;
			case 9: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open9); break;
			case 10: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open10); break;
			case 11: B->OnClicked.AddDynamic(this, &UE3DSDemoMapPanel::Open11); break;
			default: break;
			}
			UVerticalBoxSlot* S = List->AddChildToVerticalBox(B);
			S->SetPadding(FMargin(0.f, 2.f, 0.f, 0.f));
		}
		List->SetVisibility(ESlateVisibility::Collapsed); // closed by default
	}
	return Super::RebuildWidget();
}

void UE3DSDemoMapPanel::OnToggle()
{
	if (List)
	{
		List->SetVisibility(List->GetVisibility() == ESlateVisibility::Collapsed ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UE3DSDemoMapPanel::OpenIndex(int32 Index)
{
	const TArray<FE3DSDemoMapEntry>& Maps = GetMaps();
	if (!Maps.IsValidIndex(Index))
	{
		UE_LOG(LogE3DSDemoMapPanel, Error, TEXT("[E3DS-ONE-DEMO-MERGE] map button %d has no map"), Index);
		return;
	}
	UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-MERGE] opening %s (%s)"), *Maps[Index].Label, *Maps[Index].MapPath);
	UGameplayStatics::OpenLevel(this, FName(*Maps[Index].MapPath), true);
}

void UE3DSDemoMapPanel::Open0() { OpenIndex(0); }
void UE3DSDemoMapPanel::Open1() { OpenIndex(1); }
void UE3DSDemoMapPanel::Open2() { OpenIndex(2); }
void UE3DSDemoMapPanel::Open3() { OpenIndex(3); }
void UE3DSDemoMapPanel::Open4() { OpenIndex(4); }
void UE3DSDemoMapPanel::Open5() { OpenIndex(5); }
void UE3DSDemoMapPanel::Open6() { OpenIndex(6); }
void UE3DSDemoMapPanel::Open7() { OpenIndex(7); }
void UE3DSDemoMapPanel::Open8() { OpenIndex(8); }
void UE3DSDemoMapPanel::Open9() { OpenIndex(9); }
void UE3DSDemoMapPanel::Open10() { OpenIndex(10); }
void UE3DSDemoMapPanel::Open11() { OpenIndex(11); }

void UE3DSDemoMapPanelSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bEnabled = !IsRunningDedicatedServer() && !FParse::Param(FCommandLine::Get(), TEXT("E3DSNoMapPanel"));
	if (bEnabled)
	{
		PostLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UE3DSDemoMapPanelSubsystem::OnPostLoadMap);
	}
	if (bEnabled && FSlateApplication::IsInitialized() && FParse::Param(FCommandLine::Get(), TEXT("E3DSPanelDebug")))
	{
		ClickProbe = MakeShared<FE3DSPanelClickProbe>();
		FSlateApplication::Get().RegisterInputPreProcessor(ClickProbe, FInputPreprocessorRegistrationKey{ EInputPreProcessorType::PreEngine, 0 }); // before every other one
	}
	// the showroom TVs play the intro reel from an S3 address that answers 404 - point them at our R2 copy (no asset re-save needed)
	ActorsInitHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UE3DSDemoMapPanelSubsystem::OnWorldActorsInitialized);
	UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-MERGE] map panel %s (%d maps)"), bEnabled ? TEXT("on") : TEXT("off"), UE3DSDemoMapPanel::GetMaps().Num());
}

void UE3DSDemoMapPanelSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadMapHandle);
	FWorldDelegates::OnWorldInitializedActors.Remove(ActorsInitHandle);
	if (ClickProbe && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(ClickProbe);
	}
	Super::Deinitialize();
}

// [E3DS-ONE-DEMO-VIDEO-R2] old intro reel link (S3, 404 since 2026) -> R2 copy of the same file (66,282,598 bytes)
static const TCHAR* GOldVideoUrlPart = TEXT("test-upload-app.s3.amazonaws.com/demo/VideoAssets/NextGenGamesReel.mp4");
static const TCHAR* GNewVideoUrl = TEXT("https://downloads.eaglepixelstreaming.com/demos/feature-template/NextGenGamesReel.mp4");

static int32 FixVideoUrls(UObject* Obj)
{
	int32 Fixed = 0;
	for (TFieldIterator<FStrProperty> It(Obj->GetClass()); It; ++It)
	{
		FString* Value = It->ContainerPtrToValuePtr<FString>(Obj);
		if (Value && Value->Contains(GOldVideoUrlPart))
		{
			*Value = GNewVideoUrl;
			++Fixed;
		}
	}
	return Fixed;
}

void UE3DSDemoMapPanelSubsystem::OnWorldActorsInitialized(const FActorsInitializedParams& Params)
{
	UWorld* World = Params.World;
	if (!World || !World->IsGameWorld())
	{
		return;
	}
	// [E3DS-ONE-DEMO-EXPOSURE] the third-person / combat maps were made for the UE5 exposure range (EV100); the template's
	// showroom for the legacy one. With the project default (legacy) those maps stream all white, with the UE5 range
	// project-wide the showroom gets darker - so switch per map, before the first frame of the map (stream-tested 24 Dec).
	const FString MapPath = World->GetOutermost()->GetName();
	const int32 WantedRange = (MapPath.StartsWith(TEXT("/Game/ThirdPerson/")) || MapPath.StartsWith(TEXT("/Game/Variant_"))) ? 1 : 0;
	if (IConsoleVariable* Range = IConsoleManager::Get().FindConsoleVariable(TEXT("r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange")))
	{
		if (Range->GetInt() != WantedRange)
		{
			Range->Set(WantedRange, ECVF_SetByCode);
			UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-EXPOSURE] %s: extended luminance range %d"), *MapPath, WantedRange);
		}
	}
	else
	{
		UE_LOG(LogE3DSDemoMapPanel, Warning, TEXT("[E3DS-ONE-DEMO-EXPOSURE] cvar r.DefaultFeature.AutoExposure.ExtendDefaultLuminanceRange not found - %s may stream white"), *MapPath);
	}
	// [E3DS-ONE-DEMO-CLICK] the template turns the mouse into touch (bUseMouseForTouch=True). The engine switches that on when the
	// mouse enters the viewport, which can be between the press and the release of the first click on a new map: pressed as a mouse,
	// released as a touch -> the release is dropped and the click is lost. These maps come from projects that use a real mouse
	// (left button = attack in combat), so no touch emulation there. Not for the
	// plugin menu map: its viewport holds the mouse for good, only touches get past that to the panel. Real touches from a phone are not affected.
	if (FSlateApplication::IsInitialized())
	{
		const bool bRealMouse = UE3DSDemoMapPanel::GetMaps().ContainsByPredicate([&MapPath](const FE3DSDemoMapEntry& E) { return E.bNeedsCursor && E.MapPath == MapPath && E.MapPath.StartsWith(TEXT("/Game/")); });
		static const bool bProjectMouseForTouch = GetDefault<UInputSettings>()->bUseMouseForTouch;
		GetMutableDefault<UInputSettings>()->bUseMouseForTouch = bProjectMouseForTouch && !bRealMouse; // read by the engine at every mouse enter
		if (bRealMouse)
		{
			FSlateApplication::Get().SetGameIsFakingTouchEvents(false); // still on from the map before
		}
		UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-CLICK] %s: mouse as touch %s"), *MapPath, bRealMouse ? TEXT("off") : TEXT("as in the project settings"));
	}
	int32 Fixed = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		Fixed += FixVideoUrls(*It);
		for (UActorComponent* C : It->GetComponents())
		{
			if (C)
			{
				Fixed += FixVideoUrls(C);
			}
		}
	}
	if (Fixed > 0)
	{
		UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-VIDEO-R2] intro video link moved to R2 on %d properties (%s)"), Fixed, *World->GetOutermost()->GetName());
	}
}

void UE3DSDemoMapPanelSubsystem::OnPostLoadMap(UWorld* World)
{
	if (World && bEnabled)
	{
		PanelTries = 0;
		World->GetTimerManager().SetTimer(PanelTimer, FTimerDelegate::CreateUObject(this, &UE3DSDemoMapPanelSubsystem::ShowPanel), 1.0f, false);
	}
}

void UE3DSDemoMapPanelSubsystem::ShowPanel()
{
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	UWorld* World = GetWorld();
	if (!PC)
	{
		if (++PanelTries < 30 && World)
		{
			World->GetTimerManager().SetTimer(PanelTimer, FTimerDelegate::CreateUObject(this, &UE3DSDemoMapPanelSubsystem::ShowPanel), 0.5f, false);
		}
		else
		{
			UE_LOG(LogE3DSDemoMapPanel, Warning, TEXT("[E3DS-ONE-DEMO-MERGE] no local player controller after %d tries - map panel not shown"), PanelTries);
		}
		return;
	}
	UE3DSDemoMapPanel* Panel = CreateWidget<UE3DSDemoMapPanel>(PC, UE3DSDemoMapPanel::StaticClass());
	if (!Panel)
	{
		UE_LOG(LogE3DSDemoMapPanel, Error, TEXT("[E3DS-ONE-DEMO-MERGE] could not create the map panel"));
		return;
	}
	Panel->AddToViewport(1000);
	const FString MapName = World ? World->GetOutermost()->GetName() : FString();
	UE_LOG(LogE3DSDemoMapPanel, Log, TEXT("[E3DS-ONE-DEMO-MERGE] map panel shown on %s"), *MapName);
	for (const FE3DSDemoMapEntry& E : UE3DSDemoMapPanel::GetMaps())
	{
		if (E.bNeedsCursor && MapName == E.MapPath && E.MapPath.StartsWith(TEXT("/Game/")))
		{
			// third-person maps: keep the cursor so the panel can be clicked; the camera turns while a mouse button is held
			PC->SetShowMouseCursor(true);
			FInputModeGameAndUI Mode;
			Mode.SetHideCursorDuringCapture(false);
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			PC->SetInputMode(Mode);
		}
	}
}
