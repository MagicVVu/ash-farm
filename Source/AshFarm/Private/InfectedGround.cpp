#include "InfectedGround.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace InfectedGround
{
    constexpr double Rise=36., Drop=46., GroundGap=1.5;

    static bool FloorAt(UWorld& World,const FCollisionQueryParams& Query,FVector& Point)
    {
        const FVector Start=Point+FVector(0,0,Rise);
        const FVector End=Point-FVector(0,0,Drop);
        FHitResult Hit;
        if (World.LineTraceSingleByChannel(Hit,Start,End,ECC_Pawn,Query))
        {
            if (Hit.bStartPenetrating) return false;
            if (Hit.ImpactNormal.Z>=.78)
            {
                Point.Z=Hit.ImpactPoint.Z+GroundGap;
                return true;
            }
        }
        // The beveled ends of StoreyShell's rotated ramps meet the landing
        // along a narrow seam. Bridge that seam, never an unsupported ledge.
        const FVector Sole(0,0,9);
        if (!World.SweepSingleByChannel(Hit,Start+Sole,End+Sole,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeSphere(9),Query) || Hit.bStartPenetrating || Hit.Normal.Z<.78) return false;
        Point.Z=Hit.Location.Z-Sole.Z+GroundGap;
        return true;
    }

    bool Travel(const AActor& Body,const FVector& From,const FVector& Delta,
        float Scale,FVector& To,FVector& Wall)
    {
        UWorld& World=*Body.GetWorld();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(InfectedMove),false,&Body);
        // Match Breach::Clear's footprint and leave room for the feet to
        // articulate. Keep the head at the actual scaled hitbox height.
        const FVector Centre(0,0,95*Scale);
        const auto Hull=FCollisionShape::MakeCapsule(31*Scale,83*Scale);
        FHitResult Block;
        auto Sweep=[&](const FVector& A,const FVector& B)
        {
            return World.SweepSingleByChannel(Block,A+Centre,B+Centre,FQuat::Identity,ECC_Pawn,Hull,Query);
        };

        Wall=FVector::ZeroVector;
        To=From;
        // Subdivide runner lunges so each probe starts at the last tread.
        const int32 Count=FMath::Max(1,FMath::CeilToInt(Delta.Size2D()/28.));
        const FVector Stride=FVector(Delta.X,Delta.Y,0)/Count;
        for (int32 I=0;I<Count;++I)
        {
            const FVector Start=To;
            To+=Stride;
            if (!FloorAt(World,Query,To)) return false;
            if (!Sweep(Start,To)) continue;
            Wall=Block.ImpactNormal.GetSafeNormal2D();
            if (Block.bStartPenetrating || Block.ImpactPoint.Z>Start.Z+Rise ||
                Block.Normal.Z<0.) return false;

            // A riser can meet the front of the capsule before its centre
            // passes the edge. Sweep up, across and down, respecting lintels.
            double Lift=Rise;
            if (Sweep(Start,Start+FVector(0,0,Lift)))
            {
                if (Block.bStartPenetrating) return false;
                Lift=Block.Distance-.5;
                if (Lift<=0. || Start.Z+Lift<To.Z) return false;
            }
            const FVector Raised=Start+FVector(0,0,Lift);
            const FVector Across=Raised+Stride;
            if (Sweep(Raised,Across))
            {
                Wall=Block.ImpactNormal.GetSafeNormal2D();
                return false;
            }
            if (Across.Z>To.Z && Sweep(Across,To))
            {
                if (Block.bStartPenetrating || Block.Normal.Z<=0. ||
                    Block.ImpactPoint.Z>Start.Z+Rise) return false;
                To.Z=Block.Location.Z-Centre.Z+.5;
            }
            Wall=FVector::ZeroVector;
        }
        return true;
    }

    FVector Slide(const FVector& Heading,const FVector& Wall,float Steering,const FVector& Previous)
    {
        const FVector Tangent(-Wall.Y,Wall.X,0);
        const double Along=FVector::DotProduct(Heading,Tangent);
        // Keep the chosen end of a facade until we clear it or meet a new
        // face. Otherwise the vector towards a player behind it reverses
        // our slide as soon as we pass their perpendicular projection.
        const double Prior=FVector::DotProduct(Previous,Tangent);
        const double Sign=FMath::Abs(Prior)>.85 ? FMath::Sign(Prior) :
            (FMath::Abs(Along)<.35*Heading.Size2D() ? Steering : FMath::Sign(Along));
        return (Tangent*Sign+Wall*.015).GetSafeNormal2D()*Heading.Size2D();
    }
}
