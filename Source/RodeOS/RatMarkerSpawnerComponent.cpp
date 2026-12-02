#include "RatMarkerSpawnerComponent.h"

#include "Components/ChildActorComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

URatMarkerSpawnerComponent::URatMarkerSpawnerComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    EnsureDefaultMarkerSpecs();
}

void URatMarkerSpawnerComponent::EnsureDefaultMarkerSpecs()
{
    if (MarkerSpecs.Num() == NumMarkers)
    {
        return;
    }

    if (MarkerSpecs.Num() == 0)
    {
        MarkerSpecs.SetNum(NumMarkers);
        for (int32 i = 0; i < NumMarkers; ++i)
        {
            MarkerSpecs[i].MarkerId = FName(*FString::Printf(TEXT("marker_%02d"), i));
            MarkerSpecs[i].BoneName = NAME_None;
            MarkerSpecs[i].LocalLocation = FVector::ZeroVector;
            MarkerSpecs[i].LocalRotation = FRotator::ZeroRotator;
        }
    }
}

UPoseableMeshComponent* URatMarkerSpawnerComponent::ResolveRatMesh() const
{
    if (IsValid(TargetMesh))
    {
        return TargetMesh;
    }

    const AActor* Owner = GetOwner();
    if (!IsValid(Owner))
    {
        return nullptr;
    }

    if (UPoseableMeshComponent* DirectMesh = Owner->FindComponentByClass<UPoseableMeshComponent>())
    {
        return DirectMesh;
    }

    TArray<UChildActorComponent*> ChildActorComps;
    Owner->GetComponents<UChildActorComponent>(ChildActorComps);
    for (const UChildActorComponent* ChildComp : ChildActorComps)
    {
        if (IsValid(ChildComp) && IsValid(ChildComp->GetChildActor()))
        {
            if (UPoseableMeshComponent* ChildMesh = ChildComp->GetChildActor()->FindComponentByClass<UPoseableMeshComponent>())
            {
                return ChildMesh;
            }
        }
    }

    return nullptr;
}

void URatMarkerSpawnerComponent::ClearSpawnedMarkers()
{
    for (AActor* Marker : SpawnedMarkers)
    {
        if (IsValid(Marker))
        {
            Marker->Destroy();
        }
    }
    SpawnedMarkers.Empty();
    AttachedBones.Empty();
}

bool URatMarkerSpawnerComponent::ApplySingleMarkerState(
    int32 Index,
    FName TargetBoneName,
    FVector Location,
    FRotator Rotation,
    UPoseableMeshComponent* Mesh)
{
    if (!MarkerSpecs.IsValidIndex(Index) ||
        !SpawnedMarkers.IsValidIndex(Index) ||
        !AttachedBones.IsValidIndex(Index))
    {
        return false;
    }

    AActor* Marker = SpawnedMarkers[Index];
    if (!IsValid(Marker))
    {
        return false;
    }

    FRatMarkerSpec& Spec = MarkerSpecs[Index];

    if (TargetBoneName.IsNone())
    {
        Marker->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        AttachedBones[Index] = NAME_None;
        Spec.BoneName = NAME_None;
        Spec.LocalLocation = Location;
        Spec.LocalRotation = Rotation;
        Marker->SetActorLocationAndRotation(Location, Rotation);
        return true;
    }

    if (!IsValid(Mesh) || Mesh->GetBoneIndex(TargetBoneName) == INDEX_NONE)
    {
        UE_LOG(LogTemp, Warning, TEXT("RatMarkerSpawnerComponent: Bone '%s' not found for marker %d."), *TargetBoneName.ToString(), Index);
        return false;
    }

    if (AttachedBones[Index] != TargetBoneName || Marker->GetAttachParentActor() != Mesh->GetOwner())
    {
        Marker->AttachToComponent(Mesh, FAttachmentTransformRules::KeepRelativeTransform, TargetBoneName);
    }

    AttachedBones[Index] = TargetBoneName;
    Spec.BoneName = TargetBoneName;
    Spec.LocalLocation = Location;
    Spec.LocalRotation = Rotation;

    Marker->SetActorRelativeLocation(Location);
    Marker->SetActorRelativeRotation(Rotation);
    return true;
}

bool URatMarkerSpawnerComponent::SpawnAndAttachMarkers()
{
    ClearSpawnedMarkers();
    EnsureDefaultMarkerSpecs();

    AActor* Owner = GetOwner();
    UWorld* World = IsValid(Owner) ? Owner->GetWorld() : nullptr;
    UPoseableMeshComponent* Mesh = ResolveRatMesh();

    if (!World || !MarkerActorClass || !IsValid(Mesh))
    {
        UE_LOG(LogTemp, Warning, TEXT("RatMarkerSpawnerComponent: Missing World, MarkerActorClass, or RatMesh."));
        return false;
    }

    if (MarkerSpecs.Num() != NumMarkers)
    {
        UE_LOG(LogTemp, Warning, TEXT("RatMarkerSpawnerComponent: Expected %d MarkerSpecs, got %d."), NumMarkers, MarkerSpecs.Num());
        return false;
    }

    FActorSpawnParameters Params;
    Params.Owner = Owner;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    SpawnedMarkers.Reserve(NumMarkers);
    AttachedBones.Init(NAME_None, NumMarkers);

    bool bAllOk = true;

    for (int32 i = 0; i < NumMarkers; ++i)
    {
        const FRatMarkerSpec& Spec = MarkerSpecs[i];

        AActor* Marker = World->SpawnActor<AActor>(MarkerActorClass, FTransform::Identity, Params);
        if (!IsValid(Marker))
        {
            SpawnedMarkers.Add(nullptr);
            bAllOk = false;
            continue;
        }

        SpawnedMarkers.Add(Marker);

        if (!ApplySingleMarkerState(i, Spec.BoneName, Spec.LocalLocation, Spec.LocalRotation, Mesh))
        {
            bAllOk = false;
        }
    }

    return bAllOk && SpawnedMarkers.Num() == NumMarkers;
}

bool URatMarkerSpawnerComponent::AttachMarkerToBone(
    int32 Index,
    FName NewBoneName,
    FVector NewLocalLocation,
    FRotator NewLocalRotation)
{
    if (NewBoneName.IsNone())
    {
        return false;
    }

    UPoseableMeshComponent* Mesh = ResolveRatMesh();
    if (!IsValid(Mesh))
    {
        return false;
    }

    return ApplySingleMarkerState(Index, NewBoneName, NewLocalLocation, NewLocalRotation, Mesh);
}

bool URatMarkerSpawnerComponent::DetachMarker(int32 Index, bool bKeepWorldTransform)
{
    if (!MarkerSpecs.IsValidIndex(Index) ||
        !SpawnedMarkers.IsValidIndex(Index) ||
        !AttachedBones.IsValidIndex(Index))
    {
        return false;
    }

    AActor* Marker = SpawnedMarkers[Index];
    if (!IsValid(Marker))
    {
        return false;
    }

    Marker->DetachFromActor(
        bKeepWorldTransform
            ? FDetachmentTransformRules::KeepWorldTransform
            : FDetachmentTransformRules::KeepRelativeTransform
    );

    AttachedBones[Index] = NAME_None;
    MarkerSpecs[Index].BoneName = NAME_None;
    return true;
}

bool URatMarkerSpawnerComponent::ApplyAllMarkerTransforms(
    const TArray<FRatMarkerTransformInput>& All33Transforms)
{
    UPoseableMeshComponent* Mesh = ResolveRatMesh();

    if (All33Transforms.Num() != NumMarkers ||
        MarkerSpecs.Num() != NumMarkers ||
        SpawnedMarkers.Num() != NumMarkers ||
        AttachedBones.Num() != NumMarkers)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("RatMarkerSpawnerComponent: ApplyAllMarkerTransforms requires %d entries (input=%d, specs=%d, spawned=%d)."),
            NumMarkers, All33Transforms.Num(), MarkerSpecs.Num(), SpawnedMarkers.Num());
        return false;
    }

    bool bAllOk = true;

    for (int32 i = 0; i < NumMarkers; ++i)
    {
        const FRatMarkerTransformInput& Input = All33Transforms[i];
        if (!ApplySingleMarkerState(i, Input.BoneName, Input.LocalLocation, Input.LocalRotation, Mesh))
        {
            bAllOk = false;
        }
    }

    OnMarkerTransformsApplied.Broadcast(All33Transforms);
    return bAllOk;
}

bool URatMarkerSpawnerComponent::SetMarkerTransform(
    int32 Index,
    FVector NewLocationOrOffset,
    FRotator NewRotation)
{
    if (!MarkerSpecs.IsValidIndex(Index) ||
        !SpawnedMarkers.IsValidIndex(Index) ||
        !AttachedBones.IsValidIndex(Index))
    {
        return false;
    }

    AActor* Marker = SpawnedMarkers[Index];
    if (!IsValid(Marker))
    {
        return false;
    }

    FRatMarkerSpec& Spec = MarkerSpecs[Index];
    Spec.LocalLocation = NewLocationOrOffset;
    Spec.LocalRotation = NewRotation;

    if (AttachedBones[Index].IsNone())
    {
        Marker->SetActorLocationAndRotation(NewLocationOrOffset, NewRotation);
    }
    else
    {
        Marker->SetActorRelativeLocation(NewLocationOrOffset);
        Marker->SetActorRelativeRotation(NewRotation);
    }

    return true;
}

FString URatMarkerSpawnerComponent::BuildConfigurationReportJson(
    const FRatMarkerConfigReport& Report) const
{
    TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetNumberField(TEXT("iteration"), Report.Iteration);

    TArray<TSharedPtr<FJsonValue>> MarkersArray;
    MarkersArray.Reserve(Report.Markers.Num());

    for (const FRatMarkerConfigEntry& Entry : Report.Markers)
    {
        TSharedPtr<FJsonObject> MarkerObj = MakeShared<FJsonObject>();
        MarkerObj->SetStringField(TEXT("marker_id"), Entry.MarkerId.ToString());
        MarkerObj->SetStringField(TEXT("attached_bone"), Entry.AttachedBone.IsNone() ? TEXT("") : Entry.AttachedBone.ToString());

        TSharedPtr<FJsonObject> LocObj = MakeShared<FJsonObject>();
        LocObj->SetNumberField(TEXT("x"), Entry.Location.X);
        LocObj->SetNumberField(TEXT("y"), Entry.Location.Y);
        LocObj->SetNumberField(TEXT("z"), Entry.Location.Z);
        MarkerObj->SetObjectField(TEXT("location"), LocObj);

        TSharedPtr<FJsonObject> RotObj = MakeShared<FJsonObject>();
        RotObj->SetNumberField(TEXT("pitch"), Entry.Rotation.Pitch);
        RotObj->SetNumberField(TEXT("yaw"), Entry.Rotation.Yaw);
        RotObj->SetNumberField(TEXT("roll"), Entry.Rotation.Roll);
        MarkerObj->SetObjectField(TEXT("rotation"), RotObj);

        MarkersArray.Add(MakeShared<FJsonValueObject>(MarkerObj));
    }

    Root->SetArrayField(TEXT("markers"), MarkersArray);

    FString OutputString;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
    FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
    return OutputString;
}

bool URatMarkerSpawnerComponent::SendConfigurationReport(int32 Iteration)
{
    if (MarkerSpecs.Num() != NumMarkers ||
        SpawnedMarkers.Num() != NumMarkers ||
        AttachedBones.Num() != NumMarkers)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("RatMarkerSpawnerComponent: SendConfigurationReport requires %d markers (specs=%d, spawned=%d)."),
            NumMarkers, MarkerSpecs.Num(), SpawnedMarkers.Num());
        return false;
    }

    FRatMarkerConfigReport Report;
    Report.Iteration = Iteration;
    Report.Markers.Reserve(NumMarkers);

    for (int32 i = 0; i < NumMarkers; ++i)
    {
        const FRatMarkerSpec& Spec = MarkerSpecs[i];
        const AActor* Marker = SpawnedMarkers[i];
        const FName CurrentBone = AttachedBones[i];

        FRatMarkerConfigEntry Entry;
        Entry.MarkerId = Spec.MarkerId.IsNone() ? FName(*FString::Printf(TEXT("marker_%02d"), i)) : Spec.MarkerId;
        Entry.AttachedBone = CurrentBone;

        if (CurrentBone.IsNone())
        {
            Entry.Location = IsValid(Marker) ? Marker->GetActorLocation() : Spec.LocalLocation;
            Entry.Rotation = IsValid(Marker) ? Marker->GetActorRotation() : Spec.LocalRotation;
        }
        else
        {
            Entry.Location = IsValid(Marker) ? Marker->GetRootComponent()->GetRelativeLocation() : Spec.LocalLocation;
            Entry.Rotation = IsValid(Marker) ? Marker->GetRootComponent()->GetRelativeRotation() : Spec.LocalRotation;
        }

        Report.Markers.Add(Entry);
    }

    OnConfigurationReportReady.Broadcast(Report);

    if (FastApiReportUrl.IsEmpty())
    {
        UE_LOG(LogTemp, Warning, TEXT("RatMarkerSpawnerComponent: FastApiReportUrl is empty."));
        return false;
    }

    const FString JsonPayload = BuildConfigurationReportJson(Report);

    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(FastApiReportUrl);
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    Request->SetContentAsString(JsonPayload);
    Request->OnProcessRequestComplete().BindLambda(
        [Iteration](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bConnected)
        {
            if (!bConnected || !Response.IsValid())
            {
                UE_LOG(LogTemp, Warning, TEXT("RatMarkerSpawnerComponent: FastAPI report failed for iteration %d."), Iteration);
                return;
            }
            UE_LOG(LogTemp, Log, TEXT("RatMarkerSpawnerComponent: FastAPI iteration %d responded with HTTP %d."),
                Iteration, Response->GetResponseCode());
        });

    return Request->ProcessRequest();
}