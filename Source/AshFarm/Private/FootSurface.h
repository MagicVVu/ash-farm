#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"

namespace AshFoot
{
    enum class ESurface : uint8 { Hard, Dirt, Wood, Metal };

    namespace Detail
    {
        inline ESurface Finish(FName Material)
        {
            // Exact asset names. In particular, sandstone and concrete shop floors are hard.
            static const TMap<FName, ESurface> Finishes = {
                {"M_alluvium", ESurface::Dirt}, {"M_gravel", ESurface::Dirt}, {"M_dune_sand", ESurface::Dirt},
                {"M_silt", ESurface::Dirt}, {"M_tilled", ESurface::Dirt}, {"M_moist", ESurface::Dirt},
                {"MI_Relic_gravel", ESurface::Dirt},
                {"M_wood", ESurface::Wood}, {"M_bark", ESurface::Wood},
                {"M_tread", ESurface::Metal}, {"M_hatch", ESurface::Metal}, {"M_steel", ESurface::Metal},
                {"M_zinc", ESurface::Metal}, {"M_nickel", ESurface::Metal}, {"M_alloy", ESurface::Metal},
                {"M_rust", ESurface::Metal}, {"M_brass", ESurface::Metal}, {"M_painted", ESurface::Metal},
                {"M_patina", ESurface::Metal}, {"M_dark", ESurface::Metal},
                {"MI_Relic_steel", ESurface::Metal}, {"MI_Relic_zinc", ESurface::Metal},
                {"MI_Relic_brass", ESurface::Metal}, {"MI_Relic_rust", ESurface::Metal},
                {"MI_Relic_painted", ESurface::Metal}, {"MI_Relic_patina", ESurface::Metal},
                {"MI_Relic_dark", ESurface::Metal}
            };
            return Finishes.FindRef(Material);
        }

        // Farmstead::Install stretches a single 100 cm cube over the yard. CausewayFinish,
        // Fields and Groundwork lay non-colliding finishes on that cube. Only resolve
        // these footprints after hitting the tagged slab, never through an upper floor.
        inline ESurface Yard(const FVector& CubePoint)
        {
            const double North = CubePoint.X * 148.4 - 2000.;
            const double East = CubePoint.Y * 84.4;
            const double Side = FMath::Abs(East);
            if (Side <= 290 && FMath::Abs(North + 9129) <= 69.5) return ESurface::Metal;
            if (North >= -9120 && North < 0 && Side <= 306) return ESurface::Hard;
            if (FMath::Abs(Side - 471) <= 76.5)
                for (int Center : {-1150, -3350, -5550})
                    for (int Bridge : {-760, 0, 760})
                        if (FMath::Abs(North - Center - Bridge) <= 61.5) return ESurface::Metal;
            if (FMath::Abs(East - 3070) <= 166)
                for (int Door : {-450, -2460, -4540})
                    if (FMath::Abs(North - Door + 560) <= 72.5) return ESurface::Wood;
            if (North >= 0 && North <= 2700)
            {
                if (FMath::Abs(North - 882) <= 118.5 && East >= 1169 && East <= 1946) return ESurface::Wood;
                if (FMath::Abs(Side - 532) <= 14.5 && FMath::Abs(North - 1340) <= 1305) return ESurface::Metal;
                if (Side <= 2180 || (East >= -3840 && East < -2180 && North <= 2610)) return ESurface::Hard;
            }
            return ESurface::Dirt;
        }
    }

    // Called at foot contact. Reuse CharacterMovement's actual supporting component.
    inline ESurface Surface(const FHitResult& Hit)
    {
        auto* Part = Hit.GetComponent();
        if (!Part) return ESurface::Hard;
        const AActor* Owner = Part->GetOwner();
        if (Owner && Owner->ActorHasTag("ProductionField")) return ESurface::Dirt;
        auto* Mesh = Cast<UStaticMeshComponent>(Part);
        if (!Mesh)
        {
            // AshFarmWarehouse attaches each collision box to the tagged visual part.
            const auto* Parent = Part->GetAttachParent();
            if (Parent && Parent->ComponentHasTag("Pallets")) return ESurface::Wood;
            if (Parent && Parent->ComponentHasTag("PalletJack")) return ESurface::Metal;
            if (Parent && Parent->ComponentHasTag("Apron"))
            {
                // exterior.py::_freight_scale, with Y reversed by import_station.ue_position.
                const FVector P = Parent->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint);
                if (P.X >= 455 && P.X <= 745 && P.Y >= 766 && P.Y <= 1085) return ESurface::Metal;
            }
            return ESurface::Hard;
        }

        const UStaticMesh* Asset = Mesh->GetStaticMesh();
        if (!Asset) return ESurface::Hard;
        const FName Name = Asset->GetFName();
        // StoreyShell hides only its smooth cube ramps. UBoxComponent blockers are
        // also invisible by default, so visibility alone cannot identify stairs.
        if (Name == "Cube" && !Mesh->IsVisible() && Owner && Owner->ActorHasTag("CityStorey"))
            return ESurface::Metal;
        if (Mesh->GetNumMaterials() == 1)
        {
            const auto* Mat = Mesh->GetMaterial(0);
            if (!Mat) return ESurface::Hard;
            if (Name == "Cube" && Mat->GetFName() == "M_alluvium" && Owner && Owner->ActorHasTag("FarmGround"))
                return Detail::Yard(Mesh->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint));
            return Detail::Finish(Mat->GetFName());
        }

        int32 Face = Hit.FaceIndex;
        if (Face == INDEX_NONE)
        {
            // A movement sweep usually omits the triangle index. Only triangle-backed
            // mixed meshes need a local contact probe. Never trace the world or other actors.
            const auto* Body = Asset->GetBodySetup();
            if (Body && Body->CollisionTraceFlag == CTF_UseComplexAsSimple && Mesh->IsRegistered())
            {
                FCollisionQueryParams Params(SCENE_QUERY_STAT(AshFootContact), true);
                Params.bReturnFaceIndex = true;
                const FVector Offset(0, 0, 3);
                FHitResult Contact;
                if (Mesh->LineTraceComponent(Contact, Hit.ImpactPoint + Offset, Hit.ImpactPoint - Offset, Params))
                    Face = Contact.FaceIndex;
            }
        }
        if (Face >= 0)
        {
            int32 Section = INDEX_NONE;
            if (const auto* Mat = Mesh->GetMaterialFromCollisionFaceIndex(Face, Section))
                return Detail::Finish(Mat->GetFName());
        }

        // Convex proxies in Homestead are shared by all material slots.
        if (Name == "SM_HomeShell" || Name == "SM_Terrace")
        {
            const FVector Local = Mesh->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint);
            if (Name == "SM_HomeShell") return Local.Z < 150 ? ESurface::Wood : ESurface::Metal;
            if (FMath::Abs(Local.X - 3) <= 230.5 && FMath::Abs(Local.Y + 18) <= 361) return ESurface::Wood;
        }
        if (Name == "SM_NY_Desert" || Name == "SM_NY_Farm") return ESurface::Dirt;
        return ESurface::Hard;
    }
}
