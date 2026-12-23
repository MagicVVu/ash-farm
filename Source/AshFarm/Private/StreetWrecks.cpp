#include "StreetAftermath.h"
#include "MotorCoachwork.h"

namespace StreetAftermath
{
namespace
{
    using namespace AshMotorArt;

    // Bake wheels, frame and torn skins into one instanced shell. Only four
    // opaque finishes are used, including the backs of exposed metal sheets.
    struct FWreck : FCoach
    {
        void Face(int M,V A,V B,V C,V D,V Inside)
        {
            Tri(M,A,B,C,Inside);
            Tri(M,C,D,A,Inside);
        }

        void Sheet(int M,V A,V B,V C,V D)
        {
            V Normal=V::CrossProduct(B-A,C-A).GetSafeNormal();
            if (V::DotProduct(Normal,A-V(0,0,45))<0.) Normal=-Normal;
            Face(M,A,B,C,D,A-Normal);
            Face(Charcoal,A,B,C,D,A+Normal);
        }

        // Flatten the burned tyres against the road. The wheel at the impact
        // corner has lost its tyre and hangs askew on its exposed brake drum.
        void Wheel(double X,double Side,bool Stripped)
        {
            const V Centre(X,Side*75,Stripped?21.:24.);
            const FRotator Toe(0,Stripped?24.*Side:0.,0);
            const V Axle=Toe.RotateVector(V(0,Side,0));
            const V Along=Toe.Vector();
            const V Hub=Centre+Axle*9;
            auto Ring=[&](int I,double R,double Offset)
            {
                const double Angle=I*UE_DOUBLE_PI/6.;
                V P=Centre+Axle*Offset+R*(Along*FMath::Cos(Angle)+V::UpVector*FMath::Sin(Angle));
                P.Z=FMath::Max(0.,P.Z);
                return P;
            };
            for (int I=0;I<12;++I)
            {
                const int J=I+1;
                const double R=Stripped?21.:30.;
                Face(Stripped?Iron:Tread,Ring(I,R,-12),Ring(J,R,-12),Ring(J,R,11),Ring(I,R,11),Centre);
                if (!Stripped)
                    Face(Tread,Ring(I,R,11),Ring(J,R,11),Ring(J,21,11),Ring(I,21,11),Centre);
                Face(Iron,Ring(I,21,11),Ring(J,21,11),Ring(J,17,12),Ring(I,17,12),Centre);
                Tri(I%2?Charcoal:Tread,Hub,Ring(I,17,12),Ring(J,17,12),Centre);
            }
            Rod(Oxblood,Hub,Hub+Axle*5,10,6,.7);
        }

        void Fender(double X,double D,int Paint)
        {
            const V Inside(X,0,40);
            auto Arch=[&](int I)
            {
                const double A=I*UE_DOUBLE_PI/6.;
                return V(X+35*FMath::Cos(A),90*D,24+35*FMath::Sin(A));
            };
            for (int I=0;I<6;++I)
            {
                const V A=Arch(I), B=Arch(I+1);
                Face(Paint,A,B,{B.X,86*D,69},{A.X,86*D,69},Inside);
                const V Lip(0,-30*D,0);
                Face(Tread,A,B,B+Lip,A+Lip,{X,86*D,68});
            }
            const double F=FMath::Sign(X);
            Face(Paint,{172*F,90*D,24},{211*F,74*D,18},{209*F,72*D,57},{172*F,86*D,69},Inside);
            Face(Paint,{102*F,86*D,69},{172*F,86*D,69},{209*F,72*D,57},{102*F,64*D,74},Inside);
            Face(Tread,{102*F,64*D,74},{209*F,72*D,57},{179*F,60*D,21},{102*F,60*D,21},
                {X,89*D,42});
        }

        void Cab(bool Pickup)
        {
            // One roof corner has buckled down onto the seat. Keep open
            // silhouettes through the missing glass and the torn door.
            const double Back=Pickup?-24.:-99., Height=Pickup?137.:127.;
            const V Rear(Back,0,Height-5), Front(42,0,Height-8);
            const V Buckle(-8,-13,Height-31);
            for (double D : {-1.,1.})
            {
                const V A(Back,67*D,Height+4*D), B(42,62*D,Height+11*D-8);
                const V Sill(Pickup?-37.:-156.,84*D,71);
                Rod(Oxblood,Sill,A,7,4);
                Rod(Iron,B,{101,82*D,70},5,4);
                if (!Pickup) Rod(Charcoal,{-12,86*D,66},{-19,65*D,112},4,4);
                Rod(Charcoal,A,B,4,4);
                Sheet(Pickup?int(Charcoal):int(Oxblood),A,B,Front,Buckle);
                Sheet(Oxblood,A,Buckle,Rear,{Back-9,35*D,Height-11});
                // Exposed seat backs, tilted by the impact.
                Panel(Tread,{15,39*D,60},{17,46,62},.79,{-13,6*D,0});
                Rod(Iron,{-102,85*D,14},{102,85*D,14},6,4);
                if ((D<0)==Pickup)
                {
                    const V Dent(46,71*D,43);
                    Sheet(Oxblood,{-16,89*D,15},{101,89*D,17},Dent,{-9,92*D,67});
                    Sheet(Oxblood,{-9,92*D,67},{97,85*D,75},{101,89*D,17},Dent);
                    Rod(Iron,{-3,90*D,58},{18,85*D,58},2,4);
                }
                else
                {
                    Sheet(Charcoal,{-13,87*D,14},{46,84*D,16},{15,94*D,33},{-19,85*D,54});
                    Sheet(Oxblood,{79,88*D,15},{102,89*D,15},{101,86*D,74},{64,97*D,55});
                }
                Sheet(Pickup?int(Iron):int(Charcoal),{-102,89*D,18},{-16,88*D,14},
                    {-18,86*D,69},{-102,86*D,69});
            }
            Panel(Charcoal,{92,0,56},{24,163,45},.93);
        }

        void Nose(bool Pickup)
        {
            Panel(Tread,{157,0,38},{107,134,33});
            Panel(Iron,{149,9,56},{51,65,23},.83,{6,-6,0});
            for (double D : {-1.,1.})
            {
                Rod(Oxblood,{109,68*D,72},{201,63*D,55},5,4);
                Rod(Charcoal,{160,20*D,57},{194,36*D,48},8,5);
                // A sheared bumper hangs by one end below the radiator.
                Rod(Iron,{214,84*D,23+D*15},{222,-8,28},7,4);
            }
            Panel(Charcoal,{202,0,38},{13,145,39},.89,{-5,0,0});
            for (int I=-2;I<=2;++I) Rod(Iron,{210,16.*I,25},{205,16.*I-7,53},2,4);
            if (Pickup)
            {
                // The hood has split down its centreline.
                Sheet(Charcoal,{102,-77,74},{201,-64,57},{174,-12,82},{105,4,72});
                Sheet(Oxblood,{105,4,72},{158,10,68},{187,67,46},{101,78,74});
            }
            else
            {
                // Folded hood, crimped across a diagonal over the engine.
                Sheet(Oxblood,{100,-78,74},{123,-62,121},{164,58,106},{99,77,75});
                Sheet(Iron,{123,-62,121},{142,-53,143},{187,39,99},{164,58,106});
            }
        }

        void Tail(bool Pickup)
        {
            Rod(Charcoal,{-216,-80,16},{-219,83,21},7,4);
            Panel(Charcoal,{-199,0,36},{32,148,43});
            if (!Pickup)
            {
                Panel(Oxblood,{-157,0,65},{115,166,14},.9,{8,0,6});
                Panel(Tread,{-218,-7,40},{7,114,17});
                Rod(Iron,{-223,-69,51},{-223,33,46},3,4);
                return;
            }
            // Ribbed cargo floor. A torn corner sags out of the tailgate.
            Panel(Tread,{-115,0,47},{180,143,9});
            for (int I=-2;I<=2;++I) Rod(Iron,{-204,20.*I,52},{-32,20.*I,52},2,4);
            for (double D : {-1.,1.})
            {
                const V Lip(-126,81*D,92);
                Sheet(Charcoal,{-35,82*D,63},{-126,85*D,65},Lip,{-36,86*D,88});
                Sheet(Oxblood,{-126,85*D,65},{-212,73*D,51},{-218,90*D,74+D*9},Lip);
                Rod(Iron,{-37,86*D,88},Lip,3,4);
            }
            Sheet(Oxblood,{-213,-77,50},{-215,78,52},{-223,85,81},{-231,-65,29});
            Panel(Charcoal,{-34,0,55},{12,166,60});
        }
    };
}

UStaticMesh* BuildWreck(int Variant)
{
    using namespace AshMotorArt;
    const bool Pickup=Variant==1;
    FWreck Hull;
    Hull.Panel(Tread,{0,0,15},{405,119,14},1.);
    for (double X : {-137.,137.})
    {
        Hull.Rod(Charcoal,{X,-74,24},{X,74,24},9,5);
        for (double D : {-1.,1.})
        {
            Hull.Wheel(X,D,Pickup?(X<0 && D<0):(X>0 && D>0));
            Hull.Fender(X,D,Pickup?int(Charcoal):int(Oxblood));
        }
    }
    Hull.Cab(Pickup);
    Hull.Nose(Pickup);
    Hull.Tail(Pickup);
    return Hull.Build();
}
}
