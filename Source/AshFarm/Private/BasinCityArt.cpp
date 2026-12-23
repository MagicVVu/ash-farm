#include "BasinPopulation.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

// Greyline city wildlife. Build small, opaque, articulated meshes once per world.
// The same joint assets serve adults, young and returning families.
namespace Basin::CityArt
{
    // Geometry is authored in centimetres about the hinge of each part. Every
    // polygon uses the game's clockwise winding and a flat tangent frame.
    struct FPart
    {
        FMeshDescription Mesh;
        FStaticMeshAttributes Attributes;
        TMap<FName,FPolygonGroupID> Groups;

        FPart():Attributes(Mesh)
        {
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
        }

        void Face(FName Coat,FVector A,FVector B,FVector C,const FVector& Inside)
        {
            FVector N=FVector::CrossProduct(C-A,B-A);
            if (!N.Normalize()) return;
            if (N.Dot(A-Inside)<0.) { Swap(B,C); N=-N; }
            const FVector X=(B-A).GetSafeNormal();
            const FVector Y=FVector::CrossProduct(N,X);
            if (!Groups.Contains(Coat)) Groups.Add(Coat,Mesh.CreatePolygonGroup());
            FVertexInstanceID Corners[3];
            int32 Corner=0;
            for (const FVector& P : {A,B,C})
            {
                const FVertexID V=Mesh.CreateVertex();
                Attributes.GetVertexPositions()[V]=FVector3f(P);
                const FVertexInstanceID I=Mesh.CreateVertexInstance(V);
                Attributes.GetVertexInstanceNormals()[I]=FVector3f(N);
                Attributes.GetVertexInstanceTangents()[I]=FVector3f(X);
                Attributes.GetVertexInstanceBinormalSigns()[I]=1.f;
                Attributes.GetVertexInstanceColors()[I]=FVector4f(1,1,1,1);
                Attributes.GetVertexInstanceUVs().Set(I,0,FVector2f(float(P.Dot(X)*.02),float(P.Dot(Y)*.02)));
                Corners[Corner++]=I;
            }
            Mesh.CreateTriangle(Groups[Coat],MakeArrayView(Corners));
        }

        // Elliptical sections, with an optional countershaded belly.
        void Oval(FName Coat,FVector Origin,FVector Radii,FName Belly=NAME_None,int32 N=8)
        {
            const auto Point=[&](int32 Ring,int32 Index)
            {
                const double Phi=UE_DOUBLE_PI*(Ring*.25-.5),Theta=2.*UE_DOUBLE_PI*Index/N;
                return Origin+Radii*FVector(FMath::Sin(Phi),FMath::Cos(Phi)*FMath::Cos(Theta),FMath::Cos(Phi)*FMath::Sin(Theta));
            };
            for (int32 J=0;J<4;++J)
                for (int32 I=0;I<N;++I)
                {
                    const auto A=Point(J,I),B=Point(J+1,I),C=Point(J+1,I+1),D=Point(J,I+1);
                    const FName Mat=!Belly.IsNone() && I>=N/2 ? Belly:Coat;
                    if (J<3) Face(Mat,A,B,C,Origin);
                    if (J>0) Face(Mat,A,C,D,Origin);
                }
        }

        // A tapered closed segment with an elliptical cross section. The height
        // parameter flattens a quill into a broad feather without changing its span.
        void Stem(FName Coat,FVector A,FVector B,double Base,double End,double Height=1.,int32 N=6)
        {
            const FVector D=(B-A).GetSafeNormal();
            const FVector Side=FVector::CrossProduct(D,FMath::Abs(D.Z)>.91?FVector::RightVector:FVector::UpVector).GetSafeNormal();
            const FVector Up=FVector::CrossProduct(D,Side);
            const FVector Mid=(A+B)*.5;
            const auto Radial=[&](int32 I)
            {
                const double Angle=2.*UE_DOUBLE_PI*I/N;
                return Side*FMath::Cos(Angle)+Up*(Height*FMath::Sin(Angle));
            };
            for (int32 I=0;I<N;++I)
            {
                const FVector U=Radial(I),V=Radial(I+1);
                const FVector P=A+U*Base,Q=A+V*Base,R=B+V*End,S=B+U*End;
                Face(Coat,P,Q,R,Mid);
                Face(Coat,A,P,Q,Mid);
                if (End>0.)
                {
                    Face(Coat,P,R,S,Mid);
                    Face(Coat,B,R,S,Mid);
                }
            }
        }

        // Close both sides of each section of a wing. Giving it depth keeps a
        // glancing wing visible without relying on two-sided materials.
        void Panel(FName Coat,FVector A,FVector B,FVector C,FVector D)
        {
            const FVector Lift(0,0,.7),Mid=(A+B+C+D)*.25;
            for (double Sign : {-1.,1.})
            {
                const FVector V=Lift*Sign;
                Face(Coat,A+V,B+V,C+V,Mid);
                Face(Coat,A+V,C+V,D+V,Mid);
            }
            const FVector Rim[]={A,B,C,D,A};
            for (int32 I=0;I<4;++I)
            {
                const FVector U=Rim[I],V=Rim[I+1];
                Face(Coat,U-Lift,V-Lift,V+Lift,Mid);
                Face(Coat,U-Lift,V+Lift,U+Lift,Mid);
            }
        }

        UStaticMesh* Bake(ABasinPopulation* Owner,FName Key)
        {
            if (Groups.IsEmpty()) return nullptr;
            auto* Model=NewObject<UStaticMesh>(Owner,Key,RF_Transient);
            for (const auto& Pair:Groups)
            {
                const FString Path=TEXT("/Game/0_/Warehouse/Greyline/Materials/M_")+Pair.Key.ToString();
                auto* Material=LoadObject<UMaterialInterface>(nullptr,*Path);
                if (!Material) return nullptr;
                Attributes.GetPolygonGroupMaterialSlotNames()[Pair.Value]=Model->AddMaterial(Material);
            }
            // Runtime fast builds skip UV density analysis. Face maps .02 UV per cm.
            for (auto& Slot:Model->GetStaticMaterials())
                Slot.UVChannelData=FMeshUVChannelInfo(50.f);
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bMarkPackageDirty=false;
            Params.bCommitMeshDescription=false;
            Params.bFastBuild=true;
            return Model->BuildFromMeshDescriptions({&Mesh},Params)? Model:nullptr;
        }
    };

    struct FAnatomy
    {
        double Length,Width,Depth,Hip,Cheek;
        FName Fur,Belly,Trim;
    };

    FAnatomy GroundShape(FName Kind)
    {
        if (Kind=="Raccoon") return {28,15,16,24,10,"shale","bone","ink"};
        if (Kind=="Boar") return {44,21,24,35,16,"bark","shale","soot"};
        if (Kind=="Hare") return {20,11,13,19,10,"ochre","bone","rust"};
        if (Kind=="Skink") return {27,10,8,10,8,"jade","bone","ochre"};
        if (Kind=="Tortoise") return {32,23,18,16,9,"olive","straw","bark"};
        return {24,16,15,20,10,"bark","ochre","bone"};
    }

    void GroundBody(FPart& Part,FName Kind,const FAnatomy& Form)
    {
        const double L=Form.Length,W=Form.Width,H=Form.Hip;
        Part.Oval(Form.Fur,{0,0,H+3},{L,W,Form.Depth},Form.Belly,12);
        if (Kind=="Tortoise")
        {
            // Stagger the plate rows and leave a dark, continuous shell edge.
            Part.Oval("bark",{0,0,20},{34,25,17},NAME_None,12);
            for (int32 I=-2;I<=2;++I)
                for (int32 J=-1;J<=1;++J)
                {
                    const double X=12.*I,Y=14.*J;
                    const double Z=20.+17.*FMath::Sqrt(1.-X*X/1156.-Y*Y/625.);
                    Part.Oval((I+J)%2?"olive":"patina",{X,Y,Z-1.},{7.4,8.,4.3},NAME_None,6);
                }
        }
        else if (Kind=="Boar")
        {
            Part.Oval("bark",{19,0,41},{27,22,25});
            for (int32 I=0;I<10;++I)
                Part.Stem("soot",{32.-I*5,0,56},{26.-I*5,0,74.-I*1.35},4.,0.);
        }
        else if (Kind=="Skink")
        {
            for (int32 I=-4;I<=4;++I)
                Part.Stem(I%2?"ochre":"rust",{5.*I,0,17},{5.*I-4,0,34.-I*I*.77},3.,0.);
            for (double S:{-1.,1.})
                Part.Stem("straw",{-18,S*7,13},{16,S*8,13},1.7,1.3);
        }
        else if (Kind=="Hare")
            Part.Oval("ochre",{-10,0,20},{15,13,17},"bone");
        else if (Kind=="Raccoon")
            Part.Oval("shale",{16,0,32},{15,14,15},"bone");
    }

    void GroundHead(FPart& Part,FName Kind,const FAnatomy& Form)
    {
        const double R=Form.Cheek;
        const bool Pig=Kind=="Boar",Hare=Kind=="Hare",Mask=Kind=="Raccoon";
        const bool Reptile=Kind=="Skink" || Kind=="Tortoise";
        const double Depth=Reptile?.74*R:R;
        Part.Oval(Form.Fur,{R*.47,0,0},{1.31*R,R,Depth},Form.Belly,10);
        Part.Stem(Form.Belly,{R*.92,0,-.17*R},{(Pig?2.23:1.9)*R,0,-R*.33},.60*R,.34*R);
        if (!Reptile)
            Part.Oval("ink",{R*(Pig?2.23:1.92),0,-R*.30},{.17*R,(Pig?.44:.23)*R,(Pig?.30:.14)*R});
        for (double S:{-1.,1.})
        {
            if (Mask)
            {
                Part.Oval("ink",{10,S*7,2},{7,3.8,4});
                Part.Stem("bone",{5,S*7,6},{14,S*5,6},1.7,.64);
            }
            if (!Reptile)
            {
                const FVector Base(0,S*R*.55,R*.54);
                const FVector Tip=Base+FVector(Hare?-6.:-.4*R,S*(Hare?6.:.32*R),Hare?29.:.87*R);
                Part.Stem(Form.Fur,Base,Tip,.38*R,Hare?2.:1.);
                Part.Stem(Hare?"rust":Form.Trim,Base+FVector(.28*R,0,.18*R),Tip+FVector(1.7,0,-1.),.20*R,.6);
                if (Hare) Part.Stem("ink",Tip-FVector(0,0,2),Tip+FVector(0,0,2),2.,.5);
            }
            if (Pig)
            {
                Part.Stem("bone",{23,S*7,-9},{30,S*14,-6},3.4,2.);
                Part.Stem("bone",{30,S*14,-6},{32,S*15,3},2.4,0.);
            }
            const FVector Eye(R*1.08,S*.87*R,Depth*.25);
            Part.Oval(Mask?"ochre":"ink",Eye,FVector(.184*R));
            Part.Oval("bone",Eye+FVector(.10*R,S*.12*R,.07*R),FVector(.061*R),NAME_None,5);
        }
    }

    void GroundTail(FPart& Part,FName Kind,const FAnatomy& Form)
    {
        if (Kind=="Raccoon")
        {
            for (int32 I=0;I<7;++I)
            {
                const double X=-5.*I;
                Part.Stem(I%2?"bone":"ink",{X,0,-I*1.2},{X-5.,0,-I*1.2-1.2},6.9,I==6?1.:6.9);
            }
        }
        else if (Kind=="Skink")
        {
            Part.Stem("jade",{0,0,0},{-32,3,-7},7.5,4.);
            Part.Stem("patina",{-32,3,-7},{-58,13,-9},4.,0.);
        }
        else if (Kind=="Hare") Part.Oval("bone",{-4,0,3},{7,6,6});
        else if (Kind=="Boar")
        {
            Part.Stem("bark",{0,0,0},{-16,0,-9},2.,1.2);
            Part.Oval("soot",{-16,0,-10},{3,2,6});
        }
        else Part.Stem(Form.Fur,{0,0,0},{-15,0,-6},5.,.65);
    }

    void GroundLeg(FPart& Part,FName Joint,const FAnatomy& Form,const TMap<FName,FVector>& Pivots)
    {
        const FString Key=Joint.ToString();
        const bool Lower=Key.Len()>2;
        const bool Front=Key.StartsWith(TEXT("F"));
        const double R=Form.Width*(Front?.29:.38);
        const FVector Origin=Pivots[Joint];
        if (!Lower)
        {
            const FVector Knee=Pivots[FName(*(Key+TEXT("L")))]-Origin;
            Part.Stem(Form.Fur,FVector::ZeroVector,Knee,R*1.22,R*.76);
            Part.Oval(Form.Fur,FVector::ZeroVector,FVector(R*1.26));
        }
        else
        {
            const FVector Hip=Pivots[FName(*Key.Left(2))];
            const FVector Paw(Hip.X-Origin.X,0,-Origin.Z+R*.44);
            Part.Stem(Form.Fur,FVector::ZeroVector,Paw,R*.73,R*.55);
            Part.Oval("soot",Paw+FVector(R*.28,0,0),{R*1.15,R*.68,R*.44},NAME_None,6);
        }
    }

    void FlightPart(FPart& Part,FName Kind,FName Joint,double Span)
    {
        const bool Bat=Kind=="Bat",Owl=Kind=="Owl",Swallow=Kind=="Swallow";
        const FName Coat=Bat?"bark":Owl?"ochre":Swallow?"blue":"ink";
        const FName Belly=Bat?"rust":Owl || Swallow?"bone":"shale";
        const double L=Span*(Bat?.22:.26);
        if (Joint=="Body")
        {
            Part.Oval(Coat,{0,0,0},{L,L*.40,L*(Owl?.52:.37)},Belly,12);
            if (!Bat)
                Part.Oval(Swallow?"rust":"bone",{L*.71,0,0},{L*.17,L*.33,L*.34});
            for (double S:{-1.,1.})
                Part.Stem("soot",{-.25*L,S*.19*L,-.2*L},{-.9*L,S*.26*L,-.3*L},L*.07,L*.043);
            return;
        }
        if (Joint=="Head")
        {
            const double R=L*(Owl?.51:Bat?.39:.35);
            Part.Oval(Coat,{.48*R,0,0},FVector(R),Belly,10);
            Part.Stem(Owl?"ochre":"ink",{R,0,-.08*R},{(Bat?1.64:Owl?1.69:2.6)*R,0,-.32*R},.36*R,0.,.76);
            for (double S:{-1.,1.})
            {
                if (Owl)
                    Part.Oval("bone",{1.12*R,S*.42*R,0},{.53*R,.66*R,.86*R});
                if (Owl || Bat)
                    Part.Stem(Coat,{.1*R,S*.56*R,.56*R},{.02*R,S*1.1*R,(Bat?2.45:1.41)*R},.36*R,0.);
                const FVector Eye((Owl?1.59:1.07)*R,S*(Owl?.42:.72)*R,.13*R);
                Part.Oval(Owl?"ochre":"bone",Eye,FVector(R*(Owl?.29:.19)));
                Part.Oval("ink",Eye+FVector(.11*R,S*.05*R,0),FVector(R*(Owl?.19:.14)));
            }
            return;
        }
        if (Joint=="Tail")
        {
            if (Bat)
            {
                Part.Panel("rust",{0,-4,0},{-6,-7,0},{-10,0,-2},{0,6,0});
                return;
            }
            for (int32 I=-2;I<=2;++I)
            {
                const double Reach=Swallow?(FMath::Abs(I)==2?2.17:.66):Owl?.73:1.1;
                Part.Stem(I%2?Coat:Belly,{0,I*L*.064,0},{-L*Reach,I*L*.245,-L*.15},L*.16,Swallow?.13:L*.15,.21);
            }
            return;
        }

        // Wing tips have a separate wrist hinge. Adjacent spans overlap by 1 cm.
        const bool Wrist=Joint=="TipL" || Joint=="TipR";
        const double S=(Joint=="WingL" || Joint=="TipL")?-1.:1.;
        const double Arm=Span*(Wrist?.52:.42);
        const double Chord=Span*(Owl?.34:Swallow?.19:.28);
        const double Sweep=Wrist ? (Swallow?-.29:-.16)*Span : Span*.08;
        const FVector Root(-1.,-S,0);
        const FVector Seam(Sweep,S*Arm,Wrist?-1.:3.);
        const auto Wing=[&](double T,double Back,double Height)
        {
            return FMath::Lerp(Root,Seam,T)+FVector(-Chord*Back,0,Height);
        };
        Part.Panel(Coat,Root,Seam,Wing(1,Wrist?.13:.88,-1),Wing(0,Wrist?.88:1.,-2));
        if (Bat)
        {
            Part.Stem("rust",Root,Seam,1.5,.9);
            const int32 Count=Wrist?4:3;
            for (int32 I=0;I<Count;++I)
            {
                const double T=double(I)/Count;
                const double U=double(I+1)/Count;
                const auto Finger=[&](double F)
                {
                    return Wing(F,Wrist?1.0-F*.92:1.15-.17*F,-2.-2.*F);
                };
                Part.Panel("bark",Root,Wing(U,.10,0),Finger(U),Finger(T));
                Part.Stem("rust",Root,Finger(T),.85,.45);
            }
        }
        else
        {
            const int32 Count=Owl?9:7;
            for (int32 I=0;I<Count;++I)
            {
                const double T=double(I)/Count;
                const double Back=Wrist ? (Owl?1.04-.62*T:1.12-.98*T):1.02+.14*T;
                const FVector Base=Wing(T,.14,0);
                const FVector Tip=Wing(T+(Wrist?.19:.11),Back,-2.1);
                Part.Stem((I%3==0)?Belly:Coat,Base,Tip,Arm/Count*.75,Swallow?.11:Arm/Count*.58,.22);
            }
        }
    }
}

void ABasinPopulation::CityJoints(FName Kind,TMap<FName,FVector>& Pivots) const
{
    const auto& Profile=*Basin::CitySpecies(Kind);
    Pivots.Add("Body",FVector::ZeroVector);
    if (Profile.Airborne())
    {
        const double Span=Profile.Radius;
        Pivots.Add("Head",FVector(Span*.195,0,2.));
        Pivots.Add("Tail",FVector(-Span*.19,0,0));
        for (const double S : {-1.,1.})
        {
            Pivots.Add(S<0?"WingL":"WingR",FVector(.12*Span,S*.06*Span,0.));
            Pivots.Add(S<0?"TipL":"TipR",FVector(.2*Span,S*.48*Span,3.));
        }
        return;
    }
    const auto Form=Basin::CityArt::GroundShape(Kind);
    Pivots.Add("Head",FVector(.81*Form.Length,0.,Form.Hip+(Kind=="Hare"?10.:Kind=="Raccoon"?7.:3.)));
    Pivots.Add("Tail",FVector(-.83*Form.Length,0.,Form.Hip+3.));
    if (Kind=="Porcupine") Pivots.Add("Crest",FVector(6,0,31));
    for (const double S : {-1.,1.})
    {
        for (const bool Front:{true,false})
        {
            const FString Key=Front?(S<0?TEXT("FL"):TEXT("FR")):(S<0?TEXT("BL"):TEXT("BR"));
            const FVector Hip((Front?.57:-.56)*Form.Length,S*.72*Form.Width,Form.Hip);
            Pivots.Add(FName(*Key),Hip);
            const double Bend=Front?-.16:Kind=="Hare"?.4:.18;
            Pivots.Add(FName(*(Key+TEXT("L"))),Hip+FVector(Form.Hip*Bend,S*.075*Form.Width,-Form.Hip*.47));
        }
    }
}

UStaticMesh* ABasinPopulation::CityPart(FName Kind,FName Joint,const TMap<FName,FVector>& Pivots)
{
    using namespace Basin::CityArt;
    const FName Key(*FString::Printf(TEXT("SM_Urban_%s_%s"),*Kind.ToString(),*Joint.ToString()));
    if (auto* Ready=CityModels.Find(Key)) return Ready->Get();
    const auto& Profile=*Basin::CitySpecies(Kind);
    FPart Part;
    if (Profile.Airborne()) FlightPart(Part,Kind,Joint,Profile.Radius);
    else
    {
        const auto Form=GroundShape(Kind);
        if (Joint=="Body") GroundBody(Part,Kind,Form);
        else if (Joint=="Head") GroundHead(Part,Kind,Form);
        else if (Joint=="Tail") GroundTail(Part,Kind,Form);
        else if (Joint=="Crest")
        {
            for (int32 J=0;J<4;++J)
                for (int32 I=-3;I<=3;++I)
                {
                    const FVector Root(-J*6.,I*3.,-I*I*.51);
                    const FVector End=Root+FVector(-14.-J*4.,I*3.,25.-J*2.-I*I*.68);
                    const FVector Stripe=FMath::Lerp(Root,End,.71);
                    Part.Stem("soot",Root,Stripe,2.4,1.3);
                    Part.Stem("bone",Stripe,End,1.32,0.);
                }
        }
        else GroundLeg(Part,Joint,Form,Pivots);
    }
    UStaticMesh* Model=Part.Bake(this,Key);
    if (Model) CityModels.Add(Key,Model);
    return Model;
}
