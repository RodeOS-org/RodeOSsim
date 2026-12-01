
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RatCalibrationCaptureComponent.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;


// A single camera capture request.
// CameraLocation and CameraRotation are WORLD-SPACE values.
USTRUCT(BlueprintType)
struct RODEOS_API FRatCaptureRequest
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RodeOS|Capture")
    FName Name = TEXT("capture");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RodeOS|Capture")
    FVector CameraLocation = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RodeOS|Capture")
    FRotator CameraRotation = FRotator::ZeroRotator;
};


UCLASS(ClassGroup = (RodeOS), meta = (BlueprintSpawnableComponent))
class RODEOS_API URatCalibrationCaptureComponent : public UActorComponent
{
    GENERATED_BODY()

public:

    URatCalibrationCaptureComponent();

    UFUNCTION(BlueprintCallable, Category = "RodeOS|Capture")
    bool StartCaptureSession();

    UFUNCTION(BlueprintCallable, Category = "RodeOS|Capture")
    bool CaptureImage(const FRatCaptureRequest& Request);

    UFUNCTION(BlueprintCallable, Category = "RodeOS|Capture")
    bool CaptureSequence(const TArray<FRatCaptureRequest>& Requests);

    UFUNCTION(BlueprintCallable, Category = "RodeOS|Calibration")
    bool CaptureFiveViews();

    UFUNCTION(BlueprintCallable, Category = "RodeOS|Capture")
    void SetCaptureResolution(int32 Width, int32 Height);

    UFUNCTION(BlueprintPure, Category = "RodeOS|Capture")
    FString GetLastCaptureDirectory() const
    {
        return LastCaptureDirectory;
    }

    UFUNCTION(BlueprintPure, Category = "RodeOS|Capture")
    int32 GetLastSuccessfulCaptureCount() const
    {
        return LastSuccessfulCaptureCount;
    }

protected:

    virtual void BeginPlay() override;

    virtual void EndPlay(
        const EEndPlayReason::Type EndPlayReason
    ) override;

private:

    UPROPERTY(EditAnywhere, Category = "RodeOS|Capture", meta = (ClampMin = "64"))
    int32 CaptureWidth = 1280;

    UPROPERTY(EditAnywhere, Category = "RodeOS|Capture", meta = (ClampMin = "64"))
    int32 CaptureHeight = 960;

    // Framing margin: 1.05 means 5% additional distance.
    UPROPERTY(EditAnywhere, Category = "RodeOS|Capture", meta = (ClampMin = "1.0"))
    float DistanceMultiplier = 1.05f;

    // Minimum distance in Unreal units (centimeters).
    UPROPERTY(EditAnywhere, Category = "RodeOS|Capture", meta = (ClampMin = "1.0"))
    float MinimumCameraDistance = 10.0f;

    // Exposure compensation in stops.
    UPROPERTY(EditAnywhere, Category = "RodeOS|Capture", meta = (ClampMin = "-10.0", ClampMax = "10.0"))
    float ExposureCompensation = 2.0f;

    UPROPERTY(Transient)
    TObjectPtr<USceneCaptureComponent2D> CaptureCamera;

    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> CaptureTarget;

    FString LastCaptureDirectory;

    int32 LastSuccessfulCaptureCount = 0;

    bool InitializeCaptureResources();

    float CalculateCameraDistance(
        const FVector& BoundsExtent,
        const FVector& CameraForward,
        const FVector& CameraUp
    ) const;

    bool CaptureView(
        const FString& ViewName,
        const FVector& CameraLocation,
        const FRotator& CameraRotation
    );

    bool SaveCurrentRenderTarget(const FString& FilePath);
};
