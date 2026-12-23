#include "GreylineRover.h"
#include "FarmHandGestures.h"
#include "AshFarmFoley.h"
#include "RoverSound.h"
#include "StreetFleet.h"

#include "Camera/CameraTypes.h"
#include "Animation/AnimSequence.h"
#include "CharacterAppearanceComponent.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace GreylineDrive
{
    constexpr float Wheelbase = 232.f;
    constexpr float Radius = 41.f;
    constexpr float HullHeight = 119.f;
    // Both axes of the old basin height field can grade at 49% (34.7°
    // along the diagonal). Leave a little room for the tarmac over the soil.
    constexpr double MinUp = .79863551; // cos(37°)
    const FVector Patches[] = {{116,-85,0}, {116,85,0}, {-116,-85,0}, {-116,85,0}};
    const FVector Seat(0,-36,96);

    constexpr double RepairDelay = 15.;
    constexpr double FullRepairTime = 40.;

    static float HullCapacity(EGreylineDrive Model)
    {
        switch (Model)
        {
        case EGreylineDrive::Bike:   return 90.f;
        case EGreylineDrive::Sedan:  return 180.f;
        case EGreylineDrive::Taxi:   return 200.f;
        case EGreylineDrive::Police: return 240.f;
        case EGreylineDrive::Van:    return 280.f;
        case EGreylineDrive::Truck:  return 360.f;
        case EGreylineDrive::Bus:    return 420.f;
        case EGreylineDrive::VTOL:   return 480.f;
        case EGreylineDrive::Tank:   return 900.f;
        }
        return 180.f;
    }
}

AGreylineRover::AGreylineRover()
{
    // Put the root on the road. The query hull clears kerbs, and the tyres
    // sample the actual road separately, including decks above other roads.
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Chassis")));
    Hull = CreateDefaultSubobject<UBoxComponent>(TEXT("Hull"));
    Hull->SetupAttachment(RootComponent);
    Hull->InitBoxExtent(FVector(182,104,83));
    Hull->SetRelativeLocation(FVector(0,0,GreylineDrive::HullHeight));
    Hull->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Hull->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hull->SetGenerateOverlapEvents(false);
    Hull->SetCanEverAffectNavigation(false);

    auto AddPart = [this](FName Name,USceneComponent* Parent)
    {
        auto* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Part->SetupAttachment(Parent);
        Part->SetCollisionProfileName(TEXT("NoCollision"));
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        return Part;
    };
    Sprung = CreateDefaultSubobject<USceneComponent>(TEXT("SprungFrame"));
    Sprung->SetupAttachment(RootComponent);
    Body = AddPart(TEXT("Body"),Sprung);
    for (const TCHAR* Name : {TEXT("WheelFL"), TEXT("WheelFR"), TEXT("WheelRL"), TEXT("WheelRR")})
        Wheels.Add(AddPart(Name,RootComponent));
    for (int Side : {-1,1})
    {
        auto* Lamp = CreateDefaultSubobject<USpotLightComponent>(Side < 0 ? TEXT("LampL") : TEXT("LampR"));
        Lamp->SetupAttachment(Sprung);
        Lamp->SetRelativeLocationAndRotation(FVector(177,Side*49,96), FRotator(-8,Side*4,0));
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetIntensity(520.f);
        Lamp->SetAttenuationRadius(3100.f);
        Lamp->SetInnerConeAngle(8.f);
        Lamp->SetOuterConeAngle(31.f);
        Lamp->SetLightColor(FLinearColor(1.f,.89f,.73f));
        Lamp->SetCastShadows(false);
        Lamp->SetVisibility(false);
        Lamps.Add(Lamp);
    }
}

bool AGreylineRover::BindMeshes()
{
    auto* Shell = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/Rover/SM_Rover_Body.SM_Rover_Body"));
    auto* Left = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/Rover/SM_Rover_WheelL.SM_Rover_WheelL"));
    auto* Right = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/0_/Warehouse/Greyline/Rover/SM_Rover_WheelR.SM_Rover_WheelR"));
    if (!Shell || !Left || !Right) return false;
    Body->SetStaticMesh(Shell);
    for (int i=0; i<4; ++i) Wheels[i]->SetStaticMesh(i%2 ? Right : Left);
    return true;
}

AGreylineRover* AGreylineRover::Install(UWorld* World, bool bEstate)
{
    if (!World) return nullptr;
    for (TActorIterator<AGreylineRover> It(World); It; ++It)
        if (It->Kind==EGreylineDrive::Truck) return *It;
    // The farmstead mill occupies the old north bay. Leave the centre path open
    // and face out through the south gate, retaining the original bay in ClassicFarm.
    FVector Point = bEstate ? FVector(-8180,135,0) : FVector(4200,450,0);
    auto* Vehicle=SpawnAt(World,EGreylineDrive::Truck,Point,bEstate ? 180.f : 0.f);
    if (Vehicle && UGameplayStatics::GetCurrentLevelName(World,true)==TEXT("Main")) Vehicle->InstallMotorPool();
    return Vehicle;
}

AGreylineRover* AGreylineRover::SpawnAt(UWorld* World, EGreylineDrive Model, FVector Point, float Heading)
{
    FRotator Pose(0,Heading,0);
    auto* Vehicle = World->SpawnActor<AGreylineRover>(Point, Pose);
    if (!Vehicle) return nullptr;
    Vehicle->Kind=Model;
    Vehicle->Street=StreetCars::Find(Model);
    if (const auto* Spec=Vehicle->Street)
    {
        FVector Half=Spec->Size*.5;
        if (Model==EGreylineDrive::Van && Spec->PaintAt(Point)==0) Half.Z=108.; // Empty roof rack
        // Allow shallow kerbs under the rocker panel without letting the
        // bonnet, mirrors or roof pass through other cars and low ceilings.
        Vehicle->Hull->SetBoxExtent(Half-FVector(0,0,14));
        Vehicle->Hull->SetRelativeLocation(FVector(0,0,Half.Z+14));
        Vehicle->ChaseDistance=Spec->Chase;
    }
    else if (Model!=EGreylineDrive::Truck)
    {
        Vehicle->Hull->SetBoxExtent(Model==EGreylineDrive::Bike ? FVector(114,38,52)
            : Vehicle->Aircraft() ? FVector(278,260,86) : FVector(232,141,85));
        if (Model==EGreylineDrive::Bike)
            Vehicle->Hull->SetRelativeLocation(FVector(0,0,73));
        Vehicle->ChaseDistance=Model==EGreylineDrive::Bike ? 515.f : Vehicle->Aircraft() ? 1030.f : 825.f;
    }
    if (!Vehicle->FitTerrain(Point, Pose, true) ||
        !Vehicle->MakeShell())
    {
        if (Model==EGreylineDrive::Truck) UE_LOG(LogTemp, Warning, TEXT("Greyline 06: missing rover mesh or obstructed parking bay."));
        Vehicle->Destroy();
        return nullptr;
    }
    Vehicle->SetActorLocationAndRotation(Point, Pose);
    Vehicle->PoseWheels();
    return Vehicle;
}

FVector AGreylineRover::ClosestHullPoint(const FVector& From) const
{
    const FTransform& Pose = Hull->GetComponentTransform();
    const FVector Extent = Hull->GetUnscaledBoxExtent();
    const FVector Local = Pose.InverseTransformPosition(From);
    return Pose.TransformPosition(FBox(-Extent, Extent).GetClosestPointTo(Local));
}

float AGreylineRover::UnrepairedDamage() const
{
    // No fleet-wide tick or timer. Parked vehicles recover on the same game
    // clock as occupied ones, and a new hit only carries forward unrepaired HP.
    if (HullDamageAtHit <= 0.f) return 0.f;
    const double Elapsed = FMath::Max(0., GetWorld()->GetTimeSeconds() - RepairAfter);
    const float Repaired = float(Elapsed / GreylineDrive::FullRepairTime * GreylineDrive::HullCapacity(Kind));
    return FMath::Max(0.f, HullDamageAtHit - Repaired);
}

float AGreylineRover::GetHullPercent() const
{
    return 100.f * (1.f - UnrepairedDamage() / GreylineDrive::HullCapacity(Kind));
}

bool AGreylineRover::TakeInfectedHit(float Damage)
{
    if (!Occupied() || !FMath::IsFinite(Damage) || Damage <= 0.f) return false;
    HullDamageAtHit = FMath::Min(GreylineDrive::HullCapacity(Kind), UnrepairedDamage() + Damage);
    RepairAfter = GetWorld()->GetTimeSeconds() + GreylineDrive::RepairDelay;
    MetalImpact(140.f+FMath::Min(Damage,40.f)*12.f);
    return true;
}

bool AGreylineRover::CanBoard(const ACharacter* Visitor) const
{
    if (!IsValid(Visitor) || Occupied() || !Visitor->GetCharacterMovement()->IsMovingOnGround()) return false;
    const FVector From = Visitor->GetActorLocation();
    FVector To = Hull->GetComponentLocation();
    if (Street)
    {
        const FVector Local=GetActorTransform().InverseTransformPosition(From);
        // Approach either the front door or the rear entrance of a bus.
        const double DoorX=Street->DoorX(Local.X);
        To=GetActorTransform().TransformPosition(FVector(DoorX,0,100));
    }
    const double Range=Aircraft()?430.:Kind==EGreylineDrive::Bike?195.:Armed()?355.:300.;
    if (FVector::DistSquared2D(From, Street ? To : GetActorLocation()) > FMath::Square(Range) ||
        FMath::Abs(FVector::DotProduct(From-To,GetActorUpVector()))>130.) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RoverDoor), false, this);
    Query.AddIgnoredActor(Visitor);
    return !GetWorld()->SweepTestByChannel(From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.f), Query);
}

FVector AGreylineRover::SeatPosition() const
{
    return Street ? Street->Eye-FVector(0,0,48) : GreylineDrive::Seat;
}

void AGreylineRover::MountDriver(ACharacter* Visitor)
{
    auto* Gear=Visitor->FindComponentByClass<UCharacterAppearanceComponent>();
    auto* BodyMesh=Gear ? Gear->GetAppearanceMesh() : nullptr;
    auto* Outfit=BodyMesh ? BodyMesh->GetSkeletalMeshAsset() : nullptr;
    if (!Outfit) return;
    auto* Ride=LoadObject<UAnimSequence>(nullptr,TEXT("/Game/0_/Survivor/Ride/A_Ride.A_Ride"));
    if (!Ride || Ride->GetSkeleton()!=Outfit->GetSkeleton()) return;

    // Only the occupied bike needs a skeleton. Keep the pawn hidden and its
    // locomotion blueprint untouched, including when switching to the cab.
    SeatedDriver=NewObject<USkeletalMeshComponent>(this,NAME_None,RF_Transient);
    SeatedDriver->SetupAttachment(Body);
    SeatedDriver->SetRelativeLocationAndRotation(FVector(-30.,0.,0.),FRotator(0.,-90.,0.));
    SeatedDriver->SetSkeletalMesh(Outfit);
    SeatedDriver->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SeatedDriver->SetGenerateOverlapEvents(false);
    SeatedDriver->SetCanEverAffectNavigation(false);
    SeatedDriver->RegisterComponent();
    SeatedDriver->PlayAnimation(Ride,true);
    Gear->BindRider(SeatedDriver);
}

bool AGreylineRover::Board(ACharacter* Visitor, bool bFirstPerson)
{
    if (!CanBoard(Visitor)) return false;
    BoardingPoint = Visitor->GetActorLocation();
    if (Aircraft()) LaunchPad = GetActorTransform();
    bWasHidden = Visitor->IsHidden();
    bHadCollision = Visitor->GetActorEnableCollision();
    SetTouchDrive(false,2);
    Driver = Visitor;
    bUsed=true;
    Visitor->GetCharacterMovement()->StopMovementImmediately();
    Visitor->GetCharacterMovement()->DisableMovement();
    Visitor->SetActorEnableCollision(false);
    Visitor->SetActorHiddenInGame(true);
    Visitor->SetActorLocation(GetActorTransform().TransformPosition(SeatPosition()), false, nullptr, ETeleportType::TeleportPhysics);
    for (auto& Light : Lamps) Light->SetVisibility(true);
    if (Kind==EGreylineDrive::Bike) MountDriver(Visitor);
    SetCabin(bFirstPerson);
    const auto& Bank = RoverSound::Bank(Kind);
    if (Ignition.IsValid()) Ignition->FadeOut(.07f,0.f);
    Ignition = UAshFarmFoley::Play(this,Bank.Start,.65f);
    EngineRevs = 0.f;
    EngineDemand = 0;
    NextSurge = NextImpact = 0.;
    UAshFarmFoley::Engine(this,Bank.Loop,.12f,Bank.Idle);
    return true;
}

bool AGreylineRover::FindExit(FVector& Exit) const
{
    auto* Capsule = Driver->GetCapsuleComponent();
    const float Half = Capsule->GetScaledCapsuleHalfHeight();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, Half);
    const FCollisionQueryParams Space(SCENE_QUERY_STAT(RoverStandingRoom), false, Driver.Get());
    FCollisionQueryParams Path = Space;
    Path.AddIgnoredActor(this);
    const FVector Centre = Hull->GetComponentLocation();
    const FRotator Level(0, GetActorRotation().Yaw, 0);
    const FVector Up = GetActorUpVector();
    if (Up.Z<GreylineDrive::MinUp) return false;
    TArray<FVector,TInlineAllocator<8>> Exits;
    if (Street)
    {
        const double Side=Street->Size.Y*.5+90.;
        if (Kind==EGreylineDrive::Bus)
        {
            // Both folding doors open to the right. Use the driver's side
            // only for emergency egress if both landings are obstructed.
            for (double Y : {Side,-Side})
                for (double X : {Street->BusFront,Street->BusRear})
                    Exits.Emplace(X,Y,0);
        }
        else
        {
            for (double X : {Street->Eye.X,-82.,Street->Eye.X-45.})
                for (double Y : {-Side,Side})
                    Exits.Emplace(X,Y,0);
        }
    }
    else
    {
        Exits={{0,-185,0},{0,185,0},{-110,-185,0},{-110,185,0},
               {110,-185,0},{110,185,0},{-265,0,0},{265,0,0}};
    }
    for (FVector Offset : Exits)
    {
        // Continue the road plane out to the door. A front exit on 04 is
        // almost a metre below the cab when facing the old basin.
        if (Aircraft()) Offset*=Offset.Y==0.?1.45:1.75;
        else if (Kind==EGreylineDrive::Tank) Offset*=1.24;
        else if (Kind==EGreylineDrive::Bike) Offset*=.67;
        FVector Across = Level.RotateVector(Offset);
        Across.Z = -FVector::DotProduct(Up,Across) / Up.Z;
        const FVector Side = GetActorLocation() + Across;
        FHitResult Floor;
        if (!GetWorld()->LineTraceSingleByChannel(Floor, Side + FVector(0,0,56), Side - FVector(0,0,56), ECC_Pawn, Path)
            || !Driver->GetCharacterMovement()->IsWalkable(Floor)
            || Floor.GetComponent()->IsSimulatingPhysics() || Cast<APawn>(Floor.GetActor())) continue;
        // A ray alone could dismount onto a thin rail or the lip of a drop.
        bool bSupported = true;
        for (FVector Axis : {FVector::ForwardVector, -FVector::ForwardVector, FVector::RightVector, -FVector::RightVector})
        {
            const FVector Foot = Floor.ImpactPoint + Axis*(Radius*.55f);
            FHitResult Edge;
            if (!GetWorld()->LineTraceSingleByChannel(Edge,Foot+FVector(0,0,33),Foot-FVector(0,0,33),ECC_Pawn,Path)
                || !Driver->GetCharacterMovement()->IsWalkable(Edge))
            {
                bSupported = false;
                break;
            }
        }
        if (!bSupported) continue;
        // On a slope the bottom hemisphere touches the incline above its lowest point.
        const float Correction = Radius * (1.f / float(Floor.ImpactNormal.Z) - 1.f);
        const FVector Target = Floor.ImpactPoint + FVector(0,0,Half + Correction + 3.f);
        if (GetWorld()->OverlapBlockingTestByChannel(Target, FQuat::Identity, ECC_Pawn, Shape, Space)) continue;
        const FVector Door=Street ? GetActorTransform().TransformPosition(FVector(Offset.X,0,Half+10.))
            : Centre + FVector(0,0,Kind==EGreylineDrive::Bike?26:0);
        if (GetWorld()->SweepTestByChannel(Door, Target, FQuat::Identity, ECC_Pawn,
            FCollisionShape::MakeCapsule(Radius,FMath::Max(Radius,Half-22.f)), Path)) continue;
        Exit = Target;
        return true;
    }
    return false;
}

void AGreylineRover::Park()
{
    UAshFarmFoley::Engine(this,NAME_None,0.f,1.f);
    if (Surge.IsValid()) Surge->FadeOut(.09f,0.f);
    if (Ignition.IsValid()) Ignition->FadeOut(.07f,0.f);
    if (!IsActorBeingDestroyed() && GetWorld() && !GetWorld()->bIsTearingDown)
        Ignition = UAshFarmFoley::At(this,RoverSound::Bank(Kind).Stop,Hull->GetComponentLocation(),.65f);
    SetTouchDrive(false,2);
    Speed = Steer = 0.f;
    Heave=HeaveSpeed=0.f;
    GradeLag=FRotator::ZeroRotator;
    Sprung->SetRelativeTransform(FTransform::Identity);
    Climb=LiftSpeed=Flash=Confirmation=0.f;
    Sighted.Reset();
    bTrigger=false;
    if (Trail) Trail->SetHiddenInGame(true);
    if (Blast) Blast->SetHiddenInGame(true);
    if (SeatedDriver)
    {
        SeatedDriver->DestroyComponent();
        SeatedDriver=nullptr;
    }
    Driver.Reset();
    PoseWheels();
    for (auto& Light : Lamps) Light->SetVisibility(false);
    SetCabin(false);
}

bool AGreylineRover::Dismount(bool bForce)
{
    ACharacter* Visitor = Driver.Get();
    if (!Visitor || (!bForce && (!bLanded || FMath::Abs(Speed)>27.f))) return false;
    FVector Exit = BoardingPoint;
    if (!bForce && !FindExit(Exit)) return false;
    if (bForce && Aircraft() && !bLanded)
    {
        // Extraction must not leave an unpiloted aircraft stranded in the sky.
        SetActorTransform(LaunchPad, false, nullptr, ETeleportType::TeleportPhysics);
        bLanded = true;
        Clearance = 0.f;
    }
    Visitor->SetActorLocation(Exit, false, nullptr, ETeleportType::TeleportPhysics);
    Visitor->SetActorHiddenInGame(bWasHidden);
    Visitor->SetActorEnableCollision(bHadCollision);
    Visitor->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Park();
    return true;
}

void AGreylineRover::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (!Dismount(true) && Driver.IsStale()) UAshFarmFoley::Engine(this,NAME_None,0.f,1.f);
    if (GetWorld()) GetWorldTimerManager().ClearTimer(BikeClock);
    Super::EndPlay(EndPlayReason);
}

bool AGreylineRover::FitTerrain(FVector& Origin, FRotator& Pose, bool bInitial)
{
    using namespace GreylineDrive;
    FCollisionQueryParams Road(SCENE_QUERY_STAT(RoverGround), false, this);
    if (Driver.IsValid()) Road.AddIgnoredActor(Driver.Get());
    // Sample close to each tyre's previous contact, not from sky height.
    // Elevated trains, highway decks and tunnels share the same XY footprint.
    const FVector Range(0,0,bInitial ? 145 : 41);
    auto ReadRoad = [&](const FVector& Point, FHitResult& Hit)
    {
        return GetWorld()->LineTraceSingleByChannel(Hit, Point+Range, Point-Range, ECC_Pawn, Road)
            && !Hit.bStartPenetrating && Hit.ImpactNormal.Z >= .68;
    };
    FVector Patch[4];
    FVector SurfaceNormal=FVector::ZeroVector;
    for (int i=0; i<4; ++i)
    {
        const FVector Scale = Kind==EGreylineDrive::Bike ? FVector(79./116.,9./85.,1)
            : Armed() ? FVector(1.33,1.31,1) : FVector::OneVector;
        FVector Expected = Origin + Pose.RotateVector(Street ? Street->Patch(i) : Patches[i]*Scale);
        if (!bInitial) Expected.Z += Suspension[i]*GetActorUpVector().Z;
        FHitResult Hit;
        const bool bContact = ReadRoad(Expected,Hit);
        if (bContact) SurfaceNormal+=Hit.ImpactNormal;
        if (bContact) Patch[i] = Hit.ImpactPoint;
        if (bContact && (bInitial || Expected.Z-Hit.ImpactPoint.Z<=19.)) continue;
        // At a joint between separate FBX slabs a ray can miss both triangles
        // or touch the desert below the road. Only bridge a tyre-sized seam
        // when there is real support at the same grade on BOTH sides.
        if (!bContact && Hit.bBlockingHit) return false;
        bool bSeam = false;
        for (const FVector Offset : {FVector(6,0,0), FVector(0,6,0)})
        {
            FHitResult A,B;
            if (!ReadRoad(Expected+Offset,A) || !ReadRoad(Expected-Offset,B) ||
                FMath::Abs(A.ImpactPoint.Z-B.ImpactPoint.Z)>11.) continue;
            const FVector Average = (A.ImpactPoint+B.ImpactPoint)*.5;
            if (FMath::Abs(Expected.Z-Average.Z)>18.) continue;
            Patch[i] = Average;
            bSeam = true;
            break;
        }
        if (!bContact && !bSeam) return false;
    }

    // Fit a plane through the front/back and right/left axle midpoints. The
    // remaining diagonal height difference belongs to the suspension.
    const FVector Longitudinal = Patch[0] + Patch[1] - Patch[2] - Patch[3];
    const FVector Lateral = Patch[1] + Patch[3] - Patch[0] - Patch[2];
    const FVector Up = FVector::CrossProduct(Longitudinal, Lateral).GetSafeNormal();
    if (Up.Z < MinUp) return false;
    Origin.Z = (Patch[0].Z + Patch[1].Z + Patch[2].Z + Patch[3].Z) * .25;
    FVector Forward = FRotator(0, Pose.Yaw, 0).Vector();
    Forward.Z = -FVector::DotProduct(Forward,Up) / Up.Z;
    Pose = FRotationMatrix::MakeFromXZ(Forward, Up).Rotator();
    float Compression[4];
    float Lift = 0.f;
    for (int i=0; i<4; ++i)
    {
        // Measure perpendicular to the fitted road, so that a change in
        // pitch alone does not consume suspension travel.
        Compression[i] = float(FVector::DotProduct(Patch[i]-Origin,Up));
        if (FMath::Abs(Compression[i]) > 16.f) return false;
        Lift = FMath::Max(Lift, Compression[i] - 2.f);
    }
    // The rear deck clears the tyre by 2.5 cm. Lift the sprung body over a
    // diagonal bump while the unloaded corner extends to stay on the ground.
    Origin.Z += Lift / Up.Z;
    for (float& Offset : Compression) Offset -= Lift;

    const FCollisionShape Box = FCollisionShape::MakeBox(Hull->GetUnscaledBoxExtent());
    const FVector Centre = Origin + Up * Hull->GetRelativeLocation().Z;
    // A sweep does not rotate its box in transit. Use the intermediate
    // attitude, then check the final corners on turning and grade changes.
    const FQuat Destination = Pose.Quaternion();
    const bool bRotate = !Destination.Equals(GetActorQuat(), 1.e-5);
    if (!bInitial)
    {
        const FQuat Orientation = bRotate ? FQuat::Slerp(GetActorQuat(), Destination, .5) : Destination;
        if (GetWorld()->SweepTestByChannel(Hull->GetComponentLocation(), Centre, Orientation, ECC_Pawn, Box, Road))
        {
            MetalImpact(FMath::Abs(Speed));
            return false;
        }
    }
    if ((bInitial || bRotate) && GetWorld()->OverlapBlockingTestByChannel(Centre, Destination, ECC_Pawn, Box, Road))
    {
        if (!bInitial) MetalImpact(FMath::Abs(Speed));
        return false;
    }

    for (int i=0; i<4; ++i) Suspension[i] = Compression[i];
    if (!bInitial && !Aircraft())
    {
        // Subtract travel along the road itself. A constant grade contributes
        // nothing, while crossing either edge of a kerb compresses the springs.
        const float Rise=SurfaceNormal.Z>0. ? FVector::DotProduct(Origin-GetActorLocation(),SurfaceNormal)/SurfaceNormal.Z : 0.;
        const float Travel=Kind==EGreylineDrive::Tank ? 1.8f : Kind==EGreylineDrive::Bike ? 2.4f : 3.2f;
        Heave=FMath::Clamp(Heave-.76f*Rise,-Travel,Travel);
        // Smooth axle attitude without adding any angular rebound or yaw lag.
        const FRotator Change=(GetActorRotation()-Pose).GetNormalized();
        const double PitchLimit=FMath::RadiansToDegrees(2./(Street?Street->HalfBase:116.));
        GradeLag.Pitch=FMath::Clamp(GradeLag.Pitch+Change.Pitch,-PitchLimit,PitchLimit);
        GradeLag.Roll=FMath::Clamp(GradeLag.Roll+Change.Roll,-1.,1.);
    }
    return true;
}

void AGreylineRover::SettleRide(float Dt)
{
    // Integrate at the same bounded substeps as steering, including the last
    // few frames after braking or a blocked sweep. Only the frame moves.
    const float Rate=Kind==EGreylineDrive::Tank ? 30.f : Kind==EGreylineDrive::Bike ? 26.f : 22.f;
    HeaveSpeed-=Rate*(Rate*Heave+1.35f*HeaveSpeed)*Dt;
    Heave+=HeaveSpeed*Dt;
    if (FMath::Abs(Heave)<.001f && FMath::Abs(HeaveSpeed)<.025f) Heave=HeaveSpeed=0.f;
    GradeLag*=FMath::Exp(-Rate*Dt);
    if (GradeLag.IsNearlyZero(.001)) GradeLag=FRotator::ZeroRotator;
}

const FTransform& AGreylineRover::CabinFrame() const
{
    return Sprung->GetComponentTransform();
}

void AGreylineRover::PoseWheels()
{
    using namespace GreylineDrive;
    if (Kind==EGreylineDrive::Bike)
    {
        const float Bank=FMath::Clamp(Steer*FMath::Abs(Speed)*.00085f,-22.f,22.f);
        const FQuat Lean=FRotator(0,0,Bank).Quaternion();
        Body->SetRelativeRotation(Lean);
        for (int I=0;I<2;++I)
        {
            // Lean the fork and axle together around the contact patch.
            // Rim spin stays local to the hub, even while steering.
            const FVector Patch(I?-79:79,0,(Suspension[2*I]+Suspension[2*I+1])*.5);
            const FQuat Steering=FRotator(0,I?0:Steer,0).Quaternion();
            const FQuat Roll=FRotator(Spin[2*I],0,0).Quaternion();
            Wheels[I]->SetRelativeLocationAndRotation(Patch+Lean.RotateVector(FVector(0,0,35)),Lean*Steering*Roll);
        }
        return;
    }
    if (Kind==EGreylineDrive::Tank) { PoseTreads(); return; }
    if (Aircraft()) return;
    const float Base=Street ? Street->HalfBase*2.f : Wheelbase;
    const float Tyre=Street ? Street->Radius : Radius;
    const float Curve = FMath::Tan(FMath::DegreesToRadians(Steer)) / Base;
    for (int i=0; i<4; ++i)
    {
        // Steer the inner tyre more sharply so both front wheels share a turning centre.
        const FVector Patch=Street ? Street->Patch(i) : Patches[i];
        const float TurnAngle = i<2 ? FMath::RadiansToDegrees(FMath::Atan2(Base*Curve, 1.f-float(Patch.Y)*Curve)) : 0.f;
        Wheels[i]->SetRelativeLocationAndRotation(Patch + FVector(0,0,Tyre + Suspension[i]),
            FRotator(Spin[i],TurnAngle,0));
    }
}

void AGreylineRover::SetTouchDrive(bool bAccelerate, int32 FlightGear)
{
    bTouchAccelerate = Occupied() && bAccelerate;
    if (!bTouchAccelerate) bBoosting = false;
    TouchFlightGear = Aircraft() && Occupied() ? FMath::Clamp(FlightGear,1,5) : 2;
}

float AGreylineRover::CruiseSpeed() const
{
    if (Aircraft())
    {
        // Gear 2 matches the original cruise speed. Only horizontal thrust changes.
        static constexpr float Cruise[] = {4000.f,6600.f,8000.f,9700.f,11500.f};
        return Cruise[TouchFlightGear-1];
    }
    return Street ? Street->TopSpeed : Kind==EGreylineDrive::Bike ? 2650.f :
        Kind==EGreylineDrive::Tank ? 1440.f : 1700.f;
}

float AGreylineRover::MaxForwardSpeed() const
{
    return CruiseSpeed() * (bBoosting ? (Aircraft() ? 1.25f : 1.7f) : 1.f);
}

void AGreylineRover::Step(float Dt, float Throttle, float Turn, bool bBrake)
{
    using namespace GreylineDrive;
    if (Aircraft()) { AirStep(Dt,Throttle,Turn,bBrake); return; }
    const bool Bike=Kind==EGreylineDrive::Bike;
    const bool Tank=Kind==EGreylineDrive::Tank;
    const float OldSpeed = Speed;
    const float TopSpeed=MaxForwardSpeed();
    const float Reverse=Street?FMath::Min(580.f,TopSpeed*.28f):580.f;
    const float Demand = bBrake ? 0.f : Throttle * (Throttle>=0.f ? TopSpeed : Reverse);
    const float Brakes=Street?Street->Brake:Bike?2150.f:1550.f;
    const float Power=Street?Street->Acceleration:Bike?820.f:440.f;
    const float Acceleration = bBrake || Speed>TopSpeed ? Brakes : Demand==0.f ? 220.f :
        Demand*Speed<0.f ? 900.f : Power*(bBoosting ? 2.5f : 1.f);
    Speed = FMath::FInterpConstantTo(Speed, Demand, Dt, Acceleration);
    const float MaxAngle = FMath::Lerp(Street?Street->Lock:34.f, 7.f, FMath::Clamp((FMath::Abs(Speed)-350.f)/1350.f,0.f,1.f));
    Steer = FMath::FInterpConstantTo(Steer, MaxAngle*Turn, Dt, 115.f);
    const float Travel = .5f * (Speed + OldSpeed) * Dt;
    if (FMath::IsNearlyZero(Travel) && !(Tank && Turn!=0.f)) return;

    // Bicycle model about the rear axle. Turn signs reverse automatically in reverse gear.
    const float Base=Street ? Street->HalfBase*2.f : Bike ? 158.f : Wheelbase;
    const float Curve = FMath::Tan(FMath::DegreesToRadians(Steer)) / Base;
    const float DeltaYaw = Tank ? Turn*55.f*Dt : FMath::RadiansToDegrees(Travel * Curve);
    FRotator Pose = GetActorRotation();
    const float Pivot=Tank?0.f:Base*.5f;
    const FVector Rear = GetActorLocation() - Pose.Vector() * Pivot;
    Pose.Yaw += DeltaYaw * .5;
    const FVector End = Rear + Pose.Vector() * Travel;
    Pose.Yaw += DeltaYaw * .5;
    FVector Origin = End + Pose.Vector() * Pivot;
    if (!FitTerrain(Origin, Pose, false))
    {
        Speed = 0.f;
        return;
    }
    SetActorLocationAndRotation(Origin, Pose);
    if (Tank)
    {
        // Differential travel also handles a stationary pivot. A rejected
        // sweep never advances either the drive wheels or the track links.
        for (int I=0;I<2;++I)
        {
            const float Distance=Travel-(I?112.f:-112.f)*FMath::DegreesToRadians(DeltaYaw);
            BeltTravel[I]+=Distance;
            Spin[I]=FMath::Fmod(Spin[I]-FMath::RadiansToDegrees(Distance/32.f),360.f);
        }
        return;
    }
    for (int i=0; i<4; ++i)
    {
        const float Lateral=float(Street?Street->Patch(i).Y:Patches[i].Y);
        const float Side = Bike ? 1.f : 1.f - Lateral * Curve;
        const float Ratio = i<2 ? FMath::Sqrt(FMath::Square(Side) + FMath::Square(Base*Curve)) : Side;
        Spin[i] = FMath::Fmod(Spin[i] - FMath::RadiansToDegrees(Travel*Ratio / (Street?Street->Radius:Bike?35.f:Radius)), 360.f);
    }
}

void AGreylineRover::MetalImpact(float Intensity)
{
    // Several hull sweeps can reject the same movement. Keep unsupported road
    // edges silent and reject tiny attempts to push through a blocked wall.
    if (Intensity<70.f || !Occupied()) return;
    const double Now = GetWorld()->GetAudioTimeSeconds();
    if (Now<NextImpact) return;
    NextImpact = Now+.45;
    const float Force = FMath::Min(1.f,Intensity/1500.f);
    UAshFarmFoley::Play(this,TEXT("MetalCrash"),.18f+.63f*Force,1.1f-.27f*Force);
}

void AGreylineRover::UpdateEngine(float Dt, float PreviousSpeed, float PreviousLift, float Throttle,
                                 float Turn, bool bDisabled)
{
    const auto& Bank = RoverSound::Bank(Kind);
    const float Extra = Aircraft() && !bLanded ? .28f+.4f*FMath::Abs(LiftSpeed)/1740.f :
        Kind==EGreylineDrive::Tank ? .36f*FMath::Abs(Turn) : 0.f;
    float Target = RoverSound::Revs(Speed/CruiseSpeed(),Throttle,Extra,bBoosting);
    // A disabled vehicle can still limp home at reduced power.
    if (bDisabled) Target = FMath::Min(.35f,Target);
    EngineRevs = FMath::FInterpTo(EngineRevs,Target,Dt,Target>EngineRevs ? 5.f : 3.f);
    const float Pitch = FMath::Lerp(Bank.Idle,Bank.Redline,EngineRevs);
    const float Gain = Bank.Volume*(.47f+.53f*EngineRevs)*(bCabin?.82f:1.f);
    UAshFarmFoley::Engine(this,Bank.Loop,Gain,Pitch);

    const auto Demand = RoverSound::Demand(Throttle,Speed,PreviousSpeed,LiftSpeed,PreviousLift,bBoosting,bDisabled);
    const double Now = GetWorld()->GetAudioTimeSeconds();
    if (Demand>EngineDemand && Now>=NextSurge)
    {
        if (Surge.IsValid()) Surge->FadeOut(.08f,0.f);
        Surge = UAshFarmFoley::Play(this,Bank.Boost,bBoosting?.6f:.44f,bBoosting?1.09f:1.f);
        NextSurge = Now+.9;
    }
    EngineDemand = Demand;
}

void AGreylineRover::Drive(float Dt, float Throttle, float Turn, bool bBrake)
{
    if (!Occupied() || Dt<=0.f) return;
    Throttle = FMath::Clamp(Throttle,-1.f,1.f);
    Turn = FMath::Clamp(Turn,-1.f,1.f);
    // The Touch stick normally brakes at centre. A trigger squeeze substitutes
    // full forward power there. Allow slight Y drift at full steering lock,
    // but a deliberate pull back still brakes and reverses.
    const bool bDisabled = GetHullPercent() <= 0.f;
    const bool bTouchThrottle = bTouchAccelerate && Throttle>-.18f;
    bBoosting = bTouchThrottle && !bDisabled;
    if (bTouchThrottle)
    {
        Throttle = 1.f;
        bBrake = false;
        if (bBoosting && !Aircraft()) Turn *= .35f;
    }
    // Preserve steering, vertical lift and landing. Both input paths feed
    // this horizontal throttle before the ground and aircraft substeps.
    if (bDisabled)
    {
        bTrigger = false;
        Throttle /= 3.f;
    }
    // Bound travel per sweep even when decelerating out of boost or downshifting.
    Dt = FMath::Min(Dt,.2f);
    const float Steps = FMath::Max(Kind==EGreylineDrive::Bike ? 140.f : 90.f,
        FMath::Max(MaxForwardSpeed(),Speed) / (Aircraft() ? 74.f : 19.f));
    const int32 Count = FMath::Max(1, FMath::CeilToInt(Dt * Steps));
    const FTransform Before = GetActorTransform();
    const float PreviousSteer = Steer;
    const float PreviousSpeed = Speed, PreviousLift = LiftSpeed;
    for (int32 StepIndex=0; StepIndex<Count; ++StepIndex)
    {
        Step(Dt/Count, Throttle, Turn, bBrake);
        if (!Aircraft()) SettleRide(Dt/Count);
    }
    if (!Aircraft())
    {
        const FQuat Road=GetActorQuat();
        Sprung->SetRelativeLocationAndRotation(Road.UnrotateVector(FVector(0,0,Heave)),
            Road.Inverse()*(GetActorRotation()+GradeLag).Quaternion());
    }
    UpdateEngine(Dt,PreviousSpeed,PreviousLift,bBrake?0.f:Throttle,Turn,bDisabled);
    const bool bMoved = !Before.Equals(GetActorTransform());
    if (bMoved || PreviousSteer!=Steer) PoseWheels();
    if (bMoved)
        Driver->SetActorLocation(GetActorTransform().TransformPosition(SeatPosition()), false, nullptr, ETeleportType::TeleportPhysics);

    PanHold -= Dt;
    if (Armed())
    {
        WeaponFX(Dt);
        UpdateTurret(Dt);
    }
    if (!Armed() && PanHold<=0.f && FMath::Abs(Speed)>30.f)
    {
        LookYaw = FMath::FInterpTo(LookYaw, 0.f, Dt, 3.f);
        LookPitch = FMath::FInterpTo(LookPitch, 0.f, Dt, 3.f);
    }
}

void AGreylineRover::SetCabin(bool bEnable)
{
    bCabin = bEnable;
    if (!bCabin) for (const auto& Hand : CabinHands) Hand->SetVisibility(false);
    if (SeatedDriver) SeatedDriver->SetHiddenInGame(bCabin || !Occupied());
    // Keep the low-detail fallback for pawns without a Greyline outfit.
    if (Rider) Rider->SetHiddenInGame(bCabin || !Occupied() || SeatedDriver!=nullptr);
    LookYaw = LookPitch = PanHold = 0.f;
}

void AGreylineRover::PoseCabinHands(const FFarmHandGesture& Gesture)
{
    // Desktop Board hides the entire pawn. Draw the two cuffs on the cabin
    // owner for the short climb-in, then leave its controls unobstructed.
    if (!bCabin || !Gesture.Active())
    {
        for (const auto& Hand : CabinHands) Hand->SetVisibility(false);
        return;
    }
    if (CabinHands.IsEmpty())
    {
        for (const TCHAR* Name : {TEXT("RestL"),TEXT("RestR")})
        {
            auto* Part=NewObject<UStaticMeshComponent>(this);
            Part->SetupAttachment(GetRootComponent());
            Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(
                TEXT("/Game/0_/Combat/Arsenal/SM_FP_%s.SM_FP_%s"),Name,Name)));
            Part->SetCastShadow(false);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetOnlyOwnerSee(true);
            Part->RegisterComponent();
            CabinHands.Add(Part);
        }
    }
    FMinimalViewInfo View;
    CalcCamera(0.f,View);
    const auto Hands=Gesture.Sample();
    for (int32 I=0; I<2; ++I)
    {
        auto Hand=I ? Hands.Right : Hands.Left;
        Hand.AddToTranslation(FVector(0,0,-48)*(1.f-Hands.Weight));
        CabinHands[I]->SetWorldTransform(Hand*FTransform(View.Rotation,View.Location));
        CabinHands[I]->SetVisibility(true);
    }
}

void AGreylineRover::ChangeDistance(float Delta)
{
    if (!bCabin) ChaseDistance = Street ? FMath::Clamp(ChaseDistance+Delta,Street->Chase*.74f,Street->Chase*1.65f)
        : FMath::Clamp(ChaseDistance+Delta, Armed()?700.f:425.f, Armed()?1750.f:1050.f);
}

void AGreylineRover::LookAround(float Yaw, float Pitch)
{
    if (Yaw==0.f && Pitch==0.f) return;
    LookYaw = FRotator::NormalizeAxis(LookYaw + Yaw);
    if (bCabin && !Armed()) LookYaw = FMath::Clamp(LookYaw,-96.f,96.f);
    if (Armed()) LookPitch=FMath::Clamp(LookPitch+Pitch, Aircraft()?-65.f:-15.f, Aircraft()?48.f:47.f);
    else LookPitch = FMath::Clamp(LookPitch+Pitch, bCabin ? -28.f : -50.f, bCabin ? 35.f : 23.f);
    PanHold = 1.3f;
}

void AGreylineRover::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    if (bCabin)
    {
        OutResult.Location = CabinFrame().TransformPosition(Street?Street->Eye:Armed()?FVector(0,0,Aircraft()?228:246):
            Kind==EGreylineDrive::Bike?FVector(14,0,164):FVector(1,-36,150));
        OutResult.Rotation = (CabinFrame().GetRotation() * FRotator((Street?-9:Armed()?-4:-12) + LookPitch,LookYaw,0).Quaternion()).Rotator();
        OutResult.FOV = Armed()?60.f:100.f;
        return;
    }
    const double FocusZ=Street?Street->Size.Z*.84:Armed()?285.:130.;
    const FVector Focus = CabinFrame().TransformPosition(FVector(75,0,0)) + FVector(0,0,FocusZ);
    FRotator Look((Aircraft()?-19:Armed()?-5:-20) + LookPitch, GetActorRotation().Yaw + LookYaw, 0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(RoverCamera), false, this);
    if (Driver.IsValid()) Query.AddIgnoredActor(Driver.Get());
    FHitResult Hit;
    auto Sweep = [&]()
    {
        const FVector Eye = Focus - Look.Vector()*ChaseDistance;
        return GetWorld()->SweepSingleByChannel(Hit, Focus, Eye, FQuat::Identity, ECC_Camera,
            FCollisionShape::MakeSphere(16.f), Query) ? Hit.Location : Eye;
    };
    FVector Camera = Sweep();
    if (FVector::DistSquared(Camera, Focus) < FMath::Square(Street ? Street->Size.X*.5+120. : 296.))
    {
        Look.Pitch = -66.;
        Camera = Sweep();
    }
    OutResult.Location = Camera;
    OutResult.Rotation = Look;
    OutResult.FOV = 83.f;
}
