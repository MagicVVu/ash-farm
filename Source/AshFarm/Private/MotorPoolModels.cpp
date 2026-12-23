#include "GreylineRover.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "MotorCoachwork.h"
#include "RecoveryRover.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Sound/SoundWave.h"


// Hard-surface parts batched by mechanical pivot. Dimensions in cm. A bike
// shares all three finished meshes with the other roadside instances.
namespace AshMotorArt
{
    UStaticMesh* Kestrel()
    {
        FCoach S;
        // Split saddle, high beaked fairing, boxer engine and a trellis frame.
        S.Loft(Tread,{{V(-89,0,84),10,3},{V(-76,0,85),16,5},{V(-50,0,83),17,6},
            {V(-33,0,79),16,6},{V(-18,0,79),15,6},{V(5,0,83),12,4}},V::RightVector,V::UpVector,16,.64);
        S.Loft(Oxblood,{{V(-19,0,75),11,5},{V(-8,0,77),17,12},{V(16,0,80),23,17},
            {V(32,0,80),22,16},{V(45,0,80),15,12},{V(51,0,81),9,6}});
        S.Rod(Charcoal,V(14,0,94),V(14,0,98),7,16);
        S.Rod(Zinc,V(14,0,97),V(14,0,99),5.5,16);
        S.Loft(Charcoal,{{V(-29,0,46),9,12},{V(-12,0,44),17,19},{V(16,0,46),16,23},
            {V(30,0,50),13,17},{V(36,0,62),9,10}},V::RightVector,V::UpVector,12,.6);
        S.Loft(Iron,{{V(-27,0,25),10,3},{V(22,0,24),14,4},{V(35,0,40),15,6}});
        S.Loft(Alloy,{{V(45,0,92),12,8},{V(55,0,95),20,16},{V(68,0,94),17,15},{V(72,0,92),13,12}});
        S.Loft(Oxblood,{{V(52,0,84),16,7},{V(70,0,84),17,4},{V(88,0,81),9,2}});
        S.LampUnit(V(75,0,96),8.5,White);
        S.Rod(Iron,V(41,-22,110),V(41,22,110),2);
        S.Panel(Charcoal,V(44,0,109),V(8,25,13),.82,V(4,0,0));
        S.Panel(Blue,V(40,0,111),V(1,16,5),1,V(1,0,0));
        S.Loft(Glazing,{{V(60,0,103),18,2},{V(54,0,118),16,2},{V(47,0,130),11,1.1}},
            V::RightVector,V::ForwardVector,16,.63);
        S.Rod(Iron,V(-49,0,77),V(-95,0,83),5);
        S.Panel(Red,V(-95,0,83),V(5,18,5));
        for (double D:{-1.,1.})
        {
            const double Y=14*D;
            S.Rod(Charcoal,V(79,Y,35),V(62,Y,69),3.7);
            S.Rod(Zinc,V(62,Y,69),V(57,Y,79),2.8);
            S.Rod(Brass,V(57,Y,79),V(42,Y,109),3.8);
            S.Rod(Iron,V(79,0,35),V(79,17*D,35),3,8);
            S.Rod(Charcoal,V(-79,Y,35),V(-17,Y,43),4.3,8,1.3);
            S.Rod(Zinc,V(-57,Y,38),V(-38,Y,75),2.7);
            for (int I=0;I<7;++I)
                S.Rod(Copper,V(-52+I*2,Y,48+I*4),V(-51+I*2,Y,50+I*4),4.1,8);
            S.Rod(Oxblood,V(-80,Y,80),V(-15,Y,47),2.2);
            S.Rod(Oxblood,V(-58,Y,79),V(33,Y,63),2.5);
            S.Rod(Iron,V(-21,Y,46),V(-15,Y,72),2.5);
            S.Rod(Iron,V(37,20*D,110),V(28,39*D,112),2);
            S.Rod(Tread,V(32,30*D,111),V(26,45*D,112),3.1);
            S.Rod(Zinc,V(36,27*D,108),V(41,43*D,108),.9,6);
            S.Rod(Charcoal,V(37,24*D,110),V(34,43*D,125),1.15);
            S.Draped(Charcoal,V(34,40*D,125),V(34,52*D,129),4,4);
            S.Rod(Zinc,V(34,46*D,127),V(30,46*D,127),3.5,12);
            S.Rod(Zinc,V(-11,Y,32),V(-11,30*D,32),2.1);
            S.Rod(Iron,V(-9,13*D,47),V(-9,21*D,47),11,16,.85);
            S.Rod(Charcoal,V(-9,20*D,47),V(-9,22*D,47),7,16);
            for (int I=0;I<6;++I)
                S.Rod(Iron,V(13,15*D,44+I*3),V(13,15*D,45+I*3),10,12,.94);
            S.Rod(Brass,V(16,16*D,50),V(27,17*D,34),3);
            S.Rod(Brass,V(27,17*D,34),V(16,18*D,27),3);
            S.Rod(Iron,V(16,18*D,27),V(-43,23*D,39),3.3,10,1.22);
            S.Rod(Zinc,V(-43,23*D,39),V(-86,24*D,48),6,12,1.1);
            S.Rod(Tread,V(-86,24*D,48),V(-89,24*D,49),4,12);
            S.Rod(Charcoal,V(-65,Y,74),V(-65,25*D,74),5);
            // Waxed panniers with a rolled top and two leather straps.
            S.Loft(Olive,{{V(-89,D*27,68),7,10},{V(-84,D*27,68),11,15},
                {V(-50,D*27,67),11,15},{V(-44,D*27,68),8,11}},V::RightVector,V::UpVector,12,.42);
            S.Draped(Waxed,V(-90,D*27,82),V(-44,D*27,82),7,7);
            for (int X:{-78,-55})
            {
                S.Panel(Hide,V(X,D*38,69),V(4,2,29));
                S.Panel(Hide,V(X,D*28,88),V(4,16,3));
                S.Panel(Brass,V(X,D*39,73),V(5,2,5));
            }
            S.Rod(Ivory,V(-3,D*17,79),V(23,D*22,85),1.5);
            S.Rod(Lamp,V(62,16*D,93),V(65,24*D,94),2.4);
        }
        return S.Build();
    }

    UStaticMesh* Wheel()
    {
        FCoach S;
        S.Loft(Tread,{{V(0,-9,0),27,27},{V(0,-7,0),31,31},{V(0,-4,0),33,33},
            {V(0,0,0),34,34},{V(0,4,0),33,33},{V(0,7,0),31,31},{V(0,9,0),27,27},
            {V(0,7,0),23,23},{V(0,-7,0),23,23}},V::ForwardVector,V::UpVector,32,1.,true);
        S.Rim(Iron,V::ZeroVector,V::RightVector,25,21.8,13,32);
        S.Rod(Charcoal,V(0,-13,0),V(0,13,0),5,16);
        S.Rim(Zinc,V(0,-8,0),V::RightVector,14.5,11,1.3,24);
        for (int I=0;I<30;++I)
        {
            const double A=I*12.;
            const V Axis=FRotator(A,0,0).Vector();
            for (double D:{-1.,1.})
                S.Panel(Tread,Axis*32.6+V(0,D*3.6,0),V(3.5,7.3,4.5),.92,V::ZeroVector,FRotator(A,0,D*23));
            if (I%2==0)
            {
                const double D=I%4?1.:-1.;
                S.Rod(Zinc,Axis*4+V(0,D*5,0),FRotator(A+D*19,0,0).Vector()*23+V(0,-D*3,0),.68,5);
            }
            if (I%5==0) S.Rod(Iron,V(0,-8,0),Axis*13+V(0,-8,0),1.3,6);
        }
        return S.Build();
    }

    UStaticMesh* Biker()
    {
        FCoach S;
        // Seated silhouette for the occupied bike only. Soft shell, cloth
        // gaiter and overpack replace the rigid helmet and shoulder plates.
        S.Loft(Olive,{{V(-22,0,84),14,12},{V(-20,0,97),18,15},{V(-16,0,107),16,12},
            {V(-9,0,122),21,15},{V(-3,0,132),22,13},{V(-2,0,138),13,10}},V::RightVector,V::ForwardVector);
        S.Draped(Hide,V(-8,0,130),V(7,0,147),13,10,16);
        S.Draped(Waxed,V(-24,0,101),V(-15,0,132),15,14,16);
        S.Draped(Oxblood,V(-21,-17,129),V(-21,17,129),6,6);
        S.Loft(Ivory,{{V(8,0,140),10,12},{V(7,0,148),14,16},{V(7,0,156),14,16},
            {V(7,0,164),12,13},{V(8,0,168),7,8},{V(8,0,169),2,2}},V::RightVector,V::ForwardVector);
        S.Draped(Charcoal,V(17,-14,154),V(17,14,154),7.5,7.5,16);
        S.Draped(Glazing,V(19,-14,154),V(19,14,154),6.5,6.5,16);
        S.Loft(Hide,{{V(7,0,138),10,12},{V(9,0,142),14,15},{V(10,0,148),14,17}},
            V::RightVector,V::ForwardVector);
        for (int D:{-1,1})
        {
            S.Rod(Hide,V(-30,D*9,105),V(-26,D*9,134),2.1);
            S.Rod(Brass,V(-32,D*9,114),V(-30,D*9,118),2.6);
            S.Draped(Charcoal,V(-23,D*12,93),V(13,D*27,72),11,9);
            S.Draped(Charcoal,V(13,D*27,77),V(-8,D*26,40),9.2,7.2);
            S.Draped(Hide,V(-3,D*26,54),V(-10,D*26,33),8,7);
            S.Draped(Hide,V(-16,D*26,37),V(8,D*26,37),7.5,5.5);
            S.Draped(Olive,V(-7,D*19,132),V(-4,D*34,108),10,8);
            S.Draped(Olive,V(-9,D*33,108),V(24,D*34,112),8,6);
            S.Draped(Tread,V(20,D*34,112),V(35,D*34,111),6,5);
        }
        return S.Build();
    }
    // The road wheels and shoes are each one instanced draw per material.
    // Their local transforms are updated once after the last physics substep.
    constexpr double HalfRun=166.;
    constexpr double BeltRadius=36.;
    constexpr double Bend=UE_DOUBLE_PI*BeltRadius;
    constexpr int ShoesPerSide=60;
    constexpr double BeltLength=4.*HalfRun+2.*Bend;

    FTransform TrackPose(double Travel,double Y)
    {
        const double Run=2.*HalfRun;
        const double A=FMath::Fmod(Travel+BeltLength,BeltLength);
        double X,Z,Pitch;
        if (A<Run) { X=A-HalfRun; Z=5.; Pitch=0.; }
        else if (A<Run+Bend)
        {
            const double Angle=(A-Run)/BeltRadius;
            X=HalfRun+BeltRadius*FMath::Sin(Angle);
            Z=41.-BeltRadius*FMath::Cos(Angle);
            Pitch=FMath::RadiansToDegrees(Angle);
        }
        else if (A<2*Run+Bend)
        {
            X=HalfRun-(A-Run-Bend); Z=77.; Pitch=180.;
        }
        else
        {
            const double Angle=(A-2*Run-Bend)/BeltRadius;
            X=-HalfRun-BeltRadius*FMath::Sin(Angle);
            Z=41.+BeltRadius*FMath::Cos(Angle);
            Pitch=180.+FMath::RadiansToDegrees(Angle);
        }
        return FTransform(FRotator(Pitch,0,0),V(X,Y,Z));
    }

    UStaticMesh* TrackShoe()
    {
        FCoach S;
        S.Panel(Iron,V(0,0,1),V(13.6,53,6));
        S.Panel(Tread,V(0,0,-3),V(12,41,4));
        S.Rod(Iron,V(6,-27,1),V(6,27,1),1.9,6);
        for (double D:{-1.,1.}) S.Rod(Zinc,V(6,26*D,1),V(6,28*D,1),1.4,6);
        return S.Build();
    }

    UStaticMesh* RoadWheel()
    {
        FCoach S;
        S.Rod(Charcoal,V(0,-21,0),V(0,21,0),27,24);
        S.Rim(Tread,V::ZeroVector,V::RightVector,32,26,43,24);
        for (double D:{-1.,1.})
        {
            S.Rim(Iron,V(0,21*D,0),V::RightVector,26,22,5);
            S.Rod(Alloy,V(0,21*D,0),V(0,24*D,0),17,16,.78);
            S.Rod(Charcoal,V(0,23*D,0),V(0,26*D,0),8,12);
            for (int I=0;I<6;++I)
            {
                const V Off=FRotator(I*60.,0,0).Vector()*11.;
                S.Rod(Zinc,Off+V(0,23*D,0),Off+V(0,25*D,0),1.25,6);
            }
        }
        return S.Build();
    }

    UStaticMesh* Mastiff()
    {
        FCoach S;
        S.Loft(Charcoal,{{V(-213,0,73),77,20},{V(-188,0,62),88,36},{V(154,0,62),88,37},
            {V(203,0,72),85,22},{V(222,0,85),73,10}},V::RightVector,V::UpVector,16,.24);
        // Sloped glacis, continuous shoulder line, deck and turret race.
        S.Loft(Alloy,{{V(-218,0,99),104,15},{V(-196,0,105),129,21},{V(-120,0,105),134,23},
            {V(89,0,106),132,23},{V(173,0,100),126,17},{V(224,0,90),101,9}},
            V::RightVector,V::UpVector,20,.31);
        S.Rod(Charcoal,V(2,0,119),V(2,0,141),92,24);
        S.Rim(Iron,V(2,0,131),V::UpVector,95,90,6,32);
        for (double D:{-1.,1.})
        {
            for (int I=0;I<6;++I)
            {
                const double X=I*63.-158;
                S.Panel(I==4?Iron:Alloy,V(X,D*132,87),V(61,17,39),.94,V(4,-D*10,0));
                S.Panel(Charcoal,V(X,D*140,93),V(42,4,7));
                for (int J:{-1,1})
                    S.Rod(Zinc,V(X+J*17,D*140,93),V(X+J*17,D*144,93),1.7,6);
                if (I==4) S.Panel(Copper,V(X,D*141,79),V(11,3,19),1,V(8,0,0));
            }
            S.Rod(Iron,V(-190,D*118,109),V(189,D*118,109),3);
            S.Panel(Charcoal,V(198,D*86,104),V(44,37,21),.83,V(-7,0,0));
            S.LampUnit(V(221,D*86,105),8.5,White);
            S.LampUnit(V(219,D*101,104),4,Lamp);
            for (int I=-1;I<2;++I)
                S.Rod(Iron,V(224,D*86+6*I,93),V(224,D*86+6*I,116),1.1,6);
            S.Rod(Iron,V(215,D*86,116),V(225,D*86,116),1.7);
            S.Rod(Iron,V(224,D*75,116),V(224,D*106,116),1.8);
            S.Rim(Brass,V(222,D*52,76),V::RightVector,10,6,6,16);
            S.Panel(Charcoal,V(-213,D*89,98),V(18,48,25));
            S.Panel(Red,V(-223,D*89,98),V(3,29,7));
            S.Rod(Iron,V(-175,D*94,130),V(-222,D*94,133),13,16);
            S.Rim(Zinc,V(-222,D*94,133),V::ForwardVector,14,11,11);
            S.Rod(Tread,V(-222,D*94,133),V(-224,D*94,133),10.9,16);
            S.Panel(Charcoal,V(-151,D*48,128),V(88,75,5));
            for (int I=0;I<9;++I)
                S.Panel(Iron,V(-184+I*8,D*48,131),V(5,70,4),1.,V(2,0,0));
            for (int I=0;I<3;++I)
                S.Panel(Iron,V(126+I*11,D*48,123-I*1.5),V(7,56,3),1.,V(2,0,0));
            S.Panel(Copper,V(172,D*48,116),V(77,13,1.8),1,V::ZeroVector,FRotator(-12,0,0));
            S.Rod(Iron,V(-192,0,63),V(-214,D*64,68),3);
            S.Rim(Brass,V(-217,D*64,68),V::RightVector,9,5,5,16);
        }
        return S.Build();
    }

    UStaticMesh* Cupola(bool Air)
    {
        FCoach S;
        if (Air)
        {
            S.Draped(Charcoal,V(0,0,-14),V(0,0,21),28,24,16);
            S.Rim(Iron,V(0,0,11),V::UpVector,29,23,6,20);
            S.LampUnit(V(29,0,-7),5,Blue);
        }
        else
        {
            S.Loft(Alloy,{{V(-118,0,4),58,16},{V(-102,0,3),79,28},{V(-65,0,2),87,32},
                {V(6,0,0),89,32},{V(52,0,-2),81,26},{V(88,0,-5),52,18},{V(96,0,-5),24,13}},
                V::RightVector,V::UpVector,20,.55);
            S.Panel(Charcoal,V(-116,0,2),V(27,142,42),.87);
            S.Draped(Olive,V(-121,-67,22),V(-121,67,22),16,15,16);
            for (int Y:{-44,44}) S.Rim(Hide,V(-121,Y,22),V::RightVector,17,14,6,16);
            S.Rod(Charcoal,V(-27,-29,28),V(-27,-29,42),29,20);
            S.Rod(Zinc,V(-27,-29,42),V(-27,-29,47),26,20,.93);
            S.Rod(Alloy,V(-27,-29,46),V(-27,-29,49),22,20);
            S.Rod(Iron,V(-42,-29,51),V(-17,-29,51),2.5);
            S.Rod(Charcoal,V(-80,49,25),V(-80,49,42),5);
            S.Rod(Iron,V(-80,49,42),V(-91,49,92),1.5,8,.48);
            S.Panel(Charcoal,V(19,35,34),V(32,30,21),.87,V(-3,0,0));
            S.Panel(Jade,V(35,35,36),V(3,24,12));
            S.Panel(Blue,V(37,35,36),V(1,15,2));
            for (double D:{-1.,1.})
            {
                S.Panel(Iron,V(-66,D*82,1),V(51,19,47),.84,V(-3,-D*8,0));
                S.Panel(Copper,V(-63,D*92,-4),V(10,2,33),1,V(9,0,0));
                S.Rod(Iron,V(-8,D*88,14),V(67,D*67,9),3);
                for (int I=0;I<4;++I)
                {
                    const V P(-38+I*12,D*86,10);
                    const V Q=P+V(9,D*9,16);
                    S.Rod(Charcoal,P,Q,5.4);
                    S.Rod(Zinc,Q,Q+V(.7,D*.7,1.5),5.7);
                }
                S.Panel(Charcoal,V(63,D*49,9),V(38,26,21),.8,V(-6,-3*D,0));
                S.LampUnit(V(82,D*49,11),6,Lamp);
            }
        }
        return S.Build();
    }

    UStaticMesh* Gun(bool Air)
    {
        FCoach S;
        if (Air)
        {
            for (double D:{-1.,1.})
            {
                S.Rod(Iron,V(0,D*13,0),V(88,D*13,0),5,14);
                S.Rim(Charcoal,V(73,D*13,0),V::ForwardVector,7,4.5,23,16);
                S.Rim(Zinc,V(88,D*13,0),V::ForwardVector,6,3.5,6,16);
            }
        }
        else
        {
            S.Loft(Charcoal,{{V(49,0,0),29,24},{V(92,0,0),26,23},{V(111,0,0),23,19},
                {V(127,0,0),16,16}},V::RightVector,V::UpVector,16,.76);
            S.Rod(Iron,V(115,0,0),V(305,0,0),12,20,.75);
            for (int I=0;I<4;++I) S.Rim(Charcoal,V(105+I*6,0,0),V::ForwardVector,24-I*2,14,4,16);
            S.Rim(Copper,V(135,0,0),V::ForwardVector,14,11,12);
            S.Rim(Alloy,V(182,0,0),V::ForwardVector,14,10,33);
            S.Rim(Charcoal,V(298,0,0),V::ForwardVector,15,8,47);
            S.Rim(Zinc,V(320,0,0),V::ForwardVector,15.5,8,6);
            S.Rod(Tread,V(303,0,0),V(306,0,0),8.5,16);
            for (double D:{-1.,1.}) for (int I=0;I<3;++I)
                S.Panel(Iron,V(283+I*12,D*14.5,0),V(4,3,11));
        }
        return S.Build();
    }

    UStaticMesh* Osprey()
    {
        FCoach S;
        const V X=V::ForwardVector,Y=V::RightVector,Z=V::UpVector;
        // A rising keel and a separate bubble canopy keep the nose slender
        // without moving either the chin turret or the two lift axes.
        S.Loft(Alloy,{{V(-256,0,126),18,9},{V(-231,0,126),24,14},{V(-182,0,120),33,22},
            {V(-120,0,110),40,33},{V(-57,0,107),56,47},{V(4,0,106),61,50},
            {V(74,0,99),60,45},{V(143,0,97),54,36},{V(195,0,99),44,28},
            {V(231,0,102),33,21},{V(256,0,102),22,15},{V(270,0,101),9,8}},Y,Z,24,.77);
        S.Loft(Charcoal,{{V(-122,0,88),23,10},{V(-57,0,79),44,24},{V(22,0,73),48,27},
            {V(127,0,73),41,21},{V(178,0,80),31,14},{V(222,0,93),24,6}},Y,Z,16,.75);
        S.Loft(Ivory,{{V(-188,0,138),20,5},{V(-112,0,143),29,9},{V(-42,0,152),41,14},
            {V(7,0,151),41,17},{V(46,0,139),34,12}},Y,Z,20);
        S.Loft(Copper,{{V(224,0,104),35,21},{V(233,0,104),33,21},{V(253,0,103),23,16},
            {V(269,0,102),13,10}},Y,Z,20,.75);
        S.Loft(Charcoal,{{V(266,0,102),16,11},{V(273,0,102),10,8},{V(276,0,102),6,5}});
        S.LampUnit(V(273,0,102),4,Blue);
        // Dashboard, headrests and sill under actual translucent glass.
        S.Loft(Charcoal,{{V(0,0,145),32,12},{V(41,0,139),49,15},{V(107,0,127),52,14},
            {V(183,0,121),43,12},{V(221,0,117),30,9}},Y,Z,20,.52);
        S.Loft(Glazing,{{V(-9,0,147),25,10},{V(21,0,147),43,26},{V(62,0,144),50,41},
            {V(93,0,140),51,48},{V(123,0,137),50,48},{V(154,0,133),48,43},
            {V(180,0,129),44,34},{V(200,0,123),38,23},{V(220,0,115),27,14}},Y,Z,24);
        auto Arch=[&](double At,double Width,double Height,double Mid)
        {
            V Prev(At,Width,Mid);
            for (int I=1;I<=12;++I)
            {
                const double A=UE_DOUBLE_PI*I/12.;
                const V Next(At,Width*FMath::Cos(A),Mid+Height*FMath::Sin(A));
                S.Rod(Charcoal,Prev,Next,2.4,8);
                Prev=Next;
            }
        };
        Arch(21,43,26,147);
        Arch(93,51,48,140);
        Arch(180,44,34,129);
        S.Rod(Iron,V(-12,0,158),V(62,0,185),2.1);
        S.Rod(Iron,V(62,0,185),V(93,0,188),2.1);
        S.Rod(Iron,V(93,0,188),V(123,0,185),2.1);
        S.Rod(Iron,V(123,0,185),V(154,0,176),2.1);
        S.Rod(Iron,V(154,0,176),V(180,0,163),2.1);
        S.Rod(Iron,V(180,0,163),V(219,0,126),2.1);

        for (double D:{-1.,1.})
        {
            S.Loft(Hide,{{V(57,18*D,138),15,6},{V(49,18*D,158),13,6},{V(44,18*D,170),8,5}},
                Y,X,12,.58);
            S.Loft(Charcoal,{{V(122,17*D,129),14,6},{V(113,17*D,153),13,6},{V(109,17*D,166),9,5}},
                Y,X,12,.58);
            S.Panel(Iron,V(166,17*D,135),V(23,25,16),.83);
            S.Panel(Blue,V(155,17*D,138),V(2,15,6));
            S.Rod(Iron,V(16,47*D,144),V(93,52*D,140),3);
            S.Rod(Iron,V(93,52*D,140),V(180,44*D,129),3);
            S.Rod(Iron,V(180,44*D,129),V(220,28*D,118),3);
            S.Rod(Ivory,V(39,60*D,117),V(150,53*D,107),2.5);
            S.Rod(Copper,V(150,53*D,107),V(224,34*D,105),2.5);
            S.LampUnit(V(254,22*D,99),6,White);
            S.Loft(Alloy,{{V(-18,D*30,120),109,16},{V(-9,D*71,121),88,13},
                {V(4,D*102,123),63,9},{V(7,D*117,123),47,6}},X,Z,16,.65);
            S.Loft(Copper,{{V(-102,D*42,122),18,10},{V(-79,D*83,123),14,8},
                {V(-46,D*121,123),9,6}},X,Z,12);
            const V Centre(2,D*178,123);
            S.Loft(Alloy,{{Centre-Z*20,74,74},{Centre-Z*15,80,80},{Centre,83,83},
                {Centre+Z*15,81,81},{Centre+Z*20,77,77},{Centre+Z*21,71,71},
                {Centre+Z*16,66,66},{Centre,65,65},{Centre-Z*15,65,65},{Centre-Z*20,67,67}},
                X,Y,48,1.,true);
            S.Rim(Zinc,Centre+Z*18,Z,80,68,5.5,48);
            S.Rim(Copper,Centre-Z*16,Z,80,73,7,48);
            S.Rim(Charcoal,Centre,Z,84,81,7,48);
            for (int I=0;I<6;++I)
            {
                const V Axis=FRotator(0,I*60+30,0).Vector();
                S.Rod(Charcoal,Centre-Z*12+Axis*11,Centre-Z*15+Axis*68,3.2,8,.8);
                S.Rod(Iron,Centre+Axis*75+Z*19,Centre+Axis*75+Z*22,1.5,6);
            }
            S.Draped(Charcoal,Centre-Z*23,Centre+Z*23,17,16,16);
            S.Rim(Iron,Centre+Z*16,Z,18,13,6);
            S.Rod(Blue,Centre+Z*23,Centre+Z*25,8,16);
            S.Rod(D<0?Red:White,Centre+Y*D*80,Centre+Y*D*85,4.8,12);
            // Paired nacelles and trailing exhaust petals below the tailplane.
            S.Loft(Iron,{{V(-228,64*D,110),23,23},{V(-184,64*D,110),27,28},
                {V(-131,64*D,112),29,29},{V(-83,64*D,116),27,24},{V(-64,64*D,118),20,18}});
            S.Rim(Charcoal,V(-237,64*D,110),X,25,17,37);
            S.Rim(Brass,V(-226,64*D,110),X,26,22,7);
            S.Rim(Zinc,V(-254,64*D,110),X,24,18,10);
            S.Rod(Blue,V(-240,64*D,110),V(-242,64*D,110),17,20);
            for (int I=0;I<6;++I) S.Panel(Charcoal,V(-144+I*8,65*D,137),V(5,24,4));
            S.Loft(Alloy,{{V(-214,0,138),35,7},{V(-217,D*76,143),33,7},
                {V(-237,D*123,152),23,5},{V(-250,D*137,155),15,2}},X,Z);
            S.Loft(Alloy,{{V(-178,D*64,132),49,9},{V(-195,D*75,156),44,7},
                {V(-224,D*90,185),29,5},{V(-251,D*103,212),17,3}},X,Y,12,.7);
            S.Loft(Copper,{{V(-232,D*94,193),27,5.6},{V(-242,D*99,204),22,4.7},
                {V(-251,D*103,212),18,3.2}},X,Y,12,.7);
            S.Rod(Red,V(-253,102*D,212),V(-255,104*D,215),2.6);
            S.Rod(Iron,V(-153,D*95,4),V(172,D*95,4),4);
            S.Rod(Iron,V(172,D*95,4),V(191,D*95,17),4);
            S.Rod(Iron,V(-153,D*95,4),V(-166,D*95,10),4);
            for (int Side:{-1,1})
            {
                const V Foot(Side*121,D*95,5), Mount(Side*93,D*32,86);
                S.Rod(Charcoal,Foot,Mount,6,12,1.5);
                S.Rod(Zinc,Foot,Foot+(Mount-Foot)*.34,7.6,12);
                S.Rod(Iron,Foot,V(44*Side,35*D,71),3.1);
                S.Rod(Iron,Foot-X*13,Foot+X*13,6,12);
            }
        }
        return S.Build();
    }

    UStaticMesh* Rotor()
    {
        FCoach S;
        for (int I=0;I<11;++I)
        {
            const FRotator R(0,I*(360./11),0);
            const V U=R.RotateVector(V(0,.95,.31)), T=R.RotateVector(V(0,-.31,.95));
            S.Loft(Iron,{{R.RotateVector(V(13,0,0)),4,2.3},{R.RotateVector(V(31,-3,0)),6.5,2.1},
                {R.RotateVector(V(55,-10,0)),8,1.4},{R.RotateVector(V(61,-13,0)),7,1.}},U,T,8);
            S.Loft(Ivory,{{R.RotateVector(V(56,-10,0)),8,1.65},{R.RotateVector(V(60,-12,0)),7.8,1.3}},U,T,8);
        }
        return S.Build();
    }

    UStaticMesh* RecoveryKit()
    {
        // 06 keeps the imported body and suspension. Strap the recovery gear
        // to its existing roof rails, clear of the beacon and forward lamps.
        FRecoveryBody S;
        S.Nose();
        S.Cab();
        S.LoadBed();
        for (double D : {-1.,1.}) { S.Arches(D); S.Side(D); }
        S.Rim(Tread,V(1,0,201),V::UpVector,36,19,25,32);
        S.Rim(Zinc,V(1,0,201),V::UpVector,21,17,22,32);
        S.Rod(Charcoal,V(1,0,195),V(1,0,202),18,20);
        for (int I=0;I<28;++I)
        {
            const FRotator R(0,I*360./28.,0);
            S.Panel(Tread,V(1,0,201)+R.Vector()*36,V(3.5,6,18),.97,V(0,4,0),R);
        }
        for (double D:{-1.,1.})
        {
            S.Draped(Olive,V(-27,48*D,198),V(33,48*D,198),10,9);
            S.Rod(Hide,V(19*D,-60,190),V(19*D,-30,214),2);
            S.Rod(Hide,V(19*D,-30,214),V(19*D,30,214),2);
            S.Rod(Hide,V(19*D,30,214),V(19*D,60,190),2);
            S.Panel(Brass,V(19*D,-14,215),V(6,8,2));
        }
        return S.Build();
    }
}

void AGreylineRover::PoseTreads()
{
    using namespace AshMotorArt;
    if (!RunningGear || !Tracks) return;
    TArray<FTransform> Links, Hubs;
    Links.Reserve(2*ShoesPerSide);
    Hubs.Reserve(12);
    for (int I=0;I<2;++I)
    {
        const double Y=I?112.:-112.;
        BeltTravel[I]=FMath::Fmod(BeltTravel[I],BeltLength);
        for (int J=0;J<ShoesPerSide;++J)
            Links.Add(TrackPose(J*BeltLength/ShoesPerSide-BeltTravel[I],Y));
        for (int J=0;J<6;++J)
            Hubs.Emplace(FRotator(Spin[I],0,0),V(-HalfRun+J*HalfRun*.4,Y,41));
    }
    auto Update=[](UInstancedStaticMeshComponent* Part,const TArray<FTransform>& Poses)
    {
        if (Part->GetInstanceCount()==0) Part->AddInstances(Poses,false,false,false);
        else Part->BatchUpdateInstancesTransforms(0,Poses,false,true,true);
    };
    Update(RunningGear,Hubs);
    Update(Tracks,Links);
}

bool AGreylineRover::MakeShell()
{
    if (Street) return MakeStreetShell();
    using namespace AshMotorArt;
    auto Part=[this](USceneComponent* Parent,UStaticMesh* Mesh,V Local)
    {
        auto* Piece=NewObject<UStaticMeshComponent>(this,NAME_None,RF_Transient);
        Piece->SetupAttachment(Parent);
        Piece->SetRelativeLocation(Local);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetGenerateOverlapEvents(false);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetStaticMesh(Mesh);
        Piece->RegisterComponent();
        return Piece;
    };
    if (Kind==EGreylineDrive::Truck)
    {
        if (!BindMeshes()) return false;
        if (auto* Kit=RecoveryKit()) Part(Body,Kit,V::ZeroVector);
        return true;
    }
    if (Kind==EGreylineDrive::Bike)
    {
        AGreylineRover* Donor=nullptr;
        for (TActorIterator<AGreylineRover> It(GetWorld());It;++It)
            if (*It!=this && It->Kind==Kind && It->Rider) { Donor=*It; break; }
        Body->SetStaticMesh(Donor?Donor->Body->GetStaticMesh().Get():Kestrel());
        UStaticMesh* Rim=Donor?Donor->Wheels[0]->GetStaticMesh().Get():Wheel();
        for (int I=0;I<2;++I) Wheels[I]->SetStaticMesh(Rim);
        Rider=Part(Body,Donor?Donor->Rider->GetStaticMesh().Get():Biker(),V::ZeroVector);
        Rider->SetHiddenInGame(true);
        for (int I=0;I<2;++I)
            Lamps[I]->SetRelativeLocation(V(80,I?-4:4,96));
        return Body->GetStaticMesh() && Rim && Rider->GetStaticMesh();
    }

    const bool Air=Aircraft();
    Body->SetStaticMesh(Air?Osprey():Mastiff());
    if (Air)
    {
        auto* Fan=Rotor();
        for (int I=0;I<2;++I)
        {
            Wheels[I]->SetStaticMesh(Fan);
            Wheels[I]->SetRelativeLocation(V(2,I?178:-178,123));
        }
    }
    else
    {
        auto InstancePart=[this](UStaticMesh* Mesh)
        {
            auto* Piece=NewObject<UInstancedStaticMeshComponent>(this,NAME_None,RF_Transient);
            Piece->SetupAttachment(RootComponent);
            Piece->SetMobility(EComponentMobility::Movable);
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetGenerateOverlapEvents(false);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetStaticMesh(Mesh);
            Piece->RegisterComponent();
            return Piece;
        };
        RunningGear=InstancePart(RoadWheel());
        Tracks=InstancePart(TrackShoe());
        if (!RunningGear->GetStaticMesh() || !Tracks->GetStaticMesh()) return false;
    }
    for (int I=0;I<2;++I)
        Lamps[I]->SetRelativeLocation(V(Air?260:230,(I?1:-1)*(Air?22:86),Air?99:105));
    Turret=Part(RootComponent,Cupola(Air),Air?V(169,0,54):V(2,0,166));
    Barrel=Part(Turret,Gun(Air),V::ZeroVector);
    Trail=Part(RootComponent,LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),V::ZeroVector);
    Blast=Part(RootComponent,LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")),V::ZeroVector);
    for (UStaticMeshComponent* Effect:{Trail.Get(),Blast.Get()})
    {
        Effect->SetMaterial(0,Finish(Air?Blue:Lamp));
        Effect->SetCastShadow(false);
        Effect->SetAbsolute(true,true,true);
        Effect->SetHiddenInGame(true);
    }
    GunSound=LoadObject<USoundWave>(nullptr,Air?TEXT("/Game/0_/Combat/Arsenal/S_Rifle.S_Rifle"):
        TEXT("/Game/0_/Combat/Arsenal/S_Rocket.S_Rocket"));
    return Body->GetStaticMesh() && Turret->GetStaticMesh() && Barrel->GetStaticMesh();
}
