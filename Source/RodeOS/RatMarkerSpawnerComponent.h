#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "RatMarkerSpawnerComponent.generated.h"

USTRUCT(BlueprintType)
struct FRatMarkerSpec
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers")
    FName MarkerId = NAME_None;

    // Optional initial bone name; leave NAME_None to spawn detached.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers")
    FName BoneName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers")
    FVector LocalLocation = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers")
    FRotator LocalRotation = FRotator::ZeroRotator;
};

USTRUCT(BlueprintType)
struct FRatMarkerTransformInput
{
    GENERATED_BODY()

    // Bone to attach to; if NAME_None, detaches the marker from its bone.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers|FastAPI")
    FName BoneName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers|FastAPI")
    FVector LocalLocation = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers|FastAPI")
    FRotator LocalRotation = FRotator::ZeroRotator;
};

USTRUCT(BlueprintType)
struct FRatMarkerConfigEntry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Markers|Report")
    FName MarkerId = NAME_None;

    // NAME_None when detached.
    UPROPERTY(BlueprintReadOnly, Category = "Markers|Report")
    FName AttachedBone = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category = "Markers|Report")
    FVector Location = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Markers|Report")
    FRotator Rotation = FRotator::ZeroRotator;
};

USTRUCT(BlueprintType)
struct FRatMarkerConfigReport
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Markers|Report")
    int32 Iteration = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Markers|Report")
    TArray<FRatMarkerConfigEntry> Markers;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnMarkerTransformsApplied,
    const TArray<FRatMarkerTransformInput>&,
    AppliedTransforms
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnConfigurationReportReady,
    const FRatMarkerConfigReport&,
    Report
);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class URatMarkerSpawnerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    static constexpr int32 NumMarkers = 33;

    URatMarkerSpawnerComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers")
    TSubclassOf<AActor> MarkerActorClass;

    // Optional override; if null, resolves UPoseableMeshComponent on owner or attached rat child actor.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers")
    TObjectPtr<UPoseableMeshComponent> TargetMesh = nullptr;

    // Auto-initialized to 33 default entries when empty if SpawnAndAttachMarkers() is called.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers")
    TArray<FRatMarkerSpec> MarkerSpecs;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Markers")
    TArray<TObjectPtr<AActor>> SpawnedMarkers;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Markers")
    TArray<FName> AttachedBones;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markers|FastAPI")
    FString FastApiReportUrl = TEXT("http://127.0.0.1:8000/api/calibration/configuration");

    UPROPERTY(BlueprintAssignable, Category = "Markers|Events")
    FOnMarkerTransformsApplied OnMarkerTransformsApplied;

    UPROPERTY(BlueprintAssignable, Category = "Markers|Events")
    FOnConfigurationReportReady OnConfigurationReportReady;

    UFUNCTION(BlueprintCallable, Category = "Markers")
    UPoseableMeshComponent* ResolveRatMesh() const;

    UFUNCTION(BlueprintCallable, Category = "Markers")
    void EnsureDefaultMarkerSpecs();

    UFUNCTION(BlueprintCallable, Category = "Markers")
    bool SpawnAndAttachMarkers();

    UFUNCTION(BlueprintCallable, Category = "Markers")
    bool AttachMarkerToBone(
        int32 Index,
        FName NewBoneName,
        FVector NewLocalLocation,
        FRotator NewLocalRotation
    );

    UFUNCTION(BlueprintCallable, Category = "Markers")
    bool DetachMarker(
        int32 Index,
        bool bKeepWorldTransform = false
    );

    // Exposed for FastAPI / external caller to apply bone attachment, location & rotation for all 33 markers (scale untouched).
    UFUNCTION(BlueprintCallable, Category = "Markers|FastAPI")
    bool ApplyAllMarkerTransforms(const TArray<FRatMarkerTransformInput>& All33Transforms);

    UFUNCTION(BlueprintCallable, Category = "Markers|FastAPI")
    bool SetMarkerTransform(
        int32 Index,
        FVector NewLocationOrOffset,
        FRotator NewRotation
    );

    // Builds the configuration report for Iteration and posts it to FastAPI.
    UFUNCTION(BlueprintCallable, Category = "Markers|FastAPI")
    bool SendConfigurationReport(int32 Iteration);

    UFUNCTION(BlueprintCallable, Category = "Markers")
    void ClearSpawnedMarkers();

private:
    bool ApplySingleMarkerState(
        int32 Index,
        FName TargetBoneName,
        FVector Location,
        FRotator Rotation,
        UPoseableMeshComponent* Mesh
    );

    FString BuildConfigurationReportJson(const FRatMarkerConfigReport& Report) const;
};