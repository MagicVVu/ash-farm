#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CharacterAppearanceComponent.generated.h"

class USkeletalMeshComponent;
class UAnimMontage;
class UAnimSequence;
class UAudioComponent;
class USoundWave;

UENUM(BlueprintType)
enum class EGreylineCharacterLook : uint8
{
    Astronaut,
    SWAT
};

UCLASS(ClassGroup=(Greyline), meta=(BlueprintSpawnableComponent))
class ASHFARM_API UCharacterAppearanceComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UCharacterAppearanceComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

    UFUNCTION(BlueprintCallable,Category="Greyline|Character")
    bool SetLook(EGreylineCharacterLook NewLook);
    UFUNCTION(BlueprintPure,Category="Greyline|Character")
    EGreylineCharacterLook GetLook() const { return Look; }
    UFUNCTION(BlueprintPure,Category="Greyline|Character")
    USkeletalMeshComponent* GetAppearanceMesh() const { return AppearanceMesh; }
    // The occupied motorcycle has its own sitting pose, but shares the field outfit.
    void BindRider(USkeletalMeshComponent* Rider);
    void ToggleMask();
    void SetDownedPose(bool bDowned);
    void SetCrouchPose(bool bCrouched, float GroundSpeed);
    void SetFlight(bool bEnabled, bool bLanded);
    UFUNCTION(BlueprintPure,Category="Greyline|Flight")
    float FlightBank() const { return Bank; }
    UFUNCTION(BlueprintPure,Category="Greyline|Flight")
    FName GetFlightPose() const;

private:
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> DownedClip;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> DownedMontage;
    void FallToGround();
    FTimerHandle FallTimer;
    FTransform StandingTransform;
    FCollisionResponseContainer SavedBodyResponses;
    ECollisionEnabled::Type SavedBodyCollision = ECollisionEnabled::NoCollision;
    bool bFallingBody = false;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchIdle;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> CrouchWalk;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> CrouchMontage;
    bool bCrouchMoving = false;
    void LoadFlightLibrary();
    void PlayPose(FName Clip, bool bLoop, float BlendIn);
    void PlayLanding(float ImpactSpeed, bool bControlled);
    UFUNCTION()
    void OnFootContact(const FHitResult& Hit);
    UPROPERTY(Transient) TMap<FName,TObjectPtr<UAnimSequence>> FlightClips;
    UPROPERTY(Transient) TObjectPtr<UAnimMontage> FlightMontage;
    UPROPERTY(Transient) TObjectPtr<UAudioComponent> Wind;
    UPROPERTY(Transient) TObjectPtr<USoundWave> WindSound;
    FName PlayingPose;
    float Bank = 0.f;
    float LastYaw = 0.f;
    float LastSpeed = 0.f;
    float HoldTime = 0.f;
    bool bFlightActive = false;

    void ApplyFinishes();
    TWeakObjectPtr<USkeletalMeshComponent> SeatedMesh;
    bool bMaskVisible=false;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> AppearanceMesh;
    UPROPERTY(EditAnywhere,Category="Greyline|Character") EGreylineCharacterLook Look=EGreylineCharacterLook::Astronaut;
};
