#include "GreylineRover.h"
#include "MotorCoachwork.h"
#include "StreetFleet.h"

namespace StreetCars
{
namespace Commercial
{
    using namespace AshMotorArt;

    // X points down the road, Z is measured from the tyre contact plane.
    // Build into one shared shell. The wheels and headlight beams are separate.
    struct FBody : FCoach
    {
        void Box(int M,V Centre,V Size,V Offset=V::ZeroVector)
        {
            const V X(Size.X*.5,0,0), Y(0,Size.Y*.5,0);
            const V Low=Centre-V(0,0,Size.Z*.5), High=Centre+V(0,0,Size.Z*.5)+Offset;
            const V L[]={Low-X-Y,Low+X-Y,Low+X+Y,Low-X+Y};
            const V H[]={High-X-Y,High+X-Y,High+X+Y,High-X+Y};
            Bridge(M,L,H,4,Low,High);
        }

        // A single pane. The project's translucent glass is already two-sided.
        void Window(V A,V B,V C,V D)
        {
            Tri(Glazing,A,B,C,V(0,0,130));
            Tri(Glazing,A,C,D,V(0,0,130));
        }

        // Amber split-flap lettering. Facing the front of the coach, screen
        // right points along -Y. Reverse that direction on the rear panel.
        void Destination(V P,double Direction,double Dot,bool Full)
        {
            static const uint8 Letters[][5]={
                {7,5,5,5,7},{5,5,7,1,1},{0,0,0,0,0},{6,5,5,5,6},
                {7,4,6,4,7},{7,5,7,4,4},{7,5,5,5,7},{7,2,2,2,2}};
            const int Count=Full?8:2;
            const V Right(0,-Dot*Direction,0), Down(0,0,-Dot);
            for (int I=0;I<Count;++I)
                for (int R=0;R<5;++R)
                    for (int C=0;C<3;++C)
                    {
                        if (!(Letters[I][R] & (4>>C))) continue;
                        const V A=P+Right*(4*I+C-Count*2+.56)+Down*(R-2.44);
                        const V U=Right*.88, T=Down*.88;
                        Tri(Lamp,A,A+U,A+U+T,V::ZeroVector);
                        Tri(Lamp,A,A+U+T,A+T,V::ZeroVector);
                    }
        }

        void PlateNumber(double X,double Y,double Z)
        {
            const double D=FMath::Sign(X);
            Box(Tread,V(X,Y,Z),V(2,36,16));
            Box(Bone,V(X+1.2*D,Y,Z),V(1,34,14));
            for (int I=0;I<9;++I)
                Box(Charcoal,V(X+1.9*D,Y+I*3-12,Z),V(.5,I%3?2:1,I%2?7:8));
            for (double S:{-1.,1.}) Rod(Iron,V(X+D,Y+S*15,Z+5),V(X+2*D,Y+S*15,Z+5),.7,6);
        }

        // Form the side skins around the turning envelope. The vertical ends
        // run down to the rocker, leaving the full lower half of the tyre open.
        void Arch(double Axle,double Side,double Width,double Tyre,double Belt,int M)
        {
            const double R=Tyre+7;
            const V In(0,-Side*6,0);
            auto Point=[=](int I)
            {
                const double A=UE_DOUBLE_PI*I/12;
                return V(Axle+R*FMath::Cos(A),Side*Width,Tyre+R*FMath::Sin(A));
            };
            for (int I=0;I<12;++I)
            {
                const V A=Point(I), B=Point(I+1);
                const V C(B.X,B.Y,Belt), D(A.X,A.Y,Belt);
                const V Inside=(A+B+C+D)*.25+In*.5;
                Tri(M,A,B,C,Inside);
                Tri(M,A,C,D,Inside);
                Tri(M,A+In,B+In,C+In,Inside);
                Tri(M,A+In,C+In,D+In,Inside);
                Rod(Tread,A,B,2.8,6);
            }
            for (double S:{-1.,1.})
                Box(Tread,V(Axle+S*R,Side*Width,(Tyre+23)*.5),V(5,5,Tyre-23));
            // Close the inboard and end faces of the raised wheel tubs so
            // passengers never see the street through the cabin floor.
            const double Floor=Width>110?56:42;
            const double Inner=Width>110?52:42;
            const double Y=Side*(Inner+Width-4)*.5;
            const double Span=Width-4-Inner;
            Box(Charcoal,V(Axle,Y,Belt-4),V(2*R+1,Span,7));
            Box(Charcoal,V(Axle,Side*Inner,(Floor+Belt-4)*.5),V(2*R,3,Belt-4-Floor));
            for (double S:{-1.,1.})
                Box(Charcoal,V(Axle+S*R,Y,(Floor+Belt-4)*.5),V(3,Span,Belt-4-Floor));
            Box(Tread,V(Axle-R-2,Side*(Width-16),20),V(3,26,19));
            Rod(Iron,V(Axle,0,Tyre),V(Axle,(Width-19)*Side,Tyre),5,10);
        }

        void Skirt(double A,double B,double Side,double Width,double Belt,int M)
        {
            const double X=(A+B)*.5;
            Box(Hide,V(X,Side*Width*.69,Width>110?56:42),V(B-A,Width*.54,9));
            Box(M,V(X,(Width-4)*Side,(Belt+24)*.5),V(B-A,8,Belt-24));
            Box(Charcoal,V(X,(Width-4)*Side,24),V(B-A,10,6));
            Box(Zinc,V(X,(Width+.5)*Side,31),V(B-A,1.5,2));
            for (double U:{A+5,B-5})
                Box(Bone,V(U,(Width+1)*Side,39),V(6,1.5,3));
        }

        void Seat(double X,double Y,double Base,double Floor,double Width,int Cloth)
        {
            Panel(Charcoal,{X,Y,(Base+Floor)*.5},{26,Width*.6,Base-Floor});
            Panel(Cloth,{X,Y,Base+4},{42,Width,9},.95);
            Panel(Cloth,{X-18,Y,Base+29},{9,Width,51},.92,{-7,0,0});
            Rod(Iron,{X-26,Y-Width*.4,Base+55},{X-26,Y+Width*.4,Base+55},1.7,8);
        }

        // Keep the instrument binnacle below the forward ray of each cab.
        void Controls(V Eye,bool CityBus)
        {
            const V N=V(-1,0,.58).GetSafeNormal(), Up(N.Z,0,-N.X), Y=V::RightVector;
            const V Hub=Eye+V(43,0,-45);
            Rod(Charcoal,Hub-N*37,Hub,4.1,12);
            Rim(Tread,Hub,N,CityBus?22:19,CityBus?19:16,3.5,28);
            for (double Sign:{-1.,1.})
            {
                Rod(Iron,Hub,Hub+Y*Sign*(CityBus?20:17),2.2,8);
                const V Gauge=Eye+V(67,Sign*9,-39);
                Rod(Tread,Gauge-N*12,Gauge,8,16);
                Rim(Zinc,Gauge,N,7.6,6.5,1.5,20);
                auto Radial=[&](double Angle,double Radius)
                {
                    return Gauge+N*.8+(Up*FMath::Cos(Angle)+Y*FMath::Sin(Angle))*Radius;
                };
                for (int J=-6;J<=6;++J)
                    Rod(J>4?int(Lamp):int(Ivory),Radial(J*.37,J%3?5.2:4.45),Radial(J*.37,5.9),.22,5);
                Rod(Copper,Gauge+N*1.2,Radial(Sign*.83,5.1)+N*.4,.34,6,.4);
                Rod(Iron,Gauge,Gauge+N*1.5,.9,8);
            }
            Rod(Iron,Hub,Hub-Up*(CityBus?20:17),2.3,8);
            Rod(Hide,Hub-N*3,Hub+N*3,6,12,.82);
            Rod(Brass,Hub+N*3,Hub+N*3.6,2.8,8);
            const V Radio=Eye+V(67,34,-47);
            Box(Iron,Radio,{20,21,15});
            Box(Tread,Radio-V(10,0,0),{2,18,11});
            Box(Blue,Radio+V(-11.1,0,2),{.5,15,3});
            for (int I=-2;I<=2;++I)
            {
                const V Knob=Radio+V(-11,I*3,-2);
                Rod(I==2?int(Lamp):int(Zinc),Knob,Knob-V(1.4,0,0),.95,7);
            }
        }

        void Mirror(V Mount,double D,double Size)
        {
            const V End=Mount+V(8,21*D,4)*Size;
            Rod(Iron,Mount,End,1.7*Size,8);
            Box(Tread,End,{6*Size,12*Size,21*Size});
            Box(Zinc,End-V(3*Size,0,0),{Size,10*Size,18*Size});
        }
    };

    struct FTransit : FBody
    {
        void Entrance(double X)
        {
            // Two folding leaves on the kerb side, with lower vision panes.
            for (double S:{-1.,1.})
            {
                const double U=X+S*25;
                for (double Edge:{U-23,U+23})
                    Box(Tread,{Edge,119,134},{4,6,222});
                Box(Alloy,{U,119,44},{43,6,42});
                Box(Tread,{U,119,135},{43,6,9});
                Box(Tread,{U,119,239},{43,6,12});
                Window({U-21,119,65},{U+21,119,65},{U+21,119,131},{U-21,119,131});
                Window({U-21,119,139},{U+21,119,139},{U+21,119,234},{U-21,119,234});
                Rod(Bone,{U,113,97},{U,113,180},1.6,7);
                Rod(Iron,{U,113,105},{U,120,105},1.3,7);
                Rod(Iron,{U,113,172},{U,120,172},1.3,7);
                Box(Bone,{U,122,51},{41,1,4});
                Rod(Bone,{X+S*49,78,58},{X+S*49,78,249},1.8,8);
            }
            Box(Hide,{X,74,56},{100,55,9});
            Box(Charcoal,{X,105,27},{102,44,8});
            Box(Bone,{X,126,29},{97,3,3});
            Box(Iron,{X,115,247},{103,17,6});
        }

        void Sidewall(double D)
        {
            Arch(-257,D,122,46,112,Alloy);
            Arch(257,D,122,46,112,Alloy);
            auto Run=[&](double A,double B,int Bays)
            {
                const double X=(A+B)*.5;
                Box(Ivory,{X,118*D,118},{B-A,8,13});
                Box(Bone,{X,122.4*D,112.5},{B-A,1,3});
                Box(Tread,{X,118*D,126},{B-A,8,6});
                Box(Tread,{X,118*D,242},{B-A,8,9});
                for (int I=0;I<=Bays;++I)
                {
                    const double U=A+(B-A)*I/Bays;
                    Box(Charcoal,{U,117*D,183},{6,9,112});
                    if (I==Bays) break;
                    const double End=A+(B-A)*(I+1)/Bays;
                    Window({U,119*D,127},{End,119*D,127},{End,119*D,239},{U,119*D,239});
                    if (U<300) Box(Tread,{(U+End)*.5,119*D,207},{End-U,4,3});
                }
            };
            Skirt(-440,-310,D,122,112,Alloy);
            if (D>0)
            {
                Run(-440,-170,2);
                Run(-70,330,3);
                Skirt(-204,-170,D,122,112,Alloy);
                Skirt(-70,204,D,122,112,Alloy);
                Skirt(310,330,D,122,112,Alloy);
                Skirt(430,440,D,122,112,Alloy);
                Entrance(-120);
                Entrance(380);
            }
            else
            {
                Run(-440,304,6);
                Run(304,436,1);
                Skirt(-204,204,D,122,112,Alloy);
                Skirt(310,440,D,122,112,Alloy);
                // Fuel hatch, battery tray and access catches.
                for (double X:{-130.,0.,130.})
                {
                    Box(Charcoal,{X,-122,71},{123,2,65});
                    Box(Alloy,{X,-123,71},{120,2,61});
                    Box(Iron,{X,-125,93},{13,3,4});
                }
            }
            for (int I=0;I<6;++I)
                Box(Charcoal,{-386,D*123,63+I*6.},{84,3,3});
            Box(Ivory,{-5,D*118,257},{870,8,22});
            Box(Alloy,{-5,D*122,263},{870,1.3,5});
            for (double X:{-416.,0.,416.})
                Box(Lamp,{X,D*122,253},{9,2,3});
            for (double X:{-430.,-229.,-28.,173.,298.})
                Rod(Bone,{X,D*38,60},{X,D*38,258},1.55,8);
            Rod(Bone,{-430,D*38,230},{298,D*38,230},1.5,8);
            for (int I=0;I<9;++I)
            {
                const double X=-399+81*I;
                Rod(Tread,{X,D*38,230},{X,D*38,211},1.1,6);
                Rim(Bone,{X,D*38,205},V::RightVector,7,5,3,10);
                if (D>0 && FMath::Abs(X+120)<80) continue;
                const bool Raised=FMath::Abs(FMath::Abs(X)-257)<80;
                Seat(X,D*79,Raised?115:95,Raised?111:60,66,Enamel);
            }
        }

        void Front()
        {
            // Nearly upright screen and raked top destination box.
            Box(Ivory,{443,0,68},{17,228,88});
            Box(Tread,{444,0,113},{15,229,7});
            Window({449,-115,114},{449,115,114},{432,115,245},{432,-115,245});
            Box(Charcoal,{449,0,179},{6,4,132},{-17,0,0});
            Box(Charcoal,{427,0,262},{19,224,36});
            Box(Tread,{437,0,262},{2,211,28});
            Destination({438.4,0,262},1,4.55,true);
            Box(Alloy,{452,0,67},{2,221,40});
            Box(Tread,{449,0,38},{15,231,19});
            Box(Iron,{456,0,38},{2,205,6});
            Box(Charcoal,{452,0,66},{6,90,28});
            for (int I=0;I<4;++I) Box(Zinc,{455,0,56+I*6.},{2,85,2});
            PlateNumber(456,0,39);
            for (double D:{-1.,1.})
            {
                Box(Ivory,{441,115*D,68},{13,12,89});
                Box(Charcoal,{443,116*D,180},{15,12,132},{-13,0,0});
                Box(Ivory,{431,115*D,262},{15,13,34});
                Box(Charcoal,{452,D*83,67},{4,51,26});
                LampUnit({455,D*84,67},8.1,White);
                LampUnit({455,D*65,67},6,White);
                Box(Lamp,{455,103*D,67},{3,6,18});
                // Paired blades lie along the lower edge of the glass.
                Rod(Iron,{452,D*93,110},{451,D*52,124},1.1,6);
                Rod(Tread,{450,D*84,129},{452,D*14,119},1.15,6);
                Mirror({424,D*116,197},D,1.34);
            }
            Box(Charcoal,{422,-59,105},{42,120,54});
            Box(Tread,{420,-58,132},{46,119,5});
            Box(Iron,{419,30,96},{36,38,74});
            Box(Tread,{417,30,134},{39,41,6});
            Box(Lamp,{417,30,138},{21,6,2});
            Seat(335,-67,105,60,47,Hide);
            Controls(Find(EGreylineDrive::Bus)->Eye,true);
        }

        void Rear()
        {
            Box(Alloy,{-445,0,71},{17,227,92});
            Box(Ivory,{-445,0,124},{17,227,17});
            Box(Charcoal,{-445,0,137},{17,219,10});
            Window({-450,-105,141},{-450,105,141},{-450,105,237},{-450,-105,237});
            Box(Ivory,{-445,0,251},{17,223,31});
            Box(Tread,{-454,0,251},{2,53,27});
            Destination({-455.4,0,251},-1,4,false);
            Box(Iron,{-454,0,82},{3,152,55});
            for (int I=0;I<7;++I)
                Box(Tread,{-456,0,61+7.*I},{3,144,4});
            Box(Tread,{-449,0,37},{16,228,18});
            PlateNumber(-457,0,37);
            for (double D:{-1.,1.})
            {
                Box(Ivory,{-443,D*113,146},{15,17,244});
                Box(Tread,{-453,96*D,93},{5,22,73});
                for (int I=0;I<3;++I)
                    Rod(I==2?int(Lamp):int(Red),{-455,96*D,71+22.*I},{-458,96*D,71+22.*I},7,12);
                Box(Red,{-454,88*D,250},{3,25,7});
            }
        }

        void BuildBody()
        {
            Box(Charcoal,{0,0,40},{879,102,34});
            Box(Hide,{0,0,56},{884,108,10});
            for (double D:{-1.,1.}) Sidewall(D);
            Front();
            Rear();
            Loft(Ivory,{{{-454,0,270},105,7},{{-440,0,272},122,13},{{409,0,272},122,13},
                {{438,0,273},109,9}},V::RightVector,V::UpVector,24,.27);
            // Roof-mounted cooling cassette, guards and inspection hatches.
            Panel(Iron,{-230,0,291},{297,163,19},.96);
            for (double X:{-294.,-166.})
            {
                Rod(Tread,{X,0,298},{X,0,301},56,24);
                Rim(Zinc,{X,0,301},V::UpVector,56,52,3,28);
                for (int I=-4;I<=4;++I)
                {
                    const double Span=FMath::Sqrt(54.*54.-I*I*121.);
                    Rod(Iron,{X+I*11,-Span,302},{X+I*11,Span,302},1.3,6);
                }
                Rod(Zinc,{X,0,301},{X,0,304},10,12);
            }
            for (double X:{50.,246.})
            {
                Panel(Charcoal,{X,0,285},{85,93,5});
                Panel(Ivory,{X,0,288},{79,87,6});
            }
        }
    };

    struct FShuttle : FBody
    {
        void Sidewall(double D,int M)
        {
            Arch(-147,D,95,35,86,M);
            Arch(147,D,95,35,86,M);
            Skirt(-227,-189,D,95,86,M);
            Skirt(-105,105,D,95,86,M);
            Skirt(189,226,D,95,86,M);
            Box(M,{-14,91*D,97},{427,8,22});
            Box(Ivory,{-12,95.5*D,95},{428,2,8});
            Box(Charcoal,{-13,91*D,108},{425,8,5});
            // The raised window band converges on the narrow roof gutters.
            Window({-226,91*D,108},{197,91*D,108},{142,83*D,183},{-226,83*D,183});
            for (double U:{-225.,-114.,25.})
                Box(M,{U,91*D,146},{12,8,78},{0,-8*D,0});
            Box(Tread,{193,91*D,146},{9,9,77},{-54,-8*D,0});
            Box(Ivory,{198,91*D,146},{7,9,77},{-54,-8*D,0});
            Box(Tread,{-42,83*D,182},{368,8,6});
            Box(M,{-42,83*D,189},{368,9,10});
            for (double U:{-117.,20.,31.}) Box(Tread,{U,95*D,97},{1.6,4,22});
            Box(Tread,{25,95*D,56},{2,3,64});
            for (double U:{-7.,52.})
            {
                Box(Tread,{U,95.5*D,80},{23,2,7});
                Box(Zinc,{U,97*D,81},{17,2,2.4});
            }
            // Rearward sliding track and a scuffed tubular running board.
            Box(Charcoal,{-165,96*D,99},{116,3,6});
            Box(Zinc,{-165,97.6*D,99},{109,1,2.2});
            Rod(Iron,{-91,97*D,20},{89,97*D,20},3.1,8);
            for (double U:{-79.,74.})
                Rod(Charcoal,{U,78*D,25},{U,97*D,20},2.7,7);
            Mirror({170,D*89,129},D,.82);
            for (double X:{-158.,-39.,72.})
                Seat(X,D*43,X<-100?89:70,X<-100?85:46,56,X>0?int(Hide):int(Waxed));
        }

        void Bonnet(int M)
        {
            // Short sloping bonnet, wrap-around bumper and a single broad windscreen.
            Box(M,{226,0,56},{17,174,65});
            Loft(M,{{{185,0,96},92,11},{{204,0,96},94,10},{{227,0,91},91,8},
                {{235,0,88},84,5}},V::RightVector,V::UpVector,20,.35);
            Box(Tread,{200,0,108},{6,180,5});
            Window({200,-92,108},{200,92,108},{144,83,183},{144,-83,183});
            Box(Tread,{236,0,73},{4,92,29});
            for (int I=0;I<4;++I) Box(Zinc,{238,0,62+6.*I},{1.4,89,2});
            Box(Charcoal,{232,0,41},{16,185,24});
            Box(Iron,{240,0,43},{2,150,5});
            PlateNumber(241,0,42);
            for (double D:{-1.,1.})
            {
                Box(Charcoal,{235,67*D,74},{6,42,25});
                Box(White,{238,64*D,76},{3,27,15});
                Box(Lamp,{237,83*D,75},{5,8,16});
                Box(Tread,{237,69*D,41},{7,25,9});
                Box(Bone,{241,68*D,41},{2,17,5});
                Rod(Tread,{204,77*D,105},{195,33*D,117},.85,6);
                Rod(Charcoal,{191,62*D,122},{199,6*D,112},1.3,6);
            }
            Box(Charcoal,{172,0,92},{40,178,35});
            Panel(Tread,{169,0,110},{47,176,8});
            Controls(Find(EGreylineDrive::Van)->Eye,false);
        }

        void Rear(int M)
        {
            Box(M,{-229,0,69},{11,179,88});
            Box(M,{-229,0,184},{10,163,22});
            Box(Charcoal,{-229,0,114},{10,163,6});
            Box(Charcoal,{-229,0,173},{10,163,6});
            for (double D:{-1.,1.})
            {
                Box(M,{-229,D*85,143},{11,15,78},{0,-D*6,0});
                Window({-230,0,115},{-230,D*80,115},{-230,D*76,173},{-230,0,173});
                Box(Tread,{-235,D*80,79},{3,15,54});
                Box(Red,{-237,D*80,88},{3,12,30});
                Box(Lamp,{-237,D*80,66},{3,12,10});
                Box(Ivory,{-235,D*34,95},{2,66,8});
                for (double Z:{56.,133.})
                    Box(Iron,{-236,D*69,Z},{5,15,5});
            }
            Box(Tread,{-235,0,111},{2,3,157});
            Box(Charcoal,{-230,0,145},{10,7,62});
            Box(Charcoal,{-233,0,34},{15,185,18});
            PlateNumber(-235,-32,69);
            Box(Tread,{-236,15,83},{3,16,6});
            Box(Zinc,{-238,15,84},{2,13,2});
            Box(Red,{-234,0,184},{2,49,5});
        }

        void Rack(bool Loaded)
        {
            Loft(Ivory,{{{-234,0,192},76,3},{{-226,0,194},87,9},{{116,0,194},87,7},
                {{150,0,189},81,5}},V::RightVector,V::UpVector,20,.47);
            for (double D:{-1.,1.})
            {
                Rod(Charcoal,{-200,D*72,210},{84,D*72,210},2.4,8);
                for (double X:{-180.,-55.,65.})
                    Box(Iron,{X,D*72,203},{15,8,15});
            }
            for (double X:{-180.,-55.,65.})
                Rod(Zinc,{X,-74,210},{X,74,210},2,8);
            if (Loaded)
            {
                // A tarpaulin secured to the rails by two webbing straps.
                Loft(Olive,{{{-188,0,222},45,7},{{-168,0,224},58,12},{{-67,0,225},59,13},
                    {{-41,0,222},49,8}},V::RightVector,V::UpVector,16,.58);
                for (double X:{-155.,-81.})
                {
                    Box(Hide,{X,0,238},{7,89,2});
                    for (double D:{-1.,1.})
                    {
                        Box(Hide,{X,D*72,224},{7,3,28},{0,-30*D,0});
                        Box(Brass,{X,D*63,221},{10,5,6});
                    }
                }
            }
        }

        void BuildBody(int Paint)
        {
            const int M=Paint?Oxblood:Jade;
            Box(Charcoal,{0,0,32},{452,84,23});
            Box(Hide,{0,0,42},{452,88,10});
            for (double D:{-1.,1.}) Sidewall(D,M);
            Bonnet(M);
            Rear(M);
            Rack(Paint!=0);
        }
    };
}

UStaticMesh* BuildCommercial(EGreylineDrive Kind,int32 Paint)
{
    if (Kind==EGreylineDrive::Bus)
    {
        Commercial::FTransit Bus;
        Bus.BuildBody();
        return Bus.Build();
    }
    if (Kind==EGreylineDrive::Van)
    {
        Commercial::FShuttle Van;
        Van.BuildBody(Paint);
        return Van.Build();
    }
    return nullptr;
}
}
