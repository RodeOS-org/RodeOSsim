// RodeOSApiClient.h
#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "RodeOSApiClient.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnApiJsonResponse, bool, bSuccess, const FString&, ResponseBody);

UCLASS(Blueprintable)
class RODEOS_API URodeOSApiClient : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RodeOS|API")
	FString BaseUrl = TEXT("http://127.0.0.1:8000");

	UPROPERTY(BlueprintAssignable, Category = "RodeOS|API")
	FOnApiJsonResponse OnResponseReceived;

	UFUNCTION(BlueprintCallable, Category = "RodeOS|API")
	void GetJson(const FString& Route);

	UFUNCTION(BlueprintCallable, Category = "RodeOS|API")
	void PostJson(const FString& Route, const FString& JsonPayload);

private:
	void SendRequest(const FString& Verb, const FString& Route, const FString& JsonPayload);
	void HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnectedSuccessfully);
};