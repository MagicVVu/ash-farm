#pragma once

#include "GameFramework/HUD.h"
#include "Engine/Engine.h"

// Flat stencil plates. Coordinates are local to each instrument, in design units.
namespace GreylineField
{
    inline const FLinearColor Ink(.007f,.013f,.013f,.92f), Slate(.019f,.031f,.031f,.97f),
        Paper(.896f,.807f,.617f), Aqua(.227f,.552f,.521f), Amber(.831f,.397f,.082f),
        Muted(.445f,.555f,.505f), Danger(1.f,.199f,.097f), Track(.075f,.11f,.107f),
        Leaf=FColor::FromHex("BCD592FF");

    struct FPlate
    {
        AHUD& Hud;
        float X, Y, Scale;

        void Block(float U,float V,float Width,float Height,FLinearColor Color) const
        {
            if (Width>0.f && Height>0.f)
                Hud.DrawRect(Color,X+U*Scale,Y+V*Scale,Width*Scale,Height*Scale);
        }

        void Stroke(float U,float V,float EndX,float EndY,float Weight,FLinearColor Color) const
        {
            Hud.DrawLine(X+U*Scale,Y+V*Scale,X+EndX*Scale,Y+EndY*Scale,Color,FMath::Max(1.f,Weight*Scale));
        }

        void Label(const FString& Caption,float U,float V,float Size,FLinearColor Color,float Anchor=0.f,float Limit=250.f) const
        {
            auto* Font=GEngine->GetLargeFont();
            float Width,Height;
            Hud.GetTextSize(Caption,Width,Height,Font,1.f);
            const float Magnification=Scale*FMath::Min(Size,Limit/FMath::Max(1.f,Width));
            Hud.DrawText(Caption,Color,X+U*Scale-Width*Magnification*Anchor,
                Y+V*Scale-Height*Magnification*.5f,Font,Magnification);
        }

        void Key(const FString& Caption,float U,float V,FLinearColor Color,float Width=17.f) const
        {
            Block(U,V,Width,16,Color);
            Label(Caption,U+Width*.5f,V+8,.91f,Ink,.5f,Width-3);
        }

        void Gauge(float U,float V,float Width,int32 Ticks,float Level,FLinearColor Color) const
        {
            if (Ticks<=0) return;
            const float Pitch=(Width+2.f)/Ticks;
            for (int32 I=0;I<Ticks;++I)
            {
                Block(U+Pitch*I,V,Pitch-2,4,Track);
                Block(U+Pitch*I,V,(Pitch-2)*FMath::Clamp(Level*Ticks-I,0.f,1.f),4,Color);
            }
        }

        // Condensed versions of the ledger's grain and water marks.
        void Wheat(float U,float V,FLinearColor Color) const
        {
            Stroke(U+7,V,U+7,V+17,2,Color);
            for (int I=0; I<3; ++I)
            {
                const float Top=V+1+4*I;
                Stroke(U+1,Top,U+7,Top+4,2,Color);
                Stroke(U+13,Top,U+7,Top+4,2,Color);
            }
        }

        void Drop(float U,float V,FLinearColor Color) const
        {
            for (int D : {-1,1})
            {
                Stroke(U+7,V,U+7+D*6,V+10,2,Color);
                Stroke(U+7+D*6,V+9,U+7+D*5,V+14,2,Color);
                Stroke(U+7+D*5,V+14,U+7,V+16,2,Color);
            }
            Stroke(U+4,V+10,U+5,V+13,1.6f,Color);
        }

        // Shared silhouettes for the belt and the equipment sheet. Facing right.
        void Stencil(int32 Slot,FLinearColor Paint,FLinearColor Accent) const
        {
            switch (Slot)
            {
                case 0:
                    Block(4,8,23,6,Accent);
                    for (int I=0;I<4;++I) Stroke(9+4*I,8,7+4*I,14,1.35f,Ink);
                    Block(25,4,3,13,Paint);
                    Block(28,7,26,8,Paint);
                    Stroke(51,11,65,9,5,Paint);
                    Stroke(49,13,66,8,2,Paint);
                    Block(32,9,17,1.5f,Track);
                    break;
                case 1:
                    Block(1,8,9,9,Paint);
                    Block(7,8,16,4,Paint);
                    Stroke(8,15,17,10,3,Paint);
                    Block(20,6,21,8,Paint);
                    Stroke(26,13,23,21,4,Paint);
                    Stroke(35,12,39,21,6,Accent);
                    Block(23,2,14,3,Paint);
                    Block(28,4,5,3,Paint);
                    Block(40,6,13,6,Accent);
                    for (int I=0;I<3;++I) Block(42+4*I,7,2,3,Ink);
                    Block(53,8,14,2,Paint);
                    Block(62,7,6,4,Paint);
                    break;
                case 2:
                    Block(1,4,6,14,Paint);
                    Block(7,6,55,10,Paint);
                    Block(62,4,5,14,Accent);
                    Block(15,6,12,10,Accent);
                    Block(32,2,12,4,Paint);
                    Block(29,15,5,7,Paint);
                    Block(46,14,4,7,Paint);
                    Block(50,7,2,8,Ink);
                    break;
                case 3:
                    Block(2,7,13,9,Paint);
                    Block(12,4,27,12,Paint);
                    Block(17,7,14,5,Ink);
                    Block(19,8,10,3,Accent);
                    Stroke(21,15,18,22,5,Paint);
                    Block(38,7,26,6,Accent);
                    for (int I=0;I<4;++I) Block(40+5*I,4,3,12,Paint);
                    Block(60,3,8,4,Paint);
                    Block(60,13,8,4,Paint);
                    break;
                case 4:
                    Block(14,4,39,7,Paint);
                    Block(16,2,4,2,Paint);
                    Block(48,2,3,2,Accent);
                    Block(36,11,15,2,Paint);
                    Stroke(24,10,20,21,9,Paint);
                    Stroke(24,11,21,20,5,Accent);
                    Block(27,15,9,2,Paint);
                    Block(34,11,2,6,Paint);
                    for (int I=0;I<4;++I) Stroke(18+3*I,5,17+3*I,9,1,Ink);
                    Block(35,6,15,1,Ink);
                    break;
                case 5:
                    for (int I=20;I<49;I+=10)
                    {
                        Block(I+2,2,3,6,Accent);
                        Block(I,7,7,10,Paint);
                        Block(I,18,7,2,Paint);
                    }
                    break;
                case 6:
                    Block(27,0,14,3,Accent);
                    Block(18,3,32,18,Paint);
                    Block(24,3,2,18,Accent);
                    Block(42,3,2,18,Accent);
                    Block(28,10,12,4,Ink);
                    Block(32,6,4,12,Ink);
                    break;
            }
        }
    };
}
