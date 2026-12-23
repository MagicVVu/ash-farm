#include "StreetFleet.h"
#include "MotorCoachwork.h"

namespace StreetCars
{
namespace Saloon
{
    using namespace AshMotorArt;

    struct FBody : FCoach
    {
        const bool Taxi,Police,Wagon;
        const int Paint;
        const double RoofZ,RearTop,RearBase,FrontTop;

        FBody(EGreylineDrive Kind,int32 Colour)
            : Taxi(Kind==EGreylineDrive::Taxi), Police(Kind==EGreylineDrive::Police),
              Wagon(Kind==EGreylineDrive::Sedan),
              Paint(Taxi?int(Bone):Police?int(Charcoal):Colour==1?int(Oxblood):Colour==2?int(Enamel):int(Jade)),
              RoofZ(Taxi?146.:Police?136.:143.), RearTop(Wagon?-143.:Taxi?-98.:-75.),
              RearBase(Wagon?-182.:Taxi?-151.:-169.), FrontTop(Taxi?45.:Police?31.:41.) {}

        void Quad(int Surface,V A,V B,V C,V D,V Inside)
        {
            Tri(Surface,A,B,C,Inside);
            Tri(Surface,C,D,A,Inside);
        }

        // Painted strokes are a single face. The same alphabet reads correctly
        // on both sides, across the trunk and on the taxi's roof light.
        void Legend(int Colour,const char* Word,int Count,V Start,V Across,double Size)
        {
            const V Up=V::UpVector;
            auto Stroke=[&](double X,double Z,double U,double H)
            {
                const V A=Start+Size*(X*Across+Z*Up);
                const V B=Start+Size*(U*Across+H*Up);
                const V In=Start+V::CrossProduct(Across,Up);
                const V Along=(B-A).GetSafeNormal()*Size*.47;
                const V Edge=V::CrossProduct(In-Start,Along);
                Quad(Colour,A-Along-Edge,B+Along-Edge,B+Along+Edge,A-Along+Edge,In);
            };
            for (int I=0;I<Count;++I)
            {
                switch (Word[I])
                {
                case 'T': Stroke(0,6,4,6); Stroke(2,0,2,6); break;
                case 'A': Stroke(0,0,1.6,6); Stroke(2.4,6,4,0); Stroke(1,2,3,2); break;
                case 'X': Stroke(0,0,4,6); Stroke(0,6,4,0); break;
                case 'I': Stroke(2,0,2,6); Stroke(.7,6,3.3,6); Stroke(.7,0,3.3,0); break;
                case 'P': Stroke(0,0,0,6); Stroke(0,6,4,6); Stroke(4,6,4,3); Stroke(4,3,0,3); break;
                case 'O': Stroke(0,0,0,6); Stroke(4,0,4,6); Stroke(0,6,4,6); Stroke(0,0,4,0); break;
                case 'L': Stroke(0,0,0,6); Stroke(0,0,4,0); break;
                case 'C': Stroke(0,0,0,6); Stroke(0,6,4,6); Stroke(0,0,4,0); break;
                case 'E': Stroke(0,0,0,6); Stroke(0,6,4,6); Stroke(0,0,4,0); Stroke(0,3,3,3); break;
                }
                Start+=Across*Size*6;
            }
        }

        void Arch(double X,double D)
        {
            // Recess the well to clear a 33 cm tyre even at full steering
            // lock. Join the entire rim to the shoulder without a solid sill.
            const V In(X,0,85);
            auto Arc=[&](int I,double R,double Y)
            {
                const double A=UE_DOUBLE_PI*I/16.;
                return V(X+R*FMath::Cos(A),Y*D,33+R*FMath::Sin(A));
            };
            for (int I=0;I<16;++I)
            {
                const V A=Arc(I,38,91),B=Arc(I+1,38,91);
                Quad(Paint,A,B,V(B.X,B.Y,80),V(A.X,A.Y,80),In);
                Quad(Tread,A,B,Arc(I+1,38,47),Arc(I,38,47),Arc(I,50,47));
                Quad(Charcoal,A,B,Arc(I+1,37,93),Arc(I,37,93),In);
                Quad(Paint,Arc(I,37,93),Arc(I+1,37,93),Arc(I+1,41,92),Arc(I,41,92),In);
            }
            for (double F:{-1.,1.})
            {
                const V Edge(X+38*F,91*D,33);
                Quad(Tread,Edge,Edge-V(0,0,13),Edge-V(0,44*D,13),Edge-V(0,44*D,0),Edge+V(F,0,0));
                Panel(Charcoal,Edge-V(0,0,6),V(3,4,15));
            }
        }

        void Shell()
        {
            Panel(Tread,V(0,0,20),V(415,93,12),1);
            Panel(Tread,V(0,0,25),V(192,178,12),1);
            for (double F:{-1.,1.})
            {
                Panel(Charcoal,V(F*139,0,47),V(103,96,61),1);
                Panel(Tread,V(F*134,0,75),V(86,173,8),1);
                // Continuous deck above the wheel tubs, swept down at the nose.
                const double End=F>0?73.:83.;
                const double Shoulder=F>0?87.:90.;
                const double X=F>0?101.:RearBase*-1.;
                Loft(Paint,{{V(F*X,0,Shoulder-5),83,6},{V(F*186,0,End+1),84,6},
                    {V(F*205,0,End-1),82,5},{V(F*219,0,End-4),73,4}},
                    V::RightVector,V::UpVector,20,.4);
                Panel(Paint,V(F*194,0,46),V(44,168,55),1);
                for (double D:{-1.,1.})
                {
                    Arch(F*134,D);
                    const V In(F*175,0,50);
                    const V A(F*172,91*D,20),B(F*203,87*D,23),C(F*219,75*D,25);
                    const V H(F*172,91*D,80),J(F*203,87*D,End-4),K(F*219,75*D,End-6);
                    Quad(Paint,A,B,J,H,In);
                    Quad(Paint,B,C,K,J,In);
                    Quad(Paint,H,J,V(203*F,78*D,End+1),V(172*F,80*D,End+6),In);
                    Quad(Paint,J,K,V(219*F,70*D,End-1),V(203*F,78*D,End+1),In);
                    Quad(Paint,V(96*F,91*D,80),H,V(172*F,80*D,End+6),V(96*F,82*D,88),In);
                }
            }
            for (double D:{-1.,1.})
            {
                const V In(0,0,46);
                Quad(Police?int(Ivory):Paint,V(-96,D*91,20),V(96,D*91,20),V(96,D*91,80),V(-96,D*91,80),In);
                Quad(Paint,V(-96,D*91,80),V(96,D*91,80),V(96,D*82,88),V(-96,D*82,88),In);
                Panel(Tread,V(0,D*86,55),V(193,9,64),1);
                Panel(Charcoal,V(0,D*90,21),V(194,7,9));
                Panel(Zinc,V(0,D*93.5,24),V(186,1.4,1.6),1);
                Panel(Charcoal,V(0,D*91.5,32),V(187,2,4),1);
                // Worn strips on the sill and the two corners nearest the kerb.
                for (int I=0;I<5;++I)
                    Panel(I%2?int(Zinc):int(Iron),V(-65+I*19,D*92,26+I%3),V(8+I*2,1.2,.8),1,V(4,0,0));
                for (double X:{-91.,-10.,90.})
                    Panel(Charcoal,V(X,D*91.1,54),V(1,.6,55),1);
                for (double X:{-77.,6.})
                {
                    Panel(Tread,V(X,D*91.6,74),V(17,1.8,5),.9);
                    Rod(Zinc,V(X-7,D*93,74),V(X+7,D*93,74),1.45,8);
                }
                if (Taxi)
                {
                    Panel(Charcoal,V(0,D*91.4,63),V(190,.75,13),1);
                    for (int I=0;I<31;++I)
                    {
                        const V P(-90+I*6,D*92,60+(I%2)*6);
                        Quad(Ivory,P-V(3,0,3),P+V(3,0,-3),P+V(3,0,3),P+V(-3,0,3),In);
                    }
                    Legend(Charcoal,"TAXI",4,V(40-22*D,D*91.6,39),V(D,0,0),2);
                }
                if (Police)
                {
                    Panel(Enamel,V(0,D*91.6,53),V(190,1.4,29),1);
                    Legend(Ivory,"POLICE",6,V(-51*D,92.6*D,44),V(D,0,0),3);
                    for (double X:{-76.,76.})
                    {
                        Rod(Zinc,V(X,D*92,53),V(X,D*93,53),10,6);
                        Rod(Brass,V(X,D*93,53),V(X,D*93.5,53),8,6);
                    }
                }
                // Wing mirror on a short swept stalk.
                Rod(Tread,V(71,83*D,87),V(67,99*D,96),2.2);
                Panel(Paint,V(65,100*D,97),V(10,18,10),.8);
                Panel(Zinc,V(60,100*D,97),V(1,14,7),.97);
            }
        }

        void Cabin()
        {
            // A single curved layer of the station's two-sided 20% glass.
            // Its lower corners line up with the deck, leaving a clean
            // forward view at the common driver eye (17,-40,116).
            const V In(0,0,110);
            const double Top=RoofZ-6;
            for (double D:{-1.,1.})
            {
                const V A(101,82*D,87),B(FrontTop,66*D,Top);
                const V C(RearTop,66*D,Top),E(RearBase,82*D,89);
                Quad(Glazing,A,B,C,E,In);
                Quad(Glazing,V(109,0,87),V(FrontTop+5,0,Top),B,A,In);
                Quad(Glazing,V(RearBase-4,0,89),V(RearTop-4,0,Top),C,E,In);
                Rod(Tread,A,B,5,8);
                Rod(Paint,A+V(1,D*2,0),B+V(1,D*2,0),4.2,8);
                Rod(Tread,B,C,4,8);
                Rod(Tread,A,E,3,8);
                Rod(Zinc,A+V(0,3*D,0),E+V(0,3*D,0),1.4,8);
                Rod(Tread,V(-10,82*D,86),V(-15,66*D,Top),4.6,8);
                Rod(Tread,V(-89,82*D,88),V(Wagon?-91:-76,66*D,Top),2,8);
                const double Pillar=Wagon?14.:24.;
                Quad(Paint,C+V(Pillar,D*2,0),C+V(0,D*2,0),E+V(0,D*2,0),E+V(Pillar,D*2,0),In);
                Rod(Paint,C,E,5.5,8);
                Rod(Tread,C+V(Pillar,D*1.5,0),E+V(Pillar,D*1.5,0),2.7,8);
                Rod(Tread,E,V(RearBase-4,0,89),2,8);
                Rod(Tread,A,V(109,0,87),2.6,8);
                // Wipers sit against the dark gasket rather than the driver's eyeline.
                Rod(Charcoal,V(100,38*D,94),V(97,38*D+29,93),.95,6);
                Rod(Tread,V(99,38*D-24,94),V(98,38*D+29,93),1.1,6);
                if (Wagon)
                {
                    Rod(Charcoal,V(-136,58*D,RoofZ),V(28,58*D,RoofZ),2.5,8);
                    for (double X:{-120.,12.})
                        Rod(Tread,V(X,58*D,RoofZ-4),V(X,58*D,RoofZ+4),3.5,8);
                }
            }
            Loft(Paint,{{V(RearTop-9,0,Top-1),62,2},{V(RearTop,0,Top+1),69,4},
                {V(-18,0,Top+2),70,5},{V(FrontTop,0,Top+1),69,4},
                {V(FrontTop+9,0,Top-1),64,2}},V::RightVector,V::UpVector,20,.36);
            if (Wagon)
                for (double X:{-120.,12.})
                    Rod(Zinc,V(X,-58,RoofZ+3),V(X,58,RoofZ+3),2,8);
            if (Taxi)
            {
                Panel(Tread,V(-25,0,RoofZ+2),V(32,77,5));
                Panel(Bone,V(-25,0,RoofZ+13),V(25,70,19),.94);
                for (double F:{-1.,1.})
                {
                    Panel(White,V(-25+12.6*F,0,RoofZ+13),V(1.6,60,16),1);
                    Legend(Tread,"TAXI",4,V(-25+13.8*F,22*F,RoofZ+7),V(0,-F,0),2);
                }
            }
            if (Police)
            {
                Panel(Tread,V(-14,0,RoofZ+5),V(27,124,5));
                for (double D:{-1.,1.})
                {
                    Panel(Tread,V(-14,D*48,RoofZ+1),V(19,9,7));
                    for (int I=0;I<4;++I)
                        Panel(I?(D>0?int(Blue):int(Red)):int(White),V(-14,D*(7.5+15*I),RoofZ+11),V(24,14,8),.84);
                }
                Panel(Charcoal,V(-14,0,RoofZ+15),V(19,117,2));
                Rod(Iron,V(-194,60,86),V(-209,60,168),.9,6,.48);
                Rod(Tread,V(-194,60,84),V(-196,60,94),2.6,8);
            }
        }

        void Seats()
        {
            Panel(Hide,V(-126,0,80),V(110,164,12),.97);
            for (double D:{-1.,1.})
            {
                const int Cloth=Wagon?int(Waxed):int(Hide);
                const double Y=D*40;
                Panel(Hide,V(19,Y,42),V(54,54,19),.94);
                Panel(Cloth,V(-4,Y,71),V(17,53,60),.83,V(-10,0,0));
                Panel(Hide,V(-87,Y,80),V(19,69,44),.81,V(-9,0,0));
                for (double X:{-14.,-96.})
                {
                    Rod(Zinc,V(X,Y-7,97),V(X,Y-7,111),1);
                    Rod(Zinc,V(X,Y+7,97),V(X,Y+7,111),1);
                    Panel(Cloth,V(X,Y,112),V(14,31,18),.88,V(-2,0,0));
                }
                Rod(Tread,V(-15,63*D,122),V(-28,75*D,62),2.4,6);
                Panel(Tread,V(24,77*D,64),V(56,11,8),1.);
                Panel(Zinc,V(36,73*D,68),V(10,6,2));
            }
            Panel(Tread,V(32,0,49),V(76,25,36),.87);
            Rod(Iron,V(36,0,67),V(33,0,77),1.8);
            Panel(Hide,V(32,0,79),V(10,7,6));
            Rod(Tread,V(42,0,RoofZ-5),V(54,0,126),1.35);
            Panel(Charcoal,V(53,0,127),V(4,26,8),.98);
            Panel(Zinc,V(51,0,127),V(.7,23,6),1.);
        }

        void Dash()
        {
            Panel(Tread,V(86,0,74),V(41,166,27),.97,V(-4,0,0));
            Panel(Hide,V(67,0,82),V(12,161,11),.94);
            Panel(Iron,V(60,7,79),V(3,138,2.4),1.);
            for (double Y:{-65.,-15.,14.,62.})
            {
                Panel(Charcoal,V(60,Y,83),V(3,14,7),1.);
                for (double Z:{81.,83.,85.}) Panel(Iron,V(58.3,Y,Z),V(1,12,.62),1.);
            }
            Panel(Charcoal,V(68,-40,87),V(17,40,13),.8);
            for (double Y:{-48.,-32.})
            {
                const V N=V(-.866,0,.5).GetSafeNormal();
                const V P(58,Y,86);
                Rod(Tread,P-N*3.,P,7.1,16);
                Rim(Zinc,P,N,7.2,6.2,1,16);
                const V Up(.5,0,.866);
                for (int I=-5;I<=5;++I)
                {
                    const V R=Up*FMath::Cos(I*.42)+V::RightVector*FMath::Sin(I*.42);
                    Rod(I>=4?int(Red):int(Ivory),P+R*4.65+N*.24,P+R*5.7+N*.24,.22,5);
                }
                Rod(Lamp,P+N*.53,P+N*.53+Up*3.1+V(0,Y<-40?-3:3,0),.28,6);
                Rod(Zinc,P,P+N*.83,.85,8);
            }
            const V Hub(51,-40,77);
            const V Axis=V(-.94,0,.34).GetSafeNormal();
            Rod(Tread,V(69,-40,69),Hub,4.);
            Rim(Tread,Hub,Axis,18.,14.8,3.7,28);
            for (double D:{-1.,1.}) Rod(Iron,Hub,Hub+V(-1,D*16,-3),2.4,6);
            Rod(Iron,Hub,Hub-V(5.5,0,15),2,6);
            Panel(Charcoal,Hub,V(6,16,9),.88);
            Panel(Zinc,Hub-V(3,0,0),V(1,7,2));
            // The fare meter, dispatch radio and school-run stereo share a
            // dashboard cutout. The top remains below the bonnet sight line.
            const double H=Taxi?93.:Police?90.:73.;
            Panel(Tread,V(68,0,H),V(15,26,12),.9);
            Panel(Iron,V(60,0,H),V(1,23,9),.96);
            Panel(Charcoal,V(59,0,H),V(1.5,19,7),1.);
            for (int I=0;I<5;++I)
                Panel(Taxi?Lamp:Blue,V(58,-7+I*3,H),V(.6,1.75,I%2?1.4:3.3),1.);
            Rod(Zinc,V(60,7,H),V(57.8,7,H),1.4,8);
        }

        void Fascia()
        {
            for (double F:{-1.,1.})
            {
                Panel(Paint,V(F*216,0,48),V(8,150,46),1.);
                Panel(Charcoal,V(F*217,0,30),V(15,163,17),.99);
                Panel(Police?int(Iron):Paint,V(F*217,0,38),V(13,163,10),.98);
                Panel(Zinc,V(F*224,0,41),V(2,154,2),1);
                // Recessed enamel number plate on the front and rear aprons.
                const double Z=F>0?33.:49.;
                Panel(Tread,V(224*F,0,Z),V(3,35,16),1);
                Panel(Ivory,V(226*F,0,Z),V(1,32,13),1);
                Panel(Enamel,V(226.8*F,0,Z+4),V(.55,30,2),1);
                for (int I=0;I<7;++I)
                    Panel(Charcoal,V(227*F,-12+I*4,Z-1),V(.6,I%3?2.4:1.2,5),1);
            }
            // Lamps and grille sit forward of the rolled corners of the hood.
            Panel(Tread,V(220,0,57),V(6,159,24),.96);
            for (int I=-2;I<=2;++I)
                Panel(I%2?int(Iron):int(Zinc),V(223.6,0,57+3.9*I),V(1.5,74,1.15),1);
            Panel(Tread,V(224,0,58),V(2,17,10),.86);
            Panel(Police?int(Brass):int(Zinc),V(225.3,0,58),V(1.5,8,4),.8);
            Panel(Paint,V(-217,0,72),V(9,154,17),.96,V(1,0,0));
            Panel(Tread,V(-221,0,62),V(6,154,16),1.);
            Panel(Zinc,V(-224,0,69),V(2,148,2.2),1.);
            if (Police)
            {
                Legend(Ivory,"POLICE",6,V(-225,-30.6,57),V::RightVector,1.8);
                Rod(Charcoal,V(231,-47,53),V(231,47,53),3.2);
                Rod(Charcoal,V(231,-47,67),V(231,47,67),3.2);
                Panel(Paint,V(-218,0,85),V(20,156,4),.9,V(-2,0,1));
            }
            for (double D:{-1.,1.})
            {
                if (Wagon)
                {
                    Panel(Zinc,V(223.4,58*D,60),V(3,36,16));
                    Panel(White,V(224.7,58*D,61),V(2,31,9));
                }
                else
                {
                    LampUnit(V(223,52*D,60),7.2,White);
                    LampUnit(V(223,68*D,60),6.6,White);
                }
                if (Police)
                {
                    Rod(Charcoal,V(230,D*44,25),V(230,D*44,80),4.);
                    Rod(Charcoal,V(219,D*44,32),V(230,D*44,32),3.5);
                    Rod(Charcoal,V(219,D*44,76),V(230,D*44,76),3.5);
                }
                Panel(Lamp,V(224,76*D,53),V(2,4,8));
                Panel(Tread,V(224,D*57,30),V(3,31,9));
                Panel(Ivory,V(225.6,D*62,30),V(1.6,13,4));
                for (int I=0;I<3;++I)
                    Panel(I==2?int(Lamp):int(Red),V(-224.6,D*(46+I*12),61),V(2,10,10));
                Rod(Iron,V(-205,D*60,19),V(-225,D*60,19),5.2,12);
                Rod(Tread,V(-224,D*60,19),V(-226,D*60,19),4.2,12);
                // Pressings, indicators and rub marks on the outer wings.
                Rod(Paint,V(109,D*52,86),V(201,D*39,76),1.4,6);
                Rod(Iron,V(180,D*90,36),V(198,D*88,39),.95,6);
                Panel(Lamp,V(184,D*90,60),V(12,2,4),1.);
                Panel(Red,V(-183,D*90,61),V(14,2,5),1.);
            }
        }
    };
}

UStaticMesh* BuildSaloon(EGreylineDrive Kind,int32 Paint)
{
    Saloon::FBody Car(Kind,Paint);
    Car.Shell();
    Car.Cabin();
    Car.Seats();
    Car.Dash();
    Car.Fascia();
    return Car.Build();
}
}
