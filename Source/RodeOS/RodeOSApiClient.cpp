// RodeOSApiClient.cpp
#include "RodeOSApiClient.h"
#include "HttpModule.h"

void URodeOSApiClient::GetJson(const FString& Route)
{
	SendRequest(TEXT("GET"), Route, TEXT(""));
}

void URodeOSApiClient::PostJson(const FString& Route, const FString& JsonPayload)
{
	SendRequest(TEXT("POST"), Route, JsonPayload);
}

void URodeOSApiClient::SendRequest(const FString& Verb, const FString& Route, const FString& JsonPayload)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	const FString CleanBase = BaseUrl.EndsWith(TEXT("/")) ? BaseUrl.LeftChop(1) : BaseUrl;
	const FString CleanRoute = Route.StartsWith(TEXT("/")) ? Route : FString::Printf(TEXT("/%s"), *Route);

	Request->SetURL(CleanBase + CleanRoute);
	Request->SetVerb(Verb);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));

	if (!JsonPayload.IsEmpty())
	{
		Request->SetContentAsString(JsonPayload);
	}

	Request->OnProcessRequestComplete().BindUObject(this, &URodeOSApiClient::HandleResponse);
	Request->ProcessRequest();
}

void URodeOSApiClient::HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully)
{
	if (!bConnectedSuccessfully || !Response.IsValid())
	{
		OnResponseReceived.Broadcast(false, TEXT(""));
		return;
	}

	const int32 Code = Response->GetResponseCode();
	const bool bOk = (Code >= 200 && Code < 300);
	OnResponseReceived.Broadcast(bOk, Response->GetContentAsString());
}