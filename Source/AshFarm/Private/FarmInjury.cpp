#include "FarmPlayerController.h"
#include "ExpeditionLoadout.h"
#include "FarmVRRig.h"
#include "Camera/CameraComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

// The visor and the desktop viewport paint the same injury timeline. Keep it
// independent of the camera fades used by lifts and room-scale wall protection.
class SFarmInjury final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFarmInjury) {}
    SLATE_END_ARGS()
    void Construct(const FArguments&)
    {
        SetCanTick(false);
        SetVisibility(EVisibility::HitTestInvisible);
    }
    float Flash=0.f, Remaining=0.f, Recovery=0.f;
    bool bVisor=false;

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(768,768); }
    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
    {
        using Point=FVector2f;
        const Point Size=Geo.GetLocalSize();
        const Point Center=Size*.5f;
        const float Scale=FMath::Min(Size.X,Size.Y)/800.f;
        if (Flash>0.f)
        {
            // The outer part of the head-attached plane lies beyond the lens.
            const float Strength=FMath::SmoothStep(0.f,1.f,Flash)*(bVisor?1.52f:1.f);
            auto Red=[Strength](float Alpha) { return FLinearColor(.88f,.006f,.002f,Strength*Alpha); };
            // Keep the sight picture readable while tinting the entire field.
            for (auto Axis : {Orient_Horizontal,Orient_Vertical})
            {
                FSlateDrawElement::MakeGradient(Out,Layer++,Geo.ToPaintGeometry(),
                    {{Point::ZeroVector,Red(.54f)},{Size*.17f,Red(.21f)},{Center,Red(.086f)},
                     {Size*.83f,Red(.21f)},{Size,Red(.54f)}},Axis);
            }
        }
        if (Remaining<=0.f && Recovery<=0.f) return Layer;

        // Allow time for the fall, then close in from the upper and lower edges.
        const float Elapsed=UExpeditionLoadoutComponent::DownDuration-Remaining;
        const float Opacity=Remaining>0.f?1.f:FMath::SmoothStep(0.f,1.f,Recovery);
        const float Close=FMath::SmoothStep(.52f,2.35f,Elapsed);
        const float Aperture=.49f-.48f*Close;
        auto Dark=[Opacity](float Alpha) { return FLinearColor(.004f,.009f,.009f,Opacity*Alpha); };
        const auto Shade=Dark(.92f);
        const auto Middle=Dark(FMath::Lerp(.04f,1.f,FMath::SmoothStep(.65f,bVisor?2.25f:2.55f,Elapsed)));
        FSlateDrawElement::MakeGradient(Out,Layer++,Geo.ToPaintGeometry(),
            {{Point::ZeroVector,Shade},{Size*(.5f-Aperture),Middle},{Size*(.5f+Aperture),Middle},{Size,Shade}},
            Orient_Horizontal);
        const float Signal=FMath::SmoothStep(1.08f,1.62f,Elapsed)*FMath::SmoothStep(0.f,.4f,Remaining);
        if (Signal<=0.f) return Layer;
        const FLinearColor Paper(.95f,.90f,.77f,Signal);
        const FLinearColor Alert(1.f,.16f,.085f,Signal);
        const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        auto Label=[&](const FString& Text,float Y,int32 Height,FLinearColor Tint)
        {
            const auto Font=FCoreStyle::GetDefaultFontStyle("Bold",Height);
            const Point Extent=Measure->Measure(Text,Font);
            FSlateDrawElement::MakeText(Out,Layer,Geo.ToPaintGeometry(Extent,
                FSlateLayoutTransform(Scale,Center+(Point(0,Y)-Extent*.5f)*Scale)),
                Text,Font,ESlateDrawEffect::None,Tint);
        };
        Label(TEXT("SIGNAL LOST"),-4,26,Paper);
        Label(FString::Printf(TEXT("Returning to base in %.1f s"),Remaining),36,15,Paper);

        // A last pulse flattens as the light runs out.
        const float Pulse=1.f-FMath::SmoothStep(1.85f,2.85f,Elapsed);
        TArray<Point> Wave={{-124,0},{-34,0},{-26,-5},{-20,0},{-9,0},{-5,8},{2,-23},
                             {8,12},{14,0},{23,0},{32,-5},{42,0},{124,0}};
        for (Point& P:Wave) P=Center+Point(P.X,P.Y*Pulse-54.f)*Scale;
        FSlateDrawElement::MakeLines(Out,Layer,Geo.ToPaintGeometry(),MoveTemp(Wave),
            ESlateDrawEffect::None,Alert,true,2.6f*Scale);
        return Layer;
    }
};

void AFarmPlayerController::TickInjury()
{
    const auto* Kit=GetExpeditionLoadout();
    if (!Kit || (Kit->GetDamageFlash()<=0.f && !Kit->IsDowned() && Kit->GetRecoveryFade()<=0.f))
    {
        if (Injury) RemoveInjury();
        return;
    }
    auto* Viewport=GetWorld()->GetGameViewport();
    if (!Viewport || !IsLocalPlayerController()) return;
    if (Injury && VRRig && !InjuryPanel) RemoveInjury();
    if (!Injury)
    {
        Injury=SNew(SFarmInjury);
        if (VRRig)
        {
            Injury->bVisor=true;
            InjuryPanel=NewObject<UWidgetComponent>(GetPawn(),NAME_None,RF_Transient);
            InjuryPanel->SetupAttachment(VRRig->Eyes);
            InjuryPanel->SetRelativeTransform(FTransform(FRotator(0,180,0),FVector(60,0,0),FVector(.25)));
            InjuryPanel->SetDrawSize(FVector2D(768,768));
            InjuryPanel->SetBlendMode(EWidgetBlendMode::Transparent);
            InjuryPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            InjuryPanel->SetGenerateOverlapEvents(false);
            InjuryPanel->SetCanEverAffectNavigation(false);
            InjuryPanel->SetWindowFocusable(false);
            InjuryPanel->SetCastShadow(false);
            InjuryPanel->SetOnlyOwnerSee(true);
            InjuryPanel->SetTranslucentSortPriority(100);
            InjuryPanel->SetSlateWidget(Injury);
            InjuryPanel->RegisterComponent();
        }
        else Viewport->AddViewportWidgetContent(Injury.ToSharedRef(),9000);
    }
    Injury->Flash=Kit->GetDamageFlash();
    Injury->Remaining=Kit->GetDownedRemaining();
    Injury->Recovery=Kit->GetRecoveryFade();
    Injury->Invalidate(EInvalidateWidgetReason::Paint);
}

void AFarmPlayerController::RemoveInjury()
{
    if (!Injury) return;
    if (InjuryPanel)
    {
        InjuryPanel->DestroyComponent();
        InjuryPanel=nullptr;
    }
    else if (auto* Viewport=GetWorld()->GetGameViewport())
        Viewport->RemoveViewportWidgetContent(Injury.ToSharedRef());
    Injury.Reset();
}
