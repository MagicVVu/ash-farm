#pragma once

#include "MotorCoachwork.h"

namespace TitanArt
{
    using V=FVector;

    // M_circuit_* assets are light functions. Use persistent surface emitters
    // for telegraphs and the eyes, pulsating fault lines for the finer veins.
    constexpr int AmberFault=AshMotorArt::Hide+1;
    constexpr int BlueFault=AmberFault+1;
    inline UMaterialInterface* Surface(int Index)
    {
        const TCHAR* Mat=nullptr;
        switch(Index)
        {
            case AshMotorArt::Blue: Mat=TEXT("aether"); break;
            case AshMotorArt::Lamp: Mat=TEXT("amber_arc"); break;
            case AmberFault: Mat=TEXT("fault_amber"); break;
            case BlueFault: Mat=TEXT("fault_cyan"); break;
            default: return AshMotorArt::CoachFinish(Index);
        }
        return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(
            TEXT("/Game/0_/Warehouse/Greyline/Materials/M_%s.M_%s"),Mat,Mat));
    }

    // Each piece is centred on its live joint, in centimetres. Curved lofts share
    // the tangent and UV construction used on the rover, including worn edges.
    struct FAnatomy : AshMotorArt::FCoach
    {
        const bool Air;
        const int Skin,Plate,Edge,Glow,Vein;
        UStaticMesh* FinishPart() { return Bake(Surface); }
        explicit FAnatomy(bool Flight) : Air(Flight), Skin(AshMotorArt::Charcoal),
            Plate(Air?AshMotorArt::Jade:AshMotorArt::Oxblood),
            Edge(Air?int(AshMotorArt::Zinc):int(AshMotorArt::Bone)), Glow(Air?AshMotorArt::Blue:AshMotorArt::Lamp),
            Vein(Air?BlueFault:AmberFault) {}

        // The same growth profile forms horn, muscle, claws and glowing seam.
        void Tendon(int Mat,V A,V Mid,V B,double R,double Flat=1.,double Tip=.07)
        {
            V U,T;
            (B-A).GetSafeNormal().FindBestAxisVectors(U,T);
            const V M=(Mid-(B+A)*.5)*.46;
            Loft(Mat,{{A,R*.64,R*Flat*.64},{A*.74+B*.26+M*.76,R,R*Flat},
                {(A+B)*.5+M,R*.87,R*.87*Flat},{A*.21+B*.79+M*.66,R*(.41+.49*Tip),R*Flat*(.41+.49*Tip)},
                {B,R*Tip,R*Flat*Tip}},U,T,R>25?10:6,Mat==Plate?.79:1.);
        }

        // Raise growth ridges normal to the horn, with an irregular profile
        // running from the dark keratin at its root into a worn ivory tip.
        void Horn(double S)
        {
            const V A(-21,97*S,66), B=Air?V(-262,222*S,312):V(221,239*S,189);
            const V Mid=Air?V(-94,176*S,253):V(63,211*S,76);
            V U,T;
            (B-A).GetSafeNormal().FindBestAxisVectors(U,T);
            const V M=(Mid-(B+A)*.5)*.46;
            auto Centre=[&](double Alpha)
            {
                return FMath::Lerp(A,B,Alpha)+M*(4.*Alpha*(1.-Alpha));
            };
            Loft(Edge,{{A,42,33},{Centre(.15),55,46},{Centre(.29),57,47},{Centre(.47),51,43},
                {Centre(.68),37,30},{Centre(.86),19,16},{B,2.,2.}},U,T,16);
            for (int I=0;I<9;++I)
            {
                const double H=.13+.065*I;
                const double R=I<3?57.+2.*I:62.-3.4*(I-2);
                const V P=Centre(H);
                const V Axis=(B-A).GetSafeNormal()*7.;
                Loft(I<2?Plate:Edge,{{P-Axis,R-5.,R*.73},{P,R+3.,R*.85},{P+Axis,R-4.,R*.73}},U,T,14);
            }
            Tendon(Vein,Centre(.21)+T*47.,Centre(.43)+T*49.,Centre(.77)+T*23.,5.);
        }

        void Crack(V A,V B,V C,V D,double Radius)
        {
            Rod(Vein,A,B,Radius,5,.94);
            Rod(Vein,B,C,Radius*.94,5,.67);
            Rod(Vein,C,D,Radius*.66,5,.14);
            Rod(Vein,C,C+(C-B)*.5+(A-B)*.45,Radius*.47,5,.13);
        }

        UStaticMesh* Trunk()
        {
            Loft(Skin,{{{0,0,-106},66,108},{{-6,0,-33},129,182},{{0,0,71},109,151},
                {{0,0,157},103,132},{{-11,0,289},154,214},{{-26,0,407},177,286},
                {{-28,0,487},151,267},{{-14,0,546},96,161},{{61,0,624},89,95}},
                V::ForwardVector,V::RightVector,20);
            for (double S:{-1.,1.})
            {
                Tendon(Plate,{108,37*S,298},{204,121*S,401},{52,285*S,480},86,1.21,.36);
                Tendon(Edge,{132,23*S,417},{169,125*S,512},{34,323*S,493},33,.76);
                Tendon(Glow,{173,15*S,342},{245,96*S,417},{153,212*S,476},11);
                Crack({174,24*S,372},{212,89*S,392},{185,136*S,424},{131,229*S,466},9);
                Tendon(Edge,{152,35*S,419},{234,109*S,496},{71,258*S,495},15);
                Tendon(Plate,{131,24*S,252},{146,54*S,321},{189,43*S,369},31);
                Tendon(Glow,{123,8*S,254},{163,43*S,281},{172,31*S,341},8);
                Tendon(Plate,{-107,49*S,245},{-231,123*S,455},{-18,237*S,499},90,1.);
                Tendon(Plate,{12,115*S,81},{14,203*S,21},{-50,235*S,-133},62);
                for (int J=0;J<4;++J)
                {
                    const double Z=75.+63.*J;
                    const double X=88.+12.*J;
                    Tendon(Plate,{X,16*S,Z},{X+35,84*S,Z+4},{14,(134+J*26)*S,Z+66},34,.97,.34);
                    Tendon(Glow,{X,12*S,Z-14},{X+29,83*S,Z-30},{4,(140+J*25)*S,Z+37},7);
                    const V Base(-99.-18*J,59*S,133.+98*J);
                    Tendon(Plate,Base,Base+V(-133,14*S,11),Base+V(-139.-31*J,48*S,82.+J*48),44,1.33);
                    Tendon(Glow,Base+V(0,42*S,0),Base+V(-123,83*S,10),Base+V(-127.-26*J,58*S,77.+J*39),13);
                    Crack(Base+V(-37,58*S,3),Base+V(-85,70*S,36),Base+V(-97,66*S,32),
                        Base+V(-133.-22*J,48*S,89.+J*28),9);
                    Tendon(Plate,Base+V(14,40*S,8),Base+V(-17,81*S,-33),Base+V(4,93*S,-89),33,.86);
                }
            }
            Tendon(Glow,{-118,0,65},{-261,0,318},{-129,0,538},18);
            for (int J=0;J<6;++J)
            {
                const V P(-100.-12*J,0,117.+74*J);
                Tendon(Edge,P,P+V(-150,0,32),P+V(-167.-21*J,0,83.+26*J),41,.64);
                for (double S:{-1.,1.})
                    Tendon(Glow,P+V(0,26*S,0),P+V(-162,48*S,32),P+V(-165.-20*J,4*S,80.+26*J),9.);
            }
            return FinishPart();
        }

        UStaticMesh* Skull()
        {
            Loft(Skin,{{{-132,0,-3},42,53},{{-59,0,33},109,118},{{40,0,27},104,108},
                {{114,0,3},82,73},{{158,0,-18},58,37}},V::RightVector,V::UpVector,16,.77);
            for (double S:{-1.,1.})
            {
                // The flier has a backward rake and a split crown. The breaker
                // faces its horns forwards and has a broad reinforced forehead.
                Tendon(Plate,{99,47*S,42},{-9,120*S,147},{-172,131*S,101},68,.88);
                Horn(S);
                Tendon(Plate,{164,11*S,27},{146,71*S,58},{-37,160*S,94},39,.72);
                Tendon(Skin,{168,18*S,7},{162,82*S,22},{57,121*S,47},24,.90);
                Tendon(Glow,{183,22*S,7},{173,86*S,22},{79,127*S,42},18,.77,.15);
                Tendon(Skin,{175,56*S,6},{177,56*S,19},{176,56*S,30},4);
                Tendon(Plate,{150,42*S,-15},{149,107*S,-1},{47,132*S,15},16);
                Crack({142,69*S,50},{121,88*S,75},{86,98*S,81},{23,139*S,110},7);
                Tendon(Plate,{144,43*S,-27},{89,131*S,-44},{-83,146*S,-119},43,.65);
                Tendon(Glow,{129,65*S,-26},{55,144*S,-25},{-74,143*S,-102},6);
                Tendon(Edge,{117,67*S,-42},{157,84*S,-69},{139,78*S,-123},19);
                for (int J=0;J<5;++J)
                {
                    const V P(149.-3*J,S*(7.+11*J),-47);
                    Tendon(Edge,P,P+V(7,0,-18),P+V(-3,0,-31.-J*3),8);
                }
            }
            Tendon(Plate,{151,0,12},{133,0,166},{-118,0,Air?260.:124.},64,.80);
            Tendon(Vein,{173,0,14},{176,0,106},{20,0,157},10);
            return FinishPart();
        }

        UStaticMesh* Mandible()
        {
            Loft(Plate,{{{0,0,0},78,36},{{52,0,-13},85,44},{{134,0,-22},64,36},{{165,0,-23},31,22}});
            for (double S:{-1.,1.})
            {
                Tendon(Edge,{80,63*S,-19},{164,105*S,-23},{190,84*S,49},22);
                Tendon(Glow,{53,69*S,-11},{123,79*S,-21},{164,35*S,-21},8);
            }
            return FinishPart();
        }

        UStaticMesh* Arm(double S)
        {
            Draped(Skin,{0,0,5},{17,78*S,-302},105,70);
            Tendon(Skin,{57,0,-45},{137,64*S,-162},{45,79*S,-309},73,1.,.37);
            Tendon(Plate,{65,-18*S,-80},{0,89*S,107},{-137,124*S,-126},127,1.);
            for (int J=0;J<3;++J)
            {
                const V P(62.-76*J,54*S,24.-17*J);
                Tendon(Plate,P,P+V(-30,122*S,31),P+V(-52.-43*J,197*S,109.+31*J),55,1.31);
                Tendon(Glow,P+V(38,19*S,-16),P+V(29,133*S,-13),P+V(-53.-43*J,185*S,96.+29*J),12);
            }
            Tendon(Edge,{40,134*S,-39},{-51,161*S,-132},{-127,131*S,-289},46);
            Tendon(Plate,{83,86*S,-56},{89,142*S,-134},{17,143*S,-243},42);
            Crack({62,152*S,-86},{46,164*S,-114},{65,152*S,-141},{23,150*S,-216},9.);
            for (int J=0;J<3;++J)
            {
                const V P(66.-25*J,(108.+23*J)*S,-163.-13*J);
                Tendon(Plate,P,P+V(8,24*S,-55),P+V(-10,4*S,-103),22);
            }
            return FinishPart();
        }

        UStaticMesh* Fist(double S)
        {
            Draped(Skin,{0,0,15},{98,0,-308},93,79);
            Tendon(Plate,{-97,20*S,88},{-42,123*S,-162},{91,65*S,-331},95,.93,.42);
            Tendon(Glow,{-39,91*S,-11},{-23,187*S,-150},{88,91*S,-303},14);
            for (int J=0;J<3;++J)
            {
                const V P(-49.+28*J,43*S,-70.-68*J);
                Tendon(Plate,P,P+V(-86,70*S,8),P+V(-147,85*S,103),47);
            }
            for (int J=0;J<3;++J)
            {
                const V P(-71.+48*J,(134.-14*J)*S,-26.-88*J);
                Tendon(Plate,P+V(82,-26*S,18),P+V(-12,73*S,11),P+V(-99,-13*S,-32),31,.81);
                Tendon(Edge,P+V(63,-16*S,3),P+V(-17,78*S,-8),P+V(-97,-24*S,-58),11);
                Crack(P+V(49,19*S,-2),P+V(23,39*S,-11),P+V(6,42*S,-7),P+V(-77,11*S,-47),7.);
            }
            const double R=Air?66.:111.;
            Draped(Plate,{83,0,-262},{136,0,-367},R,R*.83);
            for (int J=0;J<4;++J)
            {
                const V P(125.+R*.45,S*(J-1.5)*R*.46,-312.-9*J);
                Tendon(Plate,P+V(-41,0,70),P+V(32,0,48),P+V(23,0,-56),R*.256);
                Tendon(Glow,P+V(-8,0,45),P+V(46,0,21),P+V(29,0,-33),R*.062);
                Tendon(Skin,P,P+V(74,0,-46),P+V(12,0,-89),R*.29,.96,.78);
                Tendon(Edge,P+V(37,0,-57),P+V(32,0,-113),P+(Air?V(-16,0,-193):V(-66,0,-86)),R*.24);
            }
            Tendon(Edge,{98,-77*S,-276},{191,-123*S,-286},{203,-61*S,-371},39);
            return FinishPart();
        }

        UStaticMesh* Thigh(double S)
        {
            Draped(Skin,{0,0,19},{68,38*S,-287},109,82);
            Tendon(Plate,{43,69*S,9},{109,155*S,-157},{71,98*S,-292},72,1.);
            Tendon(Skin,{73,-24*S,5},{174,-16*S,-126},{93,15*S,-276},63);
            return FinishPart();
        }

        UStaticMesh* Shin(double S)
        {
            Draped(Skin,{0,0,15},{-52,13*S,-280},79,59);
            Tendon(Plate,{71,0,102},{117,0,-32},{-2,0,-255},83,.81);
            Tendon(Plate,{-74,51*S,-11},{0,163*S,42},{95,64*S,-33},41);
            Tendon(Edge,{-53,94*S,-13},{27,151*S,35},{84,66*S,-33},17);
            Crack({-68,77*S,7},{-32,97*S,-29},{-46,91*S,-54},{1,74*S,-118},7.);
            Tendon(Glow,{87,55*S,61},{104,63*S,-39},{4,33*S,-230},11);
            Tendon(Plate,{-91,0,-61},{-202,30*S,-88},{-103,25*S,-247},58);
            Loft(Plate,{{{-15,0,-341},126,99},{{-17,0,-307},132,104},{{-46,0,-252},94,82},{{-52,2*S,-211},62,55}},
                V::ForwardVector,V::RightVector,14);
            for (double J:{-1.,0.,1.})
                Tendon(Edge,{29,58*J,-299},{126,76*J,-257},{205.-28*J*J,99*J,-341},36);
            return FinishPart();
        }

        // The lightning spans local +/-500. Scale only its longitudinal
        // extent to meet the locked target as the sail drifts overhead.
        UStaticMesh* WarningBand()
        {
            for (int I=0; I<32; ++I)
            {
                const FRotator Rot(0,I*11.25,0);
                Panel(Glow,Rot.Vector()*100.,V(4.5,15.5,5.),1.,V::ZeroVector,Rot);
                if (I%4==0) Panel(Glow,Rot.Vector()*91.,V(8,2.5,5.),1.,V::ZeroVector,Rot);
            }
            return FinishPart();
        }

        UStaticMesh* Lightning()
        {
            FRandomStream Pattern(1942);
            V Root(0,0,-500);
            for (int J=1;J<=19;++J)
            {
                const V Node=J==19?V(0,0,500):V(Pattern.FRandRange(-57.f,57.f),
                    Pattern.FRandRange(-63.f,63.f),-500.+1000.*J/19.);
                Rod(Glow,Root,Node,15.,7,.68);
                if ((J%3)==0 && J<17)
                {
                    V Branch=Root;
                    const V Arc=FRotator(39.,131.*J,0).Vector()*77.;
                    for (int K=0;K<5;++K)
                    {
                        const V Next=Branch+Arc+V(Pattern.FRandRange(-42.f,42.f),Pattern.FRandRange(-42.f,42.f),3.);
                        Rod(Glow,Branch,Next,7.-K,5,.55);
                        Branch=Next;
                    }
                }
                Root=Node;
            }
            return FinishPart();
        }

        UStaticMesh* Sail(double S,bool Outer)
        {
            // Membrane panels arch between metacarpals. Opposed windings keep
            // the ventral surface visible with single-sided opaque materials.
            const V A(0,0,0);
            const V B=Outer?V(31,729*S,99):V(-71,650*S,266);
            const V C=Outer?V(-297,562*S,-373):V(-309,650*S,-271);
            const V D=Outer?V(-238,0,-537):V(-213,0,-320);
            const V Points[]={D,C,(B+C)*.5+V(74,103*S,-9),B};
            for (int J=0;J<3;++J)
            {
                const V End=Points[J], Next=Points[J+1];
                Tendon(Edge,A,End*.57+V(4,0,82),End,32,.68);
                Tendon(Glow,A+V(14,0,-8),End*.57+V(18,0,77),End+V(9,0,0),13);
                auto At=[&](double T,double H)
                {
                    const double W=4.*H*(1.-H);
                    return FMath::Lerp(End,Next,H)*T+V(-77*W*T,0,49*T*(1.-T)-35*W*T);
                };
                auto Both=[&](V X,V Y,V Z)
                {
                    const V Normal=V::CrossProduct(Y-X,Z-X).GetSafeNormal();
                    Tri(Plate,X,Y,Z,X+Normal);
                    Tri(Plate,X,Y,Z,X-Normal);
                };
                for (int K=0;K<6;++K)
                {
                    const V RimPoint=At(1.,K/6.);
                    const V Seam=At(1.,(K+1)/6.);
                    Both(A,RimPoint,Seam);
                    if (K%2==1) Tendon(Vein,A,RimPoint*.5+V(36,0,0),RimPoint,6.);
                    Rod(Skin,RimPoint,Seam,7,6);
                }
            }
            Tendon(Plate,A,B*.52+V(67,0,99),B,56,.8,.35);
            Tendon(Glow,{40,0,0},B*.52+V(106,0,112),B,14);
            Tendon(Edge,B*.71,B+V(52,66*S,70),B+V(-73,126*S,147),38);
            return FinishPart();
        }
    };
}
