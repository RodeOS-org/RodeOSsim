
#include "RodeOSWebSocketClient.h"

#include "WebSocketsModule.h"
#include "IWebSocket.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

#include "Async/Async.h"

DEFINE_LOG_CATEGORY_STATIC(LogRodeOSWs, Log, All);


void URodeOSWebSocketClient::ConnectSocket()
{
    UE_LOG(
        LogRodeOSWs,
        Log,
        TEXT("RODEOS WS: ConnectSocket called. Target: %s"),
        *WebSocketUrl
    );

    if (WebSocketUrl.IsEmpty())
    {
        UE_LOG(LogRodeOSWs, Error, TEXT("RODEOS WS: WebSocket URL is empty."));
        return;
    }

    if (!WebSocketUrl.StartsWith(TEXT("ws://")) &&
        !WebSocketUrl.StartsWith(TEXT("wss://")))
    {
        UE_LOG(
            LogRodeOSWs,
            Error,
            TEXT("RODEOS WS: Invalid WebSocket URL: %s"),
            *WebSocketUrl
        );
        return;
    }

    if (!FModuleManager::Get().IsModuleLoaded(TEXT("WebSockets")))
    {
        FModuleManager::LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));
    }

    DisconnectSocket();

    Socket = FWebSocketsModule::Get().CreateWebSocket(WebSocketUrl);

    if (!Socket.IsValid())
    {
        UE_LOG(
            LogRodeOSWs,
            Error,
            TEXT("RODEOS WS: Failed to create WebSocket for URL: %s"),
            *WebSocketUrl
        );
        return;
    }

    Socket->OnConnected().AddUObject(
        this,
        &URodeOSWebSocketClient::HandleConnected
    );

    Socket->OnConnectionError().AddUObject(
        this,
        &URodeOSWebSocketClient::HandleConnectionError
    );

    Socket->OnClosed().AddUObject(
        this,
        &URodeOSWebSocketClient::HandleClosed
    );

    Socket->OnMessage().AddUObject(
        this,
        &URodeOSWebSocketClient::HandleMessage
    );

    UE_LOG(
        LogRodeOSWs,
        Log,
        TEXT("RODEOS WS: Opening connection to %s"),
        *WebSocketUrl
    );

    Socket->Connect();
}


void URodeOSWebSocketClient::DisconnectSocket()
{
    if (!Socket.IsValid())
    {
        return;
    }

    if (Socket->IsConnected())
    {
        UE_LOG(LogRodeOSWs, Warning, TEXT("RODEOS WS: Closing socket."));
        Socket->Close(1000, TEXT("Client closing"));
    }

    Socket.Reset();
}


void URodeOSWebSocketClient::SendRawMessage(const FString& Message)
{
    if (Socket.IsValid() && Socket->IsConnected())
    {
        UE_LOG(
            LogRodeOSWs,
            Log,
            TEXT("RODEOS WS SENDING: %s"),
            *Message
        );

        Socket->Send(Message);
    }
    else
    {
        UE_LOG(
            LogRodeOSWs,
            Error,
            TEXT("RODEOS WS: Cannot send message. Socket is not connected. Message: %s"),
            *Message
        );
    }
}


void URodeOSWebSocketClient::SendMarkerAck(
    const FString& MarkerId,
    bool bSuccess,
    const FString& Detail
)
{
    TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();

    Root->SetStringField(TEXT("event"), TEXT("MARKER_ACK"));
    Root->SetStringField(TEXT("marker_id"), MarkerId);
    Root->SetBoolField(TEXT("success"), bSuccess);
    Root->SetStringField(TEXT("detail"), Detail);

    FString OutputString;

    TSharedRef<TJsonWriter<>> Writer =
        TJsonWriterFactory<>::Create(&OutputString);

    FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);

    SendRawMessage(OutputString);
}


void URodeOSWebSocketClient::CaptureCompleted(
    const FString& Filename,
    const FString& CaptureId
)
{
    if (Filename.IsEmpty() || CaptureId.IsEmpty())
    {
        UE_LOG(
            LogRodeOSWs,
            Error,
            TEXT("RODEOS WS: CaptureCompleted rejected. Filename or CaptureId is empty.")
        );
        return;
    }

    TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();

    Root->SetStringField(TEXT("event"), TEXT("CAPTURE_COMPLETED"));
    Root->SetStringField(TEXT("capture_id"), CaptureId);
    Root->SetStringField(TEXT("filename"), Filename);

    FString OutputString;

    TSharedRef<TJsonWriter<>> Writer =
        TJsonWriterFactory<>::Create(&OutputString);

    if (!FJsonSerializer::Serialize(Root.ToSharedRef(), Writer))
    {
        UE_LOG(
            LogRodeOSWs,
            Error,
            TEXT("RODEOS WS: Failed to serialize capture completion message.")
        );
        return;
    }

    UE_LOG(
        LogRodeOSWs,
        Warning,
        TEXT("RODEOS WS: Reporting capture completion. ID=%s | File=%s"),
        *CaptureId,
        *Filename
    );

    SendRawMessage(OutputString);
}


bool URodeOSWebSocketClient::IsSocketConnected() const
{
    return Socket.IsValid() && Socket->IsConnected();
}


void URodeOSWebSocketClient::BeginDestroy()
{
    DisconnectSocket();

    Super::BeginDestroy();
}


void URodeOSWebSocketClient::HandleConnected()
{
    TWeakObjectPtr<URodeOSWebSocketClient> WeakThis(this);

    AsyncTask(ENamedThreads::GameThread, [WeakThis]()
    {
        if (!WeakThis.IsValid())
        {
            return;
        }

        URodeOSWebSocketClient* Self = WeakThis.Get();

        UE_LOG(
            LogRodeOSWs,
            Warning,
            TEXT("==============================================")
        );

        UE_LOG(
            LogRodeOSWs,
            Warning,
            TEXT("RODEOS WS: CONNECTED SUCCESSFULLY")
        );

        UE_LOG(
            LogRodeOSWs,
            Warning,
            TEXT("RODEOS WS: Server URL: %s"),
            *Self->WebSocketUrl
        );

        UE_LOG(
            LogRodeOSWs,
            Warning,
            TEXT("==============================================")
        );

        Self->OnConnectionChanged.Broadcast(true);
    });
}


void URodeOSWebSocketClient::HandleConnectionError(const FString& Error)
{
    TWeakObjectPtr<URodeOSWebSocketClient> WeakThis(this);

    AsyncTask(ENamedThreads::GameThread, [WeakThis, Error]()
    {
        if (!WeakThis.IsValid())
        {
            return;
        }

        URodeOSWebSocketClient* Self = WeakThis.Get();

        UE_LOG(
            LogRodeOSWs,
            Error,
            TEXT("RODEOS WS CONNECTION ERROR: %s"),
            *Error
        );

        Self->OnConnectionChanged.Broadcast(false);
    });
}


void URodeOSWebSocketClient::HandleClosed(
    int32 StatusCode,
    const FString& Reason,
    bool bWasClean
)
{
    TWeakObjectPtr<URodeOSWebSocketClient> WeakThis(this);

    AsyncTask(
        ENamedThreads::GameThread,
        [WeakThis, StatusCode, Reason, bWasClean]()
        {
            if (!WeakThis.IsValid())
            {
                return;
            }

            URodeOSWebSocketClient* Self = WeakThis.Get();

            UE_LOG(
                LogRodeOSWs,
                Warning,
                TEXT("RODEOS WS CLOSED: Code=%d | Clean=%s | Reason=%s"),
                StatusCode,
                bWasClean ? TEXT("true") : TEXT("false"),
                *Reason
            );

            Self->OnConnectionChanged.Broadcast(false);
        }
    );
}


void URodeOSWebSocketClient::HandleMessage(const FString& Message)
{
    TWeakObjectPtr<URodeOSWebSocketClient> WeakThis(this);

    AsyncTask(ENamedThreads::GameThread, [WeakThis, Message]()
    {
        if (!WeakThis.IsValid())
        {
            return;
        }

        URodeOSWebSocketClient* Self = WeakThis.Get();

        UE_LOG(
            LogRodeOSWs,
            Warning,
            TEXT("RODEOS WS RECEIVED: %s"),
            *Message
        );

        Self->OnMessageReceived.Broadcast(Message);

        TSharedPtr<FJsonObject> JsonObj;

        const TSharedRef<TJsonReader<>> Reader =
            TJsonReaderFactory<>::Create(Message);

        if (!FJsonSerializer::Deserialize(Reader, JsonObj) ||
            !JsonObj.IsValid())
        {
            UE_LOG(
                LogRodeOSWs,
                Warning,
                TEXT("RODEOS WS: Received message is not valid JSON.")
            );

            return;
        }

        FString Command;
        FString MarkerId;

        JsonObj->TryGetStringField(TEXT("command"), Command);
        JsonObj->TryGetStringField(TEXT("marker_id"), MarkerId);

        FString ServerMessage;
        JsonObj->TryGetStringField(TEXT("message"), ServerMessage);

        if (!ServerMessage.IsEmpty())
        {
            UE_LOG(
                LogRodeOSWs,
                Warning,
                TEXT("RODEOS SERVER MESSAGE: %s"),
                *ServerMessage
            );
        }

        FVector Position = FVector::ZeroVector;

        const TArray<TSharedPtr<FJsonValue>>* PosArray = nullptr;

        if (JsonObj->TryGetArrayField(TEXT("position"), PosArray) &&
            PosArray &&
            PosArray->Num() >= 3)
        {
            Position.X = static_cast<float>((*PosArray)[0]->AsNumber());
            Position.Y = static_cast<float>((*PosArray)[1]->AsNumber());
            Position.Z = static_cast<float>((*PosArray)[2]->AsNumber());
        }

        if (!Command.IsEmpty())
        {
            UE_LOG(
                LogRodeOSWs,
                Warning,
                TEXT("RODEOS COMMAND RECEIVED: %s | Marker: %s | Position: %s"),
                *Command,
                *MarkerId,
                *Position.ToString()
            );

            Self->OnMarkerCommandReceived.Broadcast(
                Command,
                MarkerId,
                Position,
                Message
            );
        }
    });
}
