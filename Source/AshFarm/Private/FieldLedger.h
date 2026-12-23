#pragma once

#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"

namespace Greyline
{
    // Cut stencils based on the 04 sleeve patch. A 24-unit grid keeps the
    // small marks crisp on the wrist readout and the enlarged station signs.
    class SFieldMark final : public SLeafWidget
    {
    public:
        SLATE_BEGIN_ARGS(SFieldMark) : _Size(24.f), _Tint(FLinearColor::White) {}
            SLATE_ARGUMENT(float, Size)
            SLATE_ARGUMENT(FLinearColor, Tint)
            SLATE_ARGUMENT(FName, Symbol)
        SLATE_END_ARGS()
        void Construct(const FArguments& Args)
        {
            Size=Args._Size; Tint=Args._Tint; Symbol=Args._Symbol;
            SetVisibility(EVisibility::HitTestInvisible);
        }
        virtual FVector2D ComputeDesiredSize(float) const override
        {
            return FVector2D(Size*(Symbol=="Horizon"?3.8f:1.f),Size);
        }
        virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Out,
                              int32 Layer,const FWidgetStyle& W,bool) const override
        {
            const float S=Size/24.f;
            FLinearColor Paint=Tint;
            auto L=[&](TArray<FVector2f> P,float Weight=1.8f)
            {
                for (auto& Point : P) Point*=S;
                FSlateDrawElement::MakeLines(Out,Layer,G.ToPaintGeometry(),MoveTemp(P),ESlateDrawEffect::None,
                    Paint*W.GetColorAndOpacityTint(),true,FMath::Max(1.f,S*Weight));
            };
            if (Symbol=="Horizon")
            {
                // Engraved sunset, grain elevator, derelict skyline and the road to the farm.
                Paint=FColor::FromHex("EBA951");
                for (int I=-6;I<=4;++I)
                {
                    const float Y=I*.91f, X=FMath::Sqrt(33-Y*Y);
                    L({{59-X,9+Y},{59+X,9+Y}},.71f);
                }
                Paint=Tint;
                L({{1,18},{10,16},{28,16},{43,13},{52,14},{64,14},{83,17},{90,17}},.94f);
                L({{9,15},{9,12},{16,8},{23,12},{23,15},{23,6},{26,4},{29,6},{29,14}},.95f);
                L({{13,16},{13,12},{17,12},{17,16}},.75f);
                L({{33,13},{35,4},{37,13}},.81f);
                L({{35,5},{30,4},{32,2},{35,5},{36,0}},.94f);
                L({{35,5},{41,6},{38,8},{35,5},{34,10}},.91f);
                L({{38,12},{46,10},{51,12},{63,12},{67,10},{67,7},{70,6},{70,13},{72,13},{72,4},{74,5},{75,12},{78,12},{78,8},{81,8},{81,14},{87,15}},.65f);
                L({{5,22},{26,18},{43,16},{49,14}},.7f);
                L({{24,23},{46,16},{52,15},{43,23}},.76f);
                L({{54,16},{67,23}},.82f); L({{59,16},{81,22}},.88f);
            }
            else if (Symbol=="Stock" || Symbol=="Annex")
            {
                L({{2,7},{12,2},{22,7},{22,17},{12,22},{2,17},{2,7},{12,12},{22,7}});
                L({{12,12},{12,22}}); L({{7,5},{17,10},{17,14}});
            }
            else if (Symbol=="Build" || Symbol=="Upgrade")
            {
                L({{3,21},{1,19},{12,8},{16,12},{6,22},{3,21}});
                L({{6,6},{12,2},{16,3},{21,8},{18,11},{13,6},{6,6}});
            }
            else if (Symbol=="Crew")
            {
                L({{4,10},{5,5},{8,3},{12,3},{15,6},{16,10},{2,10}});
                L({{9,2},{9,7}}); L({{6,12},{8,16},{12,16},{14,12}});
                L({{2,22},{3,19},{7,17}}); L({{13,17},{17,19},{18,22}});
                L({{18,6},{21,9},{18,15},{22,18},{22,21}});
            }
            else if (Symbol=="Pack")
            {
                L({{4,21},{4,9},{7,5},{17,5},{20,9},{20,21},{4,21}});
                L({{9,5},{9,2},{15,2},{15,5}}); L({{8,9},{16,9}});
                L({{7,18},{7,13},{17,13},{17,18},{7,18}}); L({{12,13},{12,15}});
            }
            else if (Symbol=="Defense" || Symbol=="Advisory")
            {
                L({{2,19},{12,2},{22,19},{2,19}}); L({{12,8},{12,13}},2.3f); L({{12,14.5},{12,17}},2.3f);
            }
            else if (Symbol=="Wildlife" || Symbol=="Observe")
            {
                L({{5,18},{9,12},{14,12},{19,18},{18,21},{12,19},{6,21},{5,18}},2);
                L({{2,8},{4,13}},3.2f); L({{8,3},{9,9}},3.2f); L({{16,3},{15,9}},3.2f); L({{22,8},{20,13}},3.2f);
            }
            else if (Symbol=="Help")
            {
                L({{2,4},{8,4},{12,6},{16,4},{22,4},{22,19},{17,19},{12,21},{7,19},{2,19},{2,4}});
                L({{12,6},{12,21}}); L({{5,9},{9,10}}); L({{5,13},{9,14}});
            }
            else if (Symbol=="Water")
            {
                L({{12,2},{5,13},{5,17},{9,21},{15,21},{19,17},{19,13},{12,2}});
                L({{9,12},{8,15},{10,18}});
            }
            else if (Symbol=="Material")
            {
                L({{2,14},{12,4},{18,4},{22,8},{22,12},{12,22},{6,22},{2,18},{2,14},{8,14},{12,18},{12,22}});
                L({{8,14},{18,4}}); L({{6,17},{8,19}});
            }
            else if (Symbol=="Combat")
            {
                L({{12,2},{21,6},{20,15},{17,19},{12,22},{7,19},{4,15},{3,6},{12,2}}); L({{12,7},{12,17}},3); L({{7,12},{17,12}},3);
            }
            else if (Symbol=="Seed" || Symbol=="Plant")
            {
                L({{12,22},{12,12},{17,6},{22,5},{21,10},{18,13},{12,14}});
                L({{12,14},{4,10},{2,3},{8,5},{12,10}});
            }
            else if (Symbol=="Dwelling")
            {
                L({{1,12},{12,3},{23,12}}); L({{5,10},{5,21},{10,21},{10,15},{14,15},{14,21},{19,21},{19,10}});
            }
            else
            {
                L({{12,22},{12,2}},2);
                for (float Y : {3.f,8.f,13.f})
                {
                    L({{5,Y},{8,Y+4},{12,Y+6},{16,Y+4},{19,Y}},1.9f);
                }
                if (Symbol!="Harvest")
                {
                    L({{2,12},{2,17},{7,22}}); L({{22,12},{22,17},{17,22}});
                }
            }
            return Layer;
        }
    private:
        FName Symbol;
        FLinearColor Tint;
        float Size=24.f;
    };

    inline TSharedRef<SFieldMark> Mark(FName Key,float Size,FLinearColor Color)
    {
        return SNew(SFieldMark).Symbol(Key).Size(Size).Tint(Color);
    }
}
