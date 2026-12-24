// Copyright Eagle 3D Streaming, All Rights Reserved.

#include "E3DSFeaturesFixedLibrary.h"
#include "E3DSFeatures.h"
#include "E3DSPixelStreamingBridge.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(E3DSFeaturesFixedLibrary)

using E3DSPixelStreaming::EscapeJson;

namespace
{
	void Send(const FString& Json)
	{
		UE_LOG(LogE3DSFeatures, Log, TEXT("[E3DS-FEATURES-FIXED-NODES] send %s"), *Json);
		UE3DSPixelStreamingBlueprints::SendResponse(Json);
	}
}

FString UE3DSFeaturesFixedLibrary::GetSessionId(bool& bFound)
{
	bFound = false;
	const FString CmdLine = FCommandLine::Get();
	// Accept "-PixelStreamingID=<id>" (current E3DS launcher), "-PixelStreamingID= <id>" (old launcher, two arguments)
	// and quoted values.
	static const TCHAR* Key = TEXT("-PixelStreamingID=");
	const int32 At = CmdLine.Find(Key, ESearchCase::IgnoreCase);
	if (At == INDEX_NONE)
	{
		UE_LOG(LogE3DSFeatures, Log, TEXT("[E3DS-FEATURES-FIXED-NODES] GetSessionId: no -PixelStreamingID on the command line (not started by E3DS?)"));
		return FString();
	}
	const TCHAR* Rest = *CmdLine + At + FCString::Strlen(Key);
	while (*Rest == TEXT(' '))
	{
		++Rest;
	}
	FString Value;
	if (!FParse::Token(Rest, Value, false) || Value.IsEmpty() || Value.StartsWith(TEXT("-")))
	{
		return FString();
	}
	bFound = true;
	return Value;
}

void UE3DSFeaturesFixedLibrary::LaunchEmail(const FString& To, const FString& Subject, const FString& Body)
{
	// "value" kept = the address, so an older page that only reads "value" still opens a mail to the right address.
	Send(FString::Printf(TEXT("{\"cmd\":\"lunchMailApp\",\"value\":\"%s\",\"to\":\"%s\",\"subject\":\"%s\",\"body\":\"%s\"}"),
		*EscapeJson(To), *EscapeJson(To), *EscapeJson(Subject), *EscapeJson(Body)));
}

void UE3DSFeaturesFixedLibrary::CopyTextToUserClipboard(const FString& Text)
{
	Send(MakeCommandMessage(TEXT("copytoclipboard"), Text));
}

void UE3DSFeaturesFixedLibrary::RequestUserClipboardText()
{
	Send(TEXT("{\"cmd\":\"sendClipBoardData\"}"));
}

void UE3DSFeaturesFixedLibrary::ShowOnScreenKeyboard(const FString& WidgetId, const FString& CurrentText, const FString& Hint)
{
	Send(FString::Printf(TEXT("{\"cmd\":\"launchKeyBoard\",\"id\":\"%s\",\"value\":\"%s\",\"hint\":\"%s\"}"),
		*EscapeJson(WidgetId), *EscapeJson(CurrentText), *EscapeJson(Hint)));
}

void UE3DSFeaturesFixedLibrary::AskChatGpt(const FString& Question)
{
	Send(MakeCommandMessage(TEXT("askChatGpt"), Question));
}

void UE3DSFeaturesFixedLibrary::DoInAppPurchase(const FString& ItemId)
{
	Send(MakeCommandMessage(TEXT("doInAppPurchase"), ItemId));
}

FString UE3DSFeaturesFixedLibrary::MakeCommandMessage(const FString& Cmd, const FString& Value)
{
	return FString::Printf(TEXT("{\"cmd\":\"%s\",\"value\":\"%s\"}"), *EscapeJson(Cmd), *EscapeJson(Value));
}
