#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

namespace AshMotorArt
{
    using V=FVector;
    enum EFinish { Iron, Alloy, Charcoal, Tread, Enamel, Copper, Bone, Lamp, Blue, Total };
    inline UMaterialInterface* Finish(int Index)
    {
        static const TCHAR* Surfaces[]={TEXT("steel"),TEXT("painted"),TEXT("dark"),TEXT("rubber"),
            TEXT("blue"),TEXT("orange"),TEXT("old_paint"),TEXT("circuit_amber"),TEXT("circuit_cyan")};
        const auto Path=FString::Printf(TEXT("/Game/0_/Warehouse/Greyline/Materials/M_%s.M_%s"),Surfaces[Index],Surfaces[Index]);
        return LoadObject<UMaterialInterface>(nullptr,*Path);
    }

    struct FSheet
    {
        FMeshDescription Mesh;
        FStaticMeshAttributes Channels;
        TMap<int,FPolygonGroupID> Slots;
        FSheet():Channels(Mesh)
        {
            Channels.Register();
            Channels.GetVertexInstanceUVs().SetNumChannels(1);
        }

        // Pick the winding by reference to a point inside the convex panel.
        void Tri(int Paint,V A,V B,V C,V Inside)
        {
            V N=V::CrossProduct(C-A,B-A).GetSafeNormal();
            if (N.IsNearlyZero()) return;
            if (V::DotProduct(N,A-Inside)<0) { Swap(B,C); N=-N; }
            V U=V::CrossProduct(FMath::Abs(N.Z)>.91?V::RightVector:V::UpVector,N).GetSafeNormal();
            const V T=V::CrossProduct(N,U);
            FVertexInstanceID Ids[3];
            const V Points[]={A,B,C};
            for (int I=0;I<3;++I)
            {
                const FVertexID Vertex=Mesh.CreateVertex();
                Mesh.GetVertexPositions()[Vertex]=FVector3f(Points[I]);
                const FVertexInstanceID Corner=Mesh.CreateVertexInstance(Vertex);
                Channels.GetVertexInstanceNormals()[Corner]=FVector3f(N);
                Channels.GetVertexInstanceTangents()[Corner]=FVector3f(U);
                Channels.GetVertexInstanceBinormalSigns()[Corner]=1;
                Channels.GetVertexInstanceUVs().Set(Corner,0,FVector2f(V::DotProduct(U,Points[I])/150.,V::DotProduct(T,Points[I])/150.));
                Ids[I]=Corner;
            }
            if (!Slots.Contains(Paint)) Slots.Add(Paint,Mesh.CreatePolygonGroup());
            Mesh.CreateTriangle(Slots.FindChecked(Paint),MakeArrayView(Ids));
        }

        void Bridge(int Paint,const V* L,const V* H,int Count,V MidLo,V MidHi)
        {
            V Centre=(MidLo+MidHi)*.5;
            for (int I=0; I<Count; ++I)
            {
                const int J=(I+1)%Count;
                Tri(Paint,MidLo,L[I],L[J],Centre);
                Tri(Paint,MidHi,H[I],H[J],Centre);
                Tri(Paint,H[I],L[I],L[J],Centre);
                Tri(Paint,H[I],H[J],L[J],Centre);
            }
        }

        // Clipped corners, tapered shoulders and offset caps form eight-sided armor sections.
        void Panel(int Paint,V P,V Size,double Scale=.93,V Shift=V::ZeroVector,FRotator Tilt=FRotator::ZeroRotator)
        {
            const V A=Size*.5;
            const double R=FMath::Min(A.X,A.Y)*.32;
            const V Ring[]={V(A.X-R,A.Y,0),V(A.X,A.Y-R,0),V(A.X,-A.Y+R,0),V(A.X-R,-A.Y,0),
                V(-A.X+R,-A.Y,0),V(-A.X,-A.Y+R,0),V(-A.X,A.Y-R,0),V(-A.X+R,A.Y,0)};
            const V Floor=P-Tilt.RotateVector(V(0,0,A.Z));
            const V Top=P+Tilt.RotateVector(V(0,0,A.Z)+Shift);
            V Lo[8],Hi[8];
            for (int I=0; I<8; ++I)
            {
                const V D=Tilt.RotateVector(Ring[I]);
                Lo[I]=Floor+D;
                Hi[I]=Top+D*Scale;
            }
            Bridge(Paint,Lo,Hi,8,Floor,Top);
        }

        void Rod(int Paint,V A,V B,double Radius,int N=10,double EndScale=1.)
        {
            V U,T;
            (B-A).GetSafeNormal().FindBestAxisVectors(U,T);
            V Lo[24],Hi[24];
            check(N<=24);
            for (int I=0;I<N;++I)
            {
                const double Angle=2*UE_DOUBLE_PI*I/N;
                const V D=Radius*(U*FMath::Cos(Angle)+T*FMath::Sin(Angle));
                Lo[I]=A+D;
                Hi[I]=B+D*EndScale;
            }
            Bridge(Paint,Lo,Hi,N,A,B);
        }

        // Hollow duct. Winding on the bore points toward its axis.
        void Duct(int Paint,V P,double Outer,double Inner,double Height)
        {
            for (int I=0;I<24;++I)
            {
                const V U=FRotator(0,I*15,0).Vector(), T=FRotator(0,(I+1)*15,0).Vector();
                const V Lift(0,0,Height*.5);
                const V L[]={P+U*Outer-Lift,P+U*Inner-Lift,P+U*Inner+Lift,P+U*Outer+Lift};
                const V H[]={P+T*Outer-Lift,P+T*Inner-Lift,P+T*Inner+Lift,P+T*Outer+Lift};
                Bridge(Paint,L,H,4,P+U*(Outer+Inner)*.5,P+T*(Outer+Inner)*.5);
            }
        }

        UStaticMesh* Bake(UMaterialInterface* (*Resolve)(int) = Finish)
        {
            UStaticMesh* Out=NewObject<UStaticMesh>(GetTransientPackage(),NAME_None,RF_Transient);
            for (const auto& Pair:Slots)
            {
                const FName Slot(*FString::Printf(TEXT("Plate%d"),Pair.Key));
                Channels.GetPolygonGroupMaterialSlotNames()[Pair.Value]=Slot;
                auto& Material=Out->GetStaticMaterials().Emplace_GetRef(Resolve(Pair.Key),Slot);
                // Runtime fast builds skip UV density analysis. Tri maps 150 cm per UV.
                Material.UVChannelData=FMeshUVChannelInfo(150.f);
            }
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bAllowCpuAccess=true;
            Params.bMarkPackageDirty=false;
            Params.bCommitMeshDescription=false;
            Params.bFastBuild=true;
            return Out->BuildFromMeshDescriptions({&Mesh},Params)?Out:nullptr;
        }
    };
}
