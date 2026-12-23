#include "FarmSeason.h"
#include "SeedLab.h"
#include "Farmstead.h"
#include "BasinAnimal.h"
#include "EclipseBasin.h"
#include "FarmGameMode.h"
#include "FarmPlayerController.h"
#include "GreylineRover.h"
#include "AshFarmInventorySubsystem.h"
#include "CombatSubsystem.h"
#include "CityInfected.h"
#include "CitySiege.h"
#include "TowerSerpent.h"
#include "NightWatch.h"
#include "FarmDisaster.h"
#include "FarmWeather.h"
#include "TradeStation.h"
#include "TradeSubsystem.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FeedbackContext.h"
#include "HAL/PlatformMisc.h"

#if PLATFORM_ANDROID
namespace
{
    void LimitQuestScenery(UWorld* World)
    {
        // Districts share a pivot at the farm. Use their real extents so the
        // nearest street stays visible even when its mesh centre is far away.
        struct FScenery
        {
            TWeakObjectPtr<UStaticMeshComponent> Part;
            FBox Extent;
            double Range;
        };
        TArray<FScenery> Scenery;
        for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
        {
            auto* Part = It->GetStaticMeshComponent();
            if (!Part || It->IsHidden() || !Part->IsVisible() || !Part->GetStaticMesh()) continue;
            const FString Name = Part->GetStaticMesh()->GetName();
            if (Name == TEXT("SM_NY_Erosion") || Name == TEXT("SM_NY_Dust"))
            {
                // These are city-wide decorative overlays, never the ground.
                Part->SetVisibility(false);
                continue;
            }
            if (!Name.StartsWith(TEXT("SM_NY_")) && !Name.StartsWith(TEXT("SM_Basin_")) &&
                Name != TEXT("SM_Scrub") && Name != TEXT("SM_Outcrops")) continue;
            const double Range = Name.StartsWith(TEXT("SM_NY_Fit_")) ? 1600. : 10500.;
            Scenery.Add({Part, Part->Bounds.GetBox(), Range});
        }
        if (Scenery.IsEmpty()) return;
        auto Refresh = [World, Scenery = MoveTemp(Scenery)]()
        {
            auto* Player = UGameplayStatics::GetPlayerPawn(World, 0);
            if (!Player) return;
            const FVector Eye = Player->GetActorLocation();
            for (const auto& Item : Scenery)
            {
                auto* Part = Item.Part.Get();
                if (!Part) continue;
                const double Range = Item.Range + (Part->IsVisible() ? 400. : 0.);
                const bool Visible = Item.Extent.ComputeSquaredDistanceToPoint(Eye) < FMath::Square(Range);
                if (Part->IsVisible() != Visible) Part->SetVisibility(Visible);
            }
        };
        Refresh();
        FTimerHandle Handle;
        World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(World, MoveTemp(Refresh)), .5f, true);
    }
}
#endif

bool AFarmLedger::PostBalanceDelta(int32 Delta)
{
    const int64 Next = static_cast<int64>(Balance) + Delta;
    if (!Delta || Next < 0 || Next > MAX_int32) return false;
    Balance = static_cast<int32>(Next);
    return true;
}

bool AFarmLedger::TrySpend(int32 Cost)
{
    if (Cost<=0 || !PostBalanceDelta(-Cost)) return false;
    Changed.Broadcast();
    return true;
}

bool AFarmLedger::AddFunds(int32 Amount)
{
    if (Amount<=0 || !PostBalanceDelta(Amount)) return false;
    Changed.Broadcast();
    return true;
}

void AFarmGameMode::StartPlay()
{
    auto* Session=Cast<UGreylineInstance>(GetGameInstance());
    auto* Stock=GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    if (Stock && Session && Session->bPlayed) Stock->ResetSeason();
    if (Session) Session->bPlayed=true;
    Deadline=FMath::Clamp(Deadline,1,365);
    Difficulty=FMath::Clamp(Difficulty,1,3);
    TargetProduce=FMath::Clamp(TargetProduce,1,10000)+2*(Difficulty-1);
    TargetFacilities=FMath::Clamp(TargetFacilities,0,50);
    DaySeconds=FMath::Clamp(DaySeconds,1.f,86400.f);
    Super::StartPlay();
    auto* PC=GetWorld()->GetFirstPlayerController();
    auto* Account=PC ? PC->GetPlayerState<AFarmLedger>() : nullptr;
    if (Account) Account->AddFunds(StartingCredits);
    ATradeStation::InstallAtWarehouse(GetWorld());
    if (UGameplayStatics::GetCurrentLevelName(this,true) == TEXT("Main"))
    {
        if (auto* Combat=GetWorld()->GetSubsystem<UCombatSubsystem>())
        {
            Combat->RegisterCombatResources();
            Combat->InstallMainCaches();
        }
        // ProductionField tags determine wildlife routes, sample sites and the rover bay.
        const bool bEstate=Farmstead::Install(GetWorld());
        ABasinAnimal::Populate(GetWorld());
        ASeedLab::Install(GetWorld(),bEstate);
        ACityInfectedDirector::Install(GetWorld());
        ANightWatch::Install(GetWorld(),bEstate);
        ACitySiegeDirector::Install(GetWorld());
#if PLATFORM_ANDROID
        LimitQuestScenery(GetWorld());
#endif
        if (auto* Local = Cast<AFarmPlayerController>(PC))
        {
            Local->Basin = GetWorld()->SpawnActor<AEclipseBasin>(AEclipseBasin::Origin, FRotator::ZeroRotator);
            Local->TowerSerpent=ATowerSerpent::Install(GetWorld());
            Local->RegisterRover(AGreylineRover::Install(GetWorld(),bEstate));
        }
    }
    if (auto* Market=GetWorld()->GetSubsystem<UTradeSubsystem>())
        Market->StartSeason(GetGameState<AFarmSeason>(),Account,Stock);
    if (auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>())
    {
        Hazards->Changed.AddUObject(this,&AFarmGameMode::Lighting);
        Hazards->StartSeason();
    }
    for(TActorIterator<AFarmWeatherVisuals> It(GetWorld());It;++It){WeatherVisuals=*It;break;}
    if(!WeatherVisuals.IsValid())if(auto* Visuals=GetWorld()->SpawnActor<AFarmWeatherVisuals>())WeatherVisuals=Visuals;
    if(WeatherVisuals.IsValid())
        if(const auto* Season=GetGameState<AFarmSeason>())WeatherVisuals->SetPrecipitation(FName(*Season->Weather));
    InitializeLighting();
    Lighting();
    Speed(Session ? Session->PreferredSpeed : 1);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(),TEXT("CombatProbe")))
    {
        GetWorldTimerManager().SetTimerForNextTick([this]()
        {
            if (auto* Probe=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController())) Probe->CombatProbe();
            FPlatformMisc::RequestExit(false);
        });
    }
#endif
}

void AFarmGameMode::InitializeLighting()
{
    // Only the city dust ribbons use this material. The farm and the
    // southern basin retain their original atmosphere at ground level.
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("GreylineDriftingSand"))) continue;
        auto* Mesh=It->GetStaticMeshComponent();
        if (Mesh && Mesh->GetNumMaterials()==1)
            WindblownSand=Mesh->CreateDynamicMaterialInstance(0);
        break;
    }
    for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
    {
        auto* Light=It->FindComponentByClass<UDirectionalLightComponent>();
        if (!Light || Light->Mobility!=EComponentMobility::Movable ||
            !Light->bAtmosphereSunLight || Light->AtmosphereSunLightIndex!=0) continue;
        Sun=Light;
        DawnYaw=Light->GetComponentRotation().Yaw;
        DayIntensity=Light->Intensity;
        DayColor=Light->GetLightColor();
        break;
    }
    if (!Sun.IsValid()) return;
    // Both atmosphere disks remain visible at dusk. Give the single forward
    // shading slot an unambiguous owner even while the moon is being created.
    Sun->SetForwardShadingPriority(1);
    if (TActorIterator<ASkyAtmosphere> It(GetWorld()); It)
    {
        Atmosphere=It->GetComponent();
        DaySkyLuminance=Atmosphere->SkyLuminanceFactor;
    }
    for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
    {
        auto* Light=It->GetLightComponent();
        if (!Light || Light->Mobility!=EComponentMobility::Movable) continue;
        Sky=Light;
        DaySkyIntensity=Light->Intensity;
        break;
    }
    // Sample the authored values only once. Weather always starts from this baseline.
    for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("GreylineDust"))) continue;
        auto* Fog=It->GetComponent();
        BasinFog=Fog;
        DayFogDensity=Fog->FogDensity;
        DayFogColor=Fog->FogInscatteringLuminance;
        DaySunScatter=Fog->DirectionalInscatteringLuminance;
        break;
    }
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    auto* MoonActor=GetWorld()->SpawnActor<ADirectionalLight>(Params);
    if (!MoonActor) return;
    auto* Light=CastChecked<UDirectionalLightComponent>(MoonActor->GetLightComponent());
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetAtmosphereSunLight(true);
    Light->SetAtmosphereSunLightIndex(1);
    Light->SetLightSourceAngle(3.2f);
    Light->SetAtmosphereSunDiskColorScale({.006f,.007f,.009f});
    Moon=Light;

    // The template dome draws disk 0 only. Let SkyAtmosphere draw both disks
    // behind the depth-tested ring mesh, without changing the saved level.
    if (BasinFog.IsValid() && Atmosphere.IsValid())
    {
        for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
        {
            const auto* Material=It->GetStaticMeshComponent()->GetMaterial(0);
            if (Material && Material->GetPathName()==TEXT("/Engine/EngineSky/M_SimpleSkyDome.M_SimpleSkyDome"))
                It->SetActorHiddenInGame(true);
        }
    }
}

void AFarmGameMode::Lighting()
{
    const auto* S=GetGameState<AFarmSeason>();
    if (!Sun.IsValid() || !S) return;
    SecondsSinceLighting=0;
    // One turn per day, with the opening sun already above the basin rim.
    // UE light rotations point along the incoming rays, away from the disk.
    const double Angle=(S->Minute+Remainder-720.0)*.25;
    const double Phase=FMath::DegreesToRadians(Angle);
    const float Arc=FMath::Cos(Phase);
    const float SunHeight=16.f+42.f*Arc;
    const float MoonHeight=8.f-34.f*Arc;
    const double Yaw=DawnYaw+81.0+Angle-9.0*FMath::Sin(Phase);
    const float Daylight=FMath::SmoothStep(0.f,16.f,SunHeight);
    const float Noon=FMath::SmoothStep(11.f,48.f,SunHeight);
    const float Twilight=Daylight*(1.f-Noon);
    const bool Morning=Angle<0;
    const FLinearColor Warm=Morning ? FLinearColor(1.f,.80f,.61f) : FLinearColor(1.f,.54f,.33f);
    const FLinearColor MoonColor(.43f,.58f,.82f);
    const bool Snowing=S->Weather==TEXT("Snow");
    const bool Raining=S->Weather==TEXT("Rain");
    const FLinearColor SunColor=FMath::Lerp(Warm,DayColor,Noon)*(Snowing?FLinearColor(.88f,.93f,1.f):FLinearColor::White);
    if(WeatherVisuals.IsValid())WeatherVisuals->SetPrecipitation(FName(*S->Weather));

    // Layer a temporary cast over today's lighting. Ending an event uses the
    // current hour and weather, including when it crossed midnight.
    const auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
    const FName Active=Hazards ? Hazards->GetActiveType() : NAME_None;
    FLinearColor Tint=FLinearColor::White;
    const bool Sandstorm=Active=="Sandstorm";
    if (Active=="AcidRain") Tint=FLinearColor(.68f,1.f,.82f);
    else if (Sandstorm) Tint=FLinearColor(1.f,.57f,.23f);
    else if (Active=="Radiation") Tint=FLinearColor(.84f,.68f,1.f);
    const float Weather=Raining?.78f:Snowing?.86f:S->Weather==TEXT("Clear")?1.f:.8f;
    const float Strength=DayIntensity*(Active.IsNone()?1.f:.72f);
    Sun->SetWorldRotation(FRotator(-SunHeight,Yaw,0));
    Sun->SetLightColor(SunColor*Tint);
    Sun->SetIntensity(Strength*Weather*Daylight*(.73f+.27f*Noon));
    if (auto* Light=Moon.Get())
    {
        Light->SetWorldRotation(FRotator(-MoonHeight,Yaw+180.0,0));
        Light->SetLightColor(MoonColor*Tint);
        Light->SetIntensity(Strength*.22f*(1.f-Daylight));
        // Water, glass and volumetric fog share the stronger of the two keys.
        const int32 Priority=Light->Intensity>Sun->Intensity ? 2 : 0;
        if (Light->ForwardShadingPriority!=Priority) Light->SetForwardShadingPriority(Priority);
    }
    // Keep the rings visible under the high sun. The real-time skylight
    // needs more fill when it captures the dimmer sky over the basin.
    if (auto* Air=Atmosphere.Get())
    {
        const auto DayScale=FMath::Lerp(FLinearColor::White,FLinearColor(.53f,.53f,.55f),Noon);
        const auto Scale=FMath::Lerp(FLinearColor(.92f,.63f,.43f),DayScale,Daylight);
        Air->SetSkyLuminanceFactor(DaySkyLuminance*Scale);
    }
    if (auto* Fill=Sky.Get())
        Fill->SetIntensity(DaySkyIntensity*(2.4f-1.4f*Daylight+.25f*Twilight));
    if (auto* Fog=BasinFog.Get())
    {
        const FLinearColor Horizon=Morning ? FLinearColor(.67f,.40f,.24f) : FLinearColor(.72f,.26f,.15f);
        const auto Dust=FMath::Lerp(FLinearColor(.035f,.055f,.096f),FMath::Lerp(Horizon,DayFogColor,Noon),Daylight);
        const auto Amber=FMath::Lerp(FLinearColor(.095f,.047f,.022f),FLinearColor(.87f,.41f,.12f),Daylight);
        const auto Scatter=FMath::Lerp(MoonColor*.08f,SunColor,Daylight);
        float City=0.f;
        float BasinAir=0.f;
        if (const auto* Pawn=UGameplayStatics::GetPlayerPawn(this,0))
        {
            const FVector P=Pawn->GetActorLocation();
            City=FMath::SmoothStep(5600.f,17500.f,float(P.Size2D()))*
                 FMath::SmoothStep(-34000.f,-17000.f,float(P.X));
            // The floor is 105 m below the farm. Keep a depth gradient across the three
            // landmarks without stacking the full windblown layer over the height fog.
            BasinAir=1.f-FMath::SmoothStep(32000.f,44900.f,float(FVector::Dist2D(P,AEclipseBasin::Origin)));
        }
        // The floor sits 105 m below the city fog datum. Let the three court
        // silhouettes separate across the basin, retaining haze on the rim.
        const float PrecipitationHaze=Raining?.18f:Snowing?.28f:0.f;
        Fog->SetFogDensity(DayFogDensity*(Sandstorm ? 5.f : (1.f+.24f*Twilight+PrecipitationHaze)*(1.f-.78f*BasinAir)));
        const auto Silt=FMath::Lerp(Dust,FLinearColor(.82f,.442f,.145f),City*Daylight*.68f);
        Fog->SetFogInscatteringColor(Sandstorm ? Amber : Silt*Tint);
        if (auto* Veil=WindblownSand.Get())
            Veil->SetScalarParameterValue(TEXT("Suspension"),(Sandstorm ? 1.9f : 1.f-.62f*BasinAir)*(.42f+.58f*Daylight));
        Fog->SetDirectionalInscatteringColor(DaySunScatter*Scatter*Tint);
    }
}

void AFarmGameMode::Speed(int32 N)
{
    auto* S=GetGameState<AFarmSeason>();
    if (!S || !S->Result.IsNone() || (N!=0 && N!=1 && N!=2 && N!=4)) return;
    UGameplayStatics::SetGamePaused(this,N==0);
    if (N)
    {
        UGameplayStatics::SetGlobalTimeDilation(this,N);
        if (auto* Session=Cast<UGreylineInstance>(GetGameInstance())) Session->PreferredSpeed=N;
    }
    Rate=N;
    S->Changed.Broadcast();
}

void AFarmGameMode::Tick(float Delta)
{
    Super::Tick(Delta);
    auto* S=GetGameState<AFarmSeason>();
    if (!S || Rate==0 || !S->Result.IsNone() || Delta<=0) return;
    Remainder+=Delta*1440.0/DaySeconds;
    // At 1x, 100 ms moves the disk about 0.01 degrees. Avoid invalidating
    // cached shadows every frame. Minute boundaries and hazards update immediately.
    // Four-times simulation still updates the sky at ten real-time samples per second.
    // A minute boundary below always bypasses the throttle, including disaster changes.
    SecondsSinceLighting+=Delta/FMath::Max(.001f,UGameplayStatics::GetGlobalTimeDilation(this));
    if (Remainder<1 && SecondsSinceLighting<.1f) return;
    const int32 Step=FMath::FloorToInt(Remainder);
    Remainder-=Step;
    auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
    // Fast-forward can cross both a trigger and its expiry within one frame.
    for (int32 I=0; I<Step && S->Result.IsNone() && Rate>0; ++I)
    {
        if (++S->Minute>=1440)
        {
            S->Minute=0;
            ++S->Day;
            if (S->Day>Deadline) break;
            S->SetWeather(FName(*(S->Day%3==1?FString(TEXT("Clear")):S->Day%3==2?FString(TEXT("Cloudy")):FString(TEXT("Overcast")))));
            S->DayChanged.Broadcast(S->Day);
        }
        if (Hazards) Hazards->AdvanceMinute(S->Day,S->Minute);
    }
    Lighting();
    if (Step>0) Evaluate();
}

void AFarmGameMode::Record(int32 Yield,int32 Builds,int32 Jobs)
{
    auto* S=GetGameState<AFarmSeason>();
    if (!S) return;
    // A harvest/build can settle the season inside the worker's final transaction.
    if (!S->Result.IsNone() && Jobs==1 && Yield==0 && Builds==0)
    {
        ++S->Jobs;
        S->Score+=5;
        if (auto* Session=Cast<UGreylineInstance>(GetGameInstance())) Session->PreviousScore=S->Score;
        S->Changed.Broadcast();
        return;
    }
    if (Rate==0 || !S->Result.IsNone()) return;
    S->Harvested+=Yield;
    S->Facilities+=Builds;
    S->Jobs+=Jobs;
    if (Yield>0)
        if (auto* PC=GetWorld()->GetFirstPlayerController())
            if (auto* Account=PC->GetPlayerState<AFarmLedger>()) ++Account->Deliveries;
    Evaluate();
}

void AFarmGameMode::Evaluate()
{
    auto* S=GetGameState<AFarmSeason>();
    if (!S || !S->Result.IsNone()) return;
    S->Score=10*S->Harvested+50*S->Facilities+5*S->Jobs;
    if (S->Day>Deadline) S->Result="Expired";
    else if (S->Harvested>=TargetProduce && S->Facilities>=TargetFacilities) S->Result="Recovered";
    if (!S->Result.IsNone())
    {
        Rate=0;
        if (auto* Hazards=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>()) Hazards->EndDisaster();
        if (auto* Session=Cast<UGreylineInstance>(GetGameInstance())) Session->PreviousScore=S->Score;
        UGameplayStatics::SetGamePaused(this,true);
    }
    S->Changed.Broadcast();
}

void AFarmGameMode::RestartSeason()
{
    UGameplayStatics::SetGamePaused(this,false);
    UGameplayStatics::SetGlobalTimeDilation(this,1.f);
    UGameplayStatics::OpenLevel(this,FName(*UGameplayStatics::GetCurrentLevelName(this,true)));
}
