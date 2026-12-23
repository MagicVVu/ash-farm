#pragma once

#include "MotorCoachwork.h"

namespace AshMotorArt
{
    // Expedition conversion for the imported Greyline 06. Every bracket and
    // lamp is in the body's local frame. No extra components or collision
    // shapes are needed, including on the suspension and Ackermann wheels.
    struct FRecoveryBody : FCoach
    {
        // Solid cut plate from a convex outline, with optional rolled edge.
        void Plate(int Paint,std::initializer_list<V> Outline,V Thickness,double Inset=1.)
        {
            V Centre=V::ZeroVector;
            for (const V& P : Outline) Centre+=P;
            const int Count=int(Outline.size());
            Centre/=double(Count);
            TArray<V,TInlineAllocator<10>> Face;
            for (const V& P : Outline) Face.Add(Centre+(P-Centre)*Inset+Thickness);
            Bridge(Paint,Outline.begin(),Face.GetData(),Count,Centre,Centre+Thickness);
        }

        void Rail(int Paint,std::initializer_list<V> Route,double R)
        {
            const V* P=Route.begin();
            for (int I=1;I<int(Route.size());++I)
            {
                const V Over=(P[I]-P[I-1]).GetSafeNormal()*(R*.24);
                Rod(Paint,P[I-1]-Over,P[I]+Over,R);
            }
        }

        void Nose()
        {
            // Swept skid wings flank the stock winch without screening the
            // number badge, fairlead, D rings or the four stock lamp banks.
            for (double D : {-1.,1.})
            {
                auto P=[D](double X,double Y,double H) { return V(X,D*Y,H); };
                const V Edge=P(0,1,0);
                Plate(Charcoal,{P(172,30,45),P(172,35,67),P(172,68,73),
                    P(172,81,60),P(172,64,49)},P(7,0,0),.91);
                Plate(Iron,{P(179,38,55),P(179,39,64),P(179,66,69),
                    P(179,74,62),P(179,62,55)},P(1.4,0,0),.96);
                for (double Y : {44.,51.,58.})
                    Rod(Tread,P(180,Y,60),P(181,Y,60),2.1,6);
                Rail(Charcoal,{P(155,91,71),P(166,84,68),P(176,71,69),P(177,36,72),
                    P(177,28,96),P(176,23,102),P(176,0,102)},3.7);
                Rail(Charcoal,{P(177,38,69),P(173,52,46),P(158,50,41)},3.4);
                Rod(Copper,P(177,35,75),P(177,31,87),4.1,12);
                Rod(Iron,P(176,14,102),P(176,18,102),4.25,12);
                Rod(Zinc,P(155,17,98),P(176,17,102),2.7,8);
                Panel(Charcoal,P(161,82,83),V(16,27,18),.85,P(-1,0,0));
                LampUnit(P(169,81,83),6.6,White);
                Rim(Copper,P(168,81,83),V::ForwardVector,8.1,7.4,2.45,16);
                Rail(Iron,{P(161,66,99),P(156,74,104),P(141,83,96)},2);
                Rod(Zinc,P(168,91,81),P(169,91,81),1.15,6);
                Panel(Lamp,P(168.8,91,85),V(1.1,2.9,6));
                Rod(Charcoal,P(174,46,84),P(172,65,84),1.75);
                Rod(Charcoal,P(172,65,84),P(160,72,98),1.75);
                Rod(Charcoal,P(174,46,84),P(172,36,81),1.75);
                // Recessed heat shedding fins down the sides of the cowl.
                Plate(Charcoal,{P(85,55,95),P(123,55,94),P(148,55,98),P(104,55,108),
                    P(85,55,108)},Edge*5,.88);
                for (int I=0;I<6;++I)
                {
                    const double X=95+I*6;
                    Rod(Iron,P(X,60,96),P(X-3,60,106-I*1.25),.98,6);
                }
            }
            // Split induction hood. Its top is kept below the depressed
            // driving sight line, even at full steering lock.
            Loft(Charcoal,{{V(68,0,111),17,3},{V(78,0,112),20,5.5},
                {V(108,0,111),28,7},{V(147,0,105),24,7},{V(155,0,102),17,4}},
                V::RightVector,V::UpVector,12,.42);
            Loft(Iron,{{V(78,0,116),8,2.3},{V(100,0,116),14,4},
                {V(134,0,111),13,4},{V(148,0,107),10,2}},V::RightVector,V::UpVector,12,.54);
            Panel(Tread,V(133,0,115.6),V(9,22,2),.94,V::ZeroVector,FRotator(-9,0,0));
            for (double Y : {-8.,-4.,0.,4.,8.})
                Panel(Zinc,V(133,Y,116.9),V(8,.8,.85),1.,V::ZeroVector,FRotator(-9,0,0));
            for (double D : {-1.,1.})
            {
                for (int I=0;I<3;++I)
                    Panel(Copper,V(107+7*I,19*D,118-.97*I),V(4,9,1.2),
                        .99,V::ZeroVector,FRotator(-8,10*D,0));
                Rod(Tread,V(111,32*D,107),V(112,32*D,114),3,12);
                Rod(Zinc,V(112,32*D,114),V(112,32*D,115),2.25,6);
                Rail(Iron,{V(112,32*D,114),V(125,37*D,113),V(145,38*D,101)},.7);
            }
        }

        void Arches(double D)
        {
            // Use the exact folds of truck.py. No new piece extends below
            // the original fenders into the turning or compression envelope.
            for (double X : {-116.,116.})
            {
                const V P[]={{X-49,D*98,66},{X-39,D*98,81},{X-22,D*98,90},
                    {X+23,D*98,90},{X+42,D*98,81},{X+50,D*98,70}};
                for (int I=0;I<5;++I)
                {
                    V A=P[I],B=P[I+1],E=(B-A).GetSafeNormal()*.36;
                    V W(0,-D*(I==2?28:26),0), Z(0,0,4.35);
                    Plate(Charcoal,{A+E+Z,B-E+Z,B-E+Z+W,A+E+Z+W},V(0,0,3.6),.96);
                    Rod(Iron,A+E+Z+V(0,D*2,1.7),B-E+Z+V(0,D*2,1.7),2.05,8);
                    if (I==2)
                    {
                        for (double U : {-14.,14.})
                        {
                            Rod(Zinc,V(X+U,D*94,97),V(X+U,D*94,98.8),1.45,6);
                            Rod(Tread,V(X+U,D*94,98.7),V(X+U,D*94,99),.62,6);
                        }
                    }
                    else if (I==1 || I==3)
                    {
                        const V Centre=(A+B)*.5+V(0,-D*11,8.08);
                        const V T=(B-A).GetSafeNormal()*2.1;
                        const V M(0,D*9,0);
                        for (double F : {-1.9,1.9})
                        {
                            const V C=Centre+T*F;
                            Plate(Copper,{C-T-M,C+T-M,C+T+M,C-T+M},V(0,0,.28));
                        }
                    }
                }
            }
        }


        void Side(double D)
        {
            auto P=[D](double X,double Y,double H) { return V(X,D*Y,H); };
            const V Edge=P(0,1,0);
            // Half-height ballistic door and a recessed hand pull. Leave
            // the original hip opening clear above the shoulder rail.
            Plate(Charcoal,{P(-51,72,85),P(32,72,59),P(65,72,93),
                P(53,72,114),P(-43,72,118),P(-53,72,110)},Edge*6,.94);
            Plate(Iron,{P(-45,78,88),P(26,78,67),P(57,78,94),
                P(50,78,107),P(-39,78,111)},Edge*3,.9);
            Plate(Tread,{P(-36,81,91),P(18,81,76),P(39,81,94),P(-29,81,102)},Edge*.9,.96);
            for (int I=0;I<3;++I)
            {
                const double X=11*I-15;
                Plate(I==2?Bone:Copper,{P(X-6,82,87-I*2),P(X,82,85-I*2),
                    P(X+11,82,99-I),P(X+5,82,100-I)},Edge*.55);
            }
            Rail(Iron,{P(-43,76,111),P(-39,85,111),P(-19,85,111),P(-15,76,111)},1.6);
            for (double X : {-42.,43.})
            {
                Rod(Zinc,P(X,79,103),P(X,82,103),1.4,6);
                Rod(Charcoal,P(X,70,43),P(X,92,43),2.9,8);
            }
            Rail(Charcoal,{P(-59,74,53),P(-51,92,43),P(50,92,43),P(64,72,55)},3.3);
            Rod(Copper,P(-17,92,43),P(23,92,43),3.55);
            Rail(Iron,{P(75,72,110),P(57,74,177),P(49,74,184),
                P(-41,74,184),P(-51,74,175),P(-56,74,111)},3);
            Rail(Charcoal,{P(-49,72,179),P(-80,72,174),P(-152,72,143),P(-158,72,123)},3.7);
            Rod(Iron,P(-80,72,174),P(-106,72,129),2.6);
            Rod(Copper,P(-120,72,157),P(-141,72,148),3.95);
            Rail(Charcoal,{P(-48,68,184),P(-39,68,197),P(34,68,197),P(44,68,184)},2.25);
            Panel(Charcoal,P(49,66,191),V(14,17,14));
            LampUnit(P(56,66,191),5.9,White);

            // Paired stamped fuel and water cans in a hanging cradle.
            const int Can=D>0 ? Oxblood : Olive;
            Panel(Charcoal,P(-132,84,101),V(43,23,5));
            Panel(Can,P(-132,86,121),V(36,18,38),.89,P(-2,0,0));
            Rail(Can,{P(-144,86,135),P(-142,86,145),P(-126,86,145),P(-121,86,136)},2.45);
            Rod(Tread,P(-119,86,137),P(-119,86,142),4.2,10);
            for (double F : {-1.,1.})
            {
                Rod(Can,P(-132+12*F,94.5,108),P(-132-12*F,94,133),1.7,8);
                Rod(Charcoal,P(-132+18*F,96,101),P(-132+18*F,96,127),2);
                Rod(Charcoal,P(-132+18*F,96,125),P(-132+18*F,72,125),2);
            }
            Panel(Hide,P(-132,96,122),V(36,2,6));
            Panel(Brass,P(-137,97,122),V(7,2,7));
            Panel(Hide,P(-137,98,122),V(4,1,4));
            // Tail uprights protect the original tailgate lettering.
            Plate(Charcoal,{P(-172,55,72),P(-172,77,67),P(-172,76,119),
                P(-172,69,131),P(-172,57,131)},P(-7,0,0),.91);
            for (int I=0;I<3;++I)
                Panel(I==2?int(Lamp):int(Red),P(-179,66,89+12*I),V(2,10,7));
            Rail(Iron,{P(-151,83,67),P(-174,83,65),P(-179,73,64),
                P(-179,37,63),P(-173,29,57)},3.3);
        }

        void Cab()
        {
            // Low-profile accessory instruments on the original dashboard.
            // The tilted faces look back up at the stock (1,-36,150) eye.
            // These are mechanical trim, not a second speed readout.
            const V Normal(-.83205,0,.5547), Up(.5547,0,.83205);
            const V Across=V::RightVector;
            Panel(Charcoal,V(51,-36,114.6),V(18,38,2.6),.92);
            for (double D : {-1.,1.})
            {
                const V C(47,-36+D*8.4,119);
                Rod(Tread,C-Normal*9,C,7.55,24,.93);
                Rim(Iron,C,Normal,7.2,6.15,2.1,28);
                Rim(Zinc,C+Normal*.9,Normal,6.47,6.02,.65,28);
                Rod(Charcoal,C,C+Normal*.4,6.1,24);
                auto Scale=[&](double Angle,double Radius,double Lift)
                {
                    return C+Normal*Lift+Radius*(Up*FMath::Cos(Angle)+Across*FMath::Sin(Angle));
                };
                for (int I=0;I<=20;++I)
                {
                    const double Angle=(I-10)*.215;
                    const bool Major=I%4==0;
                    Rod(I>=17 ? int(Lamp) : int(Major ? White : Ivory),
                        Scale(Angle,Major ? 4.04 : 4.87,.56),Scale(Angle,5.51,.56),
                        Major ? .23 : .13,6);
                }
                Rod(Copper,C+Normal*.82,Scale(D>0 ? .64 : -.41,4.72,.82),.34,8,.4);
                Rod(Zinc,C+Normal*.47,C+Normal*1.17,.86,10);
                Rod(Tread,C+Normal*1.17,C+Normal*1.25,.48,8);
                for (int I=-1;I<=1;++I)
                {
                    const V Marker=C+Normal*.58-Up*3.4+Across*(I*1.24);
                    Rod(I==1 ? Iron : Blue,Marker-Up*.55,Marker+Up*.55,.35,6);
                }
            }
            // Defroster slots, grip piping and recessed machine screws.
            for (double Y : {-36.,5.,42.})
            {
                Panel(Tread,V(62,Y,114.3),V(6,32,.78));
                for (int I=-1;I<=1;++I)
                    Rod(Iron,V(62+I*1.48,Y-14,114.75),V(62+I*1.48,Y+14,114.75),.42,6);
            }
            Rod(Tread,V(42,-64,114),V(42,64,114),.86,10);
            Rod(Copper,V(41.4,-64,114.43),V(41.4,64,114.43),.24,8);
            for (double Y : {-61.,-13.,24.,62.})
            {
                Rod(Iron,V(46,Y,114),V(46,Y,114.6),1.36,10);
                Rod(Tread,V(46,Y,114.58),V(46,Y,114.85),.75,6);
            }
            // Auxiliary electrical panel with a guarded master switch,
            // knurled rotary control and cable leading under the dash.
            Panel(Iron,V(50,3,114.7),V(17,27,2),.91);
            Panel(Tread,V(49,3,115.75),V(14,24,1),.94);
            for (double Y : {-7.,-2.,3.})
            {
                Rod(Zinc,V(48,Y,116),V(48,Y,117),1.31,8);
                Rod(Iron,V(48,Y,117),V(49,Y,119.8),.52,8);
                Rod(Y<0 ? Tread : Copper,V(49,Y,119.6),V(49.4,Y,120.55),.85,8);
                Panel(Y<0 ? Blue : Lamp,V(52,Y,116.5),V(1.15,2.4,.52));
            }
            Rail(Copper,{V(45,5.6,116),V(46,5.6,121),V(52,5.6,121),V(53,5.6,116)},.48);
            Rod(Iron,V(49,10,116),V(49,10,117),3,16);
            Rod(Tread,V(49,10,117),V(49,10,120),2.44,16);
            Rod(Ivory,V(49,10,120),V(50,8.45,120),.22,6);
            Rail(Tread,{V(44,12,115),V(41,13,115),V(39,16,112),V(39,16,109),V(43,16,105)},.76);
        }

        void LoadBed()
        {
            // Slung between the bed sides, above the stock cases and cans.
            Rod(Charcoal,V(-80,-72,174),V(-80,72,174),3.2);
            Rod(Iron,V(-152,-72,143),V(-152,72,143),2.75);
            Panel(Charcoal,V(-118,0,130),V(16,146,5));
            Draped(Waxed,V(-118,-61,146),V(-118,61,146),14,13,16);
            for (double D : {-1.,1.})
            {
                Rim(Hide,V(-118,D*37,146),V::RightVector,15,12,6,16);
                Rod(Hide,V(-132,D*37,149),V(-152,D*37,143),2,8);
                Panel(Brass,V(-133,D*37,148),V(2,7,6));
                Rod(Iron,V(-62,D*59,172),V(-62,D*72,177),1.8);
                Panel(Charcoal,V(-62,D*59,172),V(11,15,10));
                Panel(White,V(-68,D*59,172),V(1,11,5));
            }
            // Flexible whip at the rear corner opposite the stock beacon.
            Rod(Charcoal,V(-57,67,166),V(-58,67,193),2.7);
            Rod(Iron,V(-58,67,192),V(-68,67,232),.88,8,.48);
            Rod(Copper,V(-68,67,232),V(-69,67,236),1.3,8);
        }
    };
}
