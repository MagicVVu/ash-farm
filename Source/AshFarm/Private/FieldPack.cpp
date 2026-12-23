#include "FieldPack.h"

#include "CitySupplies.h"
#include "ExpeditionLoadout.h"
#include "FieldWeaponInfo.h"
#include "FarmPlayerController.h"
#include "Brushes/SlateNoResource.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateResourceHandle.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SCanvas.h"
#include "Widgets/SCompoundWidget.h"

namespace FieldPack
{
    using FPoint = FVector2f;
    // Greyline field paint, in sRGB.
    constexpr uint32 Ink=0x111C1C, Recess=0x1D2C2C, Edge=0x435856, Umber=0x2C403E;
    constexpr uint32 Cream=0xF4EAD3, Mist=0xAFC3BA, Amber=0xF2B361, Water=0x93CADA;
    constexpr uint32 Leaf=0xB5D198, Red=0xFB906B, Dim=0x79918C, Shade=0x101919;

    struct FCell { float X,Y,W,H; };
    constexpr FCell Weapon(int32 I) { return {22,101+130.f*I,258,122}; }
    constexpr FCell BuildTile{22,363,258,113};
    constexpr FCell Ration(int32 I) { return {302+96.f*(I%5),101+106.f*(I/5),90,100}; }
    constexpr FCell Aid{302,318,114,78};
    constexpr FCell Controls{610,60,166,38};
    constexpr FCell Choice(int32 I) { return {302+240.f*(I%2),101+128.f*(I/2),234,119}; }
    constexpr FCell Back=Choice(FieldWeapons::Count);
    static_assert(FCitySupplyInfo::FoodSlots==10);

    // Batch the complete surface, including its cut-paper item art, into one
    // untextured mesh. Labels stay native Slate text at the current DPI.
    struct FPaint
    {
        const FGeometry& Geo;
        FSlateWindowElementList& Out;
        int32 Layer;
        TArray<FSlateVertex> Verts;
        TArray<SlateIndex> Indices;
        TSharedRef<FSlateFontMeasure> Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
        FPoint Origin=FPoint::ZeroVector;
        float Scale=1.f;
        float Bright=1.f;

        static FColor Tone(uint32 RGB) { return FColor(RGB>>16,(RGB>>8)&255,RGB&255); }
        void Vertex(FPoint P,uint32 RGB)
        {
            FColor C=Tone(RGB);
            C.R=uint8(C.R*Bright); C.G=uint8(C.G*Bright); C.B=uint8(C.B*Bright);
            Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
                Geo.GetAccumulatedRenderTransform(), Origin+P*Scale, FPoint(.5f,.5f), C));
        }
        void Fan(int32 Start)
        {
            for (int32 I=Start+2; I<Verts.Num(); ++I)
            {
                Indices.Add(Start); Indices.Add(I-1); Indices.Add(I);
            }
        }
        void Cut(uint32 Color,std::initializer_list<FPoint> Points)
        {
            const int32 Start=Verts.Num();
            for (FPoint Point:Points) Vertex(Point,Color);
            Fan(Start);
        }
        void Box(float X,float Y,float W,float H,uint32 Color,uint32 Bottom=0)
        {
            const int32 Start=Verts.Num();
            Vertex({X,Y},Color); Vertex({X+W,Y},Color);
            Vertex({X+W,Y+H},Bottom?Bottom:Color); Vertex({X,Y+H},Bottom?Bottom:Color);
            Fan(Start);
        }
        void Oval(float X,float Y,float A,float B,uint32 Color)
        {
            const int32 Start=Verts.Num();
            for (int32 I=0; I<18; ++I)
            {
                const float Angle=I*(2.f*PI/18.f);
                Vertex({X+A*FMath::Cos(Angle),Y+B*FMath::Sin(Angle)},Color);
            }
            Fan(Start);
        }
        void Line(float X,float Y,float U,float V,float Width,uint32 Color)
        {
            const FPoint A(X,Y), B(U,V), D=FPoint(Y-V,U-X).GetSafeNormal()*(.5f*Width);
            Cut(Color,{A+D,B+D,B-D,A-D});
        }
        void Text(const FString& Label,float X,float Y,int32 Size,uint32 Tint,float Anchor=0.f,float Limit=800.f)
        {
            const auto Font=FCoreStyle::GetDefaultFontStyle("Bold",Size);
            const FPoint Extent=Measure->Measure(Label,Font);
            const float Zoom=FMath::Min(1.f,Limit/FMath::Max(1.f,Extent.X));
            const FPoint At(X-Anchor*Extent.X*Zoom,Y-.5f*Extent.Y*Zoom);
            FSlateDrawElement::MakeText(Out,Layer+1,Geo.ToPaintGeometry(Extent,FSlateLayoutTransform(Zoom,At)),
                Label,Font,ESlateDrawEffect::None,FLinearColor(Tone(Tint)));
        }
        void Tile(FCell C,bool Focused,bool Selected=false)
        {
            Box(C.X,C.Y,C.W,C.H,Focused?Amber:Selected?Water:Edge);
            Box(C.X+1,C.Y+1,C.W-2,C.H-2,Focused?0x495244:Selected?0x365553:Umber,Recess);
            if (Focused || Selected) Box(C.X,C.Y,4,C.H,Focused?Amber:Water);
        }
        void Gun(EFieldWeapon Kind,float X,float Y,float Zoom)
        {
            // All silhouettes share a 200 x 54 unit footprint and face right.
            Origin={X-100*Zoom,Y-27*Zoom}; Scale=Zoom;
            Bright=1.f;
            constexpr uint32 Gunmetal=0x80958E, Highlight=0xCED4BE, Grip=0x495E59, Copper=0xC98044;
            Oval(98,47,80,4,Recess);
            if (Kind==EFieldWeapon::Knife)
            {
                Cut(Highlight,{{79,16},{148,16},{183,22},{157,35},{79,35}});
                Cut(Gunmetal,{{79,29},{156,29},{183,22},{157,35},{79,35}});
                Box(89,20,53,3,Grip);
                for (int I=0;I<5;++I) Box(83+I*5,15,2,3,Recess);
                Box(64,9,10,33,Gunmetal); Box(67,9,4,33,Highlight);
                Box(16,17,48,17,Copper); Box(16,17,48,4,Amber);
                for (int I=0;I<6;++I) Line(21+7*I,34,25+7*I,17,3,Grip);
                Box(11,16,7,19,Highlight); Box(74,16,5,19,Grip);
            }
            else if (Kind==EFieldWeapon::Rifle)
            {
                Box(9,19,58,8,Gunmetal); Line(17,37,41,24,5,Gunmetal);
                Box(4,18,13,22,Highlight); Box(4,18,4,22,Grip);
                Cut(Gunmetal,{{58,26},{75,26},{66,47},{55,47}});
                Cut(Copper,{{85,27},{102,27},{112,46},{95,50}});
                Line(97,32,102,45,3,Amber);
                Box(52,14,59,17,Highlight); Box(52,24,59,7,Gunmetal);
                Box(65,16,26,5,Grip); Box(62,10,34,4,Gunmetal);
                Box(72,4,20,8,Grip); Box(66,3,9,10,Highlight); Box(90,2,10,10,Highlight);
                Box(109,15,50,13,Copper); Box(109,15,50,4,Amber);
                for (int I=0;I<6;++I) Box(114+7*I,20,4,5,Shade);
                Box(159,19,36,5,Gunmetal); Box(183,16,13,10,Highlight);
                Box(151,9,4,8,Highlight); Box(78,24,10,3,Amber);
            }
            else if (Kind==EFieldWeapon::Launcher)
            {
                Box(9,14,179,20,Gunmetal); Box(9,15,179,5,Highlight);
                for (int I:{4,178}) { Box(I,10,16,28,Copper); Box(I,10,5,28,Amber); }
                Box(37,13,40,22,Grip); Box(43,13,9,22,Amber);
                Box(86,6,40,9,Highlight); Box(91,4,24,8,Grip);
                Box(89,33,14,16,Highlight); Box(135,32,12,14,Gunmetal);
                Box(153,14,6,20,Grip); Box(120,22,16,4,Copper);
            }
            else if (Kind==EFieldWeapon::DesertEagle)
            {
                // Sloped slide, underlug and a short, flared grip.
                Cut(Gunmetal,{{65,19},{91,19},{81,50},{54,50}});
                Cut(Grip,{{67,23},{86,23},{79,46},{59,46}});
                for (int I=0;I<4;++I) Line(67-I*1.6f,28+I*5,82-I*1.6f,28+I*5,2,Recess);
                Oval(73,34,3,3,Copper);
                Box(53,47,29,4,Highlight);
                Line(84,32,102,32,3,Gunmetal); Line(102,32,105,20,3,Gunmetal);
                Line(94,21,91,28,3,Amber);
                Cut(Highlight,{{56,8},{78,6},{137,6},{148,11},{148,21},{55,21}});
                Box(54,16,94,6,Gunmetal); Box(104,22,40,3,Grip);
                Box(61,3,9,5,Grip); Box(136,3,5,5,Copper);
                for (int I=0;I<6;++I) Line(62+4*I,9,59+4*I,17,2,Grip);
                Box(94,10,41,2,Copper); Box(145,12,4,7,Shade);
            }
            else
            {
                Box(14,13,95,23,Gunmetal); Box(14,13,95,6,Highlight);
                Box(44,8,60,24,Highlight); Box(51,13,44,13,Grip);
                Box(56,17,34,5,Water); Box(20,19,10,11,Grip);
                Line(62,29,54,48,13,Gunmetal); Box(73,33,18,5,Copper);
                Box(107,16,70,12,Water);
                for (int I=0;I<5;++I) Box(113+13*I,10,7,25,Highlight);
                Box(174,6,17,12,Copper); Box(174,26,17,12,Copper);
                Box(179,9,15,4,Amber); Box(179,29,15,4,Amber);
            }
            Origin=FPoint::ZeroVector; Scale=Bright=1.f;
        }
        void Food(FName Id,float X,float Y,bool Available)
        {
            Origin={X-25,Y-25}; Bright=Available?1.f:.61f;
            Oval(25,45,18,3,Shade);
            constexpr uint32 DarkLeaf=0x589458, LightLeaf=0xC1DC75, Wheat=0xF9CC6B, Crust=0xC47C3F;
            if (Id=="Water")
            {
                Cut(Water,{{20,6},{30,6},{35,14},{35,42},{32,45},{18,45},{15,42},{15,14}});
                Box(19,2,12,6,0x467CA6); Box(15,17,20,17,0x367FA0);
                Box(17,14,3,27,0xBBE9EB); Box(17,36,16,2,0x68A4B9);
                Cut(Cream,{{22,27},{26,20},{30,27},{28,30},{24,30}});
            }
            else if (Id=="Food_Crackers")
            {
                Box(7,8,26,35,0xBA693B); Box(7,11,26,10,Cream);
                for (float U:{8,37}) for (int I=0;I<6;++I) Box(8+4*I,U,2,5,Amber);
                Box(13,24,18,4,Amber); Box(22,21,21,21,Crust);
                Box(23,19,21,21,Wheat);
                for (int A=0;A<3;++A) for (int B=0;B<3;++B) Box(27+5*A,23+5*B,2,2,Crust);
            }
            else if (Id=="Food_Apple")
            {
                Line(24,16,29,4,3,Amber);
                Cut(Leaf,{{26,10},{18,10},{12,3},{22,4}});
                Oval(31,28,13,16,0xB44736); Oval(20,28,14,16,0xDB5D43);
                Oval(27,23,14,10,0xDB5D43); Oval(16,21,4,5,0xFFB17E);
            }
            else if (Id=="Food_Bread")
            {
                Oval(25,30,22,12,Crust); Oval(25,25,22,13,Wheat);
                for (int I=0;I<3;++I) Line(18+9*I,14,13+9*I,24,4,Crust);
                Line(11,32,30,35,2,Cream);
            }
            else if (Id=="Food_Rice")
            {
                Line(25,24,39,3,2,Amber); Line(27,25,46,7,2,Amber);
                Oval(25,24,18,11,Cream); Box(17,40,16,4,Water);
                Cut(0x5891A8,{{4,24},{46,24},{40,35},{33,41},{17,41},{10,35}});
                Box(4,24,42,4,Water); Box(14,32,22,3,Cream);
            }
            else if (Id=="Crop_Carrot")
            {
                Cut(0xD57136,{{6,45},{17,16},{29,11},{39,22},{32,34}});
                Cut(0xFAA446,{{6,45},{17,16},{29,11},{34,16}});
                for (int I=0;I<3;++I) Line(17-3*I,20+7*I,22-3*I,24+7*I,2,Crust);
                for (FPoint End: {FPoint(30,2),FPoint(43,5),FPoint(48,18)}) Line(33,18,End.X,End.Y,5,Leaf);
            }
            else if (Id=="Crop_Cabbage")
            {
                Oval(25,26,21,19,DarkLeaf); Oval(22,22,16,15,Leaf);
                Cut(LightLeaf,{{7,22},{17,23},{28,32},{33,44},{15,41},{8,34}});
                Cut(0x81B860,{{15,42},{24,27},{44,17},{43,34},{33,43}});
                Line(21,42,38,26,2,LightLeaf); Line(32,30,32,24,2,LightLeaf);
                Line(12,16,23,24,2,DarkLeaf); Line(34,12,24,20,2,DarkLeaf);
            }
            else if (Id=="Crop_Potato")
            {
                Oval(30,20,16,13,Crust); Oval(21,31,17,12,0xE6B768);
                for (FPoint P:{FPoint(16,26),FPoint(29,21),FPoint(40,14),FPoint(25,35),FPoint(11,34)})
                    Oval(P.X,P.Y,2,1.5f,0xA9673D);
            }
            else if (Id=="Crop_Corn")
            {
                Oval(25,23,12,21,Crust);
                for (int I=0;I<4;++I) for (int J=0;J<5;++J)
                    Box(14+6*I,6+6*J,5,5,I==1?Cream:Wheat);
                Cut(DarkLeaf,{{10,16},{26,31},{29,46},{14,40}});
                Cut(Leaf,{{17,46},{23,33},{40,18},{37,39},{26,46}});
            }
            else
            {
                Line(25,20,22,4,4,Leaf); Line(24,18,37,5,5,DarkLeaf); Line(25,19,12,8,5,LightLeaf);
                Oval(25,28,17,13,0xB04064); Oval(22,25,11,8,0xE47285);
                Cut(0xB04064,{{19,38},{31,38},{22,48}});
            }
            Origin=FPoint::ZeroVector; Bright=1.f;
        }
    };

    class SFieldPack final : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFieldPack) {}
            SLATE_ARGUMENT(AFarmPlayerController*, Player)
            SLATE_ARGUMENT(bool, InVR)
        SLATE_END_ARGS()

        void Construct(const FArguments& Args)
        {
            Player=Args._Player;
            bVR=Args._InVR;
            SetCanTick(false);
            ForceVolatile(true);
            auto Canvas=SNew(SCanvas);
            ChildSlot[Canvas];
            // Keep actual buttons in the Slate hit grid. A lost controller or
            // a deferred release must not activate another button underneath.
            static const FButtonStyle Clear=FButtonStyle().SetNormal(FSlateNoResource())
                .SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource());
            auto Button=[&](FName Action,FCell Bounds,int32 Page=0)
            {
                Canvas->AddSlot().Position(FVector2D(Bounds.X,Bounds.Y)).Size(FVector2D(Bounds.W,Bounds.H))
                [
                    SNew(SButton).Tag(Action).ButtonStyle(&Clear).IsFocusable(false)
                    .Visibility_Lambda([this,Page]()
                    {
                        const bool Visible=Page==0 || (Page==1 ? EditSlot==INDEX_NONE : EditSlot!=INDEX_NONE);
                        return Visible ? EVisibility::Visible : EVisibility::Collapsed;
                    })
                    .ClickMethod(EButtonClickMethod::MouseDown)
                    .OnHovered(this,&SFieldPack::Enter,Action).OnUnhovered(this,&SFieldPack::Leave,Action)
                    .OnClicked(this,&SFieldPack::Activate,Action)
                ];
            };
            Button("PackA",Weapon(0));
            Button("PackB",Weapon(1));
            Button("Build",BuildTile);
            if (bVR) Button("Controls",Controls,1);
            for (int32 I=0; I<FCitySupplyInfo::FoodSlots; ++I)
                Button(FCitySupplyInfo::Food(I).Id,Ration(I),1);
            Button("Medkit",Aid,1);
            for (int32 I=0; I<FieldWeapons::Count; ++I) Button(FieldWeapons::List[I].Key,Choice(I),2);
            Button("Back",Back,2);
        }

        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(800,540); }

        virtual int32 OnPaint(const FPaintArgs& Args,const FGeometry& Geo,const FSlateRect& Clip,
            FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle& Style,bool Enabled) const override
        {
            auto* Kit=Player.IsValid()?Player->GetExpeditionLoadout():nullptr;
            if (!Kit) return Layer;
            FPaint P{Geo,Out,Layer,{},{}};
            P.Verts.Reserve(2600);
            P.Indices.Reserve(5200);
            Header(P,*Kit);
            Equipment(P,*Kit);
            if (EditSlot==INDEX_NONE) Supplies(P,*Kit);
            else Picker(P,*Kit);
            P.Box(22,491,754,1,Edge);
            P.Text(FeedbackUntil>FPlatformTime::Seconds()?Feedback:Hint(*Kit),22,514,13,Cream,0,536);
            P.Text(bVR?TEXT("Right grip   /   Close"):TEXT("RMB   /   Close"),776,514,12,Mist,1,205);
            FSlateDrawElement::MakeCustomVerts(Out,Layer,FSlateResourceHandle(),P.Verts,P.Indices,nullptr,0,0);
            return SCompoundWidget::OnPaint(Args,Geo,Clip,Out,Layer+2,Style,Enabled);
        }

    private:
        TWeakObjectPtr<AFarmPlayerController> Player;
        bool bVR=false;
        int32 EditSlot=INDEX_NONE;
        FName Hot;
        FString Feedback;
        double FeedbackUntil=0.;

        void Enter(FName Action) { Hot=Action; }
        void Leave(FName Action) { if (Hot==Action) Hot=NAME_None; }
        FReply Activate(FName Action)
        {
            auto* PC=Player.Get();
            // Reading is available even when the jetpack has suspended item use.
            if (PC && Action=="Controls")
            {
                PC->OpenPackControls();
                return FReply::Handled();
            }
            auto* Kit=PC?PC->GetExpeditionLoadout():nullptr;
            if (!Kit || PC->IsIncapacitated() || PC->IsDriving() || PC->IsJetpackActive() || PC->IsVaulting())
                return FReply::Handled();
            Feedback.Reset();
            if (Action=="PackA" || Action=="PackB")
            {
                const int32 Slot=Action=="PackB"?1:0;
                EditSlot=(Slot==EditSlot)?INDEX_NONE:Slot;
            }
            else if (Action=="Build")
            {
                EditSlot=INDEX_NONE;
                PC->OpenPackBuild();
                return FReply::Handled();
            }
            else if (EditSlot!=INDEX_NONE)
            {
                if (Action=="Back") EditSlot=INDEX_NONE;
                for (int32 I=0; I<FieldWeapons::Count; ++I)
                {
                    const auto& Weapon=FieldWeapons::List[I];
                    if (Action!=Weapon.Key) continue;
                    if (Kit->AssignSlot(EditSlot,EFieldWeapon(I)))
                    {
                        Feedback=FString::Printf(TEXT("Slot %s    /    %s"),EditSlot?TEXT("B"):TEXT("A"),Weapon.Label);
                        EditSlot=INDEX_NONE;
                    }
                    else Feedback=TEXT("Cannot change weapons right now.");
                    break;
                }
            }
            else if (Action=="Medkit")
            {
                Feedback=Kit->UseMedkit()?TEXT("Medkit used"):!Kit->GetMedkits()?TEXT("No medkits left"):
                    Kit->IsReloading()?TEXT("Finish reloading first"):TEXT("Health is full");
            }
            else if (const auto* Item=FCitySupplyInfo::FindFood(Action))
            {
                const bool Drink=Action=="Water";
                if (Kit->ConsumeProvision(Action))
                    Feedback=FString::Printf(TEXT("%s    /    %d left"),Item->Label,Kit->GetCarryQuantity(Action));
                else Feedback=!Kit->GetCarryQuantity(Action)?TEXT("None in the backpack"):Kit->IsReloading()?
                    TEXT("Finish reloading first"):Drink?TEXT("Fully hydrated"):TEXT("Already full");
            }
            FeedbackUntil=Feedback.IsEmpty()?0.:FPlatformTime::Seconds()+1.7;
            Invalidate(EInvalidateWidgetReason::Layout);
            return FReply::Handled();
        }

        FString Hint(const UExpeditionLoadoutComponent& Kit) const
        {
            if (Hot=="Controls") return TEXT("Open the Touch controller guide.");
            if (Hot=="Build") return TEXT("Choose a facility and check its material cost.");
            if (EditSlot!=INDEX_NONE) return TEXT("Choose a weapon. Picking the other slot swaps the pair.");
            if (Hot=="Medkit") return TEXT("Use a medkit    /    +40 health");
            if (const auto* Item=FCitySupplyInfo::FindFood(Hot))
            {
                const bool Drink=Hot=="Water";
                return FString::Printf(TEXT("%s %s    /    +%d %s"),Drink?TEXT("Drink"):TEXT("Eat"),Item->Label,
                    Item->Restore,Drink?TEXT("water"):TEXT("food"));
            }
            if (const auto* Item=FCitySupplyInfo::FindFood(Kit.GetHeldItem()))
                return FString::Printf(TEXT("In hand   %s x%d    /    Close for %s and %s"),Item->Label,
                    Kit.GetHeldCount(),bVR?TEXT("A"):TEXT("1"),bVR?TEXT("B"):TEXT("2"));
            return bVR?TEXT("Right trigger    /    Change a weapon or use a supply"):
                TEXT("Click a slot to change weapons or a supply to use it.");
        }

        static void Header(FPaint& P,const UExpeditionLoadoutComponent& Kit)
        {
            P.Box(0,0,800,540,Ink);
            P.Box(0,0,800,56,Recess,Ink);
            P.Box(22,57,754,1,Edge);
            P.Box(22,57,64,2,Amber);
            // Field pack stencil and the farm sleeve's wheat detail.
            P.Box(33,10,14,6,Amber); P.Box(36,13,8,4,Ink);
            P.Box(26,16,28,28,Amber); P.Box(21,24,4,16,Amber); P.Box(55,24,4,16,Amber);
            P.Box(30,29,20,12,Ink); P.Box(32,31,16,8,Amber); P.Box(38,30,4,4,Ink);
            P.Line(40,17,40,27,2,Ink);
            for (float Y:{18.f,22.f})
                for (float S:{-1.f,1.f}) P.Line(40+5*S,Y,40,Y+3,2,Ink);
            P.Text(TEXT("BACKPACK"),72,29,21,Cream);
            auto Gauge=[&](float X,const TCHAR* Label,float Value,uint32 Paint)
            {
                if (Value<=Kit.LowNeed) Paint=Red;
                P.Text(Label,X,23,12,Mist,0,70);
                P.Text(FString::FromInt(FMath::CeilToInt(Value)),X+110,23,14,Paint,1,36);
                P.Box(X,39,110,4,Edge);
                P.Box(X,39,1.1f*Value,4,Paint);
            };
            Gauge(246,TEXT("Health"),Kit.GetHealth(),Leaf);
            Gauge(386,TEXT("Stamina"),Kit.GetStamina(),Cream);
            Gauge(526,TEXT("Food"),Kit.GetHunger(),Amber);
            Gauge(666,TEXT("Water"),Kit.GetThirst(),Water);
        }
        void Equipment(FPaint& P,const UExpeditionLoadoutComponent& Kit) const
        {
            P.Text(TEXT("WEAPON SLOTS"),22,79,13,Amber);
            for (int32 I=0; I<2; ++I)
            {
                const FCell C=Weapon(I);
                const EFieldWeapon Kind=Kit.GetSlotWeapon(I);
                const bool Active=!Kit.IsHolstered() && Kit.GetWeapon()==Kind;
                const bool Focus=Hot==(I?"PackB":"PackA") || EditSlot==I;
                P.Tile(C,Focus,Active);
                P.Box(34,C.Y+10,28,26,Focus?Amber:Active?Water:Cream);
                P.Text(I?TEXT("B"):TEXT("A"),48,C.Y+23,15,Ink,.5f);
                const auto& Info=FieldWeapons::Get(Kind);
                P.Text(Info.Label,73,C.Y+23,15,Cream,0,194);
                P.Gun(Kind,151,C.Y+68,1.f);
                const TCHAR* State=Active?TEXT("In hand"):Info.Type;
                P.Text(State,35,C.Y+105,11,Active?Water:Mist);
                P.Text(EditSlot==I?TEXT("Cancel"):TEXT("Change   >"),266,C.Y+105,12,Amber,1);
            }
            const bool Focus=Hot=="Build";
            P.Tile(BuildTile,Focus);
            P.Text(TEXT("Building materials"),36,386,13,Cream,0,168);
            P.Text(FString::FromInt(Kit.GetCarryQuantity("Materials")),266,386,19,Amber,1,60);
            P.Box(33,410,236,55,Focus?Cream:Amber);
            P.Line(72,451,99,424,6,Ink); P.Line(88,421,105,438,8,Ink);
            P.Line(89,422,80,425,5,Ink);
            P.Text(TEXT("Build"),168,437,16,Ink,.5f);
            P.Text(TEXT(">"),250,437,16,Ink,.5f);
        }
        void Picker(FPaint& P,const UExpeditionLoadoutComponent& Kit) const
        {
            P.Text(EditSlot?TEXT("ASSIGN TO SLOT B"):TEXT("ASSIGN TO SLOT A"),302,79,13,Amber);
            for (int32 I=0; I<FieldWeapons::Count; ++I)
            {
                const FCell C=Choice(I);
                const auto& Info=FieldWeapons::List[I];
                const bool Current=Kit.GetSlotWeapon(EditSlot)==EFieldWeapon(I);
                const bool SwapSlots=Kit.GetSlotWeapon(1-EditSlot)==EFieldWeapon(I);
                P.Tile(C,Hot==Info.Key,Current);
                P.Text(Info.Label,C.X+12,C.Y+20,15,Cream);
                P.Gun(EFieldWeapon(I),C.X+117,C.Y+59,.95f);
                P.Text(Current?TEXT("Assigned"):SwapSlots?TEXT("Swap slots"):TEXT("Assign"),
                    C.X+12,C.Y+100,13,Current?Water:Amber);
                P.Text(Info.Type,C.X+222,C.Y+100,12,Mist,1);
            }
            P.Tile(Back,Hot=="Back");
            P.Line(Back.X+34,Back.Y+48,Back.X+23,Back.Y+59,3,Amber);
            P.Line(Back.X+23,Back.Y+59,Back.X+34,Back.Y+70,3,Amber);
            P.Text(TEXT("Back to supplies"),Back.X+132,Back.Y+59,14,Cream,.5f);
        }
        void Supplies(FPaint& P,const UExpeditionLoadoutComponent& Kit) const
        {
            P.Text(TEXT("FOOD & WATER"),302,79,13,Amber);
            int32 Total=0;
            for (int32 I=0; I<FCitySupplyInfo::FoodSlots; ++I)
            {
                const auto& Item=FCitySupplyInfo::Food(I);
                const int32 N=Kit.GetCarryQuantity(Item.Id);
                Total+=N;
                const bool Focus=Item.Id==Hot;
                const FCell C=Ration(I);
                P.Tile(C,Focus);
                P.Text(Item.Label,C.X+45,C.Y+15,12,N?Cream:Mist,.5f,79);
                P.Food(Item.Id,C.X+45,C.Y+49,N>0);
                P.Text(FString::Printf(TEXT("x%d"),N),C.X+79,C.Y+85,13,N?Amber:Dim,1,68);
            }
            P.Text(FString::Printf(TEXT("%d packed"),Total),bVR?590:776,79,12,Mist,1);
            if (bVR)
            {
                P.Tile(Controls,Hot=="Controls");
                P.Text(TEXT("Controls   >"),693,79,14,Amber,.5f);
            }
            P.Tile(Aid,Hot=="Medkit");
            P.Box(311,344,22,6,Red); P.Box(319,336,6,22,Red);
            P.Text(TEXT("Medkit"),340,345,13,Cream);
            P.Text(FString::Printf(TEXT("x%d"),Kit.GetMedkits()),340,374,14,Amber);
            constexpr const TCHAR* AmmoIds[]={TEXT("Ammo_556"),TEXT("Ammo_Rocket"),TEXT("Ammo_50AE")};
            constexpr EFieldWeapon Guns[]={EFieldWeapon::Rifle,EFieldWeapon::Launcher,EFieldWeapon::DesertEagle};
            for (int I=0;I<int32(UE_ARRAY_COUNT(Guns));++I)
            {
                const float X=422+120.f*I;
                P.Box(X,318,114,78,Recess);
                const int Count=I==0?3:I==1?1:2;
                const float W=I==0?6:I==1?12:8;
                for (int J=0;J<Count;++J)
                {
                    const float U=X+20-Count*(W+2)*.5f+J*(W+2);
                    const float Top=I==2?347.f:342.f;
                    P.Box(U,Top,W,357-Top,Dim);
                    P.Cut(Amber,{{U,Top},{U+W*.5f,Top-(I==2?5.f:10.f)},{U+W,Top}});
                    P.Box(U,355,W,3,Amber);
                }
                P.Text(FieldWeapons::Get(Guns[I]).Type,X+38,345,13,Cream,0,72);
                const int32 N=Kit.GetCarryQuantity(AmmoIds[I]);
                P.Text(FString::Printf(TEXT("x%d"),N),X+38,374,14,N?Amber:Dim);
            }
            P.Box(302,404,474,72,Recess);
            P.Text(TEXT("Seeds"),312,440,12,Mist);
            constexpr const TCHAR* Seeds[]={TEXT("Seed_Carrot"),TEXT("Seed_Cabbage"),TEXT("Seed_Potato"),
                                            TEXT("Seed_Corn"),TEXT("Seed_Beet")};
            for (int32 I=0;I<int32(UE_ARRAY_COUNT(Seeds));++I)
            {
                const float X=395+65.f*I;
                P.Text(FCitySupplyInfo::Food(FCitySupplyInfo::Rations+I).Label,X,425,11,Mist,.5f,61);
                P.Text(FString::FromInt(Kit.GetCarryQuantity(Seeds[I])),X,454,13,Cream,.5f);
            }
            P.Box(692,414,1,52,Edge);
            P.Text(TEXT("Trophies"),734,425,11,Mist,.5f,72);
            P.Text(FString::FromInt(Kit.GetCarryQuantity("Maw_Trophy")),734,454,13,Cream,.5f);
        }
    };

    TSharedRef<SWidget> Build(AFarmPlayerController* PC,bool bVR)
    {
        return SNew(SFieldPack).Player(PC).InVR(bVR);
    }
}
