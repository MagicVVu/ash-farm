#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GreylineRover.generated.h"

class ACharacter;
class UBoxComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UInstancedStaticMeshComponent;
class UAudioComponent;
class AHUD;
struct FStreetVehicleSpec;

enum class EGreylineDrive : uint8 { Truck, Bike, Tank, VTOL, Taxi, Police, Sedan, Bus, Van };

/** Kinematic electric utility vehicle. The origin is the centre of the four tyre contact patches. */
UCLASS(Transient, NotBlueprintable)
class ASHFARM_API AGreylineRover : public AActor
{
    GENERATED_BODY()

public:
    AGreylineRover();
    static AGreylineRover* Install(UWorld* World, bool bEstate = false);
    static AGreylineRover* SpawnAt(UWorld* World, EGreylineDrive Kind, FVector Point, float Heading);
    static AGreylineRover* Nearby(const ACharacter* Visitor);
    UFUNCTION(BlueprintPure, Category="Farm|Rover")
    FName GetVehicleType() const;
    UFUNCTION(BlueprintPure, Category="Farm|Rover")
    float GetHeightMeters() const { return Clearance * .01f; }
    UFUNCTION(BlueprintPure, Category="Farm|Rover")
    int32 GetShotsFired() const { return Shots; }
    UFUNCTION(BlueprintPure, Category="Farm|Rover")
    float GetHullPercent() const;
    FVector ClosestHullPoint(const FVector& From) const;
    bool TakeInfectedHit(float Damage);
    const TCHAR* Callsign() const;
    bool Armed() const { return Kind==EGreylineDrive::Tank || Aircraft(); }
    bool Aircraft() const { return Kind==EGreylineDrive::VTOL; }
    void DrawGuns(AHUD* HUD, float X, float Y) const;
    UFUNCTION(BlueprintCallable, Category="Farm|Rover", meta=(DevelopmentOnly))
    void SetFlightAndFire(float Vertical, bool bShoot);
    /** Supply the left Touch controls before Drive. The stick still owns braking and reverse. */
    void SetTouchDrive(bool bAccelerate, int32 FlightGear);
    bool IsNitroActive() const { return bBoosting && !Aircraft() && Speed>30.f; }

    bool CanBoard(const ACharacter* Visitor) const;
    bool Board(ACharacter* Visitor, bool bFirstPerson);
    bool Dismount(bool bForce = false);
    bool Occupied() const { return Driver.IsValid(); }
    bool InCabin() const { return bCabin; }
    const FTransform& CabinFrame() const;
    float SpeedKmh() const { return Speed * .036f; }
    void SetCabin(bool bEnable);
    void PoseCabinHands(const struct FFarmHandGesture& Gesture);
    void ChangeDistance(float Delta);
    UFUNCTION(BlueprintCallable, Category="Farm|Rover", meta=(DevelopmentOnly))
    void LookAround(float Yaw, float Pitch);
    /** Also used by the Main route regression to supply fixed-duration driving inputs. */
    UFUNCTION(BlueprintCallable, Category="Farm|Rover", meta=(DevelopmentOnly))
    void Drive(float Dt, float Throttle, float Turn, bool bBrake);

    virtual void CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult) override;

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    EGreylineDrive Kind=EGreylineDrive::Truck;
    const FStreetVehicleSpec* Street=nullptr;
    float HullDamageAtHit = 0.f;
    double RepairAfter = 0.;
    float UnrepairedDamage() const;
    void InstallStreetFleet();
    bool MakeStreetShell();
    FVector SeatPosition() const;
    bool MakeShell();
    void PoseTreads();
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> RunningGear;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Tracks;
    double BeltTravel[2]{};
    void InstallMotorPool();
    void RefreshBikes();
    void AirStep(float Dt, float Throttle, float Turn, bool bBrake);
    void UpdateTurret(float Dt);
    void WeaponFX(float Dt);
    bool bUsed=false;
    float Climb=0, Clearance=0, LiftSpeed=0;
    bool bLanded=true, bTrigger=false;
    float Cooldown=0, Flash=0, Confirmation=0;
    TWeakObjectPtr<AActor> Sighted;
    int32 Shots=0;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Turret;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Barrel;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Trail;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Blast;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Rider;
    UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> SeatedDriver;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> CabinHands;
    void MountDriver(ACharacter* Visitor);
    TWeakObjectPtr<UAudioComponent> Ignition;
    TWeakObjectPtr<UAudioComponent> Surge;
    float EngineRevs = 0.f;
    uint8 EngineDemand = 0;
    double NextSurge = 0., NextImpact = 0.;
    void UpdateEngine(float Dt, float PreviousSpeed, float PreviousLift, float Throttle, float Turn, bool bDisabled);
    void MetalImpact(float Intensity);
    FTimerHandle BikeClock;
    FRandomStream BikeDraw;
    bool BindMeshes();
    bool FitTerrain(FVector& Origin, FRotator& Pose, bool bInitial);
    bool FindExit(FVector& Exit) const;
    void Park();
    void PoseWheels();
    void SettleRide(float Dt);
    float CruiseSpeed() const;
    float MaxForwardSpeed() const;
    void Step(float Dt, float Throttle, float Turn, bool bBrake);

    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> Hull;
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Sprung;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USpotLightComponent>> Lamps;

    TWeakObjectPtr<ACharacter> Driver;
    FVector BoardingPoint = FVector::ZeroVector;
    FTransform LaunchPad;
    bool bWasHidden = false;
    bool bHadCollision = true;
    bool bCabin = false;
    bool bTouchAccelerate = false;
    bool bBoosting = false;
    int32 TouchFlightGear = 2;
    float Speed = 0.f;
    float Steer = 0.f;
    float ChaseDistance = 635.f;
    float LookYaw = 0.f;
    float LookPitch = 0.f;
    float PanHold = 0.f;
    float Spin[4]{};
    float Suspension[4]{};
    float Heave=0.f, HeaveSpeed=0.f;
    FRotator GradeLag=FRotator::ZeroRotator;
};
