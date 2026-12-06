
#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "RodeOSWebSocketClient.generated.h"

class IWebSocket;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWsConnected, bool, bConnected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWsMessageReceived, const FString&, RawMessage);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
    FOnWsMarkerCommand,
    const FString&, Command,
    const FString&, MarkerId,
    FVector, Position,
    const FString&, RawJson
);

UCLASS(Blueprintable)
class RODEOS_API URodeOSWebSocketClient : public UObject
{
    GENERATED_BODY()

public:

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RodeOS|WebSocket")
    FString WebSocketUrl = TEXT("ws://127.0.0.1:8001/ws/unreal");

    UPROPERTY(BlueprintAssignable, Category = "RodeOS|WebSocket")
    FOnWsConnected OnConnectionChanged;

    UPROPERTY(BlueprintAssignable, Category = "RodeOS|WebSocket")
    FOnWsMessageReceived OnMessageReceived;

    UPROPERTY(BlueprintAssignable, Category = "RodeOS|WebSocket")
    FOnWsMarkerCommand OnMarkerCommandReceived;

    UFUNCTION(BlueprintCallable, Category = "RodeOS|WebSocket")
    void ConnectSocket();

    UFUNCTION(BlueprintCallable, Category = "RodeOS|WebSocket")
    void DisconnectSocket();

    UFUNCTION(BlueprintCallable, Category = "RodeOS|WebSocket")
    void SendRawMessage(const FString& Message);

    UFUNCTION(BlueprintCallable, Category = "RodeOS|WebSocket")
    void SendMarkerAck(
        const FString& MarkerId,
        bool bSuccess,
        const FString& Detail = TEXT("")
    );

    // Reports that a high-resolution capture has completed.
    UFUNCTION(BlueprintCallable, Category = "RodeOS|WebSocket")
    void CaptureCompleted(
        const FString& Filename,
        const FString& CaptureId
    );

    UFUNCTION(BlueprintPure, Category = "RodeOS|WebSocket")
    bool IsSocketConnected() const;

    virtual void BeginDestroy() override;

private:

    TSharedPtr<IWebSocket> Socket;

    void HandleConnected();
    void HandleConnectionError(const FString& Error);
    void HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean);
    void HandleMessage(const FString& Message);
};
