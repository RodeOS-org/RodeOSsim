
#include "RatCalibrationCaptureComponent.h"

#include "ImageCore.h"
#include "ImageUtils.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/Scene.h"
#include "GameFramework/Actor.h"
#include "Math/RotationMatrix.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"


URatCalibrationCaptureComponent::URatCalibrationCaptureComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}


void URatCalibrationCaptureComponent::BeginPlay()
{
    Super::BeginPlay();

    InitializeCaptureResources();
}


void URatCalibrationCaptureComponent::EndPlay(
    const EEndPlayReason::Type EndPlayReason)
{
    if (CaptureCamera)
    {
        CaptureCamera->DestroyComponent();
        CaptureCamera = nullptr;
    }

    CaptureTarget = nullptr;

    Super::EndPlay(EndPlayReason);
}


void URatCalibrationCaptureComponent::SetCaptureResolution(
    int32 Width,
    int32 Height)
{
    CaptureWidth = FMath::Max(64, Width);
    CaptureHeight = FMath::Max(64, Height);

    if (CaptureCamera)
    {
        CaptureCamera->DestroyComponent();
        CaptureCamera = nullptr;
    }

    CaptureTarget = nullptr;

    InitializeCaptureResources();
}


// ------------------------------------------------------------
// Capture resource initialization
// ------------------------------------------------------------

bool URatCalibrationCaptureComponent::InitializeCaptureResources()
{
    AActor* Owner = GetOwner();

    if (!Owner || !Owner->GetRootComponent())
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Capture] Owner or root component missing."));
        return false;
    }

    if (CaptureCamera && CaptureTarget)
    {
        return true;
    }

    CaptureTarget = NewObject<UTextureRenderTarget2D>(
        this,
        TEXT("RodeOSCalibrationRenderTarget")
    );

    if (!CaptureTarget)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Capture] Could not create render target."));
        return false;
    }

    CaptureTarget->RenderTargetFormat = RTF_RGBA8;
    CaptureTarget->ClearColor = FLinearColor::Black;
    CaptureTarget->InitAutoFormat(CaptureWidth, CaptureHeight);
    CaptureTarget->UpdateResourceImmediate(true);

    CaptureCamera = NewObject<USceneCaptureComponent2D>(
        Owner,
        TEXT("RodeOSCalibrationCamera")
    );

    if (!CaptureCamera)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Capture] Could not create capture camera."));
        return false;
    }

    CaptureCamera->SetupAttachment(Owner->GetRootComponent());

    CaptureCamera->TextureTarget = CaptureTarget;
    CaptureCamera->ProjectionType = ECameraProjectionMode::Perspective;
    CaptureCamera->FOVAngle = 50.0f;
    CaptureCamera->bCaptureEveryFrame = false;
    CaptureCamera->bCaptureOnMovement = false;
    CaptureCamera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;

    // Exposure settings belong to this capture camera only.
    CaptureCamera->PostProcessBlendWeight = 1.0f;

    CaptureCamera->PostProcessSettings.bOverride_AutoExposureMethod = true;
    CaptureCamera->PostProcessSettings.AutoExposureMethod =
        EAutoExposureMethod::AEM_Manual;

    CaptureCamera->PostProcessSettings.bOverride_AutoExposureBias = true;
    CaptureCamera->PostProcessSettings.AutoExposureBias =
        ExposureCompensation;

    CaptureCamera->RegisterComponent();

    UE_LOG(LogTemp, Log,
        TEXT("[RodeOS Capture] Initialized: %dx%d, FOV %.1f, Exposure %.1f"),
        CaptureWidth,
        CaptureHeight,
        CaptureCamera->FOVAngle,
        ExposureCompensation
    );

    return true;
}


// ------------------------------------------------------------
// Capture sessions
// ------------------------------------------------------------

bool URatCalibrationCaptureComponent::StartCaptureSession()
{
    if (!InitializeCaptureResources())
    {
        return false;
    }

    const FString Timestamp = FString::Printf(
        TEXT("%s_%llu"),
        *FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S")),
        static_cast<uint64>(FDateTime::UtcNow().GetTicks())
    );

    LastCaptureDirectory = FPaths::Combine(
        FPaths::ProjectSavedDir(),
        TEXT("RodeOSCalibration"),
        Timestamp
    );

    const bool bDirectoryCreated =
        IFileManager::Get().MakeDirectory(
            *LastCaptureDirectory,
            true
        );

    if (!bDirectoryCreated &&
        !IFileManager::Get().DirectoryExists(*LastCaptureDirectory))
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Capture] Could not create directory: %s"),
            *LastCaptureDirectory
        );

        return false;
    }

    LastSuccessfulCaptureCount = 0;

    UE_LOG(LogTemp, Log,
        TEXT("[RodeOS Capture] Session started: %s"),
        *LastCaptureDirectory
    );

    return true;
}


// ------------------------------------------------------------
// Single image capture
// ------------------------------------------------------------

bool URatCalibrationCaptureComponent::CaptureImage(
    const FRatCaptureRequest& Request)
{
    if (!InitializeCaptureResources())
    {
        return false;
    }

    if (LastCaptureDirectory.IsEmpty())
    {
        if (!StartCaptureSession())
        {
            return false;
        }
    }

    FString CaptureName = FPaths::MakeValidFileName(
        Request.Name.ToString()
    );

    if (CaptureName.IsEmpty())
    {
        CaptureName = TEXT("capture");
    }

    return CaptureView(
        CaptureName,
        Request.CameraLocation,
        Request.CameraRotation
    );
}


// ------------------------------------------------------------
// Sequential capture
// ------------------------------------------------------------

bool URatCalibrationCaptureComponent::CaptureSequence(
    const TArray<FRatCaptureRequest>& Requests)
{
    if (Requests.IsEmpty())
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[RodeOS Capture] Capture sequence is empty."));
        return false;
    }

    if (!StartCaptureSession())
    {
        return false;
    }

    bool bAllSucceeded = true;

    for (const FRatCaptureRequest& Request : Requests)
    {
        if (!CaptureImage(Request))
        {
            bAllSucceeded = false;

            UE_LOG(LogTemp, Error,
                TEXT("[RodeOS Capture] Failed sequence item: %s"),
                *Request.Name.ToString()
            );
        }
    }

    UE_LOG(LogTemp, Log,
        TEXT("[RodeOS Capture] Finished: %d/%d images. Directory: %s"),
        LastSuccessfulCaptureCount,
        Requests.Num(),
        *LastCaptureDirectory
    );

    return bAllSucceeded;
}


// ------------------------------------------------------------
// Five fixed camera positions
// ------------------------------------------------------------

bool URatCalibrationCaptureComponent::CaptureFiveViews()
{
    AActor* Owner = GetOwner();

    if (!Owner)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Calibration] No owning actor."));
        return false;
    }

    if (!InitializeCaptureResources())
    {
        return false;
    }

    // Fixed camera distance in Unreal units (centimeters).
    // Change this value to adjust framing for the rat.
    constexpr float CameraDistance = 250.0f;

    FVector TargetLocation = FVector::ZeroVector;
    FVector BoundsExtent = FVector::ZeroVector;

    // Use the owning rat actor's bounds, excluding child actors.
    Owner->GetActorBounds(
        false,
        TargetLocation,
        BoundsExtent,
        false
    );

    if (BoundsExtent.IsNearlyZero())
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Calibration] Actor bounds are empty."));
        return false;
    }

    const FTransform ActorTransform = Owner->GetActorTransform();

    const FVector Forward = ActorTransform.GetUnitAxis(EAxis::X);
    const FVector Right = ActorTransform.GetUnitAxis(EAxis::Y);
    const FVector Up = ActorTransform.GetUnitAxis(EAxis::Z);

    TArray<FRatCaptureRequest> Requests;
    Requests.Reserve(5);

    auto AddView = [&Requests, &TargetLocation](
        const FName Name,
        const FVector& OutwardDirection,
        const FVector& CameraUp)
    {
        constexpr float FixedDistance = CameraDistance;

        const FVector Outward = OutwardDirection.GetSafeNormal();
        const FVector ViewDirection = -Outward;

        FRatCaptureRequest Request;

        Request.Name = Name;

        Request.CameraLocation =
            TargetLocation + Outward * FixedDistance;

        Request.CameraRotation =
            FRotationMatrix::MakeFromXZ(
                ViewDirection,
                CameraUp
            ).Rotator();

        Requests.Add(Request);

        UE_LOG(LogTemp, Warning,
            TEXT("[RodeOS Calibration] %s | Location: %s | Target: %s"),
            *Name.ToString(),
            *Request.CameraLocation.ToString(),
            *TargetLocation.ToString()
        );
    };

    // Five positions around the rat.
    AddView(TEXT("front"), Forward, Up);
    AddView(TEXT("left"), -Right, Up);
    AddView(TEXT("right"), Right, Up);
    AddView(TEXT("back"), -Forward, Up);
    AddView(TEXT("top"), Up, Forward);

    UE_LOG(LogTemp, Warning,
        TEXT("[RodeOS Calibration] Actor: %s"),
        *Owner->GetName()
    );

    UE_LOG(LogTemp, Warning,
        TEXT("[RodeOS Calibration] Target center: %s"),
        *TargetLocation.ToString()
    );

    UE_LOG(LogTemp, Warning,
        TEXT("[RodeOS Calibration] Bounds extent: %s"),
        *BoundsExtent.ToString()
    );

    UE_LOG(LogTemp, Warning,
        TEXT("[RodeOS Calibration] Fixed camera distance: %.1f"),
        CameraDistance
    );

    return CaptureSequence(Requests);
}


// ------------------------------------------------------------
// Camera capture
// ------------------------------------------------------------

bool URatCalibrationCaptureComponent::CaptureView(
    const FString& ViewName,
    const FVector& CameraLocation,
    const FRotator& CameraRotation)
{
    if (!CaptureCamera || !CaptureTarget)
    {
        return false;
    }

    CaptureCamera->SetWorldLocationAndRotation(
        CameraLocation,
        CameraRotation
    );

    UE_LOG(LogTemp, Warning,
        TEXT("[RodeOS Capture] %s | Location: %s | Rotation: %s"),
        *ViewName,
        *CaptureCamera->GetComponentLocation().ToString(),
        *CaptureCamera->GetComponentRotation().ToString()
    );

    CaptureCamera->CaptureScene();

    const FString FilePath = FPaths::Combine(
        LastCaptureDirectory,
        ViewName + TEXT(".png")
    );

    const bool bSaved = SaveCurrentRenderTarget(FilePath);

    if (bSaved)
    {
        ++LastSuccessfulCaptureCount;

        UE_LOG(LogTemp, Log,
            TEXT("[RodeOS Capture] Saved: %s"),
            *FilePath
        );
    }
    else
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Capture] Failed to save: %s"),
            *ViewName
        );
    }

    return bSaved;
}


// ------------------------------------------------------------
// PNG encoding and file output
// ------------------------------------------------------------

bool URatCalibrationCaptureComponent::SaveCurrentRenderTarget(
    const FString& FilePath)
{
    if (!CaptureTarget)
    {
        return false;
    }

    FTextureRenderTargetResource* Resource =
        CaptureTarget->GameThread_GetRenderTargetResource();

    if (!Resource)
    {
        return false;
    }

    TArray<FColor> Pixels;

    FReadSurfaceDataFlags ReadFlags(
        RCM_UNorm,
        CubeFace_MAX
    );

    ReadFlags.SetLinearToGamma(true);

    if (!Resource->ReadPixels(Pixels, ReadFlags))
    {
        return false;
    }

    if (Pixels.Num() != CaptureWidth * CaptureHeight)
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Capture] Unexpected pixel count: %d"),
            Pixels.Num()
        );

        return false;
    }

    const FImageView ImageView(
        Pixels.GetData(),
        CaptureWidth,
        CaptureHeight,
        EGammaSpace::sRGB
    );

    TArray64<uint8> CompressedPNG;

    const bool bCompressed = FImageUtils::CompressImage(
        CompressedPNG,
        TEXT("png"),
        ImageView,
        100
    );

    if (!bCompressed || CompressedPNG.IsEmpty())
    {
        UE_LOG(LogTemp, Error,
            TEXT("[RodeOS Capture] PNG compression failed."));
        return false;
    }

    return FFileHelper::SaveArrayToFile(
        CompressedPNG,
        *FilePath
    );
}
