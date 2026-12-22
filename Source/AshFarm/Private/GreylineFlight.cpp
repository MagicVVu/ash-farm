#include "CharacterAppearanceComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "FarmPlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

namespace GreylineFlight
{
    constexpr float CruiseMps[] = {8.f,16.f,30.f,55.f,90.f,112.5f};
    constexpr int32 Stages = UE_ARRAY_COUNT(CruiseMps);
    constexpr float CrossFade = .17f;
    constexpr float OneShotFade = .075f;

    float TimeScale(const UObject* Context)
    {
        return FMath::Max(.01f, UGameplayStatics::GetGlobalTimeDilation(Context));
    }

    UAnimInstance* Driver(const AActor* Owner)
    {
        const auto* Pilot = Cast<ACharacter>(Owner);
        return Pilot && Pilot->GetMesh() ? Pilot->GetMesh()->GetAnimInstance() : nullptr;
    }

    FName CruiseClip(int32 Index, int32 Direction)
    {
        static const FName Clips[Stages][3] = {
            {TEXT("Cruise1Left"), TEXT("Cruise1"), TEXT("Cruise1Right")},
            {TEXT("Cruise2Left"), TEXT("Cruise2"), TEXT("Cruise2Right")},
            {TEXT("Cruise3Left"), TEXT("Cruise3"), TEXT("Cruise3Right")},
            {TEXT("Cruise4Left"), TEXT("Cruise4"), TEXT("Cruise4Right")},
            {TEXT("Cruise5Left"), TEXT("Cruise5"), TEXT("Cruise5Right")},
            {TEXT("Cruise6Left"), TEXT("Cruise6"), TEXT("Cruise6Right")}
        };
        return Clips[Index][Direction+1];
    }

    FName Choose(float Speed, float Vertical, float Bank, bool bNearFloor)
    {
        if (Vertical < -1.f && (Speed < 4.f || bNearFloor)) return TEXT("Descend");
        if (Speed < 4.f) return Vertical > 2.f ? TEXT("Rise") : TEXT("Hover");
        int32 Index = 0;
        while (Index+1 < Stages && 2.f*Speed > CruiseMps[Index]+CruiseMps[Index+1]) ++Index;
        return CruiseClip(Index, Bank < -.32f ? -1 : Bank > .32f ? 1 : 0);
    }
}

void UCharacterAppearanceComponent::LoadFlightLibrary()
{
    auto LoadClip = [this](FName Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/0_/Survivor/Flight/A_Flight_%s.A_Flight_%s"),
                                             *Name.ToString(), *Name.ToString());
        if (auto* Clip = LoadObject<UAnimSequence>(nullptr, *Path)) FlightClips.Add(Name, Clip);
    };
    for (const TCHAR* Name : {TEXT("Launch"), TEXT("Hover"), TEXT("Rise"), TEXT("Brake"),
                              TEXT("Descend"), TEXT("Land"), TEXT("Impact")})
        LoadClip(Name);
    for (int32 Stage=0; Stage<GreylineFlight::Stages; ++Stage)
        for (int32 Direction=-1; Direction<=1; ++Direction)
            LoadClip(GreylineFlight::CruiseClip(Stage, Direction));

    WindSound = LoadObject<USoundWave>(nullptr, TEXT("/Game/0_/Survivor/Flight/S_Flight_Wind.S_Flight_Wind"));
    LandingSound = LoadObject<USoundWave>(nullptr, TEXT("/Game/0_/Survivor/Flight/S_Flight_Land.S_Flight_Land"));
    ImpactSound = LoadObject<USoundWave>(nullptr, TEXT("/Game/0_/Survivor/Flight/S_Flight_Impact.S_Flight_Impact"));
}

FName UCharacterAppearanceComponent::GetFlightPose() const
{
    const auto* Anim = GreylineFlight::Driver(GetOwner());
    return Anim && FlightMontage && Anim->Montage_IsPlaying(FlightMontage) ? PlayingPose : NAME_None;
}

void UCharacterAppearanceComponent::PlayPose(FName Clip, bool bLoop, float BlendIn)
{
    auto* Anim = GreylineFlight::Driver(GetOwner());
    UAnimSequence* Sequence = FlightClips.FindRef(Clip);
    if (!Anim || !Sequence) return;
    const float Scale = GreylineFlight::TimeScale(this);
    // Play on the hidden Manny driver so the follower, jetpack socket and outfit all sample the same pose.
    // No motion is extracted from the montage. The controller owns the upright collision capsule.
    FlightMontage = Anim->PlaySlotAnimationAsDynamicMontage(Sequence, TEXT("DefaultSlot"),
        BlendIn*Scale, (bLoop ? GreylineFlight::CrossFade : .12f)*Scale, 1.f/Scale, bLoop ? 10000 : 1);
    PlayingPose = FlightMontage ? Clip : NAME_None;
}

void UCharacterAppearanceComponent::SetFlight(bool bEnabled, bool bLanded)
{
    if (bEnabled == bFlightActive) return;
    bFlightActive = bEnabled;
    SetComponentTickEnabled(bEnabled);
    Bank = LastSpeed = HoldTime = 0.f;
    if (bEnabled)
    {
        LastYaw = GetOwner()->GetActorRotation().Yaw;
        PlayPose(TEXT("Launch"), false, GreylineFlight::OneShotFade);
        HoldTime = .25f;
        if (WindSound) Wind = UGameplayStatics::SpawnSound2D(this, WindSound, .10f, .8f);
    }
    else
    {
        if (IsValid(Wind)) Wind->FadeOut(.24f, 0.f);
        Wind = nullptr;
        if (bLanded) PlayLanding(240.f, true);
        else if (auto* Anim = GreylineFlight::Driver(GetOwner()); Anim && FlightMontage)
        {
            Anim->Montage_Stop(.15f*GreylineFlight::TimeScale(this), FlightMontage);
            FlightMontage = nullptr;
        }
    }
}

void UCharacterAppearanceComponent::OnFootContact(const FHitResult& Hit)
{
    const auto* Pilot = Cast<ACharacter>(GetOwner());
    if (!Pilot || bFlightActive) return;
    if (const auto* PC = Cast<AFarmPlayerController>(Pilot->GetController()))
        if (PC->IsDriving() || PC->IsVaulting()) return;
    PlayLanding(-Pilot->GetVelocity().Z, false);
}

void UCharacterAppearanceComponent::PlayLanding(float ImpactSpeed, bool bControlled)
{
    const auto* Pilot = Cast<ACharacter>(GetOwner());
    if (!Pilot || ImpactSpeed < 180.f) return;
    const float Gravity = FMath::Max(1.f, FMath::Abs(Pilot->GetCharacterMovement()->GetGravityZ()));
    const float Drop = bControlled ? 0.f : ImpactSpeed*ImpactSpeed/(2.f*Gravity);
    const bool bHard = Drop >= 700.f;
    if (USoundWave* Hit = bHard ? ImpactSound.Get() : LandingSound.Get())
        UGameplayStatics::PlaySound2D(this, Hit, FMath::Clamp(ImpactSpeed/1500.f, .2f, .78f), bHard ? .91f : 1.f);
    // Preserve the driver's normal jump recovery on tiny drops and ordinary running jumps.
    if (bControlled || Drop > 300.f)
        PlayPose(bHard ? TEXT("Impact") : TEXT("Land"), false, GreylineFlight::OneShotFade);
}

void UCharacterAppearanceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    if (!bFlightActive || DeltaTime <= SMALL_NUMBER) return;

    const auto* Pilot = Cast<ACharacter>(GetOwner());
    if (!Pilot || !Pilot->GetCharacterMovement()->IsFlying())
    {
        SetFlight(false, false);
        return;
    }
    const auto* PC = Cast<AFarmPlayerController>(Pilot->GetController());
    const float Scale = GreylineFlight::TimeScale(this);
    const float Dt = DeltaTime/Scale;
    const FVector Velocity = Pilot->GetVelocity() * (.01f*Scale);
    const float Speed = Velocity.Size2D();
    const float Yaw = Pilot->GetActorRotation().Yaw;
    const float Turn = FMath::FindDeltaAngleDegrees(LastYaw, Yaw)/FMath::Max(Dt, .001f);
    const float Demand = FMath::Clamp(Turn/100.f, -1.f, 1.f)*FMath::Clamp(Speed/8.f, 0.f, 1.f);
    Bank = FMath::FInterpTo(Bank, Demand, Dt, FMath::IsNearlyZero(Demand) ? 5.f : 13.f);
    LastYaw = Yaw;
    const bool bBraking = LastSpeed > 12.f && (LastSpeed-Speed) > 160.f*Dt && Speed < LastSpeed*.85f;
    LastSpeed = Speed;

    if (IsValid(Wind))
    {
        const float Air = FMath::Clamp(float(Velocity.Size())/112.5f, 0.f, 1.f);
        Wind->SetVolumeMultiplier(.1f + .44f*FMath::Sqrt(Air));
        Wind->SetPitchMultiplier(.8f + .5f*Air + .035f*FMath::Abs(Bank));
    }
    auto* Anim = GreylineFlight::Driver(Pilot);
    if (!Anim) return;
    if (FlightMontage) Anim->Montage_SetPlayRate(FlightMontage, 1.f/Scale);

    HoldTime = FMath::Max(0.f, HoldTime-Dt);
    if (HoldTime > 0.f) return;
    if (bBraking)
    {
        PlayPose(TEXT("Brake"), false, .13f);
        HoldTime = .25f;
        return;
    }
    const FName Next = GreylineFlight::Choose(Speed, Velocity.Z, Bank, PC && PC->GetJetpackAltitudeMeters() < 4.f);
    if (Next != GetFlightPose())
    {
        PlayPose(Next, true, GreylineFlight::CrossFade);
        // Rapid acceleration can cross multiple gear midpoints within a single blend.
        HoldTime = .09f;
    }
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Animation/Skeleton.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGreylineFlightArt, "AshFarm.Survival.FlightArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGreylineFlightArt::RunTest(const FString& Parameters)
{
    using namespace GreylineFlight;
    auto* Skeleton = LoadObject<USkeleton>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SK_Mannequin.SK_Mannequin"));
    if (!TestNotNull(TEXT("The pilot uses the existing animation skeleton"), Skeleton)) return false;
    const auto& Reference = Skeleton->GetReferenceSkeleton();
    auto ClipFor = [this, Skeleton](FName Name) -> UAnimSequence*
    {
        const FString Path = FString::Printf(TEXT("/Game/0_/Survivor/Flight/A_Flight_%s.A_Flight_%s"),
                                             *Name.ToString(), *Name.ToString());
        auto* Clip = LoadObject<UAnimSequence>(nullptr, *Path);
        if (!TestNotNull(Path, Clip)) return nullptr;
        TestTrue(Name.ToString()+TEXT(" drives the original mesh"), Clip->GetSkeleton()==Skeleton);
        TestTrue(Name.ToString()+TEXT(" has no root motion"), !Clip->HasRootMotion());
        return Clip;
    };
    auto Sample = [&Reference](UAnimSequence* Clip, FName Bone) -> FVector
    {
        FTransform Transform = FTransform::Identity;
        for (int32 Index = Reference.FindBoneIndex(Bone); Index != INDEX_NONE; Index = Reference.GetParentIndex(Index))
        {
            FTransform Local = Reference.GetRefBonePose()[Index];
            if (Clip) Clip->GetBoneTransform(Local, FSkeletonPoseBoneIndex(Index), FAnimExtractContext(0.), true);
            Transform *= Local;
        }
        return Transform.GetLocation();
    };
    auto Spine = [&Sample](UAnimSequence* Clip)
    {
        return (Sample(Clip, TEXT("spine_05"))-Sample(Clip, TEXT("spine_03"))).GetSafeNormal();
    };
    const FVector Rest = Spine(nullptr);
    constexpr double Angles[] = {10.,22.,38.,57.,75.,80.};
    for (int32 Stage=0; Stage<Stages; ++Stage)
    {
        for (int32 Side=-1; Side<=1; ++Side)
        {
            const FName Label = CruiseClip(Stage, Side);
            TestEqual(TEXT("Select by measured speed and turn"), Choose(CruiseMps[Stage],0.f,Side,false), Label);
            auto* Clip = ClipFor(Label);
            if (!Clip) continue;
            const FVector Hip = Sample(Clip, TEXT("pelvis"));
            TestTrue(Label.ToString()+TEXT(" retains bind scale"), Hip.Z>89. && Hip.Z<105.);
            for (const TCHAR* Limb : {TEXT("foot_l"),TEXT("foot_r"),TEXT("hand_l"),TEXT("hand_r")})
            {
                const FName Effector(*FString::Printf(TEXT("ik_%s"), Limb));
                const double Drift = FVector::Distance(Sample(Clip,Limb), Sample(Clip,Effector));
                TestTrue(Label.ToString()+TEXT(" tracks ")+Effector.ToString(), Drift<1.);
            }
            if (Side==0)
            {
                const double Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Rest, Spine(Clip))));
                TestTrue(FString::Printf(TEXT("%s pitch %.2f degrees"), *Label.ToString(), Angle),
                         FMath::Abs(Angle-Angles[Stage])<1.);
            }
            else
            {
                const FVector Delta = Sample(Clip, TEXT("upperarm_l"))-Sample(Clip, TEXT("upperarm_r"));
                TestTrue(Label.ToString()+TEXT(" lowers inside shoulder"), Side*Delta.Z>10.);
            }
        }
    }
    for (const TCHAR* Name : {TEXT("Launch"), TEXT("Hover"), TEXT("Rise"), TEXT("Brake"),
                              TEXT("Descend"), TEXT("Land"), TEXT("Impact")})
        ClipFor(Name);
    TestEqual(TEXT("Hover"), Choose(0.f,0.f,0.f,false), FName(TEXT("Hover")));
    TestEqual(TEXT("Climb"), Choose(0.f,13.f,0.f,false), FName(TEXT("Rise")));
    TestEqual(TEXT("Prepare for touchdown"), Choose(30.f,-10.f,0.f,true), FName(TEXT("Descend")));
    return true;
}
#endif
