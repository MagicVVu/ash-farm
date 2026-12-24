#include "StoreyDressing.h"

#include "CitySupplies.h"
#include "Math/RandomStream.h"

namespace Storeys
{
namespace
{
// First ten indices follow ny_rooms.py. The remaining bays serve offices and civic buildings.
enum EUse
{
    Laundry, Market, Pharmacy, Radio, Kitchen, Library, Dorm, Lounge, Nursery, Purifier,
    Office, Ward, Classroom, Police, Transit, Machine, Archive
};

// Work in elevation, from left to right (U), away from the wall (V) and up (Z).
// Only the supporting furniture is solid. Handles, shelves and loose objects all
// share the building's decorative instance batches.
struct FBay
{
    FPlace Place;
    FSupply Supply;
    FStorage Storage;
    const FRandomStream& Random;
    double X,Y,Height;
    int32 Side,Hand;

    FVector Point(double U,double V,double Z) const
    {
        return Side?FVector(X-Side*Hand*U,Y-Side*V,Z):FVector(X-V,Y+Hand*U,Z);
    }

    void B(const char* M,double U,double V,double Z,double W,double D,double H,
           bool Solid=false,double Angle=0) const
    {
        const FVector P=Point(U,V,Z);
        Place(M,P.X,P.Y,Z,Side?W:D,Side?D:W,H,Solid,Hand*Angle);
    }

    void Put(ECitySupply Kind,double U,double V,double Base,int32 Count=1) const
    {
        // Mirror offsets with the bay, keeping labels upright and facing the aisle.
        Supply(Kind,Count,Point(U,V,Base),Side*90.);
    }

    const char* Dye() const
    {
        static constexpr const char* Stock[]={"olive","rust","painted","canvas","oxblood","wood"};
        return Stock[Random.RandRange(0,5)];
    }

    void Cross(double U,double V,double Z) const
    {
        B("oxblood",U,V,Z,38,2,38);
        B("paper",U,V+1.3,Z,28,1,9);
        B("paper",U,V+1.5,Z,9,1,28);
    }

    void Supplies(int32 Use,int32 Roll) const
    {
        const bool Clinic=Use==Pharmacy;
        const char* Frame=Clinic?"bone":Use==Library?"wood":"rust";
        const double Pitch=(FMath::Min(Height-10,200.)-44)/3;
        B("dark",0,13,21+1.5*Pitch,212,26,42+3*Pitch,true);
        for (int S:{-1,1})
        {
            B(Frame,S*104,25,21+1.5*Pitch,6,50,42+3*Pitch);
            B(Clinic?"bone":"wood",S*51,37,21,100,22,38);
            Storage(Point(S*51,50,21),Side*90.,{99,38},false,
                Clinic?ECitySupply::Medkit:S<0?ECitySupply::Crackers:ECitySupply::Apple,
                (Roll+(S<0?1:0))%3?1:0);
        }
        for (int I=0;I<=3;++I)
        {
            const double Z=44+I*Pitch;
            B(Frame,0,26,Z-2,216,52,4);
            if (I==3) break;
            const int N=Use==Library?7:4;
            for (int J=0;J<N;++J)
            {
                const double U=196.*((J+.5)/N-.5);
                const double H=Pitch-Random.RandRange(8,18);
                // Replace cartons with working supplies on two reachable shelves.
                // The first slot retains the old item and its single-serving count.
                if ((I==1 || I==2) && J==(Roll+2*(I-1))%4 && (Use==Market || Clinic))
                {
                    static constexpr ECitySupply Goods[]={
                        ECitySupply::Rice,ECitySupply::Bread,ECitySupply::Crackers,ECitySupply::Apple};
                    if (!Clinic) Dye(); // Keep the remaining stock's random colours.
                    if (Clinic) Put(I==1?ECitySupply::Water:ECitySupply::Medkit,U,40,Z);
                    else Put(Goods[(Roll/4+I-1)%4],U,40,Z,I);
                    continue;
                }
                if (Use==Library)
                {
                    // Some volumes lie flat between standing runs of old bindings.
                    const bool Flat=(I+J)%4==2;
                    B(Dye(),U,37,Z+(Flat?5:H/2),Flat?26:25,22,Flat?10:H);
                    B(Flat?"paper":"brass",U,48.6,Z+(Flat?5:H-6),Flat?23:16,1,Flat?6:2);
                }
                else if (Clinic)
                {
                    const bool Jar=(J+I)%2==0;
                    B(Jar?"brass":"paper",U,38,Z+H/2,Jar?20:37,22,H);
                    B(Jar?"bone":"painted",U,Jar?38:50,Jar?Z+H+1.5:Z+H-6,Jar?16:37,Jar?18:2,4);
                    B(Jar?"paper":"oxblood",U,50,Z+H*.4,13,2,6);
                }
                else
                {
                    const bool Files=Use==Archive;
                    B(Files?"canvas":Dye(),U,38,Z+H/2,43,23,H);
                    B(Files?"wood":"steel",U,39,Z+H-1,45,25,4);
                    B("paper",U,50.5,Z+H*.48,19,2,8);
                    if (Files) B("dark",U,52,Z+H*.48,12,1,2);
                }
            }
        }
        if (Clinic)
        {
            // Keep the marker clear of the moving drawer fronts and medicine jars.
            B("oxblood",0,53,Pitch*.5+44,20,2,20);
            B("paper",0,54.3,Pitch*.5+44,15,1,5);
            B("paper",0,54.5,Pitch*.5+44,5,1,15);
        }
    }

    void Washers() const
    {
        B("steel",0,34,47,204,68,94,true);
        B("wood",0,36,97,212,72,6);
        for (int S:{-1,1})
        {
            const double U=51*S;
            B(S<0?"bone":"painted",U,69,47,99,3,90);
            B("dark",U,71,82,88,2,13);
            B("zinc",U+27,73,82,21,3,6);
            B(S<0?"warm":"brass",U-25,73,82,15,3,4);
            // Stepped steel bezel, tinted inspection door and latch.
            B("zinc",U,72,40,64,4,44);
            B("zinc",U,72.3,40,44,4,63);
            B("dark",U,75,40,50,3,34);
            B("dark",U,75.3,40,34,3,50);
            B("steel",U-9,77,51,17,1,4);
            B("brass",U+30,75,40,6,5,15);
        }
        for (int I=0;I<3;++I) B(I==1?"paper":"olive",-54,39,105+I*10,65,49,10,false,I*6-5);
        B("steel",0,5,159,206,8,5);
        for (int I=0;I<6;++I)
        {
            const double H=I<3?42:34;
            B(I<3?"canvas":"olive",21+I*13,10+I%2*2,160-H/2,14,5,H);
            B("paper",21+I*13,13+I%2*2,166-H,14,2,3);
        }
    }

    void Desk(const char* Surface) const
    {
        B(Surface,0,34,77,206,68,8,true);
        B("steel",0,8,49,185,6,33);
        B("steel",93,32,36.5,9,60,73);
        B("dark",-69,32,36.5,54,61,73,true);
        for (int I=0;I<3;++I)
        {
            Storage(Point(-69,65,14+22*I),Side*90.,{50,20},false,
                I==0?ECitySupply::Ammo556:I==1?ECitySupply::Apple:ECitySupply::Crackers,
                I==2?1:I==1?0:6);
        }
    }

    void Console(bool Receiver) const
    {
        Desk("wood");
        B("steel",0,18,87,54,19,12);
        B("dark",0,17,119,114,27,56);
        B("zinc",0,31,119,108,3,51);
        B("cell",-8,33,119,87,2,46);
        for (int I=0;I<8;++I)
        {
            if (Receiver)
            {
                const double H=Random.RandRange(5,32);
                B(I==4?"warm":"painted",-43+I*10,35,101+H/2,6,2,H);
            }
            else
            {
                const double W=Random.RandRange(20,70);
                B(I==1?"warm":"zinc",-46+W/2,35,136-I*5,W,2,2);
            }
        }
        for (int I=0;I<3;++I) B(I==0?"brass":"dark",44,35,105+14*I,9,6,9);
        B("steel",-3,52,83,66,20,4);
        for (int I=0;I<3;++I) B("dark",-3,46+6*I,85.5,60,4,1);
        B("paper",66,39,81.6,37,35,1,false,-9);
        B("oxblood",73,41,83,3,23,2,false,12);
        if (Receiver)
        {
            B("rust",-80,17,108,32,32,54);
            for (int I=0;I<5;++I) B("dark",-80,34,99+6*I,28,3,3);
            B("zinc",-89,11,151,3,3,32);
            B("steel",-63,54,96,4,4,30);
            B("dark",-63,54,112,13,10,16);
        }
        else
        {
            B("steel",-73,29,109,5,5,56);
            B("painted",-73,37,138,42,25,8);
            B("warm",-73,39,133,34,17,3);
        }
    }

    void Galley() const
    {
        B("steel",0,32,44,215,64,88,true);
        B("bone",0,34,91,219,68,6);
        B("dark",-43,65,38,110,4,52);
        B("zinc",-43,69,64,89,6,6);
        for (int I=0;I<5;++I) B(I==3?"oxblood":"brass",-87+22*I,66,78,9,7,9);
        for (int I=0;I<2;++I)
        {
            Storage(Point(38+43*I,66,45),Side*90.,{41,80},true,I?ECitySupply::Rice:ECitySupply::Water,1);
        }
        B("zinc",-43,4,125,118,7,62);
        B("dark",-44,36,96,97,44,4);
        B("steel",-53,35,111,38,34,26);
        B("rust",-53,35,125,42,38,4);
        B("dark",-53,35,129,13,7,5);
        B("dark",-53,35,118,56,6,5);
        B("steel",-43,25,158,125,50,15);
        B("warm",-43,37,150,80,7,2);
        B("rust",-43,9,(Height+165)/2,51,18,Height-165);
        for (int I=0;I<3;++I)
        {
            const int H=Random.RandRange(14,32);
            B(Dye(),39+23*I,19,94+H*.5,17,17,H);
            B("brass",39+23*I,19,95+H,14,14,3);
            B("paper",39+23*I,28,94+H*.46,12,1,7);
        }
        B("olive",-71,73,47,31,3,39);
        B("canvas",-71,75,32,31,2,5);
    }

    void Beds(bool Medical) const
    {
        const bool Bunk=!Medical && Height>=242;
        const double Rail=Bunk?199:83;
        for (int S:{-1,1})
        {
            for (int V:{5,72}) B("steel",S*97,V,Rail/2,6,6,Rail);
            B("zinc",S*97,38,Rail-4,5,69,5);
        }
        for (int I=0;I<=(Bunk?1:0);++I)
        {
            const int Z=I*116;
            const char* Blanket=Medical?"painted":I?"canvas":"olive";
            B("steel",0,38,Z+35,200,74,10,true);
            B("bone",0,38,Z+49,189,71,18,true);
            B("paper",-71,38,Z+64,39,53,12,false,-7);
            B(Blanket,24,38,Z+61,140,73,6);
            B("paper",-35,38,Z+64,16,73,3);
            B(Blanket,25,75,Z+51,137,3,24);
            B("canvas",24,77,Z+44,136,2,4);
        }
        if (Bunk)
        {
            B("wood",-22,73,194,153,6,8);
            for (int U:{53,88}) B("steel",U,76,92,4,4,184);
            for (int I=1;I<=5;++I) B("rust",70,76,I*30,35,4,4);
        }
        else if (Medical)
        {
            B("steel",-111,42,82,4,5,164);
            B("steel",-111,42,3,18,32,6);
            B("zinc",-99,42,164,30,5,4);
            B("bone",-90,42,143,17,8,35);
            B("painted",-90,47,145,12,3,10);
            B("rubber",-90,42,99,2,2,54);
            B("bone",0,3,125,89,6,60);
            Cross(0,7,125);
        }
        else
        {
            B("wood",0,3,124,116,6,68);
            B("olive",0,7,124,108,3,60);
            for (int I=-1;I<=1;++I)
            {
                B("paper",I*33,10,121+I*6,28,2,39);
                B("oxblood",I*33,12,136+I*6,4,2,4);
            }
        }
        for (int I=0;I<2;++I)
        {
            B(Medical?"bone":"wood",I*75-37,40,13,70,57,26);
            Storage(Point(I*75-37,71,13),Side*90.,{70,25},false,
                Medical?ECitySupply::Medkit:ECitySupply::Bread,I);
        }
    }

    void Settee() const
    {
        const char* Cloth=Random.RandRange(0,1)?"olive":"canvas";
        B("wood",0,38,23,210,73,32,true);
        B(Cloth,0,12,64,211,23,62,true);
        for (int S:{-1,1})
        {
            B(Cloth,S*46,49,45,91,50,15);
            B("canvas",S*98,44,51,19,64,34);
            B(Cloth,S*44,26,71,86,13,44);
        }
        B("olive",-58,52,55,47,49,6);
        B("olive",-58,75,37,47,4,36);
        B("paper",-58,77,27,47,1,4);
        // Framed skyline cut from old blue, oxide and brass sheet.
        B("wood",0,3,137,156,6,62);
        B("painted",0,7,137,146,3,52);
        B("brass",-43,9,149,21,2,20);
        for (int I=-4;I<=4;++I)
        {
            const double H=Random.RandRange(9,38);
            B(I%2?"dark":"rust",16*I,11,111+H/2,16,3,H);
            B(I%3?"canvas":"brass",16*I,13,106+H,9,2,4);
        }
    }

    void SeedTrays() const
    {
        const double Step=FMath::Min(99.,(Height-20)*.5);
        for (int S:{-1,1}) B("steel",101*S,29,Step+6,7,56,2*Step+12,true);
        for (int I=0;I<2;++I)
        {
            const double Z=I*Step;
            B("wood",0,29,Z+19,201,56,26,true);
            B("moist",0,29,Z+32,189,50,3);
            B("rust",0,57,Z+11,205,5,6);
            B("steel",0,28,Z+Step+6,201,18,6);
            B("warm",0,28,Z+Step+2,185,9,3);
            for (int J=-2;J<=2;++J)
            {
                const double H=Random.RandRange(14,27);
                const int V=Random.RandRange(21,36);
                B("leaf",38*J,V,Z+35+H/2,4,4,H+4);
                for (int S:{-1,1})
                    B(S<0?"leaf":"olive",38*J+6*S,V,Z+33+H+S*4,19,9,5,false,38*S);
            }
            B("paper",-68,60,Z+22,32,2,8);
        }
    }

    void Utilities(bool Water) const
    {
        const double H=FMath::Min(Height-24,209.);
        B("dark",0,26,8,213,52,16,true);
        B("rust",0,10,H+8,183,12,11);
        for (int S:{-1,1})
        {
            const int U=S*51;
            B("zinc",U,10,H+2,15,16,15);
            B(Water?"painted":"steel",U,27,8+H/2,89,53,H-16,true);
            B("dark",U,54,H*.64,74,4,Water?52:H*.6);
            if (Water)
            {
                B("bone",U,57,H*.64,44,4,41);
                B("brass",U,60,H*.64,6,3,31);
                B("oxblood",U,61,H*.64+14,11,2,5);
                B("rust",U+31,57,H/2,8,9,H-24);
                B("zinc",U,55,H*.27,88,5,8);
                B("steel",U,61,31,12,15,12);
                B("oxblood",U,70,31,39,5,6);
                B("oxblood",U,71,31,6,5,28);
                B("paper",U-18,55,H*.35,35,2,8);
            }
            else
            {
                for (int I=0;I<6;++I)
                {
                    const double Z=H*(.4+I*.093);
                    B("steel",U,57,Z,65,4,11);
                    B("dark",U-9,60,Z,36,2,4);
                    B(I==3?"warm":"brass",U+21,60,Z,9,2,4);
                }
                B("tread",U,55,H*.22,70,4,22);
            }
        }
        B("rust",0,32,6+H/2,7,7,H+12);
    }

    void Blackboard() const
    {
        B("wood",0,4,128,207,7,87);
        B("dark",0,8,128,199,3,79);
        B("wood",0,13,89,206,17,4);
        B("canvas",-65,14,94,26,9,7);
        B("paper",46,18,92,11,2,2);
        // Weekly crop tally with ruled columns and a legend.
        B("paper",-43,10,105,87,1,2);
        for (int I=0;I<6;++I)
        {
            const double H=Random.RandRange(12,48);
            B(I==3?"brass":"bone",-78+I*14,10,106+H/2,9,1,H);
            B("bone",47,10,112+I*8,Random.RandRange(42,77),1,1.5);
        }
        Desk("wood");
        for (int I=0;I<3;++I) B(Dye(),-56,45,83+I*4,39,27,4,false,I*8-10);
        B("paper",22,44,82,51,32,2,false,11);
    }

    void Lockup() const
    {
        const double H=FMath::Min(Height-9,216.);
        B("dark",0,25,H/2,208,50,H,true);
        for (int I=0;I<4;++I)
        {
            const int U=-75+50*I;
            Storage(Point(U,52,H/2),Side*90.,{48,H-10},true,
                I==2?ECitySupply::Medkit:ECitySupply::Ammo556,I==2?1:I==1?0:12);
        }
    }

    void Departure() const
    {
        B("steel",0,36,34,213,49,10,true);
        for (int S:{-1,1}) B("dark",S*86,36,16,9,50,32);
        for (int I=-1;I<=1;++I)
        {
            B(I?"painted":"canvas",I*70,38,44,65,53,10);
            B("steel",I*70,10,65,64,9,61);
            B(I?"painted":"canvas",I*70,17,72,63,9,45);
        }
        B("dark",0,4,135,181,8,60);
        for (int I=0;I<5;++I)
        {
            const int Z=115+I*10;
            B(I==2?"warm":"brass",-73,9,Z,16,2,4);
            B("bone",-22,9,Z,Random.RandRange(35,66),2,3);
            B(I==3?"oxblood":"painted",54,9,Z,36,2,4);
        }
        B("rust",62,43,69,47,24,40,true);
        B("dark",62,43,92,21,7,6);
        for (int S:{-1,1}) B("brass",62+14*S,43,69,4,25,41);
    }

    void Main(int32 Use,int32 Roll) const
    {
        switch (Use)
        {
        case Laundry: Washers(); break;
        case Market: case Pharmacy: case Library: case Archive: Supplies(Use,Roll); break;
        case Radio: case Office: Console(Use==Radio); break;
        case Kitchen: Galley(); break;
        case Dorm: case Ward: Beds(Use==Ward); break;
        case Lounge: Settee(); break;
        case Nursery: SeedTrays(); break;
        case Purifier: case Machine: Utilities(Use==Purifier); break;
        case Classroom: Blackboard(); break;
        case Police: Lockup(); break;
        case Transit: Departure(); break;
        }
        // These work surfaces have an open patch in front of their fixtures.
        if (Use==Kitchen)
        {
            Put(Roll<28?ECitySupply::Bread:Roll<48?ECitySupply::Rice:ECitySupply::Apple,61,47,94);
            Put(ECitySupply::Water,24,53,94,2);
        }
        if (Use==Laundry) Put(ECitySupply::Water,26,49,100);
        if (Use==Radio || Use==Office)
            Put(Roll<11?ECitySupply::Water:ECitySupply::Crackers,-84,51,81);
        if (Use==Classroom) Put(ECitySupply::Apple,72,41,81);
        if (Use==Transit) Put(ECitySupply::Crackers,0,41,49);
        if (Use==Dorm || Use==Ward)
            Put(Use==Ward?ECitySupply::Medkit:ECitySupply::Crackers,21,54,64);
        if (Use==Lounge) Put(ECitySupply::Bread,44,56,52.5);
        // Flat fittings sit above the finished floor and never take collision.
        if (Use==Dorm || Use==Lounge || Use==Office || Use==Library)
        {
            B("olive",0,111,.5,203,105,1);
            for (int S:{-1,1})
            {
                B("canvas",93*S,111,1.2,5,105,.5);
                B("canvas",0,111+44*S,1.2,178,4,.5);
            }
            B("canvas",Random.RandRange(-66,66),146,1.2,23,11,.5,false,6);
        }
        else if (Use==Machine || Use==Purifier || Use==Kitchen || Use==Laundry)
        {
            // The paint is broken where operators stand in front of the panel.
            for (int S:{-1,1})
            {
                B("brass",S*78,98,.4,59,5,.8);
                B("brass",S*105,86,.4,5,18,.8);
            }
        }
        else if (Use==Classroom || Use==Archive || Use==Transit || Use==Police)
        {
            const int U=Random.RandRange(-66,66);
            B("paper",U-15,121,.35,26,34,.6,false,-16);
            B("paper",U,113,.9,31,39,.6,false,7);
            for (int I=0;I<3;++I) B("steel",U,103+I*5,1.3,20-I*2,1.8,.3,false,7);
        }
    }

    // Smaller stations occupy at most 162 x 56 cm, plus 44 for a pulled-out seat.
    void Table(int32 Use,bool Seat,int32 Roll) const
    {
        const bool Clean=Use==Ward || Use==Pharmacy || Use==Nursery;
        B(Clean?"bone":"wood",0,27,75,162,54,6,true);
        for (int S:{-1,1}) B("steel",S*69,25,36,9,44,72);
        B("steel",0,9,25,145,6,5);
        if (Use==Kitchen || Use==Lounge)
        {
            for (int S:{-1,1})
            {
                B("olive",S*41,27,79,53,37,2);
                if (S==1)
                    Put(Roll<21?ECitySupply::Apple:ECitySupply::Crackers,39,33,80);
                else if (Use==Kitchen)
                    Put(Roll%2?ECitySupply::Rice:ECitySupply::Bread,-39,33,80,2);
                else B("bone",S*41,29,81,23,23,3,false,12*S);
                B("zinc",S*60,16,87,10,10,14);
            }
        }
        else
        {
            const bool Books=Use==Transit || Use==Market;
            if (Use==Police)
            {
                B("olive",-3,29,78.5,96,41,1);
                if (Roll<4) Put(ECitySupply::Laser,-3,29,79);
                else
                {
                    if (Roll<12) Put(ECitySupply::Launcher,-3,29,79);
                    else if (Roll<29) Put(ECitySupply::DesertEagle,-3,29,79);
                    else if (Roll<55) Put(ECitySupply::Rifle,-3,29,79);
                    Put(ECitySupply::Ammo556,62,32,78,Roll%2?12:18);
                }
            }
            else
            {
                B("paper",-15,28,79,53,34,2,false,-8);
                B("brass",-11,29,81,3,24,2,false,29);
                if (Use==Purifier || Use==Ward || Use==Nursery || (Use==Machine && Roll<40))
                    Put(ECitySupply::Water,47,31,78);
                else if (Use==Machine && Roll>=80) Put(ECitySupply::Rocket,47,31,78);
                else if (Use==Radio && Roll<40) Put(ECitySupply::Ammo50AE,47,31,78,7);
                else if (Use==Machine || Use==Radio)
                    Put(ECitySupply::Ammo556,47,31,78,Use==Radio?18:12);
                else if (Use==Pharmacy) Put(ECitySupply::Medkit,47,31,78);
                else if (!Books) Put(Roll%2?ECitySupply::Crackers:ECitySupply::Apple,47,31,78);
            }
            for (int J=0;J<3;++J)
            {
                const char* Cover=Clean?"canvas":Dye();
                if (Books)
                    B(Cover,47,23,81+6*J,42,29,6,false,J*6-5);
            }
            B("steel",-59,22,99,5,5,42);
            B("painted",-59,26,122,31,22,7);
            B("warm",-59,29,118,22,12,2);
        }
        if (Seat)
        {
            B("steel",-18,77,21,32,31,42,true);
            B("wood",-18,77,44,42,40,5);
            B("wood",-18,97,65,42,5,46);
        }
    }

    void Cases(bool Bench,int32 Roll) const
    {
        if (Bench)
        {
            B("wood",0,27,43,156,48,8,true);
            B("steel",0,5,65,151,7,41);
            for (int S:{-1,1}) B("steel",S*63,25,20,8,39,40);
            B("olive",32,30,51,62,42,8);
            B("canvas",32,30,59,56,38,8,false,6);
        }
        else
        {
            for (int I=0;I<3;++I)
            {
                const int U=I==1?38:-38;
                const int Z=I==2?47:0;
                B(I==2?Dye():"wood",U,26,Z+23,71,48,46,true);
                for (int S:{-1,1}) B("rust",U+S*24,26,Z+23.5,6,50,47);
                B("paper",U,51,Z+26,28,2,12);
            }
        }
        // The left end of a bench and the gap between the packing straps
        // are open even in the narrow bays. Keep some of these surfaces bare.
        if (Roll<46)
            Put(Roll%2?ECitySupply::Bread:ECitySupply::Water,-38,31,Bench?47:93,2);
    }
};
}

void Dress(const FRoom& Room,FPlace Box,FSupply Supply,FStorage Storage)
{
    const double W=Room.Width,D=Room.Depth,H=Room.Height;
    if (W<260 || D<210 || H<182) return;
    const FRandomStream Random(Room.Seed ^ (Room.Floor*8191));
    // One independent roll per room. Rebuilding a streamed floor must preserve
    // both the supply position and the existing furniture sequence.
    const int32 Roll=FRandomStream(Room.Seed ^ (Room.Floor*31337)).RandRange(0,99);
    const int Hand=Random.RandRange(0,1)?1:-1;
    const int Use=Room.Style;
    const bool Wide=W>=455;
    const bool Seating=Use==Laundry || Use==Dorm || Use==Ward || Use==Transit || Use==Lounge;
    const bool Stock=Use==Market || Use==Pharmacy || Use==Machine || Use==Archive || Use==Purifier;
    // Reserve the last 80 cm for the back wall and keep a 130 cm aisle from the
    // threshold. A wide bay gets a second station. Narrow ones offset the focal
    // piece a little so adjacent windows do not show a line of identical desks.
    const double Shift=Wide?.21*W:(W-250)*Random.FRandRange(-.3f,.3f);
    const FBay Back{Box,Supply,Storage,Random,D-2,-Hand*Shift,H,0,Hand};
    Back.Main(Use,Roll);
    if (Wide)
    {
        const FBay Other{Box,Supply,Storage,Random,D-2,Hand*.26*W,H,0,-Hand};
        if (Seating || Stock) Other.Cases(Seating,Roll);
        else Other.Table(Use,false,Roll);
    }
    if (D>=300)
    {
        const double Spread=FMath::Min(94.,(D-300)*.33);
        const FBay Left{Box,Supply,Storage,Random,(D-90)*.5+Spread,Hand*(W*.5-2),H,Hand,-Hand};
        if (Wide && !Seating && !Stock) Left.Cases(Use==Classroom || Use==Kitchen,(Roll+31)%100);
        else Left.Table(Use,W>=356,Roll);
        if (D>=422 || W>=545)
        {
            const FBay Right{Box,Supply,Storage,Random,(D-90)*.5-Spread,-Hand*(W*.5-2),H,-Hand,Hand};
            if (Use==Classroom || Use==Office || Use==Library) Right.Table(Use,W>=356,100);
            else Right.Cases(Wide?!Seating:Seating,(Roll+67)%100);
        }
    }
}
}
