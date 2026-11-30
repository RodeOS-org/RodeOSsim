
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "RatRigActor.generated.h"

// Publishes a complete component-space pose in one batch.
UCLASS()
class URatPoseableMeshComponent : public UPoseableMeshComponent
{
    GENERATED_BODY()

public:
    bool PublishComponentPose(const TArray<FTransform>& Pose);
};

UENUM(BlueprintType)
enum class ERatChain : uint8
{
    Spine UMETA(DisplayName = "Spine"),
    Tail UMETA(DisplayName = "Tail"),
    LegL UMETA(DisplayName = "Left Rear Leg"),
    LegR UMETA(DisplayName = "Right Rear Leg"),
    ArmL UMETA(DisplayName = "Left Front Leg"),
    ArmR UMETA(DisplayName = "Right Front Leg")
};

UENUM(BlueprintType)
enum class ERatLegJoint : uint8
{
    Hip,
    Thigh,
    Shin,
    Foot
};

UENUM(BlueprintType)
enum class ERatArmJoint : uint8
{
    Clavicle,
    Shoulder,
    Forearm,
    Hand
};

// Virtual re-parenting.
USTRUCT(BlueprintType)
struct FRatAttachment
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attachment")
    FName Bone = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attachment")
    FName NewParent = NAME_None;
};

// Target rotation for a streamed pose frame.
USTRUCT(BlueprintType)
struct FRatBoneTarget
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rat Pose")
    FName BoneName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rat Pose")
    float Horizontal = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rat Pose")
    float Vertical = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rat Pose")
    float Roll = 0.f;
};

// ------------------------------------------------------------
// AMBER LANDMARK DATA
// ------------------------------------------------------------

// One anatomical marker attached to one skeletal bone.
USTRUCT(BlueprintType)
struct FRatMarkerDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AMBER")
    FName MarkerId = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AMBER")
    FName BoneName = NAME_None;

    // Position and rotation relative to the attached bone.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AMBER")
    FTransform LocalTransform = FTransform::Identity;

    // Sphere radius in Unreal units (normally centimeters).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AMBER",
        meta = (ClampMin = "0.1"))
    float Radius = 1.5f;
};

// One exported marker sample.
USTRUCT(BlueprintType)
struct FRatMarkerSample
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "AMBER")
    FName MarkerId = NAME_None;

    UPROPERTY(BlueprintReadOnly, Category = "AMBER")
    FName BoneName = NAME_None;

    // Transform in Unreal world coordinates.
    UPROPERTY(BlueprintReadOnly, Category = "AMBER")
    FTransform WorldTransform = FTransform::Identity;

    // Transform relative to the rat actor.
    UPROPERTY(BlueprintReadOnly, Category = "AMBER")
    FTransform ActorRelativeTransform = FTransform::Identity;
};

// Runtime bone animation state.
struct FRatBoneMotion
{
    FQuat Start = FQuat::Identity;
    FQuat Target = FQuat::Identity;
    FQuat Current = FQuat::Identity;

    float Elapsed = 0.f;
    float Duration = 0.f;

    bool bIndependent = false;
};

UCLASS(Blueprintable)
class ARatRigActor : public AActor
{
    GENERATED_BODY()

public:

    ARatRigActor();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    // --------------------------------------------------------
    // RAT MESH
    // --------------------------------------------------------

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rat")
    UPoseableMeshComponent* RatMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rat")
    USkeletalMesh* RatAsset = nullptr;

    // --------------------------------------------------------
    // ROTATION AXES
    // --------------------------------------------------------

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axes")
    FVector HorizontalAxis = FVector::UpVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axes")
    FVector VerticalAxis = FVector::RightVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Axes")
    FVector RollAxis = FVector::ForwardVector;

    // --------------------------------------------------------
    // VIRTUAL ATTACHMENTS
    // --------------------------------------------------------

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rig")
    TArray<FRatAttachment> Attachments;

    UFUNCTION(BlueprintCallable, Category = "Rat|Setup")
    bool RebuildRig();

    // --------------------------------------------------------
    // AMBER MARKERS
    // --------------------------------------------------------

    // Must contain exactly 33 marker definitions.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AMBER|Markers")
    TArray<FRatMarkerDefinition> MarkerDefinitions;

    // Assign Engine/BasicShapes/Sphere or another sphere mesh.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AMBER|Markers")
    UStaticMesh* MarkerSphereMesh = nullptr;

    // Assign a green emissive material in the editor.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AMBER|Markers")
    UMaterialInterface* MarkerMaterial = nullptr;

    // Generated marker components.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AMBER|Markers")
    TArray<TObjectPtr<UStaticMeshComponent>> MarkerComponents;

    UFUNCTION(BlueprintCallable, Category = "AMBER|Markers")
    bool BuildMarkers();

    UFUNCTION(BlueprintCallable, Category = "AMBER|Markers")
    void GetMarkerSamples(TArray<FRatMarkerSample>& OutMarkers) const;

    UFUNCTION(BlueprintCallable, Category = "AMBER|Markers")
    int32 GetMarkerCount() const;

    // --------------------------------------------------------
    // BATCH POSE
    // --------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool ApplyBoneTargets(const TArray<FRatBoneTarget>& Targets);

    // --------------------------------------------------------
    // INDIVIDUAL BONE ANIMATION
    // --------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateBone(
        FName BoneName,
        float HorizontalDegrees,
        float VerticalDegrees,
        float RollDegrees = 0.f,
        float Duration = 0.5f,
        bool Independent = false
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateBoneRotator(
        FName BoneName,
        FRotator RotationDegrees,
        float Duration = 0.5f,
        bool Independent = false
    );

    // --------------------------------------------------------
    // CHAIN ANIMATION
    // --------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateChain(
        ERatChain Chain,
        FName StartBone,
        float HorizontalDegrees,
        float VerticalDegrees,
        float HorizontalStepDegrees = 0.f,
        float VerticalStepDegrees = 0.f,
        float Duration = 0.5f,
        float RollDegrees = 0.f,
        float RollStepDegrees = 0.f
    );

    // --------------------------------------------------------
    // CONVENIENCE ANIMATION
    // --------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateHead(
        float HorizontalDegrees,
        float VerticalDegrees,
        float RollDegrees = 0.f,
        float Duration = 0.5f
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateNeck(
        float HorizontalDegrees,
        float VerticalDegrees,
        float RollDegrees = 0.f,
        float Duration = 0.5f
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateHips(
        float HorizontalDegrees,
        float VerticalDegrees,
        float RollDegrees = 0.f,
        float Duration = 0.5f
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateLegJoint(
        bool bLeft,
        ERatLegJoint Joint,
        float HorizontalDegrees,
        float VerticalDegrees,
        float RollDegrees = 0.f,
        float Duration = 0.5f
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateArmJoint(
        bool bLeft,
        ERatArmJoint Joint,
        float HorizontalDegrees,
        float VerticalDegrees,
        float RollDegrees = 0.f,
        float Duration = 0.5f
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateLeg(
        bool bLeft,
        float HorizontalDegrees,
        float VerticalDegrees,
        float HorizontalStepDegrees = 0.f,
        float VerticalStepDegrees = 0.f,
        float Duration = 0.5f,
        float RollDegrees = 0.f,
        float RollStepDegrees = 0.f,
        bool bFront = false
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateArm(
        bool bLeft,
        float HorizontalDegrees,
        float VerticalDegrees,
        float HorizontalStepDegrees = 0.f,
        float VerticalStepDegrees = 0.f,
        float Duration = 0.5f,
        float RollDegrees = 0.f,
        float RollStepDegrees = 0.f
    );

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool AnimateTail(
        float HorizontalDegrees,
        float VerticalDegrees,
        float HorizontalStepDegrees = 0.f,
        float VerticalStepDegrees = 0.f,
        float Duration = 0.5f,
        FName StartBone = NAME_None,
        float RollDegrees = 0.f,
        float RollStepDegrees = 0.f
    );

    // --------------------------------------------------------
    // RESET
    // --------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool ResetBone(FName BoneName, float Duration = 0.5f);

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    bool ResetChain(ERatChain Chain, float Duration = 0.5f);

    UFUNCTION(BlueprintCallable, Category = "Rat|Animation")
    void ResetAll(float Duration = 0.5f);

private:

    TArray<FName> Names;
    TArray<int32> Parents;

    TArray<FTransform> RestLocal;
    TArray<FTransform> RestComponent;
    TArray<FTransform> WorkingComponent;

    TArray<uint8> VisitState;

    TMap<int32, FRatBoneMotion> Motions;
    TSet<int32> ReleaseAfterReset;
    TSet<int32> DirectBoneEvents;

    // These arrays stay aligned with MarkerComponents.
    TArray<FName> BuiltMarkerIds;
    TArray<FName> BuiltMarkerBones;

    bool bRigReady = false;

    static TArray<FName> GetChainBones(ERatChain Chain);

    FQuat MakeOffset(
        float Horizontal,
        float Vertical,
        float Roll
    ) const;

    FQuat ToJointLocal(
        int32 Index,
        const FQuat& ComponentOffset
    ) const;

    void SetMotion(
        int32 Index,
        FQuat Target,
        float Duration,
        bool Independent
    );

    void EvaluatePose(float DeltaSeconds);

    void SolveBone(int32 Index);
};
