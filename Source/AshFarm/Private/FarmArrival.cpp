#include "FarmPlayerController.h"
#include "FarmSeason.h"
#include "FarmTerminal.h"
#include "FarmVRRig.h"
#include "CitySupplyArt.h"
#include "CitySupplies.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

// The game thread owns all spawn / mesh work. Slate only paints the current
// frame and never loads content or touches the world during a paint pass.
class SFarmArrival final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFarmArrival) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&) { SetCanTick(false); }
    static constexpr double Duration=8.;
    double Start=0.;
    float Progress=0;
    bool bViewport=false;
    TArray<void (*)(AFarmPlayerController&)> Regions;
    int32 NextRegion=0;

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1280,1024); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
    {
        using Point=FVector2f;
        const Point Size=Geo.GetLocalSize();
        const float Scale=FMath::Min(Size.X/800.f,Size.Y/740.f);
        const Point Center=Size*.5f;
        const float Alpha=1.f-FMath::SmoothStep(.94f,1.f,Progress);
        const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
        auto Color=[Alpha](uint32 RGB)
        {
            FLinearColor C(FColor(RGB>>16,(RGB>>8)&255,RGB&255));
            C.A=Alpha;
            return C;
        };
        FSlateDrawElement::MakeBox(Out,Layer,Geo.ToPaintGeometry(),White,
            ESlateDrawEffect::None,Color(0x111C1C));
        auto Box=[&](float X,float Y,float W,float H,uint32 RGB)
        {
            FSlateDrawElement::MakeBox(Out,Layer+1,Geo.ToPaintGeometry(Point(W,H),
                FSlateLayoutTransform(Scale,Center+Point(X,Y)*Scale)),White,ESlateDrawEffect::None,Color(RGB));
        };
        auto Stroke=[&](TArray<Point> P,float Width,uint32 RGB)
        {
            for (auto& V:P) V=Center+V*Scale;
            FSlateDrawElement::MakeLines(Out,Layer+2,Geo.ToPaintGeometry(),MoveTemp(P),
                ESlateDrawEffect::None,Color(RGB),true,Width*Scale);
        };
        const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        auto Label=[&](const FString& S,float Y,int32 Height,uint32 RGB)
        {
            const auto Font=FCoreStyle::GetDefaultFontStyle("Bold",Height);
            const Point Extent=Measure->Measure(S,Font);
            FSlateDrawElement::MakeText(Out,Layer+3,Geo.ToPaintGeometry(Extent,
                FSlateLayoutTransform(Scale,Center+(Point(0,Y)-Extent*.5f)*Scale)),
                S,Font,ESlateDrawEffect::None,Color(RGB));
        };

        // A striped sun clears the horizon above two banks of planted rows.
        constexpr uint32 Amber=0xF2B361, Green=0x93B5A2, Muted=0x435856;
        const float Sun=-79.f-34.f*FMath::SmoothStep(0.f,.88f,Progress);
        for (int32 I=-5; I<=5; ++I)
        {
            const float H=I*6.f;
            if (Sun+H>-79.f) break;
            const float R=FMath::Sqrt(32.f*32.f-H*H);
            Box(-R,Sun+H,R*2,4,Amber);
        }
        Stroke({{-110,-74},{-76,-74},{-53,-88},{-24,-74},{31,-74},{62,-92},{86,-74},{110,-74}},2,Green);
        for (int32 I=0; I<4; ++I)
        {
            const float Offset=I*13.f;
            Stroke({{-79+Offset,-65},{-42+Offset,-42}},2,Muted);
            Stroke({{79-Offset,-65},{42-Offset,-42}},2,Muted);
        }
        Label(TEXT("ASH FARM"),-2,34,0xF4EAD3);
        Label(TEXT("G R E Y L I N E"),41,11,Green);
        Box(-132,85,264,3,Muted);
        Box(-132,85,264*FMath::Min(Progress/.94f,1.f),3,Amber);
        Label(FString::Printf(TEXT("Preparing farm   /   %02d s"),FMath::CeilToInt((1.f-Progress)*8.f)),114,13,0xAFC3BA);
        return Layer+3;
    }
};

void AFarmPlayerController::StartArrival()
{
    auto* Session=Cast<UGreylineInstance>(GetGameInstance());
    if (Arrival || !GetWorld()->GetGameViewport() || (Session && Session->bArrivalShown)) return;
    if (Session) Session->bArrivalShown=true;
    Arrival=SNew(SFarmArrival);
    DisableInput(this);
}

void AFarmPlayerController::PrepareRegion(void (*Install)(AFarmPlayerController&))
{
    if (Arrival) Arrival->Regions.Add(Install);
    else Install(*this);
}

bool AFarmPlayerController::TickArrival()
{
    auto* Viewport=GetWorld()->GetGameViewport();
    if (VRRig && !ArrivalPanel)
    {
        if (Arrival->bViewport && Viewport) Viewport->RemoveViewportWidgetContent(Arrival.ToSharedRef());
        Arrival->bViewport=false;
        ArrivalPanel=NewObject<UWidgetComponent>(GetPawn(),NAME_None,RF_Transient);
        ArrivalPanel->SetupAttachment(VRRig->Eyes);
        ArrivalPanel->SetRelativeTransform(FTransform(FRotator(0,180,0),FVector(65,0,0),FVector(.16)));
        ArrivalPanel->SetDrawSize(FVector2D(1280,1024));
        ArrivalPanel->SetBlendMode(EWidgetBlendMode::Transparent);
        ArrivalPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ArrivalPanel->SetGenerateOverlapEvents(false);
        ArrivalPanel->SetCanEverAffectNavigation(false);
        ArrivalPanel->SetWindowFocusable(false);
        ArrivalPanel->SetCastShadow(false);
        ArrivalPanel->SetOnlyOwnerSee(true);
        ArrivalPanel->SetSlateWidget(Arrival);
        ArrivalPanel->RegisterComponent();
    }
    else if (!VRRig && !Arrival->bViewport && Viewport)
    {
        Viewport->AddViewportWidgetContent(Arrival.ToSharedRef(),10000);
        Arrival->bViewport=true;
    }
    const double Now=FPlatformTime::Seconds();
    if (!Arrival->Start)
    {
        Arrival->Start=Now;
        UE_LOG(LogTemp,Display,TEXT("AshFarm arrival started (%s)"),ArrivalPanel ? TEXT("stereo") : TEXT("desktop"));
        return true;
    }

    const double Elapsed=Now-Arrival->Start;
    // Let the first frame present before doing any work. Spread the heavy
    // installs and first-use model builds out, even after a slow frame.
    if (VRRig && !VRRig->bSignsReady && GetWorld()->HasBegunPlay())
        VRRig->InstallStationSigns();
    else if (Arrival->NextRegion<Arrival->Regions.Num())
    {
        if (Elapsed>=.25+.65*Arrival->NextRegion)
            Arrival->Regions[Arrival->NextRegion++](*this);
    }
    else if (WarmSupplies.Num()<FCitySupplyInfo::FoodSlots)
    {
        if (Elapsed>=1.2+.32*WarmSupplies.Num())
            WarmSupplies.Add(CitySupplyArt::WarmFood(WarmSupplies.Num()));
    }
    else if (Elapsed>=SFarmArrival::Duration)
    {
        UE_LOG(LogTemp,Display,TEXT("AshFarm arrival ready after %.3fs (%d regions, %d supplies)"),
            Elapsed,Arrival->NextRegion,WarmSupplies.Num());
        RemoveArrival();
        OfferControls();
        return false;
    }
    const bool Ready=Arrival->NextRegion==Arrival->Regions.Num() && WarmSupplies.Num()==FCitySupplyInfo::FoodSlots;
    Arrival->Progress=FMath::Min(float(Elapsed/SFarmArrival::Duration),Ready?1.f:.93f);
    Arrival->Invalidate(EInvalidateWidgetReason::Paint);
    return true;
}

namespace
{
    constexpr auto ControlsSection = TEXT("AshFarm.Controls");
    const TCHAR* ControlsKey(bool bVR) { return bVR ? TEXT("TouchRead") : TEXT("DesktopRead"); }
}

void AFarmPlayerController::OfferControls()
{
    // Keep headset and desktop onboarding independent on a shared PC.
    bool bRead = false;
    GConfig->GetBool(ControlsSection, ControlsKey(IsFarmVR()), bRead, GGameUserSettingsIni);
    bFirstControls = !bRead && (VRRig || Terminal);
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    // The simulated Touch run always exercises a first launch, in memory only.
    if (FParse::Param(FCommandLine::Get(),TEXT("FarmVRProbe"))) bFirstControls = IsFarmVR();
#endif
    if (bFirstControls && !VRRig)
    {
        Terminal->Command("Help");
        UE_LOG(LogTemp, Display, TEXT("AshFarm desktop controls opened"));
    }
}

void AFarmPlayerController::AcknowledgeControls()
{
    // Losing focus, failing to place the panel and unloading Main are not acknowledgements.
    if (!bFirstControls) return;
    bFirstControls = false;
#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(),TEXT("FarmVRProbe"))) return;
#endif
    GConfig->SetBool(ControlsSection, ControlsKey(IsFarmVR()), true, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
    UE_LOG(LogTemp, Display, TEXT("AshFarm controls acknowledged (%s)"), ControlsKey(IsFarmVR()));
}

void AFarmPlayerController::RemoveArrival()
{
    if (!Arrival) return;
    if (Arrival->bViewport)
        if (auto* Viewport=GetWorld()->GetGameViewport()) Viewport->RemoveViewportWidgetContent(Arrival.ToSharedRef());
    if (ArrivalPanel)
    {
        ArrivalPanel->DestroyComponent();
        ArrivalPanel=nullptr;
    }
    Arrival.Reset();
    EnableInput(this);
}
