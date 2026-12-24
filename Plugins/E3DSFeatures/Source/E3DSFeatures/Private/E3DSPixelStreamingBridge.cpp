// Copyright Eagle 3D Streaming, All Rights Reserved.

#include "E3DSPixelStreamingBridge.h"
#include "E3DSFeatures.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "GameFramework/Actor.h"
#include "Modules/ModuleManager.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UObject/UnrealType.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(E3DSPixelStreamingBridge)

// [E3DS-PS2-BRIDGE] Class paths of the real Pixel Streaming classes. Looked up at run time, never linked.
static const TCHAR* GPS1InputClass = TEXT("/Script/PixelStreaming.PixelStreamingInput");
static const TCHAR* GPS2InputClass = TEXT("/Script/PixelStreaming2.PixelStreaming2Input");
static const TCHAR* GPS1BlueprintsClass = TEXT("/Script/PixelStreaming.PixelStreamingBlueprints");
static const TCHAR* GPS2BlueprintsClass = TEXT("/Script/PixelStreaming2.PixelStreaming2Blueprints");

namespace
{
	// FindObject does not follow CoreRedirects, but guard anyway: never treat our own bridge class as a "real" PS class.
	UClass* FindRealClass(const TCHAR* Path)
	{
		UClass* C = FindObject<UClass>(nullptr, Path);
		if (C && (C->IsChildOf(UE3DSPixelStreamingInput::StaticClass()) || C->IsChildOf(UE3DSPixelStreamingBlueprints::StaticClass())))
		{
			return nullptr;
		}
		return C;
	}

	bool IsPS1Loaded() { return FModuleManager::Get().IsModuleLoaded(TEXT("PixelStreaming")) && FindRealClass(GPS1InputClass) != nullptr; }
	bool IsPS2Loaded() { return FModuleManager::Get().IsModuleLoaded(TEXT("PixelStreaming2")) && FindRealClass(GPS2InputClass) != nullptr; }

	FString JsonValueToString(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid())
		{
			return FString();
		}
		switch (Value->Type)
		{
		case EJson::String: return Value->AsString();
		case EJson::Number:
		{
			const double D = Value->AsNumber();
			return (D == FMath::FloorToDouble(D) && FMath::Abs(D) < 1e15) ? FString::Printf(TEXT("%lld"), static_cast<int64>(D)) : FString::SanitizeFloat(D);
		}
		case EJson::Boolean: return Value->AsBool() ? TEXT("true") : TEXT("false");
		case EJson::Null: return FString();
		default:
		{
			FString Out;
			TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
			if (Value->Type == EJson::Object)
			{
				FJsonSerializer::Serialize(Value->AsObject().ToSharedRef(), W);
			}
			else
			{
				FJsonSerializer::Serialize(Value->AsArray(), W);
			}
			return Out;
		}
		}
	}
}

namespace E3DSPixelStreaming
{
	bool CallByName(UObject* Target, FName FunctionName, const TArray<FString>& StringArgs, const TArray<int32>& IntArgs, TArray<FString>* OutStringArray)
	{
		if (!Target)
		{
			UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] CallByName(%s): no target"), *FunctionName.ToString());
			return false;
		}
		UFunction* Func = Target->FindFunction(FunctionName);
		if (!Func)
		{
			UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] %s has no function %s"), *Target->GetClass()->GetPathName(), *FunctionName.ToString());
			return false;
		}
		uint8* Params = static_cast<uint8*>(FMemory_Alloca_Aligned(Func->ParmsSize, Func->GetMinAlignment()));
		FMemory::Memzero(Params, Func->ParmsSize);
		Func->InitializeStruct(Params);
		int32 S = 0, I = 0;
		for (TFieldIterator<FProperty> It(Func); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			FProperty* P = *It;
			if (P->HasAnyPropertyFlags(CPF_ReturnParm) || (P->HasAnyPropertyFlags(CPF_OutParm) && !P->HasAnyPropertyFlags(CPF_ReferenceParm)))
			{
				continue;
			}
			if (FStrProperty* SP = CastField<FStrProperty>(P))
			{
				SP->SetPropertyValue_InContainer(Params, StringArgs.IsValidIndex(S) ? StringArgs[S] : FString());
				++S;
			}
			else if (FIntProperty* IP = CastField<FIntProperty>(P))
			{
				IP->SetPropertyValue_InContainer(Params, IntArgs.IsValidIndex(I) ? IntArgs[I] : 0);
				++I;
			}
		}
		Target->ProcessEvent(Func, Params);
		if (OutStringArray)
		{
			if (FArrayProperty* RP = CastField<FArrayProperty>(Func->GetReturnProperty()))
			{
				if (CastField<FStrProperty>(RP->Inner))
				{
					*OutStringArray = *RP->ContainerPtrToValuePtr<TArray<FString>>(Params);
				}
			}
		}
		Func->DestroyStruct(Params);
		return true;
	}

	FString EscapeJson(const FString& In)
	{
		FString Out;
		Out.Reserve(In.Len() + 8);
		for (TCHAR C : In)
		{
			switch (C)
			{
			case TEXT('"'): Out += TEXT("\\\""); break;
			case TEXT('\\'): Out += TEXT("\\\\"); break;
			case TEXT('\n'): Out += TEXT("\\n"); break;
			case TEXT('\r'): Out += TEXT("\\r"); break;
			case TEXT('\t'): Out += TEXT("\\t"); break;
			default:
				if (C < 0x20)
				{
					Out += FString::Printf(TEXT("\\u%04x"), static_cast<int32>(C));
				}
				else
				{
					Out.AppendChar(C);
				}
			}
		}
		return Out;
	}
}

UE3DSPixelStreamingInput::UE3DSPixelStreamingInput(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAutoActivate = true;
}

void UE3DSPixelStreamingInput::AddInner(const TCHAR* ClassPath, EE3DSPixelStreamingVersion Version)
{
	UClass* InnerClass = FindRealClass(ClassPath);
	AActor* Owner = GetOwner();
	if (!InnerClass || !Owner)
	{
		return;
	}
	UActorComponent* Inner = NewObject<UActorComponent>(Owner, InnerClass, MakeUniqueObjectName(Owner, InnerClass, FName(*FString::Printf(TEXT("E3DS_%s"), *InnerClass->GetName()))), RF_Transient);
	FMulticastDelegateProperty* DelegateProp = FindFProperty<FMulticastDelegateProperty>(InnerClass, TEXT("OnInputEvent"));
	if (!DelegateProp)
	{
		UE_LOG(LogE3DSFeatures, Error, TEXT("[E3DS-PS2-BRIDGE] %s has no OnInputEvent - this engine's Pixel Streaming API changed"), ClassPath);
		Inner->MarkAsGarbage();
		return;
	}
	FScriptDelegate Listener;
	Listener.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UE3DSPixelStreamingInput, HandleInnerInput));
	DelegateProp->AddDelegate(MoveTemp(Listener), Inner);
	Inner->RegisterComponent(); // registers it with the Pixel Streaming module (its BeginPlay) so it receives UI interactions
	InnerInputs.Add(Inner);
	ConnectedVersion = (ConnectedVersion == EE3DSPixelStreamingVersion::None) ? Version : EE3DSPixelStreamingVersion::Both;
	UE_LOG(LogE3DSFeatures, Log, TEXT("[E3DS-PS2-BRIDGE] %s: listening through %s"), *Owner->GetName(), *InnerClass->GetName());
}

void UE3DSPixelStreamingInput::BeginPlay()
{
	Super::BeginPlay();
	if (IsRunningDedicatedServer())
	{
		return; // no Pixel Streaming on a dedicated server
	}
	if (IsPS2Loaded())
	{
		AddInner(GPS2InputClass, EE3DSPixelStreamingVersion::PS2);
	}
	if (IsPS1Loaded())
	{
		AddInner(GPS1InputClass, EE3DSPixelStreamingVersion::PS1);
	}
	if (InnerInputs.Num() == 0)
	{
		UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] no Pixel Streaming plugin is loaded - enable Pixel Streaming 2 (or 1) in the project. E3DS messages will not be sent or received."));
	}
}

void UE3DSPixelStreamingInput::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (UActorComponent* Inner : InnerInputs)
	{
		if (IsValid(Inner))
		{
			Inner->DestroyComponent();
		}
	}
	InnerInputs.Reset();
	Super::EndPlay(EndPlayReason);
}

void UE3DSPixelStreamingInput::HandleInnerInput(const FString& Descriptor)
{
	UE_LOG(LogE3DSFeatures, Verbose, TEXT("[E3DS-PS2-BRIDGE] in: %s"), *Descriptor);
	OnInputEvent.Broadcast(Descriptor);
}

void UE3DSPixelStreamingInput::SendPixelStreamingResponse(const FString& Descriptor)
{
	UE_LOG(LogE3DSFeatures, Verbose, TEXT("[E3DS-PS2-BRIDGE] out: %s"), *Descriptor);
	if (InnerInputs.Num() == 0)
	{
		// Not begun play yet (or placed in a level that did not start): fall back to the module-level send.
		UE3DSPixelStreamingBlueprints::SendResponse(Descriptor);
		return;
	}
	for (UActorComponent* Inner : InnerInputs)
	{
		if (!IsValid(Inner))
		{
			continue;
		}
		const bool bIsPS2 = Inner->GetClass()->GetPathName() == GPS2InputClass;
		E3DSPixelStreaming::CallByName(Inner, bIsPS2 ? FName(TEXT("SendPixelStreaming2Response")) : FName(TEXT("SendPixelStreamingResponse")), { Descriptor }, {});
	}
}

void UE3DSPixelStreamingInput::GetJsonStringValue(FString Descriptor, FString FieldName, FString& StringValue, bool& Success)
{
	StringValue.Reset();
	Success = false;
	TSharedPtr<FJsonObject> Obj;
	TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Descriptor);
	if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
	{
		return;
	}
	TArray<FString> Parts;
	FieldName.ParseIntoArray(Parts, TEXT("."), true);
	if (Parts.Num() == 0)
	{
		return;
	}
	for (int32 i = 0; i < Parts.Num() - 1; ++i)
	{
		const TSharedPtr<FJsonObject>* Child = nullptr;
		if (!Obj->TryGetObjectField(Parts[i], Child) || !Child || !Child->IsValid())
		{
			return;
		}
		Obj = *Child;
	}
	TSharedPtr<FJsonValue> Value = Obj->TryGetField(Parts.Last());
	if (!Value.IsValid())
	{
		return;
	}
	StringValue = JsonValueToString(Value);
	Success = true;
}

void UE3DSPixelStreamingInput::AddJsonStringValue(const FString& Descriptor, FString FieldName, FString StringValue, FString& NewDescriptor, bool& Success)
{
	Success = false;
	TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
	if (!Descriptor.IsEmpty())
	{
		TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Descriptor);
		if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
		{
			UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] AddJsonStringValue: descriptor is not JSON: %s"), *Descriptor);
			NewDescriptor = Descriptor;
			return;
		}
	}
	Obj->SetStringField(FieldName, StringValue);
	NewDescriptor.Reset();
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&NewDescriptor);
	Success = FJsonSerializer::Serialize(Obj.ToSharedRef(), W);
}

TArray<FString> UE3DSPixelStreamingBlueprints::GetConnectedPlayers()
{
	TArray<FString> Players;
	const TCHAR* Path = IsPS2Loaded() ? GPS2BlueprintsClass : (IsPS1Loaded() ? GPS1BlueprintsClass : nullptr);
	UClass* Lib = Path ? FindRealClass(Path) : nullptr;
	if (!Lib)
	{
		UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] GetConnectedPlayers: no Pixel Streaming plugin loaded"));
		return Players;
	}
	E3DSPixelStreaming::CallByName(Lib->GetDefaultObject(), TEXT("GetConnectedPlayers"), {}, {}, &Players);
	return Players;
}

void UE3DSPixelStreamingBlueprints::SetPlayerLayerPreference(FString PlayerId, int SpatialLayerId, int TemporalLayerId)
{
	UClass* Lib = IsPS1Loaded() ? FindRealClass(GPS1BlueprintsClass) : nullptr;
	if (!Lib)
	{
		UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] SetPlayerLayerPreference is a Pixel Streaming 1 (SFU) function - not available with Pixel Streaming 2; ignored"));
		return;
	}
	E3DSPixelStreaming::CallByName(Lib->GetDefaultObject(), TEXT("SetPlayerLayerPreference"), { PlayerId }, { SpatialLayerId, TemporalLayerId });
}

void UE3DSPixelStreamingBlueprints::SendResponse(FString Descriptor)
{
	bool bSent = false;
	if (IsPS2Loaded())
	{
		if (UClass* Lib = FindRealClass(GPS2BlueprintsClass))
		{
			bSent = E3DSPixelStreaming::CallByName(Lib->GetDefaultObject(), TEXT("SendResponse"), { Descriptor }, {});
		}
	}
	if (!bSent && IsPS1Loaded())
	{
		// PS1 has no static send; use a temporary input component's function on the CDO (it only needs the module).
		if (UClass* C = FindRealClass(GPS1InputClass))
		{
			bSent = E3DSPixelStreaming::CallByName(C->GetDefaultObject(), TEXT("SendPixelStreamingResponse"), { Descriptor }, {});
		}
	}
	if (!bSent)
	{
		UE_LOG(LogE3DSFeatures, Warning, TEXT("[E3DS-PS2-BRIDGE] SendResponse: no Pixel Streaming plugin loaded, message dropped: %s"), *Descriptor);
	}
}

EE3DSPixelStreamingVersion UE3DSPixelStreamingBlueprints::GetLoadedPixelStreamingVersion()
{
	const bool b1 = IsPS1Loaded();
	const bool b2 = IsPS2Loaded();
	return b1 && b2 ? EE3DSPixelStreamingVersion::Both : b2 ? EE3DSPixelStreamingVersion::PS2 : b1 ? EE3DSPixelStreamingVersion::PS1 : EE3DSPixelStreamingVersion::None;
}
